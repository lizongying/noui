#ifndef NOUI_SHIM_H
#define NOUI_SHIM_H

/* ============================================================================
 * noui 平台 C 桥（SDL_Render + SDL_ttf 后端）—— 只保留 Nolang 绕不过的部分：
 *   - SDL_Event union 字段读取（布局 / 联合体成员只有 C 能安全访问）；
 *   - 结构体按值 / 指针传参且无法在 Nolang 侧安全构造的 SDL 调用
 *     （SDL_FRect / SDL_Rect / SDL_Color / float 形参 / float* 出参）；
 *   - TTF_RenderText_Blended（SDL_Color 按值）与 surface 字段访问；
 *   - 回调（文件对话框）与线程（后台 HTTP）跳板；
 *   - 信号处理（signal handler 只能是 C 函数）。
 * 窗口注册表 / 事件解码与打包 / 字体候选与回退 / 文字纹理 LRU / 图片注册表 /
 * 圆角与投影几何 / 事件注入队列等全部逻辑都在 noui/src/plat/sdl.no。
 * ========================================================================== */

/* --- 信号（SIGINT / SIGTERM）--- */
int noui_signal_install(void);
int noui_signal_pending(void);
int noui_signal_take(void);

/* --- SDL 事件：轮询进静态区，标量 getter 读字段 --- */
int noui_ev_poll(void);
long long noui_ev_type(void);
long long noui_ev_win(void);
long long noui_ev_button(void);
long long noui_ev_clicks(void);
long long noui_ev_key(void);
long long noui_ev_wheel(void);
double noui_ev_x(void);
double noui_ev_y(void);
double noui_ev_pressure(void);
double noui_ev_axis(void);
const char *noui_ev_text(void);
const char *noui_ev_drop(void);

/* --- 环境变量 --- */
long long noui_max_frames_env(void);

/* --- 渲染（结构体 / float 形参桥）--- */
void noui_render_scale_set(long long ren, double sx, double sy);
double noui_window_display_scale(long long win);
void noui_fill_rect(long long ren, double x, double y, double w, double h,
                    int r, int g, int b, int a);
void noui_draw_tex(long long ren, long long tex, double x, double y, double w, double h);
void noui_draw_tex_rot(long long ren, long long tex, double x, double y, double w, double h,
                       double angle, int flip);
void noui_debug_text(long long ren, double x, double y, const char *text);
void noui_set_clip(long long ren, int x, int y, int w, int h);
void noui_set_text_input_area(long long win, int x, int y, int w, int h);
void noui_set_window_opacity(long long win, double o);

/* --- TTF / surface / texture --- */
long long noui_ttf_open_font(const char *path, double ptsize);
long long noui_ttf_render_text(long long font, const char *text, int r, int g, int b, int a);
int noui_surf_w(long long sf);
int noui_surf_h(long long sf);
long long noui_surf_from_rgba(const void *rgba, int w, int h);
long long noui_surf_pixel(long long sf, int x, int y);
double noui_tex_w(long long tex);
double noui_tex_h(long long tex);

/* --- 剪贴板读（拷贝 + 释放 SDL 分配的内存）--- */
const char *noui_clipboard_paste(void);

/* --- 原生文件 / 文件夹对话框（回调 + atomic 就绪标志）--- */
void noui_dialog_open_file(long long win, const char *default_location);
void noui_dialog_open_folder(long long win, const char *default_location);
long long noui_dialog_ready(void);
const char *noui_dialog_take(void);

/* --- 后台 HTTP GET（工作线程跳板）--- */
void noui_http_async_start(const char *url);
int noui_http_async_state(void);
const char *noui_http_async_body(void);
void noui_http_async_reset(void);

#endif
