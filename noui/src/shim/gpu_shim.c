/*
 * noui SDL_GPU backend shim —— 用 SDL_GPU (Metal/Vulkan/DX12) 画彩色四边形与纹理。
 * 与 shim.c (SDL_Render 回退) 并列：此文件导出 noui_gpu_* 标量 FFI。
 *
 * 阶段79：只有彩色矩形（无纹理管线）。
 * 阶段82：补齐纹理管线 ——
 *   - 纹理注册表：PNG 图片与文字蒙版纹理共用（id 从 1 起，0=无效）；
 *   - 两条图形管线：四边形（片元 SDF 圆角，aux 携带 size/rad）与纹理采样；
 *   - 指令按 Scene 顺序入 op 队列，帧末按序绘制，保证 z 序与软件后端一致；
 *   - alpha 混合打开（src_alpha / one_minus_src_alpha），半透明主题色生效；
 *   - 文字走 TTF -> surface -> RGBA 纹理（白底 alpha 蒙版，着色时乘颜色），
 *     按字符串做 LRU 缓存，避免每帧重建纹理。
 * MSL shader 以源码形式交给 SDL_CreateGPUShader (format=MSL)，macOS 走 Metal。
 */
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdlib.h>
#include <string.h>
#include <math.h>
#include "gpu_shim.h"
#include "img_png.h"

/* ---- 顶点格式 ----
 * 四边形：clip pos(2) + uv(2) + color(4) + aux(3: sx, sy, rad) = 48 bytes。
 * 纹理：  clip pos(2) + uv(2) + color(4) = 32 bytes。 */
typedef struct { float x, y, u, v, r, g, b, a, sx, sy, rad; } QVert;
typedef struct { float x, y, u, v, r, g, b, a; } TVert;

enum { OP_QUAD = 0, OP_TEX = 1 };
typedef struct {
    int kind;
    int start;          /* 在各自顶点数组里的起始下标（顶点序号） */
    long long tex;      /* OP_TEX：纹理 id */
    /* 入队时的裁剪快照（物理像素坐标；con=0 表示不裁剪）。op 在帧提交时才绘制，
     * 所以裁剪必须随 op 走，而不是靠绘制时的全局状态。 */
    int con, cx, cy, cw, ch;
} Op;

/* 当前裁剪矩形（由 noui_gpu_clip 设置，ops_push 时快照进 op） */
static int g_clip_con = 0;
static int g_clip_x = 0, g_clip_y = 0, g_clip_w = 0, g_clip_h = 0;

#define NOUI_GPU_TEX_MAX 256
#define NOUI_GPU_TEXT_MAX 128

static SDL_GPUDevice *g_dev = NULL;
static SDL_Window *g_win = NULL;
static SDL_GPUGraphicsPipeline *g_pipe_quad = NULL;
static SDL_GPUGraphicsPipeline *g_pipe_tex = NULL;
static SDL_GPUSampler *g_smp = NULL;

static QVert *g_qv = NULL;
static int g_qn = 0, g_qcap = 0;
static TVert *g_tv = NULL;
static int g_tn = 0, g_tcap = 0;
static Op *g_ops = NULL;
static int g_on = 0, g_ocap = 0;

static SDL_GPUTexture *g_tex[NOUI_GPU_TEX_MAX];
static Uint32 g_tex_w[NOUI_GPU_TEX_MAX];
static Uint32 g_tex_h[NOUI_GPU_TEX_MAX];

/* 文字纹理缓存（key -> 纹理 id），LRU 淘汰 */
typedef struct { char *key; long long id; int tick; } TextEnt;
static TextEnt g_texts[NOUI_GPU_TEXT_MAX];
static int g_tick = 0;

static TTF_Font *g_font = NULL;

/* CJK 字形回退（定义在候选表之后，这里先声明供字体初始化调用） */
static void gpu_fallbacks_clear(void);
static void gpu_fallbacks_attach(TTF_Font *font, double ptsize);
/* 清屏色（由 noui_gpu_set_clear 设置，默认深灰蓝） */
static float g_clear_r = 0.12f, g_clear_g = 0.12f, g_clear_b = 0.16f, g_clear_a = 1.0f;

/* ============================================================================
 * MSL 着色器
 * ============================================================================ */
/* 四边形：aux.xy = 盒子像素尺寸，aux.z = 圆角半径；片元用 SDF 画圆角 + 边缘 AA */
static const char *VS_QUAD_MSL =
"#include <metal_stdlib>\n"
"using namespace metal;\n"
"struct VSIn {\n"
"    float2 pos [[attribute(0)]]; float2 uv [[attribute(1)]];\n"
"    float4 color [[attribute(2)]]; float3 aux [[attribute(3)]];\n"
"};\n"
"struct VSOut { float4 pos [[position]]; float2 uv; float4 color; float3 aux; };\n"
"vertex VSOut vs_quad(VSIn in [[stage_in]]) {\n"
"    VSOut o; o.pos = float4(in.pos, 0.0, 1.0); o.uv = in.uv;\n"
"    o.color = in.color; o.aux = in.aux; return o;\n"
"}\n";

static const char *FRAG_QUAD_MSL =
"#include <metal_stdlib>\n"
"using namespace metal;\n"
"struct VSOut { float4 pos [[position]]; float2 uv; float4 color; float3 aux; };\n"
"fragment float4 fs_quad(VSOut in [[stage_in]]) {\n"
"    float2 size = in.aux.xy;\n"
"    float rad = max(in.aux.z, 0.0);\n"
"    float2 p = in.uv * size - size * 0.5;\n"
"    float2 q = abs(p) - (size * 0.5 - rad);\n"
"    float dist = min(max(q.x, q.y), 0.0) + length(max(q, 0.0)) - rad;\n"
"    float aa = fwidth(dist);\n"
"    float cov = 1.0 - smoothstep(-aa, aa, dist);\n"
"    return float4(in.color.rgb, in.color.a * cov);\n"
"}\n";

/* 纹理：采样后乘顶点色（文字蒙版靠这个染色） */
static const char *VS_TEX_MSL =
"#include <metal_stdlib>\n"
"using namespace metal;\n"
"struct VSIn {\n"
"    float2 pos [[attribute(0)]]; float2 uv [[attribute(1)]];\n"
"    float4 color [[attribute(2)]];\n"
"};\n"
"struct VSOut { float4 pos [[position]]; float2 uv; float4 color; };\n"
"vertex VSOut vs_tex(VSIn in [[stage_in]]) {\n"
"    VSOut o; o.pos = float4(in.pos, 0.0, 1.0); o.uv = in.uv;\n"
"    o.color = in.color; return o;\n"
"}\n";

static const char *FRAG_TEX_MSL =
"#include <metal_stdlib>\n"
"using namespace metal;\n"
"struct VSOut { float4 pos [[position]]; float2 uv; float4 color; };\n"
"fragment float4 fs_tex(VSOut in [[stage_in]], texture2d<float> tex [[texture(0)]],\n"
"                       sampler smp [[sampler(0)]]) {\n"
"    float4 c = tex.sample(smp, in.uv);\n"
"    return float4(c.rgb * in.color.rgb, c.a * in.color.a);\n"
"}\n";

static SDL_GPUShader *load_shader(const char *src, const char *entry,
                                  SDL_GPUShaderStage stage, Uint32 nsamp) {
    SDL_GPUShaderCreateInfo ci;
    SDL_zero(ci);
    ci.code_size = strlen(src);
    ci.code = (const Uint8 *)src;
    ci.entrypoint = entry;
    ci.format = SDL_GPU_SHADERFORMAT_MSL;
    ci.stage = stage;
    /* SDL_GPU 依赖调用方声明的资源数：为 0 时 Metal 后端不会下发
     * setFragmentSamplerStates，Metal 校验层会以「missing Sampler binding」中止。 */
    ci.num_samplers = nsamp;
    return SDL_CreateGPUShader(g_dev, &ci);
}

/* 标准 alpha 混合（两个管线共用，保证行为一致） */
static SDL_GPUColorTargetBlendState make_blend(void) {
    SDL_GPUColorTargetBlendState b;
    SDL_zero(b);
    b.src_color_blendfactor = SDL_GPU_BLENDFACTOR_SRC_ALPHA;
    b.dst_color_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    b.color_blend_op = SDL_GPU_BLENDOP_ADD;
    b.src_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE;
    b.dst_alpha_blendfactor = SDL_GPU_BLENDFACTOR_ONE_MINUS_SRC_ALPHA;
    b.alpha_blend_op = SDL_GPU_BLENDOP_ADD;
    b.enable_blend = true;
    return b;
}

/* ============================================================================
 * 设备 / 窗口
 * ============================================================================ */
int noui_gpu_init(void) {
    if (!SDL_Init(SDL_INIT_VIDEO)) return 0;
    if (!TTF_Init()) return 0;
    g_dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, true, NULL);
    return g_dev ? 1 : 0;
}

/* GPU 后端是否已初始化（app-shutdown 依此选择清理路径）。 */
int noui_gpu_active(void) { return g_dev != NULL; }

/* 设置清屏色（0..255），下一帧 frame() 生效。 */
void noui_gpu_set_clear(int r, int g, int b, int a) {
    g_clear_r = r / 255.0f;
    g_clear_g = g / 255.0f;
    g_clear_b = b / 255.0f;
    g_clear_a = a / 255.0f;
}

static void make_pipeline(SDL_GPUShader *vs, SDL_GPUShader *fs, int textured,
                          SDL_GPUGraphicsPipeline **out) {
    SDL_GPUVertexBufferDescription vb = { 0, textured ? sizeof(TVert) : sizeof(QVert),
                                          SDL_GPU_VERTEXINPUTRATE_VERTEX, 0 };
    SDL_GPUVertexAttribute attrs[4];
    attrs[0].location = 0; attrs[0].buffer_slot = 0;
    attrs[0].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2; attrs[0].offset = 0;
    attrs[1].location = 1; attrs[1].buffer_slot = 0;
    attrs[1].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT2; attrs[1].offset = 8;
    attrs[2].location = 2; attrs[2].buffer_slot = 0;
    attrs[2].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT4; attrs[2].offset = 16;
    Uint32 nattr = 3;
    if (!textured) {
        attrs[3].location = 3; attrs[3].buffer_slot = 0;
        attrs[3].format = SDL_GPU_VERTEXELEMENTFORMAT_FLOAT3; attrs[3].offset = 32;
        nattr = 4;
    }

    SDL_GPUGraphicsPipelineCreateInfo pci;
    SDL_zero(pci);
    pci.vertex_shader = vs;
    pci.fragment_shader = fs;
    pci.vertex_input_state.vertex_buffer_descriptions = &vb;
    pci.vertex_input_state.num_vertex_buffers = 1;
    pci.vertex_input_state.vertex_attributes = attrs;
    pci.vertex_input_state.num_vertex_attributes = nattr;
    pci.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    /* target format must match the swapchain */
    SDL_GPUColorTargetDescription ctd;
    SDL_zero(ctd);
    ctd.format = SDL_GetGPUSwapchainTextureFormat(g_dev, g_win);
    ctd.blend_state = make_blend();
    pci.target_info.num_color_targets = 1;
    pci.target_info.color_target_descriptions = &ctd;
    *out = SDL_CreateGPUGraphicsPipeline(g_dev, &pci);
}

long long noui_gpu_window_create(const char *title, int w, int h) {
    if (!g_dev) return 0;
    /* 与软件后端一致：高 DPI 后备缓冲。GPU 顶点已按窗口尺寸归一化到
     * [-1,1]，逻辑坐标会自动铺满物理 swapchain，无需额外 scale。 */
    g_win = SDL_CreateWindow(title, w, h, SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (!g_win) return 0;
    if (!SDL_ClaimWindowForGPUDevice(g_dev, g_win)) return 0;

    SDL_GPUShader *vq = load_shader(VS_QUAD_MSL, "vs_quad", SDL_GPU_SHADERSTAGE_VERTEX, 0);
    SDL_GPUShader *fq = load_shader(FRAG_QUAD_MSL, "fs_quad", SDL_GPU_SHADERSTAGE_FRAGMENT, 0);
    SDL_GPUShader *vt = load_shader(VS_TEX_MSL, "vs_tex", SDL_GPU_SHADERSTAGE_VERTEX, 0);
    SDL_GPUShader *ft = load_shader(FRAG_TEX_MSL, "fs_tex", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    if (!vq || !fq || !vt || !ft) return 0;

    make_pipeline(vq, fq, 0, &g_pipe_quad);
    make_pipeline(vt, ft, 1, &g_pipe_tex);

    SDL_GPUSamplerCreateInfo si;
    SDL_zero(si);
    si.min_filter = SDL_GPU_FILTER_LINEAR;
    si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    g_smp = SDL_CreateGPUSampler(g_dev, &si);

    SDL_ReleaseGPUShader(g_dev, vq);
    SDL_ReleaseGPUShader(g_dev, fq);
    SDL_ReleaseGPUShader(g_dev, vt);
    SDL_ReleaseGPUShader(g_dev, ft);
    return g_pipe_quad && g_pipe_tex ? (long long)(void *)g_win : 0;
}

long long noui_gpu_window_get_size(void) {
    if (!g_win) return 0;
    int w = 0, h = 0;
    SDL_GetWindowSize(g_win, &w, &h);
    return ((long long)w << 32) | (unsigned int)h;
}

/* ============================================================================
 * 窗口选项（阶段52 补齐 GPU 侧）
 * 与 shim.c 的同名函数一一对应，只是作用对象从 g_window 换成 g_win。
 * app-window-apply 每帧无脑推，所以每个 setter 都必须是幂等的空转友好。
 * ========================================================================== */
void noui_gpu_window_set_title(const char *title) {
    if (g_win && title) SDL_SetWindowTitle(g_win, title);
}

void noui_gpu_window_set_resizable(int yes) {
    if (g_win) SDL_SetWindowResizable(g_win, yes ? true : false);
}

void noui_gpu_window_set_min_size(int w, int h) {
    if (g_win) SDL_SetWindowMinimumSize(g_win, w, h);
}

void noui_gpu_window_set_max_size(int w, int h) {
    if (g_win) SDL_SetWindowMaximumSize(g_win, w, h);
}

void noui_gpu_window_set_fullscreen(int yes) {
    if (g_win) SDL_SetWindowFullscreen(g_win, yes ? true : false);
}

/* 最大化保留边框 / 标题栏，撤销走 SDL_RestoreWindow（set_size 会掉回建窗尺寸）。 */
void noui_gpu_window_set_maximized(int yes) {
    if (!g_win) return;
    if (yes) SDL_MaximizeWindow(g_win);
    else SDL_RestoreWindow(g_win);
}

void noui_gpu_window_set_always_on_top(int yes) {
    if (g_win) SDL_SetWindowAlwaysOnTop(g_win, yes ? true : false);
}

void noui_gpu_window_set_bordered(int yes) {
    if (g_win) SDL_SetWindowBordered(g_win, yes ? true : false);
}

void noui_gpu_window_set_opacity(double o) {
    if (!g_win) return;
    if (o < 0.0) o = 0.0;
    if (o > 1.0) o = 1.0;
    SDL_SetWindowOpacity(g_win, (float)o);
}

void noui_gpu_window_set_size(int w, int h) {
    if (g_win) SDL_SetWindowSize(g_win, w, h);
}

long long noui_gpu_window_get_flags(void) {
    if (!g_win) return 0;
    return (long long)SDL_GetWindowFlags(g_win);
}

const char *noui_gpu_window_get_title(void) {
    if (!g_win) return "";
    const char *t = SDL_GetWindowTitle(g_win);
    return t ? t : "";
}

long long noui_gpu_display_scale1000(void) {
    if (!g_win) return 1000;
    float s = SDL_GetWindowDisplayScale(g_win);
    if (!(s > 0.0f)) return 1000;
    return (long long)(s * 1000.0f + 0.5f);
}

/* 场景坐标是逻辑像素，SDL_SetGPUScissor 用的是 swapchain 物理像素。
 * 与软件后端 win_render_scale() 保持同一套换算。 */
static float gpu_render_scale(void) {
    if (!g_win) return 1.0f;
    float s = SDL_GetWindowDisplayScale(g_win);
    return (s > 0.0f) ? s : 1.0f;
}

/* ============================================================================
 * 字体与纹理
 * ============================================================================ */

/* 阶段85：最近一次成功的字体路径（DPI 重开时复用同一路径、新字号） */
static char g_font_path[1024] = "";
static double g_font_pts = 0.0;
static double g_gfont_base_pts = 0.0;  /* 未乘 DPI 的基准字号 */

/* 纹理来源：0 = 图片（img-load），1 = 文字（text-load，随字号作废）。 */
static Uint8 g_tex_src[NOUI_GPU_TEX_MAX];

static void drop_texture_at(int i);   /* 前向声明：定义在纹理区之后 */

/* 顺序必须是「先 Open 新的，成功后再 Close 旧的」：反过来的话，候选路径失败时
 * 旧字体已被关掉，重开会把可用状态弄丢。 */
int noui_gpu_font_init(const char *path, double ptsize) {
    float dpi = 1.0f;
    if (g_win) { float ds = SDL_GetWindowDisplayScale(g_win); if (ds > 0.0f) dpi = ds; }
    double base_pts = ptsize / dpi;
    if (g_font) {
        TTF_Font *f = TTF_OpenFont(path, (float)ptsize);
        if (!f) return 0;
        /* 重开（DPI 变化）：字号变了，文字纹理与文字缓存条目全部作废。
         * 只 drop 纹理不够——g_texts[] 里仍留着旧 id，命中会返回悬垂引用；
         * 所以连条目（key/id）一起清空。图片纹理不受影响。 */
        for (int i = 0; i < NOUI_GPU_TEX_MAX; i++) {
            if (g_tex_src[i]) drop_texture_at(i);
        }
        for (int i = 0; i < NOUI_GPU_TEXT_MAX; i++) {
            free(g_texts[i].key);
            g_texts[i].key = NULL;
            g_texts[i].id = 0;
        }
        gpu_fallbacks_clear();
        TTF_CloseFont(g_font);
        g_font = f;
        snprintf(g_font_path, sizeof(g_font_path), "%s", path);
        g_font_pts = ptsize;
        g_gfont_base_pts = base_pts;
        gpu_fallbacks_attach(f, ptsize);
        return 1;
    }
    TTF_Font *f = TTF_OpenFont(path, (float)ptsize);
    if (!f) return 0;
    g_font = f;
    snprintf(g_font_path, sizeof(g_font_path), "%s", path);
    g_font_pts = ptsize;
    g_gfont_base_pts = base_pts;
    gpu_fallbacks_attach(f, ptsize);
    return 1;
}

const char *noui_gpu_font_path(void) { return g_font_path; }

double noui_gpu_font_size(void) { return g_font_pts; }

/* 与软件后端 noui_font_line_h100 对称：em box 逻辑像素高 ×100。
 * 字体按 ptsize=16*scale 打开，纹理物理高 = TTF_GetFontHeight，
 * 绘制在逻辑坐标系里进行，故除以 gpu_render_scale 换算回逻辑高。
 * 无字体返回 0。 */
long long noui_gpu_font_line_h100(void) {
    if (!g_font) return 0;
    float s = gpu_render_scale();
    if (!(s > 0.0f)) s = 1.0f;
    int ph = TTF_GetFontHeight(g_font);
    return (long long)(ph * 100.0f / s + 0.5f);
}

int noui_gpu_font_active(void) { return g_font ? 1 : 0; }

void noui_gpu_font_close(void) {
    gpu_fallbacks_clear();
    if (g_font) { TTF_CloseFont(g_font); g_font = NULL; }
}

/* 阶段85：GPU 后端的候选清单（与软件后端同语义，逐条 malloc、无长度上限）。
 * Nolang 侧存不了多字符串，所以 add/count/at/defaults 都下沉到 C；Nolang
 * 只做「按序尝试」的循环。扩容与存储策略与软件后端一致。 */
/* g_font_path 仍是有界缓冲（只记「最近一次打开成功」的路径，能打开说明它
 * 没超过文件系统上限）；候选清单本身无长度限制。 */
static char **g_gfcands = NULL;
static int g_ngfcands = 0;
static int g_gfcap = 0;

static const char *GPU_FONT_DEFAULTS[5] = {
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
    "/System/Library/Fonts/Hiragino Sans GB.ttc",
    "/Library/Fonts/Arial.ttf",
    "/System/Library/Fonts/Menlo.ttc"
};

/* 与软件后端同表：主字体缺字时按序补中日韩字形。 */
static const char *GPU_CJK_FALLBACKS[] = {
    "/System/Library/Fonts/Hiragino Sans GB.ttc",
    "/System/Library/Fonts/ヒラギノ角ゴシック W4.ttc",
    "/System/Library/Fonts/AppleSDGothicNeo.ttc",
    "/System/Library/Fonts/Supplemental/Songti.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJKjp-Regular.otf",
    "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
    "C:\\Windows\\Fonts\\msyh.ttc",
    "C:\\Windows\\Fonts\\YuGothM.ttc",
    "C:\\Windows\\Fonts\\malgun.ttf"
};
#define NOUI_GPU_FB_MAX 16
static TTF_Font *g_gfb[NOUI_GPU_FB_MAX];
static int g_ngfb = 0;

static void gpu_fallbacks_clear(void) {
    int i;
    if (g_font) TTF_ClearFallbackFonts(g_font);
    for (i = 0; i < g_ngfb; i++) {
        if (g_gfb[i]) TTF_CloseFont(g_gfb[i]);
        g_gfb[i] = NULL;
    }
    g_ngfb = 0;
}

static void gpu_fallbacks_attach(TTF_Font *font, double ptsize) {
    int i, ndef = (int)(sizeof(GPU_CJK_FALLBACKS) / sizeof(GPU_CJK_FALLBACKS[0]));
    for (i = 0; i < ndef + g_ngfcands; i++) {
        const char *p = (i < ndef) ? GPU_CJK_FALLBACKS[i] : g_gfcands[i - ndef];
        TTF_Font *fb;
        if (!p || !p[0]) continue;
        if (g_ngfb >= NOUI_GPU_FB_MAX) break;
        if (g_font_path[0] && strcmp(p, g_font_path) == 0) continue;
        fb = TTF_OpenFont(p, (float)ptsize);
        if (!fb) continue;
        if (TTF_AddFallbackFont(font, fb)) {
            g_gfb[g_ngfb++] = fb;
        } else {
            TTF_CloseFont(fb);
        }
    }
}

void noui_gpu_font_cands_clear(void) {
    int k;
    for (k = 0; k < g_ngfcands; k++) free(g_gfcands[k]);
    g_ngfcands = 0;
}
int noui_gpu_font_cands_add(const char *path) {
    char *dup;
    if (!path || !path[0]) return 0;
    if (g_ngfcands >= g_gfcap) {
        int nc = g_gfcap ? g_gfcap * 2 : 8;
        char **buf = (char **)realloc(g_gfcands, (size_t)nc * sizeof(char *));
        if (!buf) return 0;
        g_gfcands = buf;
        g_gfcap = nc;
    }
    dup = strdup(path);
    if (!dup) return 0;
    g_gfcands[g_ngfcands++] = dup;
    return 1;
}
long long noui_gpu_font_cands_count(void) { return g_ngfcands; }
const char *noui_gpu_font_cands_at(long long i) {
    if (i < 0 || i >= g_ngfcands || !g_gfcands[i]) return "";
    return g_gfcands[i];
}
long long noui_gpu_font_defaults_count(void) {
    return (long long)(sizeof(GPU_FONT_DEFAULTS) / sizeof(GPU_FONT_DEFAULTS[0]));
}
const char *noui_gpu_font_defaults_at(long long i) {
    long long n = noui_gpu_font_defaults_count();
    if (i < 0 || i >= n) return "";
    return GPU_FONT_DEFAULTS[i];
}

/* 与软件后端一致：基准用当前记录的字号，scale 下限 1。 */
int noui_gpu_font_reopen(double scale1000) {
    if (!g_font_path[0]) return 0;
    double sc = scale1000 / 1000.0;
    if (sc < 1.0) sc = 1.0;
    double base = g_gfont_base_pts > 0.0 ? g_gfont_base_pts : g_font_pts;
    if (base <= 0.0) base = 16.0;
    return noui_gpu_font_init(g_font_path, base * sc);
}

static SDL_GPUTexture *create_texture(const unsigned char *rgba, int w, int h) {
    if (!g_dev || !rgba || w <= 0 || h <= 0) return NULL;
    /* tci.size / upload 区域长度都是 Uint32：超过 4GiB 时截断会让缓冲建小、
     * memcpy 按原始 size_t 写越界。入口直接拒绝（实际图片远小于该量级）。 */
    if ((size_t)w * (size_t)h * 4 > 0xFFFFFFFFULL) return NULL;
    SDL_GPUTextureCreateInfo ti;
    SDL_zero(ti);
    ti.type = SDL_GPU_TEXTURETYPE_2D;
    ti.format = SDL_GPU_TEXTUREFORMAT_R8G8B8A8_UNORM;
    ti.usage = SDL_GPU_TEXTUREUSAGE_SAMPLER;
    ti.width = (Uint32)w;
    ti.height = (Uint32)h;
    ti.layer_count_or_depth = 1;
    ti.num_levels = 1;
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(g_dev, &ti);
    if (!tex) return NULL;

    size_t bytes = (size_t)w * (size_t)h * 4;
    SDL_GPUTransferBufferCreateInfo tci;
    SDL_zero(tci);
    tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tci.size = (Uint32)bytes;
    SDL_GPUTransferBuffer *xfer = SDL_CreateGPUTransferBuffer(g_dev, &tci);
    if (!xfer) { SDL_ReleaseGPUTexture(g_dev, tex); return NULL; }
    void *dst = SDL_MapGPUTransferBuffer(g_dev, xfer, false);
    if (!dst) {
        SDL_ReleaseGPUTransferBuffer(g_dev, xfer);
        SDL_ReleaseGPUTexture(g_dev, tex);
        return NULL;
    }
    memcpy(dst, rgba, bytes);
    SDL_UnmapGPUTransferBuffer(g_dev, xfer);

    SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(g_dev);
    if (!cb) {
        SDL_ReleaseGPUTransferBuffer(g_dev, xfer);
        SDL_ReleaseGPUTexture(g_dev, tex);
        return NULL;
    }
    SDL_GPUTextureTransferInfo src = { xfer, 0, (Uint32)w, (Uint32)h };
    SDL_GPUTextureRegion dstr = { tex, 0, 0, 0, 0, 0, (Uint32)w, (Uint32)h, 1 };
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cb);
    SDL_UploadToGPUTexture(cp, &src, &dstr, false);
    SDL_EndGPUCopyPass(cp);
    SDL_SubmitGPUCommandBuffer(cb);
    SDL_ReleaseGPUTransferBuffer(g_dev, xfer);
    return tex;
}

/* 注册表：id = 下标 + 1（0 = 无效）。is_text=1 标记文字纹理（字号变了要作废）。
 * 满了返回 0。 */
static long long reg_texture(SDL_GPUTexture *tex, int w, int h, int is_text) {
    int i;
    if (!tex) return 0;
    for (i = 0; i < NOUI_GPU_TEX_MAX; i++) {
        if (!g_tex[i]) {
            g_tex[i] = tex;
            g_tex_w[i] = (Uint32)w;
            g_tex_h[i] = (Uint32)h;
            g_tex_src[i] = is_text ? 1 : 0;
            return (long long)i + 1;
        }
    }
    return 0;
}

static void drop_texture_at(int i) {
    if (i < 0 || i >= NOUI_GPU_TEX_MAX || !g_tex[i]) return;
    SDL_ReleaseGPUTexture(g_dev, g_tex[i]);
    g_tex[i] = NULL;
    g_tex_w[i] = 0;
    g_tex_h[i] = 0;
    g_tex_src[i] = 0;
}

/* 延迟释放：文字 LRU 淘汰时，旧纹理可能仍被本帧已入队的 op 引用（op 的 tex id
 * 要到帧提交绘制时才解引用），当帧立即释放会让那条文字静默不显示。改为标记槽位、
 * 帧末统一释放；槽位在释放前保持占用，顺带避免同帧被 reg_texture 复用而绑错。 */
static int g_drop_slots[NOUI_GPU_TEX_MAX];
static int g_drop_n = 0;

static void drop_texture_deferred(int i) {
    if (i < 0 || i >= NOUI_GPU_TEX_MAX || !g_tex[i]) return;
    if (g_drop_n < (int)(sizeof(g_drop_slots) / sizeof(g_drop_slots[0]))) {
        g_drop_slots[g_drop_n++] = i;
        return;
    }
    drop_texture_at(i);   /* 极端兜底：队列满时立即释放 */
}

static void flush_pending_drops(void) {
    int k;
    for (k = 0; k < g_drop_n; k++) drop_texture_at(g_drop_slots[k]);
    g_drop_n = 0;
}

static unsigned char *read_file_all(const char *path, long *out_len) {
    FILE *f = fopen(path, "rb");
    if (!f) return NULL;
    if (fseek(f, 0, SEEK_END) != 0) { fclose(f); return NULL; }
    long n = ftell(f);
    if (n <= 0) { fclose(f); return NULL; }
    rewind(f);
    unsigned char *buf = (unsigned char *)malloc((size_t)n);
    if (!buf) { fclose(f); return NULL; }
    size_t got = fread(buf, 1, (size_t)n, f);
    fclose(f);
    if (got != (size_t)n) { free(buf); return NULL; }
    *out_len = n;
    return buf;
}

long long noui_gpu_img_load(const char *path) {
    if (!path || !g_dev) return 0;
    long len = 0;
    unsigned char *data = read_file_all(path, &len);
    if (!data) return 0;
    noui_img_t im;
    if (noui_png_decode(data, len, &im) != 0) { free(data); return 0; }
    free(data);
    SDL_GPUTexture *tex = create_texture(im.rgba, im.w, im.h);
    int w = im.w, h = im.h;
    noui_img_free(&im);
    if (!tex) return 0;
    long long id = reg_texture(tex, w, h, 0);
    if (!id) { SDL_ReleaseGPUTexture(g_dev, tex); return 0; }
    return id;
}

long long noui_gpu_tex_size(long long id) {
    int i = (int)id - 1;
    if (i < 0 || i >= NOUI_GPU_TEX_MAX || !g_tex[i]) return 0;
    return ((long long)g_tex_w[i] << 32) | (unsigned int)g_tex_h[i];
}

/* 阶段90：释放图片纹理。走了帧内指令队列，纹理可能还被本帧 op 引用，
 * 所以与文字 LRU 淘汰同样走延迟释放；槽位在帧末 flush 时才真正回收。
 * 1=已安排释放，0=无效 id。 */
int noui_gpu_img_release(long long id) {
    int i = (int)id - 1;
    int k;
    if (i < 0 || i >= NOUI_GPU_TEX_MAX || !g_tex[i]) return 0;
    for (k = 0; k < NOUI_GPU_TEXT_MAX; k++) {
        if (g_texts[k].key && g_texts[k].id == id) {
            free(g_texts[k].key);
            g_texts[k].key = NULL;
            g_texts[k].id = 0;
        }
    }
    drop_texture_deferred(i);
    return 1;
}

static void text_cache_put(const char *text, long long id) {
    int i, victim = -1;
    for (i = 0; i < NOUI_GPU_TEXT_MAX; i++) {
        if (!g_texts[i].key) { victim = i; break; }
        if (victim < 0 || g_texts[i].tick < g_texts[victim].tick) victim = i;
    }
    if (victim < 0) return;
    if (g_texts[victim].key) {
        /* 淘汰：清掉缓存条目，但纹理延迟到帧末释放（见 drop_texture_deferred）。 */
        long long old = g_texts[victim].id;
        free(g_texts[victim].key);
        g_texts[victim].key = NULL;
        g_texts[victim].id = 0;
        drop_texture_deferred((int)old - 1);
    }
    g_texts[victim].key = strdup(text);
    g_texts[victim].id = id;
    g_texts[victim].tick = ++g_tick;
}

/* 文字 -> 白底 alpha 蒙版纹理（带 LRU 缓存）。无字体返回 0。 */
long long noui_gpu_text_load(const char *text) {
    if (!text || !g_font || !g_dev) return 0;
    int i;
    for (i = 0; i < NOUI_GPU_TEXT_MAX; i++) {
        if (g_texts[i].key && strcmp(g_texts[i].key, text) == 0) {
            /* 命中必须确认纹理还在：正常路径下 font_init 会清空条目，
             * 但淘汰与异常路径可能留下 id 指向已释放的槽位。 */
            long long id = g_texts[i].id;
            if (id <= 0 || id > NOUI_GPU_TEX_MAX || !g_tex[id - 1]) {
                free(g_texts[i].key);
                g_texts[i].key = NULL;
                g_texts[i].id = 0;
                break;
            }
            g_texts[i].tick = ++g_tick;
            return id;
        }
    }
    SDL_Color fg = { 255, 255, 255, 255 };
    SDL_Surface *surf = TTF_RenderText_Blended(g_font, text, 0, fg);
    if (!surf) return 0;
    /* SDL 的 RGBA8888 在内存里是 A,B,G,R（小端），而 GPU R8G8B8A8_UNORM 期望
     * 字节序 R,G,B,A；SDL_PIXELFORMAT_ABGR8888 在小端机上正是 R,G,B,A。 */
    SDL_Surface *rgba = SDL_ConvertSurface(surf, SDL_PIXELFORMAT_ABGR8888);
    SDL_DestroySurface(surf);
    if (!rgba) return 0;
    SDL_GPUTexture *tex = create_texture((const unsigned char *)rgba->pixels,
                                         rgba->w, rgba->h);
    int w = rgba->w, h = rgba->h;
    SDL_DestroySurface(rgba);
    if (!tex) return 0;
    long long id = reg_texture(tex, w, h, 1);
    if (!id) { SDL_ReleaseGPUTexture(g_dev, tex); return 0; }
    text_cache_put(text, id);
    return id;
}

/* ============================================================================
 * 指令入队（帧内累积，frame() 统一绘制）
 * ============================================================================ */
static void get_view(int *vw, int *vh) {
    *vw = 200; *vh = 150;
    if (g_win) SDL_GetWindowSize(g_win, vw, vh);
    if (*vw <= 0 || *vh <= 0) { *vw = 200; *vh = 150; }
}

static void ops_push(int kind, int start, long long tex) {
    if (g_on + 1 > g_ocap) {
        int cap = g_ocap ? g_ocap * 2 : 128;
        Op *nv = (Op *)realloc(g_ops, (size_t)cap * sizeof(Op));
        if (!nv) return;
        g_ops = nv; g_ocap = cap;
    }
    g_ops[g_on].kind = kind;
    g_ops[g_on].start = start;
    g_ops[g_on].tex = tex;
    g_ops[g_on].con = g_clip_con;
    g_ops[g_on].cx = g_clip_x;
    g_ops[g_on].cy = g_clip_y;
    g_ops[g_on].cw = g_clip_w;
    g_ops[g_on].ch = g_clip_h;
    g_on++;
}

/* 设置 / 清除当前裁剪矩形。调用方传逻辑像素；SDL_SetGPUScissor 使用物理像素，
 * 所以这里和软件后端 noui_clip 一样先乘 display scale，再按物理窗口裁剪。 */
void noui_gpu_clip(int clear, int x, int y, int w, int h) {
    if (clear || w <= 0 || h <= 0) { g_clip_con = 0; return; }
    float s = gpu_render_scale();
    int px = (int)floorf((float)x * s + 0.5f);
    int py = (int)floorf((float)y * s + 0.5f);
    int pw = (int)floorf((float)w * s + 0.5f);
    int ph = (int)floorf((float)h * s + 0.5f);

    int vpw = 0, vph = 0;
    if (g_win) SDL_GetWindowSizeInPixels(g_win, &vpw, &vph);
    if (vpw > 0 && vph > 0) {
        if (px < 0) { pw += px; px = 0; }
        if (py < 0) { ph += py; py = 0; }
        if (px > vpw) px = vpw;
        if (py > vph) py = vph;
        if (pw > vpw - px) pw = vpw - px;
        if (ph > vph - py) ph = vph - py;
    }

    g_clip_con = (pw > 0 && ph > 0);
    g_clip_x = px; g_clip_y = py; g_clip_w = pw; g_clip_h = ph;
}

static void quad_push(const double px[4], const double py[4], double w, double h,
                      double rad, int r, int g, int b, int a) {
    int vw, vh;
    get_view(&vw, &vh);
    if (g_qn + 6 > g_qcap) {
        int cap = g_qcap ? g_qcap * 2 : 256;
        while (cap < g_qn + 6) cap *= 2;
        QVert *nv = (QVert *)realloc(g_qv, (size_t)cap * sizeof(QVert));
        if (!nv) return;
        g_qv = nv; g_qcap = cap;
    }
    int st = g_qn;
    float cr = r / 255.0f, cg = g / 255.0f, cb = b / 255.0f, ca = a / 255.0f;
    float sx = (float)w, sy = (float)h, sr = (float)rad;
    QVert v[6];
    static const float U[6] = { 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f };
    static const float V[6] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f };
    static const int MAP[6] = { 0, 1, 2, 1, 3, 2 };
    int k;
    for (k = 0; k < 6; k++) {
        int m = MAP[k];
        v[k].x = (float)(px[m] / vw * 2.0 - 1.0);
        v[k].y = (float)(1.0 - py[m] / vh * 2.0);
        v[k].u = U[k]; v[k].v = V[k];
        v[k].r = cr; v[k].g = cg; v[k].b = cb; v[k].a = ca;
        v[k].sx = sx; v[k].sy = sy; v[k].rad = sr;
    }
    memcpy(g_qv + g_qn, v, sizeof(v));
    g_qn += 6;
    ops_push(OP_QUAD, st, 0);
}

static void tex_push(long long id, double x, double y, double w, double h,
                     double angle, int flip, int r, int g, int b, int a) {
    int vw, vh;
    get_view(&vw, &vh);
    int i = (int)id - 1;
    if (i < 0 || i >= NOUI_GPU_TEX_MAX || !g_tex[i]) return;
    if (g_tn + 6 > g_tcap) {
        int cap = g_tcap ? g_tcap * 2 : 128;
        while (cap < g_tn + 6) cap *= 2;
        TVert *nv = (TVert *)realloc(g_tv, (size_t)cap * sizeof(TVert));
        if (!nv) return;
        g_tv = nv; g_tcap = cap;
    }
    int st = g_tn;
    double cx = x + w * 0.5, cy = y + h * 0.5;
    double rad = angle * 3.14159265358979323846 / 180.0;
    double cs = cos(rad), sn = sin(rad);
    double dx[4] = { x - cx, x + w - cx, x - cx, x + w - cx };
    double dy[4] = { y - cy, y - cy, y + h - cy, y + h - cy };
    double px[6], py[6];
    static const int MAP[6] = { 0, 1, 2, 1, 3, 2 };
    for (int k = 0; k < 6; k++) {
        int m = MAP[k];
        px[k] = cx + dx[m] * cs - dy[m] * sn;
        py[k] = cy + dx[m] * sn + dy[m] * cs;
    }
    float cr = r / 255.0f, cg = g / 255.0f, cb = b / 255.0f, caa = a / 255.0f;
    TVert v[6];
    static const float U[6] = { 0.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f };
    static const float V[6] = { 0.0f, 0.0f, 1.0f, 0.0f, 1.0f, 1.0f };
    for (int k = 0; k < 6; k++) {
        float u = U[k], vv = V[k];
        if (flip & 1) u = 1.0f - u;
        if (flip & 2) vv = 1.0f - vv;
        v[k].x = (float)(px[k] / vw * 2.0 - 1.0);
        v[k].y = (float)(1.0 - py[k] / vh * 2.0);
        v[k].u = u; v[k].v = vv;
        v[k].r = cr; v[k].g = cg; v[k].b = cb; v[k].a = caa;
    }
    memcpy(g_tv + g_tn, v, sizeof(v));
    g_tn += 6;
    ops_push(OP_TEX, st, id);
}

void noui_gpu_draw_rect(double x, double y, double w, double h,
                        int r, int g, int b, int a) {
    double px[4] = { x, x + w, x, x + w };
    double py[4] = { y, y, y + h, y + h };
    quad_push(px, py, w, h, 0.0, r, g, b, a);
}

void noui_gpu_draw_round(double x, double y, double w, double h, double rad,
                         int r, int g, int b, int a) {
    double px[4] = { x, x + w, x, x + w };
    double py[4] = { y, y, y + h, y + h };
    quad_push(px, py, w, h, rad, r, g, b, a);
}

void noui_gpu_draw_tex(double x, double y, double w, double h, long long id,
                       int r, int g, int b, int a) {
    tex_push(id, x, y, w, h, 0.0, 0, r, g, b, a);
}

void noui_gpu_draw_tex_rot(double x, double y, double w, double h, long long id,
                           double angle, int flip) {
    tex_push(id, x, y, w, h, angle, flip, 255, 255, 255, 255);
}

/* 投影：与软件后端同构，12 层外扩半透明圆角矩形叠加，近似 CSS blur(8px) */
void noui_gpu_draw_shadow(double x, double y, double w, double h, double rad,
                          double dy, int r, int g, int b, int a) {
    const int layers = 12;
    int layer;
    for (layer = layers - 1; layer >= 0; layer--) {
        double t = (double)layer / (double)(layers - 1);
        double grow = 1.0 + t * 11.0;
        int la = (int)(a * (1.0 - t) * 0.16);
        if (la <= 0) continue;
        noui_gpu_draw_round(x - grow, y - grow + dy, w + 2.0 * grow,
                            h + 2.0 * grow, rad + grow, r, g, b, la);
    }
}

/* ============================================================================
 * 帧绘制
 * ============================================================================ */
static SDL_GPUBuffer *upload_vertex_buffer(const void *data, size_t bytes,
                                           SDL_GPUCopyPass *cp) {
    /* bci.size / tci.size 是 Uint32，截断会让 memcpy 越界写；超限直接失败。 */
    if (bytes > 0xFFFFFFFFULL) return NULL;
    SDL_GPUBufferCreateInfo bci;
    SDL_zero(bci);
    bci.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bci.size = (Uint32)bytes;
    SDL_GPUBuffer *buf = SDL_CreateGPUBuffer(g_dev, &bci);
    if (!buf) return NULL;
    SDL_GPUTransferBufferCreateInfo tci;
    SDL_zero(tci);
    tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tci.size = (Uint32)bytes;
    SDL_GPUTransferBuffer *xfer = SDL_CreateGPUTransferBuffer(g_dev, &tci);
    if (!xfer) { SDL_ReleaseGPUBuffer(g_dev, buf); return NULL; }
    void *dst = SDL_MapGPUTransferBuffer(g_dev, xfer, false);
    if (!dst) {
        SDL_ReleaseGPUTransferBuffer(g_dev, xfer);
        SDL_ReleaseGPUBuffer(g_dev, buf);
        return NULL;
    }
    memcpy(dst, data, bytes);
    SDL_UnmapGPUTransferBuffer(g_dev, xfer);
    SDL_GPUTransferBufferLocation src = { xfer, 0 };
    SDL_GPUBufferRegion region = { buf, 0, (Uint32)bytes };
    SDL_UploadToGPUBuffer(cp, &src, &region, false);
    SDL_ReleaseGPUTransferBuffer(g_dev, xfer);
    return buf;
}

/* 按 op 携带的裁剪快照设置 scissor；仅在变化时下发（同一裁剪的连续 quad 仍合并
 * 成一次绘制）。cur_* 跟踪当前状态，渲染 pass 开始时 SDL 默认不裁剪。 */
static void op_scissor(SDL_GPURenderPass *pass, int *cur_con,
                       int *cur_x, int *cur_y, int *cur_w, int *cur_h,
                       const Op *op) {
    if (!op->con) {
        if (*cur_con) { SDL_SetGPUScissor(pass, NULL); *cur_con = 0; }
        return;
    }
    if (*cur_con && *cur_x == op->cx && *cur_y == op->cy &&
        *cur_w == op->cw && *cur_h == op->ch) return;
    SDL_Rect rc;
    rc.x = op->cx; rc.y = op->cy; rc.w = op->cw; rc.h = op->ch;
    SDL_SetGPUScissor(pass, &rc);
    *cur_con = 1;
    *cur_x = op->cx; *cur_y = op->cy; *cur_w = op->cw; *cur_h = op->ch;
}

void noui_gpu_frame(void) {
    if (!g_dev || !g_win) return;
    SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(g_dev);
    /* 本帧拿不到 command buffer / 交换链（窗口最小化、尺寸为 0）时，已入队的
     * 指令不会画出来；若留着队列，下一帧成功时会整批重放并与新帧叠加（重复
     * 绘制 + z 序错乱），顶点缓冲也会持续膨胀。三个早退分支统一丢弃当帧队列。 */
    if (!cb) { g_qn = 0; g_tn = 0; g_on = 0; flush_pending_drops(); return; }
    SDL_GPUTexture *swap = NULL;
    Uint32 sw = 0, sh = 0;
    /* 拿不到交换链（窗口被最小化 / 尺寸 0）也要把 command buffer 交掉，
     * 否则 SDL 侧命令缓冲积压，且本帧指令仍然挂着。 */
    if (!SDL_AcquireGPUSwapchainTexture(cb, g_win, &swap, &sw, &sh)) {
        SDL_SubmitGPUCommandBuffer(cb);
        g_qn = 0; g_tn = 0; g_on = 0;
        flush_pending_drops();
        return;
    }
    if (!swap) { SDL_SubmitGPUCommandBuffer(cb); g_qn = 0; g_tn = 0; g_on = 0; flush_pending_drops(); return; }

    /* 顶点数据一次性上传（四边形 + 纹理两个 buffer，同一个 copy pass） */
    SDL_GPUBuffer *qbuf = NULL, *tbuf = NULL;
    if (g_qn > 0 || g_tn > 0) {
        SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cb);
        if (g_qn > 0) qbuf = upload_vertex_buffer(g_qv, (size_t)g_qn * sizeof(QVert), cp);
        if (g_tn > 0) tbuf = upload_vertex_buffer(g_tv, (size_t)g_tn * sizeof(TVert), cp);
        SDL_EndGPUCopyPass(cp);
    }

    SDL_GPUColorTargetInfo ct;
    SDL_zero(ct);
    ct.texture = swap;
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    ct.clear_color = (SDL_FColor){ g_clear_r, g_clear_g, g_clear_b, g_clear_a };
    SDL_GPURenderPass *pass = SDL_BeginGPURenderPass(cb, &ct, 1, NULL);

    int i = 0;
    int cur_con = 0, cur_x = 0, cur_y = 0, cur_w = 0, cur_h = 0;
    while (i < g_on) {
        if (g_ops[i].kind == OP_QUAD) {
            int j = i + 1;
            while (j < g_on && g_ops[j].kind == OP_QUAD &&
                   g_ops[j].con == g_ops[i].con &&
                   (!g_ops[i].con ||
                    (g_ops[j].cx == g_ops[i].cx && g_ops[j].cy == g_ops[i].cy &&
                     g_ops[j].cw == g_ops[i].cw && g_ops[j].ch == g_ops[i].ch))) j++;
            if (qbuf) {
                op_scissor(pass, &cur_con, &cur_x, &cur_y, &cur_w, &cur_h, &g_ops[i]);
                SDL_BindGPUGraphicsPipeline(pass, g_pipe_quad);
                SDL_GPUBufferBinding bb = { qbuf, 0 };
                SDL_BindGPUVertexBuffers(pass, 0, &bb, 1);
                SDL_DrawGPUPrimitives(pass, (Uint32)((j - i) * 6), 1,
                                      (Uint32)g_ops[i].start, 0);
            }
            i = j;
        } else {
            int ti = (int)g_ops[i].tex - 1;
            if (tbuf && ti >= 0 && ti < NOUI_GPU_TEX_MAX && g_tex[ti]) {
                op_scissor(pass, &cur_con, &cur_x, &cur_y, &cur_w, &cur_h, &g_ops[i]);
                SDL_BindGPUGraphicsPipeline(pass, g_pipe_tex);
                SDL_GPUTextureSamplerBinding sb = { g_tex[ti], g_smp };
                SDL_BindGPUFragmentSamplers(pass, 0, &sb, 1);
                SDL_GPUBufferBinding bb = { tbuf, 0 };
                SDL_BindGPUVertexBuffers(pass, 0, &bb, 1);
                SDL_DrawGPUPrimitives(pass, 6, 1, (Uint32)g_ops[i].start, 0);
            }
            i++;
        }
    }

    SDL_EndGPURenderPass(pass);

    SDL_SubmitGPUCommandBuffer(cb);
    if (qbuf) SDL_ReleaseGPUBuffer(g_dev, qbuf);
    if (tbuf) SDL_ReleaseGPUBuffer(g_dev, tbuf);
    g_qn = 0; g_tn = 0; g_on = 0;
    flush_pending_drops();
}

void noui_gpu_delay(int ms) { if (ms < 0) ms = 0; SDL_Delay((Uint32)ms); }

void noui_gpu_quit(void) {
    int i;
    /* 待释放队列随即失效：下面整表释放并把槽位置 NULL，清空计数避免下次
     * init 后的帧末 flush 误放新纹理。 */
    g_drop_n = 0;
    for (i = 0; i < NOUI_GPU_TEXT_MAX; i++) {
        free(g_texts[i].key);
        g_texts[i].key = NULL;
        g_texts[i].id = 0;
    }
    for (i = 0; i < NOUI_GPU_TEX_MAX; i++) {
        if (g_tex[i]) { SDL_ReleaseGPUTexture(g_dev, g_tex[i]); g_tex[i] = NULL; }
        g_tex_w[i] = 0;
        g_tex_h[i] = 0;
    }
    for (i = 0; i < g_ngfcands; i++) free(g_gfcands[i]);
    free(g_gfcands); g_gfcands = NULL; g_ngfcands = g_gfcap = 0;
    free(g_qv); g_qv = NULL; g_qn = g_qcap = 0;
    free(g_tv); g_tv = NULL; g_tn = g_tcap = 0;
    free(g_ops); g_ops = NULL; g_on = g_ocap = 0;
    gpu_fallbacks_clear();
    if (g_font) { TTF_CloseFont(g_font); g_font = NULL; }
    if (g_smp) { SDL_ReleaseGPUSampler(g_dev, g_smp); g_smp = NULL; }
    if (g_pipe_quad) { SDL_ReleaseGPUGraphicsPipeline(g_dev, g_pipe_quad); g_pipe_quad = NULL; }
    if (g_pipe_tex) { SDL_ReleaseGPUGraphicsPipeline(g_dev, g_pipe_tex); g_pipe_tex = NULL; }
    if (g_win && g_dev) { SDL_ReleaseWindowFromGPUDevice(g_dev, g_win); }
    if (g_win) { SDL_DestroyWindow(g_win); g_win = NULL; }
    if (g_dev) { SDL_DestroyGPUDevice(g_dev); g_dev = NULL; }
    TTF_Quit();
    SDL_Quit();
}
