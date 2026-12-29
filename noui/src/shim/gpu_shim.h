#ifndef NOUI_GPU_SHIM_H
#define NOUI_GPU_SHIM_H

/* ============================================================================
 * noui 平台 C 桥（SDL_GPU 后端）—— 只保留 Nolang 绕不过的 SDL_GPU 结构体调用：
 *   - 着色器 / 图形管线 / 采样器创建（SDL_GPUShaderCreateInfo 等结构体）；
 *   - 交换链获取、渲染 pass 开启（SDL_GPUColorTargetInfo）；
 *   - 顶点缓冲 / 纹理上传（SDL_GPUTransferBuffer 系列结构体）；
 *   - 管线与顶点缓冲 / 采样器绑定（binding 结构体）、scissor（SDL_Rect）。
 * 设备 / 窗口创建、纹理注册表、文字 LRU 缓存、延迟释放队列、op 队列、
 * 顶点生成、裁剪快照与帧内分组绘制全部在 noui/src/plat/gpu.no 用 Nolang 实现。
 * ========================================================================== */

int noui_gpu_pipelines_create(long long dev, long long win,
                              const char *vsq, const char *fsq,
                              const char *vst, const char *fst);
long long noui_gpu_pipe_quad(void);
long long noui_gpu_pipe_tex(void);
long long noui_gpu_sampler(void);

long long noui_gpu_swap_acquire(long long cb, long long win);
long long noui_gpu_pass_begin(long long cb, long long swap, int r, int g, int b, int a);
void noui_gpu_pass_bind_quad(long long pass, long long pipe, long long qbuf);
void noui_gpu_pass_bind_tex(long long pass, long long pipe, long long tbuf,
                            long long tex, long long smp);
void noui_gpu_scissor(long long pass, int con, int x, int y, int w, int h);
long long noui_gpu_upload_verts(long long dev, long long cb, const void *data, long long bytes);
long long noui_gpu_tex_create(long long dev, const void *rgba, int w, int h);
long long noui_gpu_tex_from_surface(long long dev, long long sf);

#endif
