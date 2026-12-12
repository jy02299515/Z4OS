#define _GNU_SOURCE   /* dladdr/Dl_info */
/* z4run_debug.c —— 调试/诊断：探针（FBO scan/trace/dump/shot）、GL 错误检查、崩溃回溯 */
#include "z4run.h"

void dbg_fbo_scan()
{
    static int scanned;
    static int when = -1;
    static int frames_seen;
    if (when < 0) {
        const char *w = env_str("Z4RUN_FBO_SCAN");
        when = (w && w[0] && w[0] != '1') ? atoi(w) : 120;
    }
    frames_seen++;
    if (!scanned && frames_seen >= when && g_hw_w > 0 && g_hw_h > 0) {
        scanned = 1;
        int w = g_hw_w, h = g_hw_h;
        unsigned char *buf = (unsigned char *)malloc((size_t)w * h * 4);
        if (buf) {
            glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, buf);
            int x0 = w, y0 = h, x1 = -1, y1 = -1;
            for (int y = 0; y < h; y++)
                for (int x = 0; x < w; x++) {
                    unsigned char *q = buf + ((size_t)y * w + x) * 4;
                    if (q[0] | q[1] | q[2]) {
                        if (x < x0) x0 = x;
                        if (x > x1) x1 = x;
                        if (y < y0) y0 = y;
                        if (y > y1) y1 = y;
                    }
                }
            char path[128];
            snprintf(path, sizeof(path), "/tmp/fbo_%dx%d.raw", w, h);
            FILE *f = fopen(path, "wb");
            if (f) { if (fwrite(buf, 1, (size_t)w * h * 4, f) < 1) {} fclose(f); }
            fprintf(stderr, "z4run: [fboscan] fbo=%dx%d bbox=%d,%d..%d,%d size=%dx%d file=%s\n",
                    w, h, x0, y0, x1, y1, x1 - x0 + 1, y1 - y0 + 1, path);
            free(buf);
        }
    }
}

void dbg_auto_disp()
{
    /* 有些核心（SwanStation）不按 av_info 尺寸画，而是画在 FBO 子区域里。
     * 这里扫非黑包围盒；只在启动早期（60~300 帧、每 30 帧）扫，抓到即冻结，
     * 几何变化时重新扫。Z4RUN_AUTO_DISP_ALWAYS=1 恢复旧的“每秒扫描”行为。 */
    static int ad_w, ad_h, ad_done;
    int ad_always = env_str("Z4RUN_AUTO_DISP_ALWAYS") != NULL;
    if (g_hw_w != ad_w || g_hw_h != ad_h) { ad_done = 0; ad_w = g_hw_w; ad_h = g_hw_h; }
    int ad_want = ad_always ||
                  (!ad_done && g_run_frames >= 60 && g_run_frames <= 300 && (g_run_frames % 30) == 0);
    if (ad_want) {
        size_t npx = (size_t)g_hw_w * g_hw_h;
        unsigned char *px = malloc(npx * 4);
        if (px) {
            glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
            glPixelStorei(GL_PACK_ALIGNMENT, 1);
            glReadPixels(0, 0, g_hw_w, g_hw_h, GL_RGBA, GL_UNSIGNED_BYTE, px);
            int minx = g_hw_w, maxx = -1, miny = g_hw_h, maxy = -1;
            for (int y = 0; y < g_hw_h; y += 2) {
                const unsigned char *row = px + (size_t)y * g_hw_w * 4;
                for (int x = 0; x < g_hw_w; x += 2) {
                    const unsigned char *q = row + (size_t)x * 4;
                    if ((int)q[0] + q[1] + q[2] > 12) {
                        if (x < minx) minx = x;
                        if (x > maxx) maxx = x;
                        if (y < miny) miny = y;
                        if (y > maxy) maxy = y;
                    }
                }
            }
            if (maxx > minx && maxy > miny) {
                int w = maxx - minx + 1, h = maxy - miny + 1;
                if (w >= g_hw_w / 8 && h >= g_hw_h / 8) {
                    int dw = (w > g_disp_w ? w - g_disp_w : g_disp_w - w);
                    int dh = (h > g_disp_h ? h - g_disp_h : g_disp_h - h);
                    int dx = (minx > g_disp_x ? minx - g_disp_x : g_disp_x - minx);
                    int dy = (miny > g_disp_y ? miny - g_disp_y : g_disp_y - miny);
                    if (dw > 4 || dh > 4 || dx > 4 || dy > 4) {
                        g_disp_x = minx; g_disp_y = miny;
                        g_disp_w = w;    g_disp_h = h;
                        fprintf(stderr, "z4run: 自动画面区域 %dx%d @ (%d,%d)（FBO %dx%d）\n",
                                w, h, minx, miny, g_hw_w, g_hw_h);
                    }
                }
            }
            free(px);
        }
        ad_done = 1;
    }
}

void dbg_dump_once()
{
    const char *df = env_str("Z4RUN_DUMP_FBO");
    static int dumped;
    if (df && df[0] && !dumped && g_run_frames > 200) { dump_fbo_bmp(df); dumped = 1; }
}

void dbg_trace_entry()
{
    static int ec;
    GLenum e0 = glGetError();   /* 核心跑完时的错误（我们还没碰 GL） */
    if ((ec++ % 120) == 0) {
        GLint vp[4] = { -1, -1, -1, -1 }, sc[4] = { -1, -1, -1, -1 }, fbv = -1;
        glGetIntegerv(GL_VIEWPORT, vp);
        glGetIntegerv(GL_SCISSOR_BOX, sc);
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fbv);
        GLint att = -1, attd = -1;
        glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0,
                                              GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &att);
        glGetFramebufferAttachmentParameteriv(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT,
                                              GL_FRAMEBUFFER_ATTACHMENT_OBJECT_NAME, &attd);
        GLint db0 = -1, scissor_en = -1, blend_en = -1, mask[4] = {-1,-1,-1,-1};
        glGetIntegerv(GL_DRAW_BUFFER0, &db0);
        scissor_en = glIsEnabled(GL_SCISSOR_TEST);
        blend_en = glIsEnabled(GL_BLEND);
        glGetIntegerv(GL_COLOR_WRITEMASK, mask);
        fprintf(stderr, "z4run: [entry] err=0x%x vp=%d,%d,%d,%d bind=%d drawbuf0=0x%x scissor=%d blend=%d mask=%d%d%d%d att=%d/%d\n",
                e0, vp[0], vp[1], vp[2], vp[3], fbv, db0, scissor_en, blend_en,
                mask[0], mask[1], mask[2], mask[3], att, attd);
    }
}

void dbg_trace_present()
{
    static int cnt;
    if ((cnt++ % 120) == 0) {
        GLint fb = -1;
        glGetIntegerv(GL_FRAMEBUFFER_BINDING, &fb);
        unsigned char px[4] = { 0, 0, 0, 0 };
        unsigned char px0[4] = { 0, 0, 0, 0 };
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glReadPixels(512, 384, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px0);
        glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
        GLenum st = glCheckFramebufferStatus(GL_FRAMEBUFFER);
        int nz = 0;
        unsigned char grid[9][4];
        for (int gy = 0; gy < 3; gy++)
            for (int gx = 0; gx < 3; gx++) {
                int sx = (g_hw_w * (2 * gx + 1)) / 6;
                int sy = (g_hw_h * (2 * gy + 1)) / 6;
                glReadPixels(sx, sy, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, grid[gy * 3 + gx]);
                if (grid[gy * 3 + gx][0] | grid[gy * 3 + gx][1] | grid[gy * 3 + gx][2]) nz++;
            }
        glReadPixels(g_hw_w / 2, g_hw_h / 2, 1, 1, GL_RGBA, GL_UNSIGNED_BYTE, px);
        fprintf(stderr, "z4run: [present] bind=%d fbo=%u %dx%d state=0x%x nz=%d/9 center=%u,%u,%u default=%u,%u,%u err=0x%x\n",
                fb, g_hw_fbo, g_hw_w, g_hw_h, st, nz, px[0], px[1], px[2], px0[0], px0[1], px0[2], glGetError());
    }
}

void dbg_trace_uv(float du, float dv, float v0)
{
    static int uc;
    if ((uc++ % 120) == 0)
    {
        GLint vp[4] = {-1,-1,-1,-1};
        glGetIntegerv(GL_VIEWPORT, vp);
        fprintf(stderr, "z4run: [uv] disp=%dx%d fbo=%dx%d du=%.3f dv=%.3f v0=%.3f blorigin=%d aspect=%.3f corevp=%d,%d,%d,%d\n",
                g_disp_w, g_disp_h, g_hw_w, g_hw_h, du, dv, v0, g_hw_blorigin, g_aspect,
                vp[0], vp[1], vp[2], vp[3]);
    }
}

void dbg_shot(int ow, int oh)
{
    static int shot_done;
    const char *sp = env_str("Z4RUN_SHOT");
    if (sp && sp[0] && !shot_done) {
        int at = 90;
        const char *sf = env_str("Z4RUN_SHOT_FRAME");
        if (sf && sf[0]) at = atoi(sf);
        if ((long)g_run_frames >= at) {
            int w = ow, h = oh;
            unsigned char *px = (unsigned char *)malloc((size_t)w * h * 4);
            if (px) {
                glBindFramebuffer(GL_FRAMEBUFFER, 0);
                glPixelStorei(GL_PACK_ALIGNMENT, 1);
                glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
                int row = (w * 3 + 3) & ~3;
                unsigned char *bmp = (unsigned char *)calloc(1, 54 + (size_t)row * h);
                if (bmp) {
                    bmp[0]='B'; bmp[1]='M';
                    unsigned int sz = 54 + row * h;
                    memcpy(bmp+2,&sz,4);
                    unsigned int off = 54; memcpy(bmp+10,&off,4);
                    unsigned int hs = 40; memcpy(bmp+14,&hs,4);
                    memcpy(bmp+18,&w,4); memcpy(bmp+22,&h,4);
                    unsigned short planes=1, bpp=24;
                    memcpy(bmp+26,&planes,2); memcpy(bmp+28,&bpp,2);
                    for (int y = 0; y < h; y++) {
                        unsigned char *dst = bmp + 54 + (size_t)y * row;
                        unsigned char *src = px + (size_t)(h - 1 - y) * w * 4;
                        for (int x = 0; x < w; x++) {
                            dst[x*3+0] = src[x*4+2];
                            dst[x*3+1] = src[x*4+1];
                            dst[x*3+2] = src[x*4+0];
                        }
                    }
                    FILE *f = fopen(sp, "wb");
                    if (f) { fwrite(bmp, 1, 54 + (size_t)row * h, f); fclose(f); fprintf(stderr, "z4run: hw 截图 -> %s\n", sp); }
                    free(bmp);
                }
                free(px);
                shot_done = 1;
            }
        }
    }
}

void dump_fbo_bmp(const char *path)
{
    int w = g_hw_w, h = g_hw_h;
    unsigned char *px = malloc((size_t)w * h * 4);
    if (!px) return;
    glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px);
    int row = (w * 3 + 3) & ~3;
    unsigned char *bmp = calloc(1, 54 + (size_t)row * h);
    if (bmp) {
        bmp[0]='B'; bmp[1]='M';
        unsigned int sz = 54 + row * h; memcpy(bmp+2,&sz,4);
        unsigned int off = 54; memcpy(bmp+10,&off,4);
        unsigned int hs = 40; memcpy(bmp+14,&hs,4);
        memcpy(bmp+18,&w,4); memcpy(bmp+22,&h,4);
        unsigned short planes=1, bpp=24; memcpy(bmp+26,&planes,2); memcpy(bmp+28,&bpp,2);
        for (int y = 0; y < h; y++) {
            unsigned char *dst = bmp + 54 + (size_t)y * row;
            unsigned char *src = px + (size_t)(h - 1 - y) * w * 4;
            for (int x = 0; x < w; x++) { dst[x*3+0]=src[x*4+2]; dst[x*3+1]=src[x*4+1]; dst[x*3+2]=src[x*4+0]; }
        }
        FILE *f = fopen(path, "wb");
        if (f) { fwrite(bmp,1,54+(size_t)row*h,f); fclose(f); fprintf(stderr, "z4run: FBO dump -> %s (%dx%d)\n", path, w, h); }
        free(bmp);
    }
    free(px);
}

void glcheck_after_core(void)
{
    if (!env_str("Z4RUN_GLCHECK")) return;
    GLenum e = glGetError();
    if (e == GL_NO_ERROR) return;
    static int n;
    if (n++ < 10)
        fprintf(stderr, "z4run: [glcheck] 核心 retro_run 后 GL 错误 0x%04x\n", (unsigned)e);
}

void glcheck_after_present(const char *where)
{
    if (!env_str("Z4RUN_GLCHECK")) return;
    GLenum e = glGetError();
    if (e == GL_NO_ERROR) return;
    static int n;
    if (n++ < 10)
        fprintf(stderr, "z4run: [glcheck] %s 后 GL 错误 0x%04x\n", where, (unsigned)e);
}

void install_sigaltstack(void)
{
    stack_t ss;
    ss.ss_sp = g_sigstack;
    ss.ss_size = sizeof(g_sigstack);
    ss.ss_flags = 0;
    sigaltstack(&ss, NULL);
}

void signal_backtrace(int sig, siginfo_t *si, void *uc_)
{
    /* 注意：绝不能在信号处理器里调用 backtrace()/malloc —— 展开器本身可能就是崩溃点，
     * 会二次崩溃导致静默。这里只打印寄存器现场（第一现场最重要）。 */
    ucontext_t *uc = (ucontext_t *)uc_;
    static int printed;   /* 只打印前几个，避免信号风暴把 /tmp 写满 */
    unsigned long pc = 0, lr = 0, sp = 0, far = 0;
    if (uc) {
        pc = (unsigned long)uc->uc_mcontext.pc;
        sp = (unsigned long)uc->uc_mcontext.sp;
        lr = (unsigned long)uc->uc_mcontext.regs[30];
    }
    if (si) far = (unsigned long)si->si_addr;
    if (printed < 6) {
        printed++;
        fprintf(stderr, "z4run: 信号 %d code=%d pc=%#lx lr=%#lx sp=%#lx fault_addr=%#lx\n",
                sig, si ? si->si_code : -1, pc, lr, sp, far);
    }
    if (printed <= 2 && env_str("Z4RUN_DEBUG_SIGNALS")) {
        Dl_info di;
        if (dladdr((void *)pc, &di) && di.dli_sname)
            fprintf(stderr, "  pc -> %s (%s)\n", di.dli_sname, di.dli_fname ? di.dli_fname : "?");
        if (dladdr((void *)lr, &di) && di.dli_sname)
            fprintf(stderr, "  lr -> %s (%s)\n", di.dli_sname, di.dli_fname ? di.dli_fname : "?");
    }
    /* 链式：调用核心原来装的处理器，别打断它的陷阱机制 */
    if (g_nold > 0) {
        for (int i = 0; i < g_nold; i++) {
            if (g_old_sig[i] != sig) continue;
            if (g_old_sa[i].sa_flags & SA_SIGINFO) {
                if (g_old_sa[i].sa_sigaction) { g_old_sa[i].sa_sigaction(sig, si, uc_); return; }
            } else if (g_old_sa[i].sa_handler != SIG_DFL && g_old_sa[i].sa_handler != SIG_IGN) {
                g_old_sa[i].sa_handler(sig);
                return;
            }
            break;
        }
    }
    if (printed <= 2 && uc) {
        fprintf(stderr, "z4run: 寄存器 x0=%#lx x1=%#lx x2=%#lx x8=%#lx x29=%#lx\n",
                (unsigned long)uc->uc_mcontext.regs[0], (unsigned long)uc->uc_mcontext.regs[1],
                (unsigned long)uc->uc_mcontext.regs[2], (unsigned long)uc->uc_mcontext.regs[8],
                (unsigned long)uc->uc_mcontext.regs[29]);
    }
    fflush(stderr);
}

