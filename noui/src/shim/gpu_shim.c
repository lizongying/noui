/*
 * noui 平台 C 桥（SDL_GPU 后端）。
 *
 * Nolang FFI 不能按值/指针安全构造 SDL_GPU 的复杂结构体，也不能访问
 * SDL_Surface 字段，因此这里只保留这些结构体调用；其余全部逻辑（设备 / 窗口、
 * 纹理注册表、文字 LRU、延迟释放、op 队列、顶点生成、帧内分组绘制）在
 * noui/src/plat/gpu.no。
 */
#include <SDL3/SDL.h>
#include <SDL3_ttf/SDL_ttf.h>
#include <stdlib.h>
#include <string.h>
#include "gpu_shim.h"

/* 管线与采样器句柄（由 pipelines_create 创建，getter 给 Nolang 释放时用） */
static SDL_GPUGraphicsPipeline *g_pipe_quad = NULL;
static SDL_GPUGraphicsPipeline *g_pipe_tex = NULL;
static SDL_GPUSampler *g_smp = NULL;

static SDL_GPUShader *load_shader(SDL_GPUDevice *dev, const char *src, const char *entry,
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
    return SDL_CreateGPUShader(dev, &ci);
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

/* 顶点格式：四边形 48 bytes（pos2+uv2+color4+aux3），纹理 32 bytes（pos2+uv2+color4） */
#define QVERT_BYTES 44
#define TVERT_BYTES 32

static void make_pipeline(SDL_GPUDevice *dev, SDL_Window *win,
                          SDL_GPUShader *vs, SDL_GPUShader *fs, int textured,
                          SDL_GPUGraphicsPipeline **out) {
    SDL_GPUVertexBufferDescription vb = { 0, textured ? TVERT_BYTES : QVERT_BYTES,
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
    ctd.format = SDL_GetGPUSwapchainTextureFormat(dev, win);
    ctd.blend_state = make_blend();
    pci.target_info.num_color_targets = 1;
    pci.target_info.color_target_descriptions = &ctd;
    *out = SDL_CreateGPUGraphicsPipeline(dev, &pci);
}

long long noui_gpu_device_create(void) {
    SDL_GPUDevice *dev = SDL_CreateGPUDevice(SDL_GPU_SHADERFORMAT_MSL, true, NULL);
    return (long long)dev;
}

void noui_gpu_device_destroy(long long dev_p) {
    if (dev_p) SDL_DestroyGPUDevice((SDL_GPUDevice *)dev_p);
}

int noui_gpu_claim_window(long long dev_p, long long win_p) {
    if (!dev_p || !win_p) return 0;
    return SDL_ClaimWindowForGPUDevice((SDL_GPUDevice *)dev_p, (SDL_Window *)win_p) ? 1 : 0;
}

void noui_gpu_release_window(long long dev_p, long long win_p) {
    if (dev_p && win_p)
        SDL_ReleaseWindowFromGPUDevice((SDL_GPUDevice *)dev_p, (SDL_Window *)win_p);
}

long long noui_gpu_cb_acquire(long long dev_p) {
    if (!dev_p) return 0;
    return (long long)SDL_AcquireGPUCommandBuffer((SDL_GPUDevice *)dev_p);
}

int noui_gpu_cb_submit(long long cb_p) {
    if (!cb_p) return 0;
    return SDL_SubmitGPUCommandBuffer((SDL_GPUCommandBuffer *)cb_p) ? 1 : 0;
}

void noui_gpu_pass_end(long long pass_p) {
    if (pass_p) SDL_EndGPURenderPass((SDL_GPURenderPass *)pass_p);
}

void noui_gpu_draw(long long pass_p, int first_vertex, int num_vertices) {
    if (!pass_p || num_vertices <= 0) return;
    SDL_DrawGPUPrimitives((SDL_GPURenderPass *)pass_p, (Uint32)num_vertices, 1,
                          (Uint32)first_vertex, 0);
}

void noui_gpu_buffer_release(long long dev_p, long long buf_p) {
    if (dev_p && buf_p) SDL_ReleaseGPUBuffer((SDL_GPUDevice *)dev_p, (SDL_GPUBuffer *)buf_p);
}

void noui_gpu_tex_release(long long dev_p, long long tex_p) {
    if (dev_p && tex_p) SDL_ReleaseGPUTexture((SDL_GPUDevice *)dev_p, (SDL_GPUTexture *)tex_p);
}

void noui_gpu_pipeline_release(long long dev_p, long long pipe_p) {
    if (dev_p && pipe_p)
        SDL_ReleaseGPUGraphicsPipeline((SDL_GPUDevice *)dev_p,
                                       (SDL_GPUGraphicsPipeline *)pipe_p);
}

void noui_gpu_sampler_release(long long dev_p, long long smp_p) {
    if (dev_p && smp_p) SDL_ReleaseGPUSampler((SDL_GPUDevice *)dev_p, (SDL_GPUSampler *)smp_p);
}

int noui_gpu_pipelines_create(long long dev_p, long long win_p,
                              const char *vsq, const char *fsq,
                              const char *vst, const char *fst) {
    SDL_GPUDevice *dev = (SDL_GPUDevice *)dev_p;
    SDL_Window *win = (SDL_Window *)win_p;
    if (!dev || !win || !vsq || !fsq || !vst || !fst) return 0;

    SDL_GPUShader *vq = load_shader(dev, vsq, "vs_quad", SDL_GPU_SHADERSTAGE_VERTEX, 0);
    SDL_GPUShader *fq = load_shader(dev, fsq, "fs_quad", SDL_GPU_SHADERSTAGE_FRAGMENT, 0);
    SDL_GPUShader *vt = load_shader(dev, vst, "vs_tex", SDL_GPU_SHADERSTAGE_VERTEX, 0);
    SDL_GPUShader *ft = load_shader(dev, fst, "fs_tex", SDL_GPU_SHADERSTAGE_FRAGMENT, 1);
    if (!vq || !fq || !vt || !ft) {
        if (vq) SDL_ReleaseGPUShader(dev, vq);
        if (fq) SDL_ReleaseGPUShader(dev, fq);
        if (vt) SDL_ReleaseGPUShader(dev, vt);
        if (ft) SDL_ReleaseGPUShader(dev, ft);
        return 0;
    }

    make_pipeline(dev, win, vq, fq, 0, &g_pipe_quad);
    make_pipeline(dev, win, vt, ft, 1, &g_pipe_tex);

    SDL_GPUSamplerCreateInfo si;
    SDL_zero(si);
    si.min_filter = SDL_GPU_FILTER_LINEAR;
    si.mag_filter = SDL_GPU_FILTER_LINEAR;
    si.mipmap_mode = SDL_GPU_SAMPLERMIPMAPMODE_NEAREST;
    si.address_mode_u = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.address_mode_v = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    si.address_mode_w = SDL_GPU_SAMPLERADDRESSMODE_CLAMP_TO_EDGE;
    g_smp = SDL_CreateGPUSampler(dev, &si);

    SDL_ReleaseGPUShader(dev, vq);
    SDL_ReleaseGPUShader(dev, fq);
    SDL_ReleaseGPUShader(dev, vt);
    SDL_ReleaseGPUShader(dev, ft);
    return (g_pipe_quad && g_pipe_tex) ? 1 : 0;
}

long long noui_gpu_pipe_quad(void) { return (long long)g_pipe_quad; }
long long noui_gpu_pipe_tex(void) { return (long long)g_pipe_tex; }
long long noui_gpu_sampler(void) { return (long long)g_smp; }

/* 取交换链纹理（SDL_AcquireGPUSwapchainTexture 要 out 指针；宽高此处不需要）。
 * 失败返回 0，调用方负责提交 command buffer 并丢弃当帧队列。 */
long long noui_gpu_swap_acquire(long long cb_p, long long win_p) {
    SDL_GPUTexture *swap = NULL;
    Uint32 sw = 0, sh = 0;
    if (!SDL_AcquireGPUSwapchainTexture((SDL_GPUCommandBuffer *)cb_p, (SDL_Window *)win_p,
                                        &swap, &sw, &sh)) return 0;
    return (long long)swap;
}

long long noui_gpu_pass_begin(long long cb_p, long long swap_p, int r, int g, int b, int a) {
    SDL_GPUColorTargetInfo ct;
    SDL_zero(ct);
    ct.texture = (SDL_GPUTexture *)swap_p;
    ct.load_op = SDL_GPU_LOADOP_CLEAR;
    ct.store_op = SDL_GPU_STOREOP_STORE;
    ct.clear_color = (SDL_FColor){ r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f };
    return (long long)SDL_BeginGPURenderPass((SDL_GPUCommandBuffer *)cb_p, &ct, 1, NULL);
}

void noui_gpu_pass_bind_quad(long long pass_p, long long pipe_p, long long qbuf_p) {
    SDL_GPURenderPass *pass = (SDL_GPURenderPass *)pass_p;
    if (!pass) return;
    SDL_BindGPUGraphicsPipeline(pass, (SDL_GPUGraphicsPipeline *)pipe_p);
    SDL_GPUBufferBinding bb = { (SDL_GPUBuffer *)qbuf_p, 0 };
    SDL_BindGPUVertexBuffers(pass, 0, &bb, 1);
}

void noui_gpu_pass_bind_tex(long long pass_p, long long pipe_p, long long tbuf_p,
                            long long tex_p, long long smp_p) {
    SDL_GPURenderPass *pass = (SDL_GPURenderPass *)pass_p;
    if (!pass) return;
    SDL_BindGPUGraphicsPipeline(pass, (SDL_GPUGraphicsPipeline *)pipe_p);
    SDL_GPUTextureSamplerBinding sb = { (SDL_GPUTexture *)tex_p, (SDL_GPUSampler *)smp_p };
    SDL_BindGPUFragmentSamplers(pass, 0, &sb, 1);
    SDL_GPUBufferBinding bb = { (SDL_GPUBuffer *)tbuf_p, 0 };
    SDL_BindGPUVertexBuffers(pass, 0, &bb, 1);
}

void noui_gpu_scissor(long long pass_p, int con, int x, int y, int w, int h) {
    SDL_GPURenderPass *pass = (SDL_GPURenderPass *)pass_p;
    if (!pass) return;
    if (!con) {
        SDL_SetGPUScissor(pass, NULL);
        return;
    }
    SDL_Rect rc;
    rc.x = x; rc.y = y; rc.w = w; rc.h = h;
    SDL_SetGPUScissor(pass, &rc);
}

/* 创建顶点缓冲并上传（SDL_GPUBufferCreateInfo / TransferBuffer 结构体）。
 * 失败返回 0。 */
long long noui_gpu_upload_verts(long long dev_p, long long cb_p,
                                const void *data, long long bytes) {
    SDL_GPUDevice *dev = (SDL_GPUDevice *)dev_p;
    if (!dev || !data || bytes <= 0 || bytes > 0xFFFFFFFFLL) return 0;
    SDL_GPUBufferCreateInfo bci;
    SDL_zero(bci);
    bci.usage = SDL_GPU_BUFFERUSAGE_VERTEX;
    bci.size = (Uint32)bytes;
    SDL_GPUBuffer *buf = SDL_CreateGPUBuffer(dev, &bci);
    if (!buf) return 0;
    SDL_GPUTransferBufferCreateInfo tci;
    SDL_zero(tci);
    tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tci.size = (Uint32)bytes;
    SDL_GPUTransferBuffer *xfer = SDL_CreateGPUTransferBuffer(dev, &tci);
    if (!xfer) { SDL_ReleaseGPUBuffer(dev, buf); return 0; }
    void *dst = SDL_MapGPUTransferBuffer(dev, xfer, false);
    if (!dst) {
        SDL_ReleaseGPUTransferBuffer(dev, xfer);
        SDL_ReleaseGPUBuffer(dev, buf);
        return 0;
    }
    memcpy(dst, data, (size_t)bytes);
    SDL_UnmapGPUTransferBuffer(dev, xfer);
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass((SDL_GPUCommandBuffer *)cb_p);
    SDL_GPUTransferBufferLocation src = { xfer, 0 };
    SDL_GPUBufferRegion region = { buf, 0, (Uint32)bytes };
    SDL_UploadToGPUBuffer(cp, &src, &region, false);
    SDL_EndGPUCopyPass(cp);
    SDL_ReleaseGPUTransferBuffer(dev, xfer);
    return (long long)buf;
}

/* 由 RGBA8 字节创建 GPU 纹理（自建 command buffer 提交上传）。失败返回 0。 */
static SDL_GPUTexture *create_texture(SDL_GPUDevice *dev, const void *rgba, int w, int h) {
    if (!dev || !rgba || w <= 0 || h <= 0) return NULL;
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
    SDL_GPUTexture *tex = SDL_CreateGPUTexture(dev, &ti);
    if (!tex) return NULL;

    size_t bytes = (size_t)w * (size_t)h * 4;
    SDL_GPUTransferBufferCreateInfo tci;
    SDL_zero(tci);
    tci.usage = SDL_GPU_TRANSFERBUFFERUSAGE_UPLOAD;
    tci.size = (Uint32)bytes;
    SDL_GPUTransferBuffer *xfer = SDL_CreateGPUTransferBuffer(dev, &tci);
    if (!xfer) { SDL_ReleaseGPUTexture(dev, tex); return NULL; }
    void *dst = SDL_MapGPUTransferBuffer(dev, xfer, false);
    if (!dst) {
        SDL_ReleaseGPUTransferBuffer(dev, xfer);
        SDL_ReleaseGPUTexture(dev, tex);
        return NULL;
    }
    memcpy(dst, rgba, bytes);
    SDL_UnmapGPUTransferBuffer(dev, xfer);

    SDL_GPUCommandBuffer *cb = SDL_AcquireGPUCommandBuffer(dev);
    if (!cb) {
        SDL_ReleaseGPUTransferBuffer(dev, xfer);
        SDL_ReleaseGPUTexture(dev, tex);
        return NULL;
    }
    SDL_GPUTextureTransferInfo src = { xfer, 0, (Uint32)w, (Uint32)h };
    SDL_GPUTextureRegion dstr = { tex, 0, 0, 0, 0, 0, (Uint32)w, (Uint32)h, 1 };
    SDL_GPUCopyPass *cp = SDL_BeginGPUCopyPass(cb);
    SDL_UploadToGPUTexture(cp, &src, &dstr, false);
    SDL_EndGPUCopyPass(cp);
    SDL_SubmitGPUCommandBuffer(cb);
    SDL_ReleaseGPUTransferBuffer(dev, xfer);
    return tex;
}

long long noui_gpu_tex_create(long long dev_p, const void *rgba, int w, int h) {
    return (long long)create_texture((SDL_GPUDevice *)dev_p, rgba, w, h);
}

/* 把 TTF 渲染出的 surface 转成 ABGR8888（内存序 R,G,B,A）后上传 GPU 纹理，
 * 并负责销毁传入 surface（调用方不再持有）。失败返回 0。 */
long long noui_gpu_tex_from_surface(long long dev_p, long long sf_p) {
    SDL_GPUDevice *dev = (SDL_GPUDevice *)dev_p;
    SDL_Surface *sf = (SDL_Surface *)sf_p;
    if (!dev || !sf) return 0;
    /* SDL 的 RGBA8888 在内存里是 A,B,G,R（小端），而 GPU R8G8B8A8_UNORM 期望
     * 字节序 R,G,B,A；SDL_PIXELFORMAT_ABGR8888 在小端机上正是 R,G,B,A。 */
    SDL_Surface *rgba = SDL_ConvertSurface(sf, SDL_PIXELFORMAT_ABGR8888);
    SDL_DestroySurface(sf);
    if (!rgba) return 0;
    SDL_GPUTexture *tex = create_texture(dev, rgba->pixels, rgba->w, rgba->h);
    SDL_DestroySurface(rgba);
    return (long long)tex;
}
