#ifndef NOUI_GPU_SHIM_H
#define NOUI_GPU_SHIM_H

int  noui_gpu_init(void);
int  noui_gpu_active(void);
void noui_gpu_set_clear(int r, int g, int b, int a);
long long noui_gpu_window_create(const char *title, int w, int h);
long long noui_gpu_window_get_size(void);
/* 窗口选项（与 shim.c 的 noui_window_* 同一套标量接口）。GPU 后端的窗口在
 * gpu_shim 自己手里（g_win），软件后端那套作用于 g_window（GPU 模式下为 NULL），
 * 所以两边各留一份出口，app-window-apply 按后端分派。未建窗口时空操作。 */
void noui_gpu_window_set_title(const char *title);
void noui_gpu_window_set_resizable(int yes);
void noui_gpu_window_set_min_size(int w, int h);
void noui_gpu_window_set_max_size(int w, int h);
void noui_gpu_window_set_fullscreen(int yes);
void noui_gpu_window_set_maximized(int yes);
void noui_gpu_window_set_always_on_top(int yes);
void noui_gpu_window_set_bordered(int yes);
void noui_gpu_window_set_opacity(double o);
void noui_gpu_window_set_size(int w, int h);
long long noui_gpu_window_get_flags(void);
const char *noui_gpu_window_get_title(void);
/* 坐标一律用 double（与 app.no 的 f64 FFI 声明一致，避免 float/double ABI 错位） */
void noui_gpu_draw_rect(double x, double y, double w, double h, int r, int g, int b, int a);

/* 阶段82：纹理管线。
 * - 字体：GPU 后端自己开 TTF 字体，文字渲染成白底 alpha 蒙版纹理（着色时再乘颜色）。
 * - 图片 / 文字统一进纹理注册表（id 从 1 起，0=无效），tex_size 打包 w<<32|h。
 * - draw_tex 把纹理拉伸到像素矩形；draw_tex_rot 绕盒中心旋转 angle 度并翻转
 *   （flip 位 1=水平、2=垂直）。
 * - round / shadow 在 GPU 上用同一套四边形管线：圆角走片元 SDF，投影拆成多层。
 */
int  noui_gpu_font_init(const char *path, double ptsize);
int  noui_gpu_font_active(void);
void noui_gpu_font_close(void);
/* 阶段85：与软件后端对称的字体候选 API；重开会清空文字纹理缓存条目。 */
void noui_gpu_font_cands_clear(void);
int  noui_gpu_font_cands_add(const char *path);
long long noui_gpu_font_cands_count(void);
const char *noui_gpu_font_cands_at(long long i);
long long noui_gpu_font_defaults_count(void);
const char *noui_gpu_font_defaults_at(long long i);
const char *noui_gpu_font_path(void);
double noui_gpu_font_size(void);
/* 与软件后端对称：em box 逻辑高 ×100；无字体返回 0。 */
long long noui_gpu_font_line_h100(void);
int  noui_gpu_font_reopen(double scale1000);
long long noui_gpu_img_load(const char *path);
/* 阶段90：释放图片纹理（帧末延迟回收，避开本帧已入队的 op 引用）。 */
int noui_gpu_img_release(long long id);
long long noui_gpu_text_load(const char *text);
long long noui_gpu_tex_size(long long id);
void noui_gpu_draw_tex(double x, double y, double w, double h, long long id,
                       int r, int g, int b, int a);
void noui_gpu_draw_tex_rot(double x, double y, double w, double h, long long id,
                           double angle, int flip);
void noui_gpu_draw_round(double x, double y, double w, double h, double rad,
                         int r, int g, int b, int a);
void noui_gpu_draw_shadow(double x, double y, double w, double h, double rad,
                          double dy, int r, int g, int b, int a);
long long noui_gpu_display_scale1000(void);

void noui_gpu_frame(void);
/* 裁剪：clear=1 清除；否则设置当前裁剪矩形（像素坐标）。op 入队时快照，
 * 帧绘制按 op 的裁剪分组下发 SDL_SetGPUScissor。与软件后端 noui_clip 对齐。 */
void noui_gpu_clip(int clear, int x, int y, int w, int h);
void noui_gpu_delay(int ms);
void noui_gpu_quit(void);

#endif
