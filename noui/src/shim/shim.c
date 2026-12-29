/*
 * noui 平台 C 桥（SDL_Render + SDL_ttf 后端）。
 *
 * 设计约束（实测）：Nolang FFI 只支持 i64/i32/f64/str/ptr，不支持结构体按值传参、
 * 不支持 float 形参 / float 返回值（ABI 与 f64 不一致）、不能访问 SDL_Event 联合体
 * 字段、不能提供 C 回调 / signal handler。因此本文件只保留这些「绕不过」的薄桥：
 *   - SDL_Event 字段读取（noui_ev_*）
 *   - SDL_FRect / SDL_Rect / SDL_Color / float 形参与出参的薄包装
 *   - TTF_RenderText_Blended（SDL_Color 按值）与 SDL_Surface 字段访问
 *   - 文件对话框回调、信号处理
 * 其余逻辑（窗口注册表、事件解码与打包、事件注入队列、字体候选与 CJK 回退、
 * 文字纹理 LRU 缓存、图片注册表与纹理缓存、圆角 / 投影几何、剪贴板读缓冲等）
 * 全部在 noui/src/plat/sdl.no 用 Nolang 实现。
 */
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <stdatomic.h>
#include <signal.h>
#include "shim.h"

/* ==========================================================================
 * 信号处理：signal handler 只能是 C 函数（只写 sig_atomic_t）。
 * ========================================================================== */
static volatile sig_atomic_t g_signal_quit = 0;
static void noui_signal_handler(int sig) {
    (void)sig;
    g_signal_quit = 1;
}
int noui_signal_install(void) {
    signal(SIGINT, noui_signal_handler);
    signal(SIGTERM, noui_signal_handler);
    return 1;
}
int noui_signal_pending(void) { return g_signal_quit ? 1 : 0; }
int noui_signal_take(void) {
    if (g_signal_quit) { g_signal_quit = 0; return 1; }
    return 0;
}

/* ==========================================================================
 * SDL 事件：轮询进静态 SDL_Event，getter 摊平成标量（联合体字段只能 C 读）。
 * ========================================================================== */
static SDL_Event g_ev;
static char g_ev_text[256];
static char g_ev_drop[1024];
static long long g_ev_type = 0, g_ev_win = 0, g_ev_button = 0, g_ev_clicks = 0;
static long long g_ev_key = 0, g_ev_wheel = 0;
static double g_ev_x = 0.0, g_ev_y = 0.0, g_ev_pressure = 0.0, g_ev_axis = 0.0;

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

int noui_ev_poll(void) {
    if (!SDL_PollEvent(&g_ev)) return 0;
    g_ev_type = g_ev.type;
    g_ev_win = ev_window_id(&g_ev);
    g_ev_button = 0; g_ev_clicks = 0; g_ev_key = 0; g_ev_wheel = 0;
    g_ev_x = 0.0; g_ev_y = 0.0; g_ev_pressure = 0.0; g_ev_axis = 0.0;
    switch (g_ev.type) {
        case SDL_EVENT_MOUSE_BUTTON_DOWN:
        case SDL_EVENT_MOUSE_BUTTON_UP:
            g_ev_button = g_ev.button.button;
            g_ev_clicks = g_ev.button.clicks;
            g_ev_x = g_ev.button.x;
            g_ev_y = g_ev.button.y;
            break;
        case SDL_EVENT_MOUSE_MOTION:
            g_ev_x = g_ev.motion.x;
            g_ev_y = g_ev.motion.y;
            break;
        case SDL_EVENT_MOUSE_WHEEL:
            g_ev_x = g_ev.wheel.mouse_x;
            g_ev_y = g_ev.wheel.mouse_y;
            g_ev_wheel = g_ev.wheel.integer_y;
            break;
        case SDL_EVENT_KEY_DOWN:
        case SDL_EVENT_KEY_UP:
            g_ev_key = g_ev.key.key;
            break;
        case SDL_EVENT_TEXT_INPUT: {
            const char *txt = g_ev.text.text ? g_ev.text.text : "";
            strncpy(g_ev_text, txt, sizeof(g_ev_text) - 1);
            g_ev_text[sizeof(g_ev_text) - 1] = '\0';
            break;
        }
        case SDL_EVENT_FINGER_DOWN:
        case SDL_EVENT_FINGER_UP:
        case SDL_EVENT_FINGER_MOTION:
            g_ev_x = g_ev.tfinger.x;
            g_ev_y = g_ev.tfinger.y;
            g_ev_pressure = g_ev.tfinger.pressure;
            break;
        case SDL_EVENT_PEN_DOWN:
        case SDL_EVENT_PEN_UP:
            g_ev_x = g_ev.ptouch.x;
            g_ev_y = g_ev.ptouch.y;
            break;
        case SDL_EVENT_PEN_MOTION:
            g_ev_x = g_ev.pmotion.x;
            g_ev_y = g_ev.pmotion.y;
            break;
        case SDL_EVENT_PEN_AXIS:
            g_ev_x = g_ev.paxis.x;
            g_ev_y = g_ev.paxis.y;
            g_ev_axis = g_ev.paxis.value;
            break;
        case SDL_EVENT_DROP_FILE:
        case SDL_EVENT_DROP_TEXT: {
            const char *data = g_ev.drop.data ? g_ev.drop.data : "";
            strncpy(g_ev_drop, data, sizeof(g_ev_drop) - 1);
            g_ev_drop[sizeof(g_ev_drop) - 1] = '\0';
            g_ev_x = g_ev.drop.x;
            g_ev_y = g_ev.drop.y;
            break;
        }
        case SDL_EVENT_DROP_POSITION:
            g_ev_x = g_ev.drop.x;
            g_ev_y = g_ev.drop.y;
            break;
        default:
            break;
    }
    return 1;
}
long long noui_ev_type(void) { return g_ev_type; }
long long noui_ev_win(void) { return g_ev_win; }
long long noui_ev_button(void) { return g_ev_button; }
long long noui_ev_clicks(void) { return g_ev_clicks; }
long long noui_ev_key(void) { return g_ev_key; }
long long noui_ev_wheel(void) { return g_ev_wheel; }
double noui_ev_x(void) { return g_ev_x; }
double noui_ev_y(void) { return g_ev_y; }
double noui_ev_pressure(void) { return g_ev_pressure; }
double noui_ev_axis(void) { return g_ev_axis; }
const char *noui_ev_text(void) { return g_ev_text; }
const char *noui_ev_drop(void) { return g_ev_drop; }

/* 测试闸：NOUI_MAX_FRAMES 环境变量（解析逻辑与平台无关，但 getenv/strtoll 走 C 最省事） */
long long noui_max_frames_env(void) {
    const char *mf = getenv("NOUI_MAX_FRAMES");
    if (!mf || !*mf) return 0;
    return (long long)strtoll(mf, NULL, 10);
}

/* ==========================================================================
 * 渲染薄桥：SDL_FRect / SDL_Rect / SDL_Color / float 形参 / float* 出参
 * ========================================================================== */
void noui_render_scale_set(long long ren, double sx, double sy) {
    if (!ren) return;
    SDL_SetRenderScale((SDL_Renderer *)ren, (float)sx, (float)sy);
}

double noui_window_display_scale(long long win) {
    if (!win) return 0.0;
    return (double)SDL_GetWindowDisplayScale((SDL_Window *)win);
}

void noui_fill_rect(long long ren, double x, double y, double w, double h,
                    int r, int g, int b, int a) {
    if (!ren) return;
    SDL_FRect rc;
    rc.x = (float)x; rc.y = (float)y; rc.w = (float)w; rc.h = (float)h;
    SDL_SetRenderDrawColor((SDL_Renderer *)ren, (Uint8)r, (Uint8)g, (Uint8)b, (Uint8)a);
    SDL_RenderFillRect((SDL_Renderer *)ren, &rc);
}

void noui_draw_tex(long long ren, long long tex, double x, double y, double w, double h) {
    if (!ren || !tex) return;
    SDL_FRect dst;
    dst.x = (float)x; dst.y = (float)y; dst.w = (float)w; dst.h = (float)h;
    SDL_RenderTexture((SDL_Renderer *)ren, (SDL_Texture *)tex, NULL, &dst);
}

void noui_draw_tex_rot(long long ren, long long tex, double x, double y, double w, double h,
                       double angle, int flip) {
    if (!ren || !tex) return;
    SDL_FRect dst;
    dst.x = (float)x; dst.y = (float)y; dst.w = (float)w; dst.h = (float)h;
    SDL_FlipMode mode = SDL_FLIP_NONE;
    if (flip & 1) mode |= SDL_FLIP_HORIZONTAL;
    if (flip & 2) mode |= SDL_FLIP_VERTICAL;
    SDL_RenderTextureRotated((SDL_Renderer *)ren, (SDL_Texture *)tex, NULL, &dst,
                             (float)angle, NULL, mode);
}

void noui_debug_text(long long ren, double x, double y, const char *text) {
    if (!ren || !text) return;
    SDL_RenderDebugText((SDL_Renderer *)ren, (float)x, (float)y, text);
}

void noui_set_clip(long long ren, int x, int y, int w, int h) {
    if (!ren) return;
    if (w <= 0 || h <= 0) {
        SDL_SetRenderClipRect((SDL_Renderer *)ren, NULL);
        return;
    }
    SDL_Rect rc;
    rc.x = x; rc.y = y; rc.w = w; rc.h = h;
    SDL_SetRenderClipRect((SDL_Renderer *)ren, &rc);
}

void noui_set_text_input_area(long long win, int x, int y, int w, int h) {
    if (!win) return;
    SDL_Rect r;
    r.x = x; r.y = y; r.w = w; r.h = h;
    SDL_SetTextInputArea((SDL_Window *)win, &r, 0);
}

void noui_set_window_opacity(long long win, double o) {
    if (!win) return;
    if (o < 0.0) o = 0.0;
    if (o > 1.0) o = 1.0;
    SDL_SetWindowOpacity((SDL_Window *)win, (float)o);
}

/* ==========================================================================
 * TTF / surface / texture 薄桥
 * ========================================================================== */
long long noui_ttf_open_font(const char *path, double ptsize) {
    if (!path) return 0;
    return (long long)TTF_OpenFont(path, (float)ptsize);
}

long long noui_ttf_render_text(long long font, const char *text, int r, int g, int b, int a) {
    if (!font || !text) return 0;
    SDL_Color fg;
    fg.r = (Uint8)r; fg.g = (Uint8)g; fg.b = (Uint8)b; fg.a = (Uint8)a;
    return (long long)TTF_RenderText_Blended((TTF_Font *)font, text, 0, fg);
}

int noui_surf_w(long long sf) {
    return sf ? ((SDL_Surface *)sf)->w : 0;
}
int noui_surf_h(long long sf) {
    return sf ? ((SDL_Surface *)sf)->h : 0;
}

/* 用 RGBA8 像素建 ABGR8888 surface：小端机上 SDL_PIXELFORMAT_ABGR8888 的内存字节序
 * 恰为 R,G,B,A（RGBA8888 在小端是 A,B,G,R，直接用会整体错位）。 */
long long noui_surf_from_rgba(const void *rgba, int w, int h) {
    if (!rgba || w <= 0 || h <= 0) return 0;
    SDL_Surface *sf = SDL_CreateSurface(w, h, SDL_PIXELFORMAT_ABGR8888);
    if (!sf) return 0;
    if (SDL_MUSTLOCK(sf)) SDL_LockSurface(sf);
    memcpy(sf->pixels, rgba, (size_t)w * (size_t)h * 4);
    if (SDL_MUSTLOCK(sf)) SDL_UnlockSurface(sf);
    return (long long)sf;
}

long long noui_surf_pixel(long long sf, int x, int y) {
    SDL_Surface *s = (SDL_Surface *)sf;
    if (!s) return 0;
    if (x < 0 || y < 0 || x >= s->w || y >= s->h) return 0;
    Uint8 r = 0, g = 0, b = 0, a = 0;
    if (!SDL_ReadSurfacePixel(s, x, y, &r, &g, &b, &a)) return 0;
    return ((long long)r << 24) | ((long long)g << 16) | ((long long)b << 8) | (long long)a;
}

double noui_tex_w(long long tex) {
    float w = 0.0f, h = 0.0f;
    if (!tex) return 0.0;
    SDL_GetTextureSize((SDL_Texture *)tex, &w, &h);
    return (double)w;
}
double noui_tex_h(long long tex) {
    float w = 0.0f, h = 0.0f;
    if (!tex) return 0.0;
    SDL_GetTextureSize((SDL_Texture *)tex, &w, &h);
    return (double)h;
}

/* 系统剪贴板读：SDL 分配的字符串拷进静态缓冲后立刻释放，超长截断。 */
const char *noui_clipboard_paste(void) {
    static char buf[4096];
    char *t = SDL_GetClipboardText();
    if (!t) { buf[0] = '\0'; return buf; }
    strncpy(buf, t, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    SDL_free(t);
    return buf;
}

/* ==========================================================================
 * 原生文件 / 文件夹选择对话框（回调 + atomic 就绪标志；回调可能是别的线程）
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

void noui_dialog_open_file(long long win, const char *default_location) {
    /* 先清路径再清 ready，避免与在飞回调交错把刚写入的结果抹掉。 */
    g_dialog_path[0] = '\0';
    atomic_store_explicit(&g_dialog_ready, 0, memory_order_relaxed);
    const char *loc = (default_location && default_location[0]) ? default_location : NULL;
    SDL_ShowOpenFileDialog(noui_dialog_cb, NULL, (SDL_Window *)win,
                           g_dialog_filters, 2, loc, false);
}

void noui_dialog_open_folder(long long win, const char *default_location) {
    const char *loc = (default_location && default_location[0]) ? default_location : NULL;
    g_dialog_path[0] = '\0';
    atomic_store_explicit(&g_dialog_ready, 0, memory_order_relaxed);
    SDL_ShowOpenFolderDialog(noui_dialog_cb, NULL, (SDL_Window *)win, loc, false);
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
