/* z4run_hw.c —— 硬件渲染路径：GLES 上下文 / FBO / 叠加层 / present */
#define _GNU_SOURCE
#include "z4run.h"

static const char *HW_VS =
    "attribute vec2 a_pos;\n"
    "attribute vec2 a_uv;\n"
    "uniform vec4 u_uv;   /* xy=起点, zw=步长（含翻转）*/\n"
    "varying vec2 v_uv;\n"
    "void main(){ v_uv = u_uv.xy + a_uv * u_uv.zw; gl_Position = vec4(a_pos, 0.0, 1.0); }\n";

static const char *HW_FS =
    "precision mediump float;\n"
    "varying vec2 v_uv;\n"
    "uniform sampler2D u_tex;\n"
    "void main(){ gl_FragColor = texture2D(u_tex, v_uv); }\n";


void calc_viewport(int ow, int oh, int sw, int sh, float aspect,
                          int *vx, int *vy, int *vw, int *vh)
{
    *vx = 0; *vy = 0; *vw = ow; *vh = oh;
    if (sw <= 0 || sh <= 0) return;
    if (g_opt_scale == 2) return;                  /* 拉伸铺满 */
    if (g_opt_scale == 1) {                        /* 整数缩放（像素完美） */
        int sx = ow / sw, sy = oh / sh;
        int sc = (sx < sy) ? sx : sy;
        if (sc < 1) sc = 1;
        *vw = sw * sc;
        *vh = sh * sc;
        *vx = (ow - *vw) / 2;
        *vy = (oh - *vh) / 2;
        return;
    }
    {
        float sar = (aspect > 0.01f) ? aspect : (float)sw / (float)sh;
        float dar = (float)ow / (float)oh;
        if (sar > dar) { *vh = (int)(ow / sar); *vy = (oh - *vh) / 2; }
        else { *vw = (int)(oh * sar); *vx = (ow - *vw) / 2; }
    }
}

void overlay_build(int ow, int oh, int vx, int vy, int vw, int vh, int sw, int sh)
{
    if (g_opt_overlay <= 0 || ow <= 0 || oh <= 0 || vw <= 0 || vh <= 0) return;
    if (g_ov_tex && g_ov_w == ow && g_ov_h == oh &&
        g_ov_vx == vx && g_ov_vy == vy && g_ov_vw == vw && g_ov_vh == vh &&
        g_ov_sw == sw && g_ov_sh == sh) return;
    if (g_ov_tex) { glDeleteTextures(1, &g_ov_tex); g_ov_tex = 0; }

    int a = g_ov_alpha;
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    int cw = (sw > 0) ? vw / sw : 1;      /* 每个游戏像素占几个屏幕像素 */
    int ch = (sh > 0) ? vh / sh : 1;
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;

    unsigned char *pix = (unsigned char *)calloc((size_t)ow * oh, 4);
    if (!pix) return;
    for (int y = 0; y < oh; y++) {
        for (int x = 0; x < ow; x++) {
            unsigned char *q = pix + ((size_t)y * ow + x) * 4;
            if (x < vx || x >= vx + vw || y < vy || y >= vy + vh) { q[3] = 0; continue; }
            int lx = (x - vx) % cw;
            int ly = (y - vy) % ch;
            int al = 0;
            if (g_opt_overlay == 1) {
                if (ly == ch - 1) al = a;             /* 每条源行底部 1px */
            } else if (g_opt_overlay == 2) {
                if (lx == cw - 1 || ly == ch - 1) al = a;   /* 像素边界网格 */
            } else {
                if (ly == ch - 1) al = a;             /* CRT：扫描线 */
                float dx = (x - ow * 0.5f) / (ow * 0.5f);
                float dy = (y - oh * 0.5f) / (oh * 0.5f);
                int va = (int)((dx * dx + dy * dy) * a * 1.2f);
                if (va > 200) va = 200;
                al += va;
                if (al > 255) al = 255;
            }
            q[3] = (unsigned char)al;
        }
    }
    glGenTextures(1, &g_ov_tex);
    glBindTexture(GL_TEXTURE_2D, g_ov_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, ow, oh, 0, GL_RGBA, GL_UNSIGNED_BYTE, pix);
    free(pix);
    g_ov_w = ow; g_ov_h = oh;
    g_ov_vx = vx; g_ov_vy = vy; g_ov_vw = vw; g_ov_vh = vh;
    g_ov_sw = sw; g_ov_sh = sh;
    fprintf(stderr, "z4run: overlay=%d win=%dx%d cell=%dx%d alpha=%d\n",
            g_opt_overlay, ow, oh, cw, ch, a);
}

void overlay_build_sdl(int vw, int vh, int sw, int sh)
{
    if (g_opt_overlay <= 0 || !g_ren || vw <= 0 || vh <= 0) return;
    int cw = (sw > 0) ? vw / sw : 1;
    int ch = (sh > 0) ? vh / sh : 1;
    if (cw < 1) cw = 1;
    if (ch < 1) ch = 1;
    if (g_ov_sdl && g_ov_sdl_w == vw && g_ov_sdl_h == vh &&
        g_ov_sdl_cw == cw && g_ov_sdl_ch == ch) return;
    if (g_ov_sdl) { SDL_DestroyTexture(g_ov_sdl); g_ov_sdl = NULL; }
    g_ov_sdl = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                                 SDL_TEXTUREACCESS_STREAMING, vw, vh);
    if (!g_ov_sdl) return;
    void *px = NULL;
    int pitch = 0;
    if (SDL_LockTexture(g_ov_sdl, NULL, &px, &pitch) != 0) {
        SDL_DestroyTexture(g_ov_sdl); g_ov_sdl = NULL; return;
    }
    int a = g_ov_alpha;
    if (a < 0) a = 0;
    if (a > 255) a = 255;
    for (int y = 0; y < vh; y++) {
        Uint32 *rowp = (Uint32 *)((unsigned char *)px + (size_t)y * pitch);
        for (int x = 0; x < vw; x++) {
            int al = 0;
            int lx = x % cw;
            int ly = y % ch;
            if (g_opt_overlay == 1) {
                if (ly == ch - 1) al = a;
            } else if (g_opt_overlay == 2) {
                if (lx == cw - 1 || ly == ch - 1) al = a;
            } else {
                if (ly == ch - 1) al = a;
                float dx = (x - vw * 0.5f) / (vw * 0.5f);
                float dy = (y - vh * 0.5f) / (vh * 0.5f);
                int va = (int)((dx * dx + dy * dy) * a * 1.2f);
                if (va > 200) va = 200;
                al += va;
                if (al > 255) al = 255;
            }
            rowp[x] = ((Uint32)al << 24);          /* ARGB8888：纯黑 + alpha */
        }
    }
    SDL_UnlockTexture(g_ov_sdl);
    SDL_SetTextureBlendMode(g_ov_sdl, SDL_BLENDMODE_BLEND);
    g_ov_sdl_w = vw; g_ov_sdl_h = vh; g_ov_sdl_cw = cw; g_ov_sdl_ch = ch;
    fprintf(stderr, "z4run: overlay(sdl)=%d %dx%d cell=%dx%d alpha=%d\n",
            g_opt_overlay, vw, vh, cw, ch, a);
}

void overlay_draw(int ow, int oh)
{
    if (!g_ov_tex || !g_hw_prog) return;
    glViewport(0, 0, ow, oh);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(g_hw_prog);
    if (g_hw_uvloc >= 0) glUniform4f(g_hw_uvloc, 0.0f, 1.0f, 1.0f, -1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_ov_tex);
    glBindBuffer(GL_ARRAY_BUFFER, g_hw_vbo);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)(2 * sizeof(GLfloat)));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, 0);
}

GLuint hw_get_fbo(void)
{
    if (env_str("Z4RUN_TRACE")) {
        static int n;
        if (n++ < 5) fprintf(stderr, "z4run: [get_fbo] -> %u\n", g_hw_fbo);
    }
    return g_hw_fbo;
}

uintptr_t hw_get_fbo_cb(void) { return (uintptr_t)hw_get_fbo(); }

void *hw_get_proc(const char *sym)
{
    void *fn = (void *)SDL_GL_GetProcAddress(sym);
    /* 兜底：SDL 解析不到的 ES 函数直接从 libGLESv2 取（z4run 已链接） */
    if (!fn) fn = dlsym(RTLD_DEFAULT, sym);
    if (env_str("Z4RUN_TRACE"))
        fprintf(stderr, "z4run: proc %-32s = %p%s\n", sym, fn, fn ? "" : "  <NULL>");
    return fn;
}

GLuint hw_make_shader(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512] = { 0 };
        glGetShaderInfoLog(s, sizeof(log) - 1, NULL, log);
        fprintf(stderr, "z4run: shader 编译失败: %s\n", log);
    }
    return s;
}

int hw_init(struct retro_hw_render_callback *cb, unsigned vw, unsigned vh)
{
    if (g_hw_mode) return 1;

    /* 软件渲染器让位 */
    if (g_tex) { SDL_DestroyTexture(g_tex); g_tex = NULL; }
    if (g_ren) { SDL_DestroyRenderer(g_ren); g_ren = NULL; }

    /* 按核心请求的 ES 版本建上下文；Mali-G52 支持 3.2。
     * Z4RUN_FORCE_ES2=1：强制 ES2（有些核心只在 GLES2 路径上稳定，例如 mkxp-z）。 */
    struct { int major, minor; } req = { 3, 1 };
    if (cb && cb->context_type == RETRO_HW_CONTEXT_OPENGLES_VERSION && cb->version_major >= 3) {
        req.major = 3;
        req.minor = cb->version_minor > 1 ? 1 : (int)cb->version_minor;
    } else if (cb && cb->version_major >= 3) { req.major = 3; req.minor = 1; }
    else if (cb && cb->context_type == RETRO_HW_CONTEXT_OPENGLES2) { req.major = 2; req.minor = 0; }
    {
        const char *force2 = env_str("Z4RUN_FORCE_ES2");
        if (force2 && force2[0] == '1') { req.major = 2; req.minor = 0; }
        const char *es30 = env_str("Z4RUN_ES30");
        if (es30 && es30[0] == '1') { req.major = 3; req.minor = 0; }
    }
    const struct { int major, minor; } tries[] = { {req.major, req.minor}, {3, 0}, {2, 0} };
    int major = 2, minor = 0;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    for (unsigned i = 0; i < sizeof(tries) / sizeof(tries[0]) && !g_gl; i++) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, tries[i].major);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, tries[i].minor);
        g_gl = SDL_GL_CreateContext(g_win);
        if (g_gl) { major = tries[i].major; minor = tries[i].minor; }
        else fprintf(stderr, "z4run: ES %d.%d 创建失败: %s\n", tries[i].major, tries[i].minor, SDL_GetError());
    }
    if (!g_gl) {
        fprintf(stderr, "z4run: 无法创建 GLES 上下文: %s\n", SDL_GetError());
        return 0;
    }
    SDL_GL_MakeCurrent(g_win, g_gl);

    g_hw_w = (int)vw; g_hw_h = (int)vh;

    glGenTextures(1, &g_hw_tex);
    glBindTexture(GL_TEXTURE_2D, g_hw_tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_hw_w, g_hw_h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);

    glGenFramebuffers(1, &g_hw_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_hw_tex, 0);

    g_hw_has_depth = 0;
    g_hw_has_stencil = 0;
    if (cb && (cb->depth || cb->stencil)) {
        glGenRenderbuffers(1, &g_hw_depth);
        glBindRenderbuffer(GL_RENDERBUFFER, g_hw_depth);
        if (cb->stencil || !env_str("Z4RUN_NO_STENCIL")) {   /* 默认统一给 DEPTH24_STENCIL8；Z4RUN_NO_STENCIL=1 时按核心请求 */
            /* PS1 硬件渲染（swanstation）等需要 stencil 做掩码位 */
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, g_hw_w, g_hw_h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_hw_depth);
            g_hw_has_depth = 1;
            g_hw_has_stencil = 1;
        } else {
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, g_hw_w, g_hw_h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_hw_depth);
            g_hw_has_depth = 1;
        }
    }
    GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
    if (st != GL_FRAMEBUFFER_COMPLETE)
        fprintf(stderr, "z4run: FBO 不完整 (0x%x)，尺寸 %dx%d\n", st, g_hw_w, g_hw_h);

    GLuint vs = hw_make_shader(GL_VERTEX_SHADER, HW_VS);
    GLuint fs = hw_make_shader(GL_FRAGMENT_SHADER, HW_FS);
    g_hw_prog = glCreateProgram();
    glAttachShader(g_hw_prog, vs);
    glAttachShader(g_hw_prog, fs);
    glBindAttribLocation(g_hw_prog, 0, "a_pos");
    glBindAttribLocation(g_hw_prog, 1, "a_uv");
    glLinkProgram(g_hw_prog);
    g_hw_uvloc = glGetUniformLocation(g_hw_prog, "u_uv");
    glDeleteShader(vs);
    glDeleteShader(fs);

    /* 全屏四边形（pos + uv） */
    static const GLfloat quad[] = {
        -1.f, -1.f, 0.f, 1.f,
         1.f, -1.f, 1.f, 1.f,
        -1.f,  1.f, 0.f, 0.f,
         1.f,  1.f, 1.f, 0.f,
    };
    glGenBuffers(1, &g_hw_vbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_hw_vbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);

    /* 交给核心的上下文回调 */
    if (cb) {
        cb->get_current_framebuffer = hw_get_fbo_cb;
        cb->get_proc_address = hw_get_proc;
        g_hw_blorigin = cb->bottom_left_origin ? 1 : 0;
        /* 尊重核心的坐标原点约定（mkxp-z 要求 false） */
        cb->context_type = (major >= 3) ? (minor >= 2 ? RETRO_HW_CONTEXT_OPENGLES3 : RETRO_HW_CONTEXT_OPENGLES3) : RETRO_HW_CONTEXT_OPENGLES2;
        cb->version_major = (unsigned)major;
        cb->version_minor = (unsigned)minor;
    }
    g_hw_mode = 1;
    fprintf(stderr, "z4run: GLES%d.%d 硬件渲染 %dx%d FBO=%u depth=%d ctx_type=%d req=%u.%u\n",
            major, minor, g_hw_w, g_hw_h, g_hw_fbo, g_hw_has_depth,
            cb ? (int)cb->context_type : -1,
            cb ? cb->version_major : 0, cb ? cb->version_minor : 0);
    fprintf(stderr, "z4run: GL_VERSION=%s GLSL=%s\n",
            (const char *)glGetString(GL_VERSION),
            (const char *)glGetString(GL_SHADING_LANGUAGE_VERSION));
    if (env_str("Z4RUN_CTXRESET_IN_ENV") && cb && cb->context_reset) {
        fprintf(stderr, "z4run: [in-env] 调用 context_reset ...\n");
        cb->context_reset();
        fprintf(stderr, "z4run: [in-env] context_reset 返回\n");
        g_ctxreset_done = 1;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
    glViewport(0, 0, g_hw_w, g_hw_h);
    /* 注意：context_reset 不能在这里调用！
     * 此时核心的 SET_HW_RENDER 环境回调还没返回，核心内部状态未就绪，
     * 重入调用 context_reset 会导致核心崩溃（实测 SIGSEGV 在 libgcc 展开代码里）。
     * 正确时机：retro_load_game 返回之后、第一次 retro_run 之前（见 main）。 */
    return 1;
}

void hw_resize(int w, int h)
{
    if (env_str("Z4RUN_FBO_WINDOW")) return;   /* 模仿 RA：FBO 保持窗口尺寸 */
    if (!g_hw_mode || w <= 0 || h <= 0) return;
    if (w == g_hw_w && h == g_hw_h) return;
    glBindTexture(GL_TEXTURE_2D, g_hw_tex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, NULL);
    glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_hw_tex, 0);
    if (g_hw_has_depth) {
        glBindRenderbuffer(GL_RENDERBUFFER, g_hw_depth);
        if (g_hw_has_stencil) {
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_hw_depth);
        } else {
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT16, w, h);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, g_hw_depth);
        }
    }
    g_hw_w = w;
    g_hw_h = h;
    glViewport(0, 0, w, h);
    fprintf(stderr, "z4run: FBO 调整为 %dx%d\n", w, h);
}

void hw_present(void)
{
    /* GLCHECK 归因：先清空历史错误，这样 present 后抓到的错误才是本帧产生的。
     * 清空前记录一次“历史残留”（通常是初始化阶段留下的一次性错误）。 */
    if (env_str("Z4RUN_GLCHECK")) {
        GLenum first = glGetError();
        if (first != GL_NO_ERROR) {
            static int logged;
            if (!logged) {
                fprintf(stderr, "z4run: [glcheck] present 前存在历史 GL 错误 0x%04x（多为初始化一次性）\n",
                        (unsigned)first);
                logged = 1;
            }
        }
        while (glGetError() != GL_NO_ERROR) {}
    }

    /* 调试探针：Z4RUN_FBO_SCAN=<帧号> 在第 N 帧 dump 整个 FBO 并报告非黑包围盒。
     * 用于判断核心到底把画面渲染到 FBO 的哪个子区域（swanstation 这类）。 */
    dbg_fbo_scan();

    dbg_auto_disp();
    dbg_dump_once();
    dbg_trace_entry();
    dbg_trace_present();
    /* 诊断：核心若把最终画面画到了默认帧缓冲，就别清屏别覆盖，直接交换 */
    if (env_str("Z4RUN_PRESENT_PASSTHROUGH")) {
        SDL_GL_SwapWindow(g_win);
        glcheck_after_present("passthrough");
        return;
    }
    int ow = 1024, oh = 768;
    SDL_GL_GetDrawableSize(g_win, &ow, &oh);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, ow, oh);
    glClearColor(0.f, 0.f, 0.f, 1.f);
    glClear(GL_COLOR_BUFFER_BIT);

    int vx = 0, vy = 0, vw = ow, vh = oh;
    calc_viewport(ow, oh,
                  (g_disp_w > 0) ? g_disp_w : g_hw_w,
                  (g_disp_h > 0) ? g_disp_h : g_hw_h,
                  g_aspect, &vx, &vy, &vw, &vh);
    glViewport(vx, vy, vw, vh);

    glUseProgram(g_hw_prog);
    {
        float du = (g_hw_w > 0) ? (float)g_disp_w / (float)g_hw_w : 1.0f;
        float dv = (g_hw_h > 0) ? (float)g_disp_h / (float)g_hw_h : 1.0f;
        float u0 = (g_hw_w > 0) ? (float)g_disp_x / (float)g_hw_w : 0.0f;
        if (du > 1.0f) du = 1.0f;
        if (dv > 1.0f) dv = 1.0f;
        if (!env_str("Z4RUN_UV_SUBRECT")) { du = 1.0f; dv = 1.0f; }
        else if (env_str("Z4RUN_NO_UVRECT")) { du = 1.0f; dv = 1.0f; }   /* 诊断：整块 FBO */
        /* libretro 语义：
         *   bottom_left_origin=1 → 核心按 GL 左下原点绘制：画面底在 v=0，
         *     采样区间 v∈[0, dv]，屏幕顶部(a_uv.y=0) 对应 v=dv
         *   bottom_left_origin=0 → 核心按左上原点绘制：画面顶在 v=1 侧，
         *     屏幕顶部对应 v=1
         */
        float vy = (g_hw_h > 0) ? (float)g_disp_y / (float)g_hw_h : 0.0f;
        float v0, vs;
        if (!env_str("Z4RUN_UV_SUBRECT")) {
            /* 整块采样。翻转规则按 libretro 语义：
             *   bottom_left_origin=0（mkxp 等）→ 屏幕顶部对应 v=0，不翻转
             *   bottom_left_origin=1（mupen64plus_next 等）→ 需要翻转
             * 可用 Z4RUN_UV_FLIP / Z4RUN_NO_UV_FLIP 强制覆盖。 */
            int flip = g_hw_blorigin;
            if (env_str("Z4RUN_UV_FLIP")) flip = 1;
            if (env_str("Z4RUN_NO_UV_FLIP")) flip = 0;
            if (flip) { v0 = dv; vs = -dv; }
            else { v0 = 0.0f; vs = dv; }
        } else if (g_hw_blorigin) {
            /* 核心左下原点：画面顶部在 v=vy+dv，向上递减 */
            v0 = vy + dv; vs = -dv;
        } else {
            /* 核心左上原点：画面顶部在 v=1-vy */
            v0 = 1.0f - vy; vs = -dv;
        }
        if (g_hw_uvloc >= 0) glUniform4f(g_hw_uvloc, u0, v0, du, vs);
        dbg_trace_uv(du, dv, v0);
    }
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_hw_tex);
    {
        GLint f = g_opt_filter ? GL_NEAREST : GL_LINEAR;
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    }
    glBindBuffer(GL_ARRAY_BUFFER, g_hw_vbo);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)(2 * sizeof(GLfloat)));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);

    /* 后处理叠加层（扫描线 / LCD / CRT-lite） */
    overlay_build(ow, oh, vx, vy, vw, vh,
                  (g_disp_w > 0) ? g_disp_w : g_hw_w,
                  (g_disp_h > 0) ? g_disp_h : g_hw_h);
    overlay_draw(ow, oh);
    toast_draw_gl(ow, oh);
    vol_draw_gl(ow, oh);

    /* 硬渲染路径截图：Z4RUN_SHOT=<path.bmp>（第 Z4RUN_SHOT_FRAME 帧，默认 90） */
    dbg_shot(ow, oh);
    /* 关键：交还控制权前清掉我们留下的 GL 状态。
     * 我们绑在 GL_TEXTURE0 上的是 FBO 的颜色纹理（tex=1）；核心下一帧要往挂着
     * 这张纹理的 FBO 里画，Mali 会判定 feedback loop（同时读写同一纹理）
     * → 绘制无效、GL_INVALID_FRAMEBUFFER_OPERATION(0x506)。 */
    glBindTexture(GL_TEXTURE_2D, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glUseProgram(0);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);

    SDL_GL_SwapWindow(g_win);
    glcheck_after_present("present");
}

void hw_context_destroy(void)
{
    if (!g_hw_mode) return;
    g_hw_mode = 0;
    if (g_hw_prog) { glDeleteProgram(g_hw_prog); g_hw_prog = 0; }
    if (g_hw_vbo) { glDeleteBuffers(1, &g_hw_vbo); g_hw_vbo = 0; }
    if (g_hw_fbo) { glDeleteFramebuffers(1, &g_hw_fbo); g_hw_fbo = 0; }
    if (g_hw_tex) { glDeleteTextures(1, &g_hw_tex); g_hw_tex = 0; }
    if (g_hw_depth) { glDeleteRenderbuffers(1, &g_hw_depth); g_hw_depth = 0; }
}

