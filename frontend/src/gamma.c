/* gamma —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* DRM 伽马句柄与属性（原 app.c 全局 → gamma.c 私有） */
static int gfd = -1;
static uint32_t g_crtc = 0, g_lut_prop = 0, g_lut_size = 0;
/* sway/Wayland：系统侧 v88 起用 /usr/bin/z4os-gamma-wl 走 zwlr_gamma_control 做硬件 gamma；
 * 前端只需在设置变化时调 z4os-gamma.sh apply（读 settings.json），并保持 gamma_size>0
 * 让 color_apply 不叠加软件 gamma。旧系统（无 helper）仍回退软件 gamma。 */
static int g_wl = 0;

static int gamma_wl_available(void)
{
    if (getenv("Z4OS_GAMMA_WL")) return 1;   /* 调试/测试 */
    const char *drv = SDL_GetCurrentVideoDriver();
    if (!drv || strcmp(drv, "wayland") != 0) return 0;
    return access("/usr/bin/z4os-gamma-wl", X_OK) == 0 &&
           access("/usr/bin/z4os-gamma.sh", X_OK) == 0;
}

void gamma_init(void)
{
    if (gamma_wl_available()) {
        g_wl = 1;
        if (P.gamma_size <= 0) P.gamma_size = 1024;
        fprintf(stderr, "gamma: wayland helper mode (z4os-gamma.sh apply) gamma_size=%d\n", P.gamma_size);
        return;
    }
    SDL_SysWMinfo wi;
    SDL_VERSION(&wi.version);
    if (!SDL_GetWindowWMInfo(win, &wi)) {
        fprintf(stderr, "gamma: wminfo fail: %s\n", SDL_GetError());
        return;
    }
    fprintf(stderr, "gamma: syswm=%d kmsdrm=%d\n", (int)wi.subsystem, (int)SDL_SYSWM_KMSDRM);
    if (wi.subsystem != SDL_SYSWM_KMSDRM) return;
    gfd = wi.info.kmsdrm.drm_fd;
    if (drmSetClientCap(gfd, DRM_CLIENT_CAP_ATOMIC, 1) != 0)
        fprintf(stderr, "z4os-shell: drmSetClientCap ATOMIC fail: %s\n", strerror(errno));
    if (gfd < 0) return;
    drmModeRes *res = drmModeGetResources(gfd);
    if (!res) { gfd = -1; return; }
    for (int c = 0; c < res->count_crtcs; c++) {
        drmModeCrtc *cr = drmModeGetCrtc(gfd, res->crtcs[c]);
        int active = cr && cr->mode_valid;
        if (cr) drmModeFreeCrtc(cr);
        if (!active) continue;
        drmModeObjectProperties *pr = drmModeObjectGetProperties(gfd, res->crtcs[c], DRM_MODE_OBJECT_CRTC);
        if (!pr) continue;
        for (uint32_t i = 0; i < pr->count_props; i++) {
            drmModePropertyRes *pp = drmModeGetProperty(gfd, pr->props[i]);
            if (!pp) continue;
            if (!strcmp(pp->name, "GAMMA_LUT")) g_lut_prop = pp->prop_id;
            if (!strcmp(pp->name, "GAMMA_LUT_SIZE")) g_lut_size = (uint32_t)pr->prop_values[i];
            drmModeFreeProperty(pp);
        }
        drmModeFreeObjectProperties(pr);
        if (g_lut_prop && g_lut_size) { g_crtc = res->crtcs[c]; break; }
    }
    drmModeFreeResources(res);
    fprintf(stderr, "z4os-shell: gamma fd=%d crtc=%u prop=%u size=%u\n", gfd, g_crtc, g_lut_prop, g_lut_size);
}


int gamma_apply(void)
{
    SettingsState *z4s_set = settings_state();
    if (g_wl) {
        int rc = system("z4os-gamma.sh apply >/dev/null 2>&1");
        if (rc != 0) {
            fprintf(stderr, "z4os-shell: gamma helper apply fail rc=%d\n", rc);
            return -1;
        }
        return 0;
    }
    if (gfd < 0 || !g_lut_prop || !g_lut_size) return -1;
    size_t bytes = (size_t)g_lut_size * sizeof(struct drm_color_lut);
    struct drm_color_lut *lut = calloc(1, bytes);
    if (!lut) return -1;
    int g[3] = { z4s_set->set_gamma_r, z4s_set->set_gamma_g, z4s_set->set_gamma_b };
    for (uint32_t i = 0; i < g_lut_size; i++) {
        double x = (double)i / (double)(g_lut_size - 1);
        unsigned short v[3];
        for (int c = 0; c < 3; c++) {
            double gamma = 100.0 / (double)g[c];
            if (gamma < 0.3) gamma = 0.3;
            if (gamma > 3.0) gamma = 3.0;
            double y = pow(x, gamma) * 65535.0;
            v[c] = (unsigned short)(y > 65535.0 ? 65535.0 : y);
        }
        lut[i].red = v[0]; lut[i].green = v[1]; lut[i].blue = v[2]; lut[i].reserved = 0;
    }
    int ok = -1;
    uint32_t blob = 0;
    if (drmModeCreatePropertyBlob(gfd, lut, bytes, &blob) == 0) {
        drmModeAtomicReq *req = drmModeAtomicAlloc();
        if (req) {
            drmModeAtomicAddProperty(req, g_crtc, g_lut_prop, blob);
            int ret = drmModeAtomicCommit(gfd, req, DRM_MODE_ATOMIC_ALLOW_MODESET, NULL);
            if (ret != 0)
                ret = drmModeAtomicCommit(gfd, req, 0, NULL);
            if (ret == 0) ok = 0;
            else fprintf(stderr, "z4os-shell: gamma commit fail errno=%d\n", errno);
            drmModeAtomicFree(req);
        }
        drmModeDestroyPropertyBlob(gfd, blob);
    }
    free(lut);
    return ok;
}




/* 核心选项：从 /apps/emulators/conf/coreopts.txt 读（key|默认值|可选值列表） */
/* 模拟器页 / 软件页：网格滚动（每页 3 行 5 列，超过就按行滚动） */
/* 「关于」页：内容从 /apps/assets/legal/about.txt 读，可滚动 */

/* 精简模式：默认只显示白名单里的常用项；X 切换全部 */

