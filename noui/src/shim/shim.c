/*
 * noui platform shim —— 把 SDL3 的 C API 摊平成标量函数供 Nolang #{c} 调用。
 * 设计约束（实测）：Nolang FFI 支持 i64/i32/f64/str/ptr，不支持结构体按值传参。
 * 故所有 SDL 结构体（SDL_FRect / SDL_Event）在此文件内部构造，Nolang 只传标量。
 */
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdatomic.h>
#include <signal.h>
#include <pthread.h>
#include <unistd.h>
#ifndef _WIN32
#include <sys/wait.h>   /* fork/waitpid：POSIX 专属，MinGW/Windows 无此头 */
#endif
#include "shim.h"
#include "img_png.h"

/* ==========================================================================
 * 阶段80：多窗口。窗口注册表 + 「attach」语义：全局 g_window / g_renderer
 * 始终指向当前 attach 的槽位，所有既有 setter/getter/绘制函数因此无需改签名
 * 就能逐窗工作。窗口 id 为 1 基槽位号（0 = 失败 / 无）。
 * ========================================================================== */
#define NOUI_WIN_MAX 8
static SDL_Window *g_windows[NOUI_WIN_MAX];
static SDL_Renderer *g_renderers[NOUI_WIN_MAX];
static Uint32 g_sdl_ids[NOUI_WIN_MAX];   /* SDL windowID -> 事件路由用 */
static int g_attached = -1;              /* 当前 g_window/g_renderer 指向的槽位 */
static int g_event_win = 0;              /* 最近一次事件所属窗口（1 基；0=未知） */

static SDL_Window *g_window = NULL;
static SDL_Renderer *g_renderer = NULL;
static TTF_Font *g_font = NULL;
/* 系统指针必须活到 SDL_Quit，故做静默缓存，避免每帧 create/destroy。 */
static SDL_Cursor *g_cursor_default = NULL;
static SDL_Cursor *g_cursor_pointer = NULL;
static int g_quit = 0;
/* Ctrl+C(SIGINT) / kill -TERM：signal handler 里只能写 sig_atomic_t。
 * SDL 自带的信号处理在 dummy 驱动 / 非主线程场景下不保证投递 SDL_EVENT_QUIT，
 * 所以显式捕获，合并进退出判定，并让 noui_poll 合成一个 QUIT 事件。 */
static volatile sig_atomic_t g_signal_quit = 0;
static void noui_signal_handler(int sig) {
    (void)sig;
    g_signal_quit = 1;
}
static long long g_frames = 0;      /* noui_end_frame 调用次数（测试闸用） */
static long long g_max_frames = 0;  /* NOUI_MAX_FRAMES，0 = 不限 */
static char g_text_buf[256];        /* 最近一次 SDL_EVENT_TEXT_INPUT 的 UTF-8 */
static char g_drop_buf[1024];       /* 阶段81：最近一次 DROP_FILE / DROP_TEXT */

/* 阶段83：事件注入队列（打包 i64，与 noui_poll 同格式）。给测试与 demo 用：
 * dummy 驱动不产生真实触摸 / 笔事件，没有注入就没法端到端验证主循环的
 * 手指 / 笔分支。容量 16，满了就丢弃新的（只影响测试构造）。 */
#define NOUI_INJ_MAX 16
static long long g_inj[NOUI_INJ_MAX];
static int g_inj_head = 0, g_inj_tail = 0;

/* 阶段81：事件类型码（低 8 位），与 src/app.no 头部注释一致。 */
#define NOUI_EV_QUIT            1
#define NOUI_EV_LDOWN           2
#define NOUI_EV_MOVE            3
#define NOUI_EV_KEYDOWN         4
#define NOUI_EV_WHEEL           5
#define NOUI_EV_LUP             6
#define NOUI_EV_TEXT            7
#define NOUI_EV_RDOWN           8
#define NOUI_EV_RUP             9
#define NOUI_EV_MDOWN           10
#define NOUI_EV_MUP             11
#define NOUI_EV_KEYUP           12
#define NOUI_EV_FINGER_DOWN     13
#define NOUI_EV_FINGER_UP       14
#define NOUI_EV_FINGER_MOTION   15
#define NOUI_EV_PEN_DOWN        16
#define NOUI_EV_PEN_UP          17
#define NOUI_EV_PEN_MOTION      18
#define NOUI_EV_DROP_FILE       19
#define NOUI_EV_DROP_POS        20
#define NOUI_EV_DROP_BEGIN      21
#define NOUI_EV_DROP_COMPLETE   22
#define NOUI_EV_PEN_AXIS        23
#define NOUI_EV_DROP_TEXT       24
/* 阶段90：多窗口下的关窗请求（SDL_EVENT_WINDOW_CLOSE_REQUESTED）。
 * 只有一个窗口时仍发 QUIT（保持单窗应用「点红叉就退出」的既有语义）。 */
#define NOUI_EV_CLOSE_REQ       25
/* 阶段92：左键双击。SDL3 的 SDL_MouseButtonEvent.clicks 由平台按系统阈值
 * 判定（1=单击 2=双击…），第二次按下时改发本事件，不另起计时器。坐标与
 * 修饰键槽和 LDOWN 一致，应用拿到后可直接复用命中测试。 */
#define NOUI_EV_LDOUBLE         26

/* 修饰键位（aux 字节 bit0..3）。 */
#define NOUI_MOD_SHIFT 1
#define NOUI_MOD_CTRL  2
#define NOUI_MOD_ALT   4
#define NOUI_MOD_META  8

/* 打包一个事件进 i64：type | x<<8 | y<<32 | aux<<56，各槽限 24 位。 */
static long long ev_pack(int type, long long x, long long y, int aux) {
    if (x < 0) x = 0;
    if (y < 0) y = 0;
    if (x > 0xFFFFFF) x = 0xFFFFFF;
    if (y > 0xFFFFFF) y = 0xFFFFFF;
    /* 用无符号累加：aux 最高位（负滚轮增量）移进符号位时，有符号左移是 UB。 */
    unsigned long long u = (unsigned long long)(unsigned int)type;
    u |= ((unsigned long long)x) << 8;
    u |= ((unsigned long long)y) << 32;
    u |= ((unsigned long long)(aux & 0xFF)) << 56;
    return (long long)u;
}

/* 当前全局修饰键状态 -> aux 位掩码。 */
static int mods_byte(void) {
    SDL_Keymod m = SDL_GetModState();
    int b = 0;
    if (m & SDL_KMOD_SHIFT) b |= NOUI_MOD_SHIFT;
    if (m & SDL_KMOD_CTRL)  b |= NOUI_MOD_CTRL;
    if (m & SDL_KMOD_ALT)   b |= NOUI_MOD_ALT;
    if (m & SDL_KMOD_GUI)   b |= NOUI_MOD_META;
    return b;
}

/* 归一化量（0..1）-> 0..255，越界夹紧。 */
static int quant_unit(float v) {
    if (!(v > 0.0f)) return 0;
    if (v >= 1.0f) return 255;
    return (int)(v * 255.0f + 0.5f);
}

/* 把 g_window / g_renderer 指到指定槽位（-1 = 都不指）。 */
static void win_attach(int slot) {
    g_attached = slot;
    g_window = (slot >= 0) ? g_windows[slot] : NULL;
    g_renderer = (slot >= 0) ? g_renderers[slot] : NULL;
}

/* 由 SDL windowID 反查槽位；未知返回 -1。 */
static int win_slot_of(Uint32 sdl_id) {
    int i;
    for (i = 0; i < NOUI_WIN_MAX; i++) {
        if (g_windows[i] && g_sdl_ids[i] == sdl_id) return i;
    }
    return -1;
}

/* 阶段78：已加载纹理注册表（id = 下标 + 1，0 = 无效）。
 * 阶段80：存的是与 renderer 无关的 SDL_Surface；SDL_Texture 按窗口槽位缓存
 * （纹理属于创建它的 renderer，跨窗复用会坏）。 */
#define NOUI_IMG_MAX 64
static SDL_Surface *g_imgs[NOUI_IMG_MAX];
static int g_img_w[NOUI_IMG_MAX];
static int g_img_h[NOUI_IMG_MAX];
static SDL_Texture *g_img_tex[NOUI_WIN_MAX][NOUI_IMG_MAX];

static void win_tex_purge_slot(int slot);
static void win_tex_purge_all(void);
static SDL_Texture *win_img_tex(long long id);

/* ==========================================================================
 * 阶段90：软件后端文字纹理缓存。
 *
 * 之前 noui_font_draw 每调一次就 TTF_RenderText_Blended -> CreateTexture
 * -> RenderTexture -> DestroyTexture；一个满屏文本的界面每帧要光栅化上百次
 * （文字内容通常整帧不变，属于纯浪费）。这里按「窗口槽位 + 颜色 + 串」缓存
 * 纹理：纹理属于创建它的 renderer，所以槽位必须进 key；LRU 淘汰，容量 256。
 * 字体重开 / 关闭窗口 / 退出时按维度清理 —— 绝不能留下指向已销毁 renderer
 * 的纹理。
 * ========================================================================== */
#define NOUI_TCACHE_MAX 256
typedef struct {
    int slot;                 /* -1 = 空槽 */
    unsigned int color;       /* r<<24|g<<16|b<<8|a */
    char *text;               /* malloc 副本（同串不同指针也能命中） */
    SDL_Texture *tex;
    float w, h;
    unsigned long long tick;  /* LRU 时间戳 */
} noui_tcache_t;
static noui_tcache_t g_tc[NOUI_TCACHE_MAX];
static unsigned long long g_tc_tick = 0;
static int g_tc_inited = 0;

static void tcache_drop(noui_tcache_t *e) {
    if (!e) return;
    if (e->tex) SDL_DestroyTexture(e->tex);
    free(e->text);
    e->tex = NULL; e->text = NULL; e->slot = -1;
    e->w = 0.0f; e->h = 0.0f; e->color = 0; e->tick = 0;
}

static void tcache_clear(void) {
    int i;
    for (i = 0; i < NOUI_TCACHE_MAX; i++) tcache_drop(&g_tc[i]);
}

static void tcache_purge_slot(int slot) {
    int i;
    for (i = 0; i < NOUI_TCACHE_MAX; i++) {
        if (g_tc[i].slot == slot) tcache_drop(&g_tc[i]);
    }
}

/* 取（或渲染并缓存）一段文字的纹理。失败返回 NULL，调用方跳过这次绘制。 */
static SDL_Texture *tcache_render(int slot, SDL_Color fg, const char *text,
                                  float *out_w, float *out_h) {
    int i, victim = -1;
    unsigned int color = ((unsigned int)fg.r << 24) | ((unsigned int)fg.g << 16) |
                         ((unsigned int)fg.b << 8) | (unsigned int)fg.a;
    unsigned long long oldest = 0;
    for (i = 0; i < NOUI_TCACHE_MAX; i++) {
        noui_tcache_t *e = &g_tc[i];
        if (e->slot != slot || e->color != color || !e->text) continue;
        if (strcmp(e->text, text) != 0) continue;
        e->tick = ++g_tc_tick;
        *out_w = e->w;
        *out_h = e->h;
        return e->tex;
    }
    SDL_Surface *surf = TTF_RenderText_Blended(g_font, text, 0, fg);
    if (!surf) return NULL;
    SDL_Texture *tex = SDL_CreateTextureFromSurface(g_renderer, surf);
    SDL_DestroySurface(surf);
    if (!tex) return NULL;
    /* 找空槽，没有就淘汰最久未用的 */
    for (i = 0; i < NOUI_TCACHE_MAX; i++) {
        if (g_tc[i].slot < 0) { victim = i; break; }
        if (victim < 0 || g_tc[i].tick < oldest) { oldest = g_tc[i].tick; victim = i; }
    }
    if (victim < 0) { SDL_DestroyTexture(tex); return NULL; }
    tcache_drop(&g_tc[victim]);
    size_t n = strlen(text);
    char *copy = (char *)malloc(n + 1);
    if (!copy) { SDL_DestroyTexture(tex); return NULL; }
    memcpy(copy, text, n + 1);
    float tw = 0.0f, th = 0.0f;
    SDL_GetTextureSize(tex, &tw, &th);
    g_tc[victim].slot = slot;
    g_tc[victim].color = color;
    g_tc[victim].text = copy;
    g_tc[victim].tex = tex;
    g_tc[victim].w = tw;
    g_tc[victim].h = th;
    g_tc[victim].tick = ++g_tc_tick;
    *out_w = tw;
    *out_h = th;
    return tex;
}

int noui_init(void) {
    g_quit = 0;
    g_signal_quit = 0;
    g_frames = 0;
    /* 静态零初始化时 slot == 0，会被误认成「窗口 0 的条目」。
     * 只在第一次 init 时统一置 -1（重复 init 不能清空已有纹理）。 */
    if (!g_tc_inited) {
        int i;
        for (i = 0; i < NOUI_TCACHE_MAX; i++) g_tc[i].slot = -1;
        g_tc_inited = 1;
    }
    g_text_buf[0] = '\0';
    g_drop_buf[0] = '\0';   /* 上一轮拖放载荷不能漏到新会话 */
    const char *mf = getenv("NOUI_MAX_FRAMES");
    if (mf && *mf) g_max_frames = strtoll(mf, NULL, 10);
    if (!SDL_Init(SDL_INIT_VIDEO)) return 0;
    if (!TTF_Init()) return 0;
    /* 在 SDL_Init 之后装，覆盖 SDL 默认 handler（dummy 驱动下它不投递 QUIT）。
     * 只捕获终止类信号；SIGSEGV 等保持默认以便调试。 */
    signal(SIGINT, noui_signal_handler);
    signal(SIGTERM, noui_signal_handler);
    return 1;
}

long long noui_window_create(const char *title, int w, int h) {
    int i;
    for (i = 0; i < NOUI_WIN_MAX; i++) {
        if (g_windows[i]) continue;
        /* Retina / 高 DPI 屏必须用高像素密度后备缓冲，否则窗口只有 1x 像素、
         * 系统放大后字和图都发虚。逻辑尺寸仍是 w×h，布局坐标不用改。 */
        g_windows[i] = SDL_CreateWindow(title, w, h, SDL_WINDOW_HIGH_PIXEL_DENSITY);
        if (!g_windows[i]) return 0;
        g_renderers[i] = SDL_CreateRenderer(g_windows[i], NULL);
        if (!g_renderers[i]) {
            SDL_DestroyWindow(g_windows[i]);
            g_windows[i] = NULL;
            return 0;
        }
        /* 颜色常量是 0xRRGGBBAA：不开启混合时 alpha<255 会被当成不透明，
         * 投影 / 半透明令牌全部画成硬边色块（选中日期下的"假阴影"即由此而来）。 */
        SDL_SetRenderDrawBlendMode(g_renderers[i], SDL_BLENDMODE_BLEND);
        g_sdl_ids[i] = SDL_GetWindowID(g_windows[i]);
        win_attach(i);          /* 新窗成为当前窗（沿用「最近建的就是主窗」语义） */
        /* SDL3 桌面端不主动投递 SDL_EVENT_TEXT_INPUT：必须显式开启，否则
         * 文本输入管线（事件→g_text_buf→noui_text_take→app-text）整条失效。
         * 全局开启即可，app 侧用 INPUT-FOCUS 自行决定是否消费文本。 */
        SDL_StartTextInput(g_windows[i]);
        return (long long)i + 1;
    }
    return 0;                   /* 槽位满 */
}

/* 当前 attach 到指定窗口（1 基 id）。返回 1=成功，0=无效 id。 */
int noui_window_attach(long long id) {
    int slot = (int)id - 1;
    if (slot < 0 || slot >= NOUI_WIN_MAX || !g_windows[slot]) return 0;
    win_attach(slot);
    return 1;
}

/* 已打开的窗口数量。 */
/* 返回宽度对齐 app.no 的 i64 声明（避免符号 / 高位不确定）。 */
long long noui_window_count(void) {
    int i, n = 0;
    for (i = 0; i < NOUI_WIN_MAX; i++) if (g_windows[i]) n++;
    return (long long)n;
}

/* 指定 id 是否还活着（1 基）。稀疏槽位下 count 会撒谎：count=2 时 id 可能
 * 是 1 和 3，遍历 1..count 会漏掉 3、重复画 1。 */
long long noui_window_alive(long long id) {
    int slot = (int)id - 1;
    if (slot < 0 || slot >= NOUI_WIN_MAX) return 0;
    return g_windows[slot] ? 1 : 0;
}

/* 第一个存活窗口的 id；无窗口返回 0。close 之后用它恢复「当前窗」。 */
long long noui_window_first_alive(void) {
    int i;
    for (i = 0; i < NOUI_WIN_MAX; i++) if (g_windows[i]) return (long long)i + 1;
    return 0;
}

/* 存活窗口的最大 id；无窗口返回 0。镜像绘制按它决定扫描上界。 */
long long noui_window_max_id(void) {
    int i;
    long long m = 0;
    for (i = 0; i < NOUI_WIN_MAX; i++) if (g_windows[i]) m = (long long)i + 1;
    return m;
}

/* 关闭指定窗口（1 基 id）。返回 1=成功，0=无效 id。
 * 关闭后 attach 到第一个还活着的窗；都关了就不 attach。 */
int noui_window_close(long long id) {
    int slot = (int)id - 1;
    if (slot < 0 || slot >= NOUI_WIN_MAX || !g_windows[slot]) return 0;
    /* 顺序要紧：SDL_DestroyRenderer 会连同它创建的纹理一起释放，必须先把
     * 本窗口的缓存纹理显式销毁，否则随后 purge 就是 use-after-free。 */
    win_tex_purge_slot(slot);
    if (g_renderers[slot]) { SDL_DestroyRenderer(g_renderers[slot]); g_renderers[slot] = NULL; }
    SDL_DestroyWindow(g_windows[slot]);
    g_windows[slot] = NULL;
    g_sdl_ids[slot] = 0;
    if (g_attached == slot) {
        int i;
        for (i = 0; i < NOUI_WIN_MAX; i++) {
            if (g_windows[i]) { win_attach(i); return 1; }
        }
        win_attach(-1);
    }
    return 1;
}

/* 最近一次 noui_poll 事件所属的窗口（1 基；0=未知 / 非窗口事件）。 */
long long noui_window_event(void) { return (long long)g_event_win; }

/* 只用于「最近一次打开成功」的路径缓冲（能打开说明它没超文件系统上限）；
 * 候选清单本身无长度限制。 */
#define NOUI_FPATH_MAX 512
static char **g_fcands = NULL;
static int g_nfcands = 0;
static int g_fcap = 0;
static char g_font_path[NOUI_FPATH_MAX] = "";
static double g_font_pts = 0.0;

/* CJK fallback 管理函数定义在下方字体区，noui_quit 会先用到 */
static void fallbacks_clear(void);

void noui_quit(void) {
    int i;
    for (i = 0; i < NOUI_IMG_MAX; i++) {
        if (g_imgs[i]) { SDL_DestroySurface(g_imgs[i]); g_imgs[i] = NULL; }
        g_img_w[i] = 0;
        g_img_h[i] = 0;
    }
    win_tex_purge_all();
    /* 阶段85：字体候选清单也是逐条 malloc，退出时连指针数组一起释放 */
    for (i = 0; i < g_nfcands; i++) free(g_fcands[i]);
    free(g_fcands); g_fcands = NULL; g_nfcands = g_fcap = 0;
    fallbacks_clear();
    if (g_font) { TTF_CloseFont(g_font); g_font = NULL; }
    for (i = 0; i < NOUI_WIN_MAX; i++) {
        if (g_renderers[i]) { SDL_DestroyRenderer(g_renderers[i]); g_renderers[i] = NULL; }
        if (g_windows[i]) { SDL_DestroyWindow(g_windows[i]); g_windows[i] = NULL; }
        g_sdl_ids[i] = 0;
    }
    win_attach(-1);
    if (g_cursor_default) { SDL_DestroyCursor(g_cursor_default); g_cursor_default = NULL; }
    if (g_cursor_pointer) { SDL_DestroyCursor(g_cursor_pointer); g_cursor_pointer = NULL; }
    TTF_Quit();
    SDL_Quit();
}

/* 鼠标指针：pointer=1 → SDL_SYSTEM_CURSOR_POINTER（小手），0 → 默认箭头。
 * 与窗口无关（全局光标），所以不依赖 g_window；无窗口的测试也可安全调用。 */
void noui_set_cursor(int pointer) {
    SDL_Cursor **slot = pointer ? &g_cursor_pointer : &g_cursor_default;
    if (!*slot) {
        *slot = SDL_CreateSystemCursor(pointer ? SDL_SYSTEM_CURSOR_POINTER
                                               : SDL_SYSTEM_CURSOR_DEFAULT);
    }
    if (*slot) SDL_SetCursor(*slot);
}

/* 输入法候选窗定位：rect 用窗口逻辑坐标（scene 定点 px*100，内部 /100）。
 * 不调用时 SDL 默认把候选窗放到窗口左上角。cursor=0 表示贴输入框左缘。 */
void noui_set_text_input_area(long long x, long long y, long long w, long long h) {
    if (!g_window) return;
    SDL_Rect r;
    r.x = (int)(x / 100);
    r.y = (int)(y / 100);
    r.w = (int)(w / 100);
    r.h = (int)(h / 100);
    SDL_SetTextInputArea(g_window, &r, 0);
}

/* 当前窗口「逻辑坐标 -> 物理像素」缩放。无窗口 / 查询失败回退 1.0。 */
static float win_render_scale(void) {
    if (!g_window) return 1.0f;
    float s = SDL_GetWindowDisplayScale(g_window);
    return (s > 0.0f) ? s : 1.0f;
}

int noui_font_reopen(double scale1000);  /* 定义在字体区，下面 DPI 变化要用 */

void noui_begin_frame(int r, int g, int b, int a) {
    if (!g_renderer) return;
    /* 每帧同步：窗口拖到不同缩放的显示器 / resize 后 DPI 可能变化。
     * 布局仍用逻辑坐标，renderer 负责把它映射到高分辨率后备缓冲。 */
    float s = win_render_scale();
    SDL_SetRenderScale(g_renderer, s, s);
    static float last_font_scale = 0.0f;
    /* 首次为 0：字体已在 app-init 按初始 DPI 开好，不必再开一次 */
    if (g_font_path[0] && last_font_scale > 0.0f && s != last_font_scale) {
        noui_font_reopen((double)s * 1000.0);
    }
    last_font_scale = s;
    SDL_SetRenderDrawColor(g_renderer, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    SDL_RenderClear(g_renderer);
}

/* 坐标 / 尺寸一律 double：app.no 侧声明 f64，Nolang codegen 不会收窄，
 * 历史上这 4 个函数用 float 形参导致坐标读成 0（见 ARCHITECTURE-NOTES）。 */
void noui_draw_rect(double x, double y, double w, double h, int r, int g, int b, int a) {
    if (!g_renderer) return;
    SDL_FRect rect;
    rect.x = (float)x; rect.y = (float)y; rect.w = (float)w; rect.h = (float)h;
    SDL_SetRenderDrawColor(g_renderer, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    SDL_RenderFillRect(g_renderer, &rect);
}

/* 字体 shaping：SDL_ttf 3.x 内部用 HarfBuzz 做 shaping；渲染成 surface -> texture -> 绘制。
 * 保留旧 noui_draw_text 作为 DebugText 回退（无字体时可用）。 */
void noui_draw_text(double x, double y, const char *text) {
    if (!g_renderer) return;
    if (g_font) {
        noui_font_draw(x, y, 255, 255, 255, 255, text);
        return;
    }
    SDL_RenderDebugText(g_renderer, x, y, text);
}

/* 阶段85：字体候选清单（C 侧持有，逐条 malloc，无长度上限）。
 * 为什么在 C：Nolang 的模块级 str 既不能数组下标写、也不能整体重赋值，
 * 字符串状态只能走 FFI。清单同时服务「按序回退」与「DPI 变化后重开」。
 * 为什么不设上限：主题声明的回退链长度不可预期，定长表只能静默截断；
 * 这里条目数组按需翻倍扩容（初始 8 条），每条路径单独 strdup——既不限制
 * 条数也不限制单条长度，add 失败只在 malloc 失败时返回 0。 */
static const char *FONT_DEFAULTS[5] = {
    "/System/Library/Fonts/Supplemental/Arial.ttf",
    "/System/Library/Fonts/Helvetica.ttc",
    "/System/Library/Fonts/Hiragino Sans GB.ttc",
    "/Library/Fonts/Arial.ttf",
    "/System/Library/Fonts/Menlo.ttc"
};

/* CJK 回退链：主字体缺字时 SDL_ttf 按这里顺序逐字形补。
 * 覆盖中日韩四套常用字形；路径不存在时 TTF_OpenFont 静默失败跳过，
 * 所以同一份表可以原样带到 Linux / Windows。 */
static const char *CJK_FALLBACK_DEFAULTS[] = {
    "/System/Library/Fonts/Hiragino Sans GB.ttc",                 /* zh-Hans */
    "/System/Library/Fonts/ヒラギノ角ゴシック W4.ttc",       /* ja（假名 + 日文汉字） */
    "/System/Library/Fonts/AppleSDGothicNeo.ttc",         /* ko（谚文） */
    "/System/Library/Fonts/Supplemental/Songti.ttc",      /* zh-Hant */
    "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    "/usr/share/fonts/opentype/noto/NotoSansCJKjp-Regular.otf",
    "/usr/share/fonts/truetype/noto/NotoSansCJK-Regular.ttc",
    "C:\\Windows\\Fonts\\msyh.ttc",
    "C:\\Windows\\Fonts\\YuGothM.ttc",
    "C:\\Windows\\Fonts\\malgun.ttf"
};
#define NOUI_FB_MAX 16
static TTF_Font *g_fallbacks[NOUI_FB_MAX];
static int g_nfallbacks = 0;

/* noui_quit 在下面，先声明 */
static void fallbacks_clear(void);

/* 先清主字体上的 fallback 引用，再关掉自己持有的字体对象。
 * 必须在换主字体 / 退出时调用：TTF_AddFallbackFont 不接管所有权。 */
static void fallbacks_clear(void) {
    int i;
    if (g_font) TTF_ClearFallbackFonts(g_font);
    for (i = 0; i < g_nfallbacks; i++) {
        if (g_fallbacks[i]) TTF_CloseFont(g_fallbacks[i]);
        g_fallbacks[i] = NULL;
    }
    g_nfallbacks = 0;
}

/* 把默认 CJK 字体 + 用户通过 app-font-cands-add 追加的候选挂到主字体上。
 * 与候选表「按序尝试打开主字体」的语义并不冲突：这里只是额外提供字形，
 * 主字体本身已在 g_font，重复路径跳过。 */
static void fallbacks_attach(TTF_Font *font, double ptsize) {
    int i, ndef = (int)(sizeof(CJK_FALLBACK_DEFAULTS) / sizeof(CJK_FALLBACK_DEFAULTS[0]));
    for (i = 0; i < ndef + g_nfcands; i++) {
        const char *p = (i < ndef) ? CJK_FALLBACK_DEFAULTS[i]
                                   : g_fcands[i - ndef];
        TTF_Font *fb;
        if (!p || !p[0]) continue;
        if (g_nfallbacks >= NOUI_FB_MAX) break;
        if (g_font_path[0] && strcmp(p, g_font_path) == 0) continue;
        fb = TTF_OpenFont(p, (float)ptsize);
        if (!fb) continue;
        if (TTF_AddFallbackFont(font, fb)) {
            g_fallbacks[g_nfallbacks++] = fb;
        } else {
            TTF_CloseFont(fb);
        }
    }
}

/* 成功才记录路径；失败保持上一个可用字体不变（DPI 重开失败不该崩现状）。
 * 顺序必须是「先 Open 新的，成功后再 Close 旧的」：反过来的话，候选路径失败时
 * 旧字体已被关掉，渲染会短暂丢掉字体，且下一次绘制走 NULL 分支。 */
static int font_open_one(const char *path, double ptsize) {
    TTF_Font *f = TTF_OpenFont(path, (float)ptsize);
    if (!f) return 0;
    /* 旧字体上的 fallback 引用先清掉，再关主字体；顺序反了会留下悬垂引用 */
    fallbacks_clear();
    if (g_font) TTF_CloseFont(g_font);
    g_font = f;
    snprintf(g_font_path, sizeof(g_font_path), "%s", path ? path : "");
    g_font_pts = ptsize;
    fallbacks_attach(f, ptsize);
    /* 字体换了，旧缓存纹理的 shaping 结果作废（字号 / 字形都可能变） */
    tcache_clear();
    return 1;
}

double noui_font_size(void) { return g_font_pts; }

/* 当前字体 em box 的逻辑像素高 ×100（与 scene 定点单位一致）。
 * TTF_GetFontHeight 是物理像素；字体打开时 ptsize 已乘过 DPI scale，
 * renderer 又按同一 scale 把逻辑坐标放大，故除回去得逻辑高。
 * 行框 CS-LINE-H=2400 恒定，文字垂直居中量 = (2400 - 本值)/2。
 * 无字体返回 0，调用方据此跳过补偿。 */
long long noui_font_line_h100(void) {
    if (!g_font) return 0;
    float s = win_render_scale();
    if (!(s > 0.0f)) s = 1.0f;
    int ph = TTF_GetFontHeight(g_font);
    return (long long)(ph * 100.0f / s + 0.5f);
}

/* 未乘 DPI 的基准字号：DPI 变化时用它 × 新 scale 重开。
 * app.no 传进来的 ptsize 已乘过初始 DPI，直接拿它当基准会逐次累积放大。 */
static double g_font_base_pts = 0.0;

int noui_font_init(const char *path, double ptsize) {
    int ok = font_open_one(path, ptsize);
    if (ok) {
        double d = win_render_scale();
        g_font_base_pts = ptsize / d;
    }
    return ok;
}

void noui_font_cands_clear(void) {
    int k;
    for (k = 0; k < g_nfcands; k++) free(g_fcands[k]);
    g_nfcands = 0;
}
int noui_font_cands_add(const char *path) {
    char *dup;
    if (!path || !path[0]) return 0;
    if (g_nfcands >= g_fcap) {
        int nc = g_fcap ? g_fcap * 2 : 8;
        char **buf = (char **)realloc(g_fcands, (size_t)nc * sizeof(char *));
        if (!buf) return 0;
        g_fcands = buf;
        g_fcap = nc;
    }
    dup = strdup(path);
    if (!dup) return 0;
    g_fcands[g_nfcands++] = dup;
    return 1;
}
long long noui_font_cands_count(void) { return g_nfcands; }
const char *noui_font_cands_at(long long i) {
    if (i < 0 || i >= g_nfcands || !g_fcands[i]) return "";
    return g_fcands[i];
}
long long noui_font_defaults_count(void) {
    return (long long)(sizeof(FONT_DEFAULTS) / sizeof(FONT_DEFAULTS[0]));
}
const char *noui_font_defaults_at(long long i) {
    long long n = noui_font_defaults_count();
    if (i < 0 || i >= n) return "";
    return FONT_DEFAULTS[i];
}
const char *noui_font_path(void) { return g_font_path; }

/* DPI 变化重开：用「未乘 DPI 的基准字号 × 新 scale」。
 * 旧实现拿 g_font_pts（已乘过初始 DPI）当基准，每次重开都会再乘一次，
 * 于是拖到 2x 屏再拖回来字会越变越大。scale 下限 1。 */
int noui_font_reopen(double scale1000) {
    if (!g_font_path[0]) return 0;
    double sc = scale1000 / 1000.0;
    if (sc < 1.0) sc = 1.0;
    double base = g_font_base_pts > 0.0 ? g_font_base_pts : g_font_pts;
    if (base <= 0.0) base = 16.0;
    return font_open_one(g_font_path, base * sc);
}

void noui_font_close(void) {
    tcache_clear();
    if (g_font) { TTF_CloseFont(g_font); g_font = NULL; }
}

void noui_font_draw(double x, double y, int r, int g, int b, int a, const char *text) {
    if (!g_renderer || !g_font || !text || !text[0]) return;
    if (g_attached < 0) return;
    SDL_Color fg = { (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a };
    float tw = 0.0f, th = 0.0f;
    SDL_Texture *tex = tcache_render(g_attached, fg, text, &tw, &th);
    if (!tex) return;
    /* 文字纹理已按「字号 × DPI」渲染成物理像素（app-font-try-all 里做的）。
     * 若再跟着 renderer 的 scale 放大一次，字会变大且发虚：
     * 这里临时切回 1:1，用物理坐标把纹理原样贴上，再恢复 scale。 */
    float s = win_render_scale();
    SDL_SetRenderScale(g_renderer, 1.0f, 1.0f);
    SDL_FRect dst = { (float)(x * s), (float)(y * s), tw, th };
    SDL_RenderTexture(g_renderer, tex, NULL, &dst);
    SDL_SetRenderScale(g_renderer, s, s);
}

/* 诊断 / 回归：当前缓存了多少条文字纹理（按窗口 + 颜色 + 串去重）。
 * 测试用它钉住「同一串不会每帧新建纹理」。 */
long long noui_text_cache_count(void) {
    long long n = 0;
    int i;
    for (i = 0; i < NOUI_TCACHE_MAX; i++) if (g_tc[i].slot >= 0) n++;
    return n;
}

void noui_set_color(int r, int g, int b, int a) {
    if (!g_renderer) return;
    SDL_SetRenderDrawColor(g_renderer, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
}

void noui_end_frame(void) {
    if (!g_renderer) return;
    SDL_RenderPresent(g_renderer);
    /* 测试闸：NOUI_MAX_FRAMES=N（>0）时第 N 帧后置 g_quit，让「等到退出事件」的
     * 窗口 demo 在 dummy 驱动下也能确定性收尾（dummy 不投递 SDL_EVENT_QUIT）。
     * 默认 0 = 不限，交互使用行为不变。 */
    if (g_max_frames > 0) {
        g_frames++;
        if (g_frames >= g_max_frames) g_quit = 1;
    }
}

/* 阶段23：滚动视口裁剪。调用方传逻辑像素（定点已 /100）。
 * 注意 SDL3 的 clip rect 是**物理像素坐标**，不受 SDL_SetRenderScale 影响：
 * 高 DPI 下必须自己乘 display scale，否则只裁到左上 1/4，滚动内容会被错误裁掉。
 * w<=0 或 h<=0 视为清除，避免 SDL 对空矩形的未定义行为。 */
void noui_clip(int x, int y, int w, int h) {
    if (!g_renderer) return;
    if (w <= 0 || h <= 0) { noui_clip_clear(); return; }
    float s = win_render_scale();
    SDL_Rect rect;
    rect.x = (int)(x * s + 0.5f);
    rect.y = (int)(y * s + 0.5f);
    rect.w = (int)(w * s + 0.5f);
    rect.h = (int)(h * s + 0.5f);
    SDL_SetRenderClipRect(g_renderer, &rect);
}

void noui_clip_clear(void) {
    if (!g_renderer) return;
    SDL_SetRenderClipRect(g_renderer, NULL);
}

/* ==========================================================================
 * 阶段52：窗口选项（C-WINDOW-EXT 直接驱动真窗口）
 * 全部标量进出；查询类把宽 / 高打包进一个 i64（w << 32 | h），flags 原样返回。
 * 未建窗口时一律空操作（组件逻辑测试会在没有窗口的情况下跑）。
 * ========================================================================== */
void noui_window_set_title(const char *title) {
    if (g_window && title) SDL_SetWindowTitle(g_window, title);
}

void noui_window_set_resizable(int yes) {
    if (g_window) SDL_SetWindowResizable(g_window, yes ? true : false);
}

void noui_window_set_min_size(int w, int h) {
    if (g_window) SDL_SetWindowMinimumSize(g_window, w, h);
}

void noui_window_set_max_size(int w, int h) {
    if (g_window) SDL_SetWindowMaximumSize(g_window, w, h);
}

void noui_window_set_fullscreen(int yes) {
    if (g_window) SDL_SetWindowFullscreen(g_window, yes ? true : false);
}

/* 最大化：SDL 里 maximize / fullscreen 是两套独立状态。撤销最大化用
 * SDL_RestoreWindow（不是 set_size），否则窗口会掉回建窗时的默认尺寸。
 * 重复 maximize 幂等，所以 app 每帧无脑推也不会抖。 */
void noui_window_set_maximized(int yes) {
    if (!g_window) return;
    if (yes) SDL_MaximizeWindow(g_window);
    else SDL_RestoreWindow(g_window);
}

void noui_window_set_always_on_top(int yes) {
    if (g_window) SDL_SetWindowAlwaysOnTop(g_window, yes ? true : false);
}

void noui_window_set_bordered(int yes) {
    if (g_window) SDL_SetWindowBordered(g_window, yes ? true : false);
}

void noui_window_set_opacity(double o) {
    if (!g_window) return;
    if (o < 0.0) o = 0.0;
    if (o > 1.0) o = 1.0;
    SDL_SetWindowOpacity(g_window, (float)o);
}

void noui_window_set_size(int w, int h) {
    if (g_window) SDL_SetWindowSize(g_window, w, h);
}

long long noui_window_get_size(void) {
    if (!g_window) return 0;
    int w = 0, h = 0;
    SDL_GetWindowSize(g_window, &w, &h);
    return ((long long)w << 32) | (unsigned int)h;
}

long long noui_window_get_flags(void) {
    if (!g_window) return 0;
    return (long long)SDL_GetWindowFlags(g_window);
}

const char *noui_window_get_title(void) {
    if (!g_window) return "";
    const char *t = SDL_GetWindowTitle(g_window);
    return t ? t : "";
}

/* 事件摊平：编码进一个 i64 返回。
 * 返回 0=无事件；否则低 8 位=事件类型，中 24 位=x 坐标(int)，高 24 位=y 坐标(int)。
 * 按键事件把 key code 放 x 槽。滚轮额外用 bit56..63 带符号增量（见下）。
 * 这样 Nolang 只需处理标量，避开输出指针。 */
/* 事件携带的 SDL windowID（不同事件类型字段名不同，统一取一次）。 */
static Uint32 ev_window_id(const SDL_Event *e) {
    switch (e->type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            return e->button.windowID;
        case SDL_EVENT_MOUSE_MOTION:
            return e->motion.windowID;
        case SDL_EVENT_MOUSE_WHEEL:
            return e->wheel.windowID;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            return e->key.windowID;
        case SDL_EVENT_TEXT_INPUT:
            return e->text.windowID;
        /* 阶段81：触摸 / 笔 / 拖放也带窗口 id */
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_MOTION:
        case SDL_EVENT_FINGER_CANCELED:
            return e->tfinger.windowID;
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP:
            return e->ptouch.windowID;
        case SDL_EVENT_PEN_MOTION:
            return e->pmotion.windowID;
        case SDL_EVENT_PEN_AXIS:
            return e->paxis.windowID;
        case SDL_EVENT_DROP_FILE:
        case SDL_EVENT_DROP_TEXT:
        case SDL_EVENT_DROP_BEGIN:
        case SDL_EVENT_DROP_COMPLETE:
        case SDL_EVENT_DROP_POSITION:
            return e->drop.windowID;
        default:
            return 0;
    }
}

/* 阶段83：事件注入队列。刻意**不**在 noui_init 里清零：测试通常先 push
 * 再 app-init / dva-run（它们会重新 init），清零会把待发事件冲掉。 */
void noui_event_push(long long e) {
    int nx = (g_inj_tail + 1) % NOUI_INJ_MAX;
    if (nx == g_inj_head) return;      /* 满 */
    g_inj[g_inj_tail] = e;
    g_inj_tail = nx;
}

long long noui_poll(void) {
    SDL_Event e;
    /* Ctrl+C / SIGTERM：合成一个 QUIT 事件，让应用主循环既能从 t==1 分支
     * 退出，也能从 should_quit 退出；只合成一次。 */
    if (g_signal_quit) {
        g_signal_quit = 0;
        g_quit = 1;
        return ev_pack(NOUI_EV_QUIT, 0, 0, 0);
    }
    if (g_inj_head != g_inj_tail) {
        long long v = g_inj[g_inj_head];
        g_inj_head = (g_inj_head + 1) % NOUI_INJ_MAX;
        /* 注入事件没有 SDL windowID：归属按「当前 attach 的窗口」算，
         * 否则 app-event-window() 会留着上一个真实事件的值。
         * 退出类型也要置 g_quit —— 否则注入的 quit 只是一个普通事件码。 */
        if ((int)(v & 0xFF) == NOUI_EV_QUIT) g_quit = 1;
        if (g_attached >= 0) g_event_win = g_attached + 1;
        return v;
    }
    if (!SDL_PollEvent(&e)) return 0;
    /* 阶段80：记录事件来自哪个窗口（未知窗口保持上次值） */
    Uint32 wid = ev_window_id(&e);
    if (wid) {
        int ws = win_slot_of(wid);
        g_event_win = (ws >= 0) ? ws + 1 : 0;
    }
    long long type = 0, x = 0, y = 0, d = 0;
    switch (e.type) {
        case SDL_EVENT_QUIT:
            g_quit = 1;
            type = NOUI_EV_QUIT;
            break;
        /* 阶段90：点窗口红叉。SDL3 先发 CLOSE_REQUESTED，QUIT 只在「最后一个
         * 窗口」场景由 hint 补发；以前这个事件落进 default 被直接丢掉，结果
         * 多窗口时次窗永远关不掉。只剩一个窗口时仍发 QUIT（单窗应用语义不变），
         * 多窗时发 25 号事件，由应用决定关哪个窗。 */
        case SDL_EVENT_WINDOW_CLOSE_REQUESTED: {
            if (noui_window_count() > 1) {
                type = NOUI_EV_CLOSE_REQ;
            } else {
                type = NOUI_EV_QUIT;
                g_quit = 1;
            }
            break;
        }
        /* 阶段81：左 / 右 / 中键的按下与抬起统一编码；修饰键走 aux 字节。
         * 阶段92：左键按下时若 SDL 判定为连击（clicks>=2），改发双击事件 26，
         * 取代第二次 LDOWN —— 这样应用收到的是「LDOWN, 26, LUP」而非两次
         * LDOWN，点击/双击可被分别处理，且无需另起计时器或改注入队列顺序。
         * 抬起始终是 LUP，拖拽的按下/抬起配对不受影响。 */
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP: {
            int up = (e.type == SDL_EVENT_MOUSE_BUTTON_UP);
            switch (e.button.button) {
                case SDL_BUTTON_LEFT:   type = up ? NOUI_EV_LUP  : NOUI_EV_LDOWN;  break;
                case SDL_BUTTON_RIGHT:  type = up ? NOUI_EV_RUP  : NOUI_EV_RDOWN;  break;
                default:                type = up ? NOUI_EV_MUP  : NOUI_EV_MDOWN;  break;
            }
            if (e.button.button != SDL_BUTTON_LEFT &&
                e.button.button != SDL_BUTTON_RIGHT &&
                e.button.button != SDL_BUTTON_MIDDLE) return 0;
            /* 只替换第二次及以后的左键按下；右键 / 中键连击维持原义。 */
            if (!up && e.button.button == SDL_BUTTON_LEFT && e.button.clicks >= 2)
                type = NOUI_EV_LDOUBLE;
            x = (long long)e.button.x;
            y = (long long)e.button.y;
            d = mods_byte();
            break;
        }
        case SDL_EVENT_MOUSE_MOTION:
            type = 3; x = (long long)e.motion.x; y = (long long)e.motion.y;
            break;
        /* 阶段23：滚轮。x/y 槽放光标位置（命中要用），增量走 integer_y
         * （整格 tick，SDL3 >= 3.2.12），夹到 int8 放 bit56..63 —— 24 位掩码装不下负数。 */
        case SDL_EVENT_MOUSE_WHEEL: {
            type = 5;
            x = (long long)e.wheel.mouse_x;
            y = (long long)e.wheel.mouse_y;
            long long w = (long long)e.wheel.integer_y;
            if (w > 127) w = 127;
            if (w < -128) w = -128;
            d = w;
            break;
        }
        /* 阶段81：key-down 与 key-up 同构：键码拆 x(低 24) + y(高 8)，
         * 修饰键状态整体走 aux 字节（Shift/Ctrl/Alt/Meta）。 */
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP: {
            type = (e.type == SDL_EVENT_KEY_DOWN) ? NOUI_EV_KEYDOWN : NOUI_EV_KEYUP;
            long long kc = (long long)e.key.key;
            x = kc & 0xFFFFFF;
            y = (kc >> 24) & 0xFF;
            d = mods_byte();
            if (e.type == SDL_EVENT_KEY_DOWN && kc == SDLK_ESCAPE) g_quit = 1;
            break;
        }
        /* 阶段76：文本输入（IME 组字结果、Unicode）。字符串塞不进 i64 事件码，
         * 先存内部缓冲，由 noui_text_take() 取走；坐标槽留 0。 */
        case SDL_EVENT_TEXT_INPUT: {
            const char *txt = e.text.text ? e.text.text : "";
            strncpy(g_text_buf, txt, sizeof(g_text_buf) - 1);
            g_text_buf[sizeof(g_text_buf) - 1] = '\0';
            type = NOUI_EV_TEXT;
            break;
        }
        /* 阶段81：触摸。SDL 给的是归一化坐标（0..1），换算成当前窗口像素；
         * 压力量化进 aux（0..255）。 */
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_MOTION: {
            /* 阶段83：手指坐标是归一化的，要按**事件所属窗口**的尺寸换算——
             * 多窗口时用当前 attach 的窗口会算错。找不到窗口就退回主窗。 */
            int ws = win_slot_of(wid);
            SDL_Window *fw = (ws >= 0) ? g_windows[ws] : g_window;
            int vw = 0, vh = 0;
            if (fw) SDL_GetWindowSize(fw, &vw, &vh);
            float sx = (vw > 0) ? (float)vw : 1.0f;
            float sy = (vh > 0) ? (float)vh : 1.0f;
            if (e.type == SDL_EVENT_FINGER_DOWN)          type = NOUI_EV_FINGER_DOWN;
            else if (e.type == SDL_EVENT_FINGER_UP)       type = NOUI_EV_FINGER_UP;
            else                                          type = NOUI_EV_FINGER_MOTION;
            x = (long long)(e.tfinger.x * sx);
            y = (long long)(e.tfinger.y * sy);
            d = quant_unit(e.tfinger.pressure);
            break;
        }
        /* 阶段81：压感笔。坐标为窗口像素；axis 事件的 value 量化进 aux
         * （压力轴 0..1 直接可用；角度等其他轴按同一映射近似）。 */
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP:
        case SDL_EVENT_PEN_MOTION:
        case SDL_EVENT_PEN_AXIS: {
            float px = 0.0f, py = 0.0f, val = 0.0f;
            switch (e.type) {
                case SDL_EVENT_PEN_DOWN:
                    type = NOUI_EV_PEN_DOWN; px = e.ptouch.x; py = e.ptouch.y; break;
                case SDL_EVENT_PEN_UP:
                    type = NOUI_EV_PEN_UP; px = e.ptouch.x; py = e.ptouch.y; break;
                case SDL_EVENT_PEN_MOTION:
                    type = NOUI_EV_PEN_MOTION; px = e.pmotion.x; py = e.pmotion.y; break;
                default:
                    type = NOUI_EV_PEN_AXIS; px = e.paxis.x; py = e.paxis.y;
                    val = e.paxis.value; break;
            }
            x = (long long)px;
            y = (long long)py;
            d = quant_unit(val);
            break;
        }
        /* 阶段81：文件 / 文本拖放。路径或文本进内部缓冲，由 noui_drop_take()
         * 取走（读完即空）；位置事件带坐标。 */
        case SDL_EVENT_DROP_FILE:
        case SDL_EVENT_DROP_TEXT: {
            const char *data = e.drop.data ? e.drop.data : "";
            strncpy(g_drop_buf, data, sizeof(g_drop_buf) - 1);
            g_drop_buf[sizeof(g_drop_buf) - 1] = '\0';
            type = (e.type == SDL_EVENT_DROP_FILE) ? NOUI_EV_DROP_FILE : NOUI_EV_DROP_TEXT;
            x = (long long)e.drop.x;
            y = (long long)e.drop.y;
            break;
        }
        case SDL_EVENT_DROP_BEGIN:
            type = NOUI_EV_DROP_BEGIN;
            break;
        case SDL_EVENT_DROP_COMPLETE:
            type = NOUI_EV_DROP_COMPLETE;
            break;
        case SDL_EVENT_DROP_POSITION:
            type = NOUI_EV_DROP_POS;
            x = (long long)e.drop.x;
            y = (long long)e.drop.y;
            break;
        default:
            return 0;
    }
    return ev_pack((int)type, x, y, (int)d);
}

int noui_should_quit(void) { return g_quit || g_signal_quit; }
void noui_delay(int ms) { if (ms < 0) ms = 0; SDL_Delay((Uint32)ms); }

/* 取走最近一次文本输入事件的 UTF-8。返回内部静态缓冲，**读完即清空**
 * （下一次调用返回 ""），所以调用方要在收到 type=7 的同一轮里取。
 * 缓冲上限 256 字节：更长的一次输入会被截断（正常 IME 组字远小于它）。 */
const char *noui_text_take(void) {
    static char out[sizeof(g_text_buf)];
    if (g_text_buf[0] == '\0') return "";
    memcpy(out, g_text_buf, sizeof(out));
    g_text_buf[0] = '\0';
    return out;
}

/* 系统剪贴板。copy 直接转交 SDL；paste 把 SDL 分配的字符串拷进静态缓冲后
 * 立刻释放，避免每粘一次漏一块。缓冲上限 4096 字节，超长截断。 */
void noui_clipboard_copy(const char *text) {
    if (text) SDL_SetClipboardText(text);
}

const char *noui_clipboard_paste(void) {
    static char buf[4096];
    char *t = SDL_GetClipboardText();
    if (!t) { buf[0] = '\0'; return buf; }
    strncpy(buf, t, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    SDL_free(t);
    return buf;
}

const char *noui_version(void) {
    static char buf[32];
    int v = SDL_GetVersion();
    SDL_snprintf(buf, sizeof(buf), "%d.%d.%d",
        SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v), SDL_VERSIONNUM_MICRO(v));
    return buf;
}

/* ============================================================================
 * 阶段78：图片 / 精灵。加载 = PNG 解码 + 建 SDL_Texture；绘制 = 拉伸到目标盒。
 * 纹理由 noui_quit() 统一释放（注册表上限 NOUI_IMG_MAX，满了返回 0）。
 * ============================================================================ */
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

static void win_tex_purge_slot(int slot) {
    int i;
    if (slot < 0 || slot >= NOUI_WIN_MAX) return;
    for (i = 0; i < NOUI_IMG_MAX; i++) {
        if (g_img_tex[slot][i]) { SDL_DestroyTexture(g_img_tex[slot][i]); g_img_tex[slot][i] = NULL; }
    }
    /* 文字缓存纹理同属这个 renderer，销毁 renderer 前必须一起清掉 */
    tcache_purge_slot(slot);
}

static void win_tex_purge_all(void) {
    int s;
    for (s = 0; s < NOUI_WIN_MAX; s++) win_tex_purge_slot(s);
}

long long noui_img_load(const char *path) {
    if (!path) return 0;
    long len = 0;
    unsigned char *data = read_file_all(path, &len);
    if (!data) return 0;
    noui_img_t im;
    if (noui_png_decode(data, len, &im) != 0) { free(data); return 0; }
    free(data);
    /* img_png.h 输出内存序 R,G,B,A；小端机上 SDL_PIXELFORMAT_ABGR8888 的内存
     * 字节序恰为 R,G,B,A（RGBA8888 在小端是 A,B,G,R，直接用会整体错位）。
     * 与 GPU 后端 SDL_ConvertSurface(..., ABGR8888) 保持一致（§5.75 坑）。 */
    SDL_Surface *sf = SDL_CreateSurface(im.w, im.h, SDL_PIXELFORMAT_ABGR8888);
    if (!sf) { noui_img_free(&im); return 0; }
    if (SDL_MUSTLOCK(sf)) SDL_LockSurface(sf);
    memcpy(sf->pixels, im.rgba, (size_t)im.w * (size_t)im.h * 4);
    if (SDL_MUSTLOCK(sf)) SDL_UnlockSurface(sf);
    int iw = im.w, ih = im.h;
    noui_img_free(&im);
    int i;
    for (i = 0; i < NOUI_IMG_MAX; i++) {
        if (!g_imgs[i]) {
            g_imgs[i] = sf;
            g_img_w[i] = iw;
            g_img_h[i] = ih;
            return (long long)i + 1;
        }
    }
    SDL_DestroySurface(sf);
    return 0;
}

long long noui_img_size(long long id) {
    int i = (int)id - 1;
    if (i < 0 || i >= NOUI_IMG_MAX || !g_imgs[i]) return 0;
    return ((long long)g_img_w[i] << 32) | (unsigned int)g_img_h[i];
}

/* 按 SDL 像素格式读回表面像素（r<<24|g<<16|b<<8|a）；无效 id / 越界返回 0。
 * 存在的意义：回归测试要能暴露「PNG 解码字节序对但 surface 像素格式选错」
 * 这类只有经 SDL 解释才会现形的缺陷（见 noui_img_load 的 ABGR8888 注释）。 */
long long noui_img_pixel(long long id, int x, int y) {
    int i = (int)id - 1;
    if (i < 0 || i >= NOUI_IMG_MAX || !g_imgs[i]) return 0;
    if (x < 0 || y < 0 || x >= g_img_w[i] || y >= g_img_h[i]) return 0;
    Uint8 r = 0, g = 0, b = 0, a = 0;
    if (!SDL_ReadSurfacePixel(g_imgs[i], x, y, &r, &g, &b, &a)) return 0;
    return ((long long)r << 24) | ((long long)g << 16) | ((long long)b << 8) | (long long)a;
}

int noui_img_release(long long id) {
    int i = (int)id - 1;
    int s;
    if (i < 0 || i >= NOUI_IMG_MAX || !g_imgs[i]) return 0;
    for (s = 0; s < NOUI_WIN_MAX; s++) {
        if (g_img_tex[s][i]) { SDL_DestroyTexture(g_img_tex[s][i]); g_img_tex[s][i] = NULL; }
    }
    SDL_DestroySurface(g_imgs[i]);
    g_imgs[i] = NULL;
    g_img_w[i] = 0;
    g_img_h[i] = 0;
    return 1;
}

void noui_draw_image(double x, double y, double w, double h, long long id) {
    int i = (int)id - 1;
    if (i < 0 || i >= NOUI_IMG_MAX || !g_imgs[i]) return;
    if (!g_renderer || g_attached < 0) return;
    /* 纹理由 surface 按当前窗口惰性创建并缓存：每个 renderer 一份 */
    SDL_Texture *tex = win_img_tex(id);
    if (!tex) return;
    SDL_FRect dst;
    dst.x = (float)x; dst.y = (float)y; dst.w = (float)w; dst.h = (float)h;
    SDL_RenderTexture(g_renderer, tex, NULL, &dst);
}

/* ============================================================================
 * 阶段81：拖放取件、DPI 缩放与新增绘制原语
 * ============================================================================ */

/* 取走最近一次 DROP_FILE / DROP_TEXT 的路径或文本（读完即空）。 */
const char *noui_drop_take(void) {
    static char empty[1] = {'\0'};
    if (g_drop_buf[0] == '\0') return empty;
    /* 直接返回内部缓冲会把「已取走」的事实暴露给调用方之外的状态；为了保持
     * 静态缓冲可复用，复制到独立静态区再清空主缓冲。 */
    static char taken[1024];
    memcpy(taken, g_drop_buf, sizeof(taken));
    g_drop_buf[0] = '\0';
    return taken;
}

/* 当前 attach 窗口的 DPI 缩放 x1000（1000 = 1.0x）。无窗口 / 查询失败回退 1000。 */
long long noui_window_display_scale1000(void) {
    if (!g_window) return 1000;
    float s = SDL_GetWindowDisplayScale(g_window);
    if (!(s > 0.0f)) return 1000;
    return (long long)(s * 1000.0f + 0.5f);
}

/* 图片纹理惰性创建（按当前 attach 窗口槽位缓存），供旋转绘制复用。 */
static SDL_Texture *win_img_tex(long long id) {
    int i = (int)id - 1;
    if (i < 0 || i >= NOUI_IMG_MAX || !g_imgs[i]) return NULL;
    if (!g_renderer || g_attached < 0) return NULL;
    SDL_Texture *tex = g_img_tex[g_attached][i];
    if (!tex) {
        tex = SDL_CreateTextureFromSurface(g_renderer, g_imgs[i]);
        if (tex) g_img_tex[g_attached][i] = tex;
    }
    return tex;
}

/* 圆角矩形近似：SDL_Renderer 没有圆角 API，用「中央矩形 + 上下逐行 sqrt 收窄」
 * 画出连续边界。半径夹到 min(w,h)/2 以内；负尺寸安全跳过。 */
void noui_draw_round_rect(double x, double y, double w, double h, double rad,
                          int r, int g, int b, int a) {
    if (!g_renderer || w <= 0.0f || h <= 0.0f) return;
    if (rad <= 0.0f) {
        SDL_FRect dst = { (float)x, (float)y, (float)w, (float)h };
        SDL_SetRenderDrawColor(g_renderer, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
        SDL_RenderFillRect(g_renderer, &dst);
        return;
    }
    float maxr = (float)((w < h ? w : h) * 0.5);
    if (rad > maxr) rad = maxr;
    SDL_SetRenderDrawColor(g_renderer, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    SDL_FRect mid = { (float)x, (float)(y + rad), (float)w,
                      (float)(h - 2.0 * rad) };
    SDL_RenderFillRect(g_renderer, &mid);
    int row;
    for (row = 0; row < (int)rad; row++) {
        float dy = (float)row + 0.5f;              /* 行中心到圆边的距离 */
        float half = sqrtf((float)(rad * rad - (double)dy * dy)); /* 该行半宽 */
        if (half <= 0.0f) continue;
        SDL_FRect line;
        line.x = (float)(x + rad - half);
        line.y = (float)(y + (rad - dy) - 0.5);
        line.w = (float)(w - 2.0 * rad + 2.0 * half);
        line.h = 1.0f;
        SDL_RenderFillRect(g_renderer, &line);
        /* 镜像到底边 */
        line.y = y + h - rad + dy - 0.5f;
        SDL_RenderFillRect(g_renderer, &line);
    }
}

/* 投影：以目标矩形为形，向下偏移 dy，画多层外扩的半透明圆角矩形叠出柔和边缘。
 * 12 层、外扩 1..11px、alpha 线性递减，近似 CSS `blur(8px)` 的灰度渐变；
 * 旧版只有 6 层 / 6px 且 alpha 过高，配上未开混合时会变成突兀的硬边色块。 */
void noui_draw_shadow(double x, double y, double w, double h, double rad, double dy,
                      int r, int g, int b, int a) {
    if (!g_renderer || w <= 0.0f || h <= 0.0f || a <= 0) return;
    const int layers = 12;
    int layer;
    for (layer = layers - 1; layer >= 0; layer--) {
        float t = (float)layer / (float)(layers - 1); /* 1=最外最淡, 0=最内最浓 */
        float grow = 1.0f + t * 11.0f;               /* 1..12px 外扩 */
        int la = (int)((float)a * (1.0f - t) * 0.16f);
        if (la <= 0) continue;
        noui_draw_round_rect(x - grow, y - grow + dy, w + 2.0f * grow,
                             h + 2.0f * grow, rad + grow, r, g, b, la);
    }
}

/* 图片旋转 / 翻转：绕目标盒中心旋转 angle 度，flip 位 1=水平、2=垂直。 */
void noui_draw_image_rot(double x, double y, double w, double h, long long id,
                         double angle, int flip) {
    SDL_Texture *tex = win_img_tex(id);
    if (!tex || !g_renderer) return;
    SDL_FRect dst;
    dst.x = (float)x; dst.y = (float)y; dst.w = (float)w; dst.h = (float)h;
    SDL_FlipMode mode = SDL_FLIP_NONE;
    if (flip & 1) mode |= SDL_FLIP_HORIZONTAL;
    if (flip & 2) mode |= SDL_FLIP_VERTICAL;
    SDL_RenderTextureRotated(g_renderer, tex, NULL, &dst,
                             angle, NULL, mode);
}

/* ==========================================================================
 * 阶段91：原生文件 / 文件夹选择对话框（SDL3 >= 3.2.0）。
 * SDL 回调可能来自不同线程，故用 atomic_int 保护 ready 状态：
 *   open_* 先把 ready 清 0 再发起；回调写 g_dialog_path 后用 release 置 1；
 *   take 用 acquire 读 1 后拷出并清 0（读完即空）。单写单读，路径缓冲在
 *   ready=1 的 happens-before 内，无数据竞争。
 * 对话框异步：主循环必须持续 SDL_PollEvent（noui_poll 已做）才能驱动回调。
 * ========================================================================== */
static char g_dialog_path[4096];
static atomic_int g_dialog_ready = 0;

/* 图片过滤器必须是静态存活到回调之后（SDL 文档要求 filters 至少活到回调）。 */
static const SDL_DialogFileFilter g_dialog_filters[] = {
    { "Images", "png;jpg;jpeg;bmp;gif;tif;tiff;webp;tga;pnm;ppm;pgm;pbm;pam" },
    { "All files", "*" }
};

static void SDLCALL noui_dialog_cb(void *userdata, const char * const *filelist,
                                   int filter) {
    (void)userdata;
    (void)filter;
    g_dialog_path[0] = '\0';
    /* filelist==NULL 表示错误；*filelist==NULL 表示用户取消。两者都当空结果。 */
    if (filelist && filelist[0]) {
        strncpy(g_dialog_path, filelist[0], sizeof(g_dialog_path) - 1);
        g_dialog_path[sizeof(g_dialog_path) - 1] = '\0';
    }
    atomic_store_explicit(&g_dialog_ready, 1, memory_order_release);
}

static void noui_dialog_begin(const char *default_location) {
    /* 先清路径再清 ready，避免与在飞回调交错把刚写入的结果抹掉。 */
    g_dialog_path[0] = '\0';
    atomic_store_explicit(&g_dialog_ready, 0, memory_order_relaxed);
    const char *loc = (default_location && default_location[0]) ? default_location : NULL;
    /* g_window 是当前 attach 的窗口；无窗口时传 NULL 也合法。 */
    SDL_ShowOpenFileDialog(noui_dialog_cb, NULL, g_window,
                           g_dialog_filters, 2, loc, false);
}

void noui_dialog_open_file(const char *default_location) {
    noui_dialog_begin(default_location);
}

void noui_dialog_open_folder(const char *default_location) {
    const char *loc = (default_location && default_location[0]) ? default_location : NULL;
    g_dialog_path[0] = '\0';
    atomic_store_explicit(&g_dialog_ready, 0, memory_order_relaxed);
    SDL_ShowOpenFolderDialog(noui_dialog_cb, NULL, g_window, loc, false);
}

long long noui_dialog_ready(void) {
    return atomic_load_explicit(&g_dialog_ready, memory_order_acquire) ? 1 : 0;
}

const char *noui_dialog_take(void) {
    static char out[sizeof(g_dialog_path)];
    if (!atomic_exchange_explicit(&g_dialog_ready, 0, memory_order_acq_rel)) return "";
    memcpy(out, g_dialog_path, sizeof(out));
    g_dialog_path[0] = '\0';
    return out;
}

/* ==========================================================================
 * 后台 HTTP GET：Nolang 侧 co 协程无法打断阻塞式 http.get（协作式调度，
 * 阻塞调用里没有挂起点），所以真正的网络 I/O 放到 detached pthread 里：
 * 线程 fork+execv(/usr/bin/curl) 并把 stdout 收进堆缓冲；主线程每帧只做
 * 一次 mutex 保护的 state 查询，绝不阻塞。state: 0 idle / 1 running /
 * 2 ok / 3 err。body() 返回稳定静态缓冲，调用方（Nolang FFI str）立即拷贝。
 * ========================================================================== */
#define NOUI_AHTTP_MAX 65536

typedef struct {
    pthread_mutex_t mu;
    int running;
    int state;
    char *body;
    int body_len;
    char *next_url;           /* 在飞期间又选了新日期：取完后立刻续跑最新的 */
} noui_ahttp_t;

static noui_ahttp_t g_ahttp = { PTHREAD_MUTEX_INITIALIZER, 0, 0, NULL, 0, NULL };
static char g_ahttp_out[NOUI_AHTTP_MAX + 1];

static void *noui_ahttp_worker(void *arg) {
    char *url = (char *)arg;
    for (;;) {
        int total = 0;
        char *buf = NULL;
        int ok = 0;
#ifndef _WIN32
        int fds[2];
        pid_t pid = -1;
        int status = 0;

        buf = (char *)malloc(NOUI_AHTTP_MAX + 1);
        if (buf) {
            if (pipe(fds) == 0) {
                pid = fork();
                if (pid == 0) {
                    close(fds[0]);
                    dup2(fds[1], STDOUT_FILENO);
                    close(fds[1]);
                    /* execv(栈上 argv 数组) 在本机沙箱下返回 EFAULT(14)，
                     * 同一参数序列改用 execl 正常。 */
                    execl("/usr/bin/curl", "curl", "-sS", "--max-time", "10", url, (char *)NULL);
                    _exit(127);
                }
                close(fds[1]);
                if (pid > 0) {
                    while (total < NOUI_AHTTP_MAX) {
                        ssize_t k = read(fds[0], buf + total, (size_t)(NOUI_AHTTP_MAX - total));
                        if (k <= 0) break;
                        total += (int)k;
                    }
                    waitpid(pid, &status, 0);
                }
                close(fds[0]);
                ok = (pid > 0 && WIFEXITED(status) && WEXITSTATUS(status) == 0 && total > 0);
            }
        }
#else
        /* Windows 无 fork/exec/curl：线程直接报 err(3)，上层走 w-fallback 默认天气。 */
        (void)url;
#endif

        pthread_mutex_lock(&g_ahttp.mu);
        if (g_ahttp.next_url) {
            /* 用户又选了别的日期：丢弃这次结果，继续取最新 URL。 */
            char *next = g_ahttp.next_url;
            g_ahttp.next_url = NULL;
            g_ahttp.state = 1;
            pthread_mutex_unlock(&g_ahttp.mu);
            free(url);
            url = next;
            free(buf);
            continue;
        }
        if (buf) {
            buf[total] = '\0';
            free(g_ahttp.body);
            g_ahttp.body = buf;
            g_ahttp.body_len = total;
        }
        g_ahttp.state = ok ? 2 : 3;
        g_ahttp.running = 0;
        pthread_mutex_unlock(&g_ahttp.mu);
        break;
    }
    free(url);
    return NULL;
}

void noui_http_async_start(const char *url) {
    char *copy;
    pthread_t th;
    if (!url || !url[0]) return;

    pthread_mutex_lock(&g_ahttp.mu);
    if (g_ahttp.running) {
        /* 不另起线程：记下最新 URL，工作线程取完当前请求后自动续跑，
         * 保证 poll 看到的 body 永远对应最后一次选中的日期。 */
        free(g_ahttp.next_url);
        g_ahttp.next_url = strdup(url);
        g_ahttp.state = 1;
        pthread_mutex_unlock(&g_ahttp.mu);
        return;
    }
    free(g_ahttp.body);
    g_ahttp.body = NULL;
    g_ahttp.body_len = 0;
    g_ahttp.state = 1;
    g_ahttp.running = 1;
    pthread_mutex_unlock(&g_ahttp.mu);

    copy = strdup(url);
    if (!copy) {
        pthread_mutex_lock(&g_ahttp.mu);
        g_ahttp.running = 0;
        g_ahttp.state = 3;
        pthread_mutex_unlock(&g_ahttp.mu);
        return;
    }
    if (pthread_create(&th, NULL, noui_ahttp_worker, copy) != 0) {
        free(copy);
        pthread_mutex_lock(&g_ahttp.mu);
        g_ahttp.running = 0;
        g_ahttp.state = 3;
        pthread_mutex_unlock(&g_ahttp.mu);
        return;
    }
    pthread_detach(th);
}

int noui_http_async_state(void) {
    int s;
    pthread_mutex_lock(&g_ahttp.mu);
    s = g_ahttp.state;
    pthread_mutex_unlock(&g_ahttp.mu);
    return s;
}

const char *noui_http_async_body(void) {
    pthread_mutex_lock(&g_ahttp.mu);
    if (g_ahttp.state == 2 && g_ahttp.body) {
        int n = g_ahttp.body_len;
        if (n > NOUI_AHTTP_MAX) n = NOUI_AHTTP_MAX;
        memcpy(g_ahttp_out, g_ahttp.body, (size_t)n);
        g_ahttp_out[n] = '\0';
    } else {
        g_ahttp_out[0] = '\0';
    }
    pthread_mutex_unlock(&g_ahttp.mu);
    return g_ahttp_out;
}

void noui_http_async_reset(void) {
    pthread_mutex_lock(&g_ahttp.mu);
    free(g_ahttp.body);
    g_ahttp.body = NULL;
    g_ahttp.body_len = 0;
    g_ahttp.state = 0;
    pthread_mutex_unlock(&g_ahttp.mu);
}
