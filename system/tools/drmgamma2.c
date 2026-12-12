// drmgamma2 —— 验证 RK3562 VOP2 硬件伽马 LUT 是否能真正生效
//
// 背景：直接 drmModeAtomicCommit 返回 EINVAL 的常见原因有两个：
//   1) 没调用 drmSetClientCap(DRM_CLIENT_CAP_ATOMIC, 1)   ← atomic 提交前提
//   2) CRTC 未激活（没有 mode/fb）                        ← gamma 必须挂在一个活动 CRTC 上
// 本工具把两件事都做全：自己拿 master → 设一个 mode → 再提交 GAMMA_LUT。
//
// 用法（必须先停掉前端，独占 DRM）：
//   systemctl stop z4os-frontend
//   /apps/selftest/drmgamma2 -l            # 列 CRTC 属性
//   /apps/selftest/drmgamma2 -t warm       # 自建模式 + 应用暖色 LUT，保持 6 秒
//   /apps/selftest/drmgamma2 -t off        # 复位成恒等 LUT
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm/drm_mode.h>
#include <drm/drm_fourcc.h>

static uint32_t prop_id_by_name(int fd, drmModeObjectProperties *props, const char *name)
{
    for (uint32_t i = 0; i < props->count_props; i++) {
        drmModePropertyRes *p = drmModeGetProperty(fd, props->props[i]);
        if (!p) continue;
        int hit = !strcmp(p->name, name);
        drmModeFreeProperty(p);
        if (hit) return props->props[i];
    }
    return 0;
}

static uint64_t prop_val(int fd, drmModeObjectProperties *props, uint32_t id)
{
    for (uint32_t i = 0; i < props->count_props; i++)
        if (props->props[i] == id) return props->prop_values[i];
    return 0;
}

int main(int argc, char **argv)
{
    int list = 0;
    const char *preset = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-l")) list = 1;
        else if (!strcmp(argv[i], "-t") && i + 1 < argc) preset = argv[++i];
    }

    int fd = open("/dev/dri/card0", O_RDWR);
    if (fd < 0) { perror("open card0"); return 1; }

    /* 关键：atomic 提交必须先开这个 cap */
    if (drmSetClientCap(fd, DRM_CLIENT_CAP_ATOMIC, 1) != 0) {
        fprintf(stderr, "drmSetClientCap(ATOMIC) 失败: %s\n", strerror(errno));
        return 2;
    }
    printf("atomic cap 已开启\n");

    if (drmSetMaster(fd) != 0) {
        fprintf(stderr, "drmSetMaster 失败（别的进程持有 DRM，先停前端）: %s\n", strerror(errno));
        return 2;
    }

    drmModeRes *res = drmModeGetResources(fd);
    if (!res) { perror("resources"); return 1; }
    uint32_t crtc_id = res->crtcs[0];

    drmModeObjectProperties *cprops =
        drmModeObjectGetProperties(fd, crtc_id, DRM_MODE_OBJECT_CRTC);
    uint32_t p_gamma = prop_id_by_name(fd, cprops, "GAMMA_LUT");
    uint32_t p_gamma_size = prop_id_by_name(fd, cprops, "GAMMA_LUT_SIZE");
    uint32_t gamma_size = (uint32_t)prop_val(fd, cprops, p_gamma_size);
    printf("CRTC%u  GAMMA_LUT prop=%u  GAMMA_LUT_SIZE=%u\n", crtc_id, p_gamma, gamma_size);

    if (list) {
        for (uint32_t i = 0; i < cprops->count_props; i++) {
            drmModePropertyRes *p = drmModeGetProperty(fd, cprops->props[i]);
            if (!p) continue;
            printf("   %-22s id=%-4u flags=0x%x val=%llu\n", p->name, p->prop_id, p->flags,
                   (unsigned long long)cprops->prop_values[i]);
            drmModeFreeProperty(p);
        }
        drmModeFreeObjectProperties(cprops);
        drmModeFreeResources(res);
        return 0;
    }
    if (!preset || !p_gamma || !gamma_size) {
        fprintf(stderr, "用法: drmgamma2 -l | -t warm|cool|off|invert\n");
        return 2;
    }

    /* ── 1. 找一个能用的 connector + mode，建 dumb fb，把 CRTC 点亮 ── */
    drmModeConnector *conn = NULL;
    for (int i = 0; i < res->count_connectors; i++) {
        drmModeConnector *c = drmModeGetConnector(fd, res->connectors[i]);
        if (c && c->connection == DRM_MODE_CONNECTED && c->count_modes > 0) { conn = c; break; }
        if (c) drmModeFreeConnector(c);
    }
    if (!conn) { fprintf(stderr, "没有已连接的 connector\n"); return 3; }
    drmModeModeInfo mode = conn->modes[0];
    printf("connector %u mode %dx%d@%d\n", conn->connector_id, mode.hdisplay, mode.vdisplay, mode.vrefresh);

    struct drm_mode_create_dumb dreq = {0};
    dreq.width = mode.hdisplay;
    dreq.height = mode.vdisplay;
    dreq.bpp = 32;
    if (drmIoctl(fd, DRM_IOCTL_MODE_CREATE_DUMB, &dreq) < 0) { perror("create_dumb"); return 4; }
    uint32_t fb = 0;
    if (drmModeAddFB(fd, dreq.width, dreq.height, 24, 32, dreq.pitch, dreq.handle, &fb) != 0) {
        perror("add_fb"); return 4;
    }
    if (drmModeSetCrtc(fd, crtc_id, fb, 0, 0, &conn->connector_id, 1, &mode) != 0) {
        perror("SetCrtc（模式设置失败）"); return 5;
    }
    printf("CRTC 已激活（legacy modeset）\n");

    /* ── 2. 造 LUT 并 atomic 提交 ── */
    size_t bytes = (size_t)gamma_size * sizeof(struct drm_color_lut);
    struct drm_color_lut *lut = calloc(1, bytes);
    for (uint32_t i = 0; i < gamma_size; i++) {
        uint32_t v = (uint32_t)((uint64_t)i * 0xffff / (gamma_size - 1));
        uint32_t r = v, g = v, b = v;
        if (!strcmp(preset, "warm")) b = v * 70 / 100;
        else if (!strcmp(preset, "cool")) r = v * 80 / 100;
        else if (!strcmp(preset, "invert")) { r = v; g = v / 3; b = 0xffff - v; }
        lut[i].red = r; lut[i].green = g; lut[i].blue = b;
    }
    uint32_t blob = 0;
    if (drmModeCreatePropertyBlob(fd, lut, bytes, &blob) != 0) { perror("blob"); return 6; }

    drmModeAtomicReq *req = drmModeAtomicAlloc();
    drmModeAtomicAddProperty(req, crtc_id, p_gamma, blob);
    int ret = drmModeAtomicCommit(fd, req, DRM_MODE_ATOMIC_ALLOW_MODESET, NULL);
    printf("atomic commit(%s): %s\n", preset, ret == 0 ? "OK ✓" : strerror(errno));
    drmModeAtomicFree(req);

    if (ret == 0 && strcmp(preset, "off")) {
        printf("保持 6 秒，请看屏幕是否明显变化（暖色/冷色/反相）…\n");
        sleep(6);
        /* 复位 */
        struct drm_color_lut *id = calloc(1, bytes);
        for (uint32_t i = 0; i < gamma_size; i++) {
            uint32_t v = (uint32_t)((uint64_t)i * 0xffff / (gamma_size - 1));
            id[i].red = id[i].green = id[i].blue = v;
        }
        uint32_t blob2 = 0;
        drmModeCreatePropertyBlob(fd, id, bytes, &blob2);
        drmModeAtomicReq *r2 = drmModeAtomicAlloc();
        drmModeAtomicAddProperty(r2, crtc_id, p_gamma, blob2);
        ret = drmModeAtomicCommit(fd, r2, DRM_MODE_ATOMIC_ALLOW_MODESET, NULL);
        printf("复位 LUT: %s\n", ret == 0 ? "OK" : strerror(errno));
        drmModeAtomicFree(r2);
        free(id);
    }

    drmModeFreeObjectProperties(cprops);
    drmModeFreeResources(res);
    drmDropMaster(fd);
    close(fd);
    return ret == 0 ? 0 : 7;
}
