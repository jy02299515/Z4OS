// z4os-gamma-apply —— 把 R/G/B 增益百分比（50..150）应用到 VOP2 的硬件 gamma LUT
//
// 为什么单独做成小工具：
//   * gamma LUT 是 CRTC 级状态，游戏 `drmSetMaster` + 自己 modeset 后会被内核复位
//   * 实测**非 master 进程也能提交 GAMMA_LUT**（前端持有 DRM 时提交成功），
//     所以 supervisor 可以在游戏起来后再重放一次，不需要抢 master
//
// 用法: z4os-gamma-apply <r> <g> <b>
//       r/g/b 为百分比，50..150（100 = 不校正）
//
// 退出码: 0 成功；2 参数/DRI 错误；3 找不到 GAMMA_LUT；4 提交失败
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

static uint32_t find_prop(int fd, drmModeObjectProperties *props, const char *name)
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

static uint64_t prop_val(drmModeObjectProperties *props, uint32_t id)
{
    for (uint32_t i = 0; i < props->count_props; i++)
        if (props->props[i] == id) return props->prop_values[i];
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 4) {
        fprintf(stderr, "用法: %s <r> <g> <b>   (百分比, 50..150)\n", argv[0]);
        return 2;
    }
    int pct[3];
    for (int i = 0; i < 3; i++) {
        pct[i] = atoi(argv[i + 1]);
        if (pct[i] < 50) pct[i] = 50;
        if (pct[i] > 150) pct[i] = 150;
    }

    int fd = open("/dev/dri/card0", O_RDWR);
    if (fd < 0) { perror("open /dev/dri/card0"); return 2; }

    /* atomic 提交前提；SDL 不会替我们开 */
    if (drmSetClientCap(fd, DRM_CLIENT_CAP_ATOMIC, 1) != 0) {
        fprintf(stderr, "DRM_CLIENT_CAP_ATOMIC 失败: %s\n", strerror(errno));
        close(fd);
        return 2;
    }

    drmModeRes *res = drmModeGetResources(fd);
    if (!res || res->count_crtcs < 1) {
        fprintf(stderr, "没有可用的 CRTC\n");
        return 2;
    }

    int done = 0;
    for (int c = 0; c < res->count_crtcs && !done; c++) {
        uint32_t crtc = res->crtcs[c];
        drmModeObjectProperties *props =
            drmModeObjectGetProperties(fd, crtc, DRM_MODE_OBJECT_CRTC);
        if (!props) continue;
        uint32_t p_lut = find_prop(fd, props, "GAMMA_LUT");
        uint32_t p_size = find_prop(fd, props, "GAMMA_LUT_SIZE");
        uint32_t n = (uint32_t)prop_val(props, p_size);
        if (!p_lut || !n) { drmModeFreeObjectProperties(props); continue; }

        size_t bytes = (size_t)n * sizeof(struct drm_color_lut);
        struct drm_color_lut *lut = calloc(1, bytes);
        for (uint32_t i = 0; i < n; i++) {
            uint32_t v = (uint32_t)((uint64_t)i * 0xffff / (n - 1));
            uint32_t r = (uint32_t)((uint64_t)v * pct[0] / 100);
            uint32_t g = (uint32_t)((uint64_t)v * pct[1] / 100);
            uint32_t b = (uint32_t)((uint64_t)v * pct[2] / 100);
            if (r > 0xffff) r = 0xffff;
            if (g > 0xffff) g = 0xffff;
            if (b > 0xffff) b = 0xffff;
            lut[i].red = r; lut[i].green = g; lut[i].blue = b;
        }
        uint32_t blob = 0;
        if (drmModeCreatePropertyBlob(fd, lut, bytes, &blob) != 0) {
            fprintf(stderr, "创建 LUT blob 失败: %s\n", strerror(errno));
            free(lut); drmModeFreeObjectProperties(props); continue;
        }
        drmModeAtomicReq *req = drmModeAtomicAlloc();
        drmModeAtomicAddProperty(req, crtc, p_lut, blob);
        /* 不用 ALLOW_MODESET：只改属性，非 master 也能提交 */
        int ret = drmModeAtomicCommit(fd, req, 0, NULL);
        if (ret != 0) {
            fprintf(stderr, "CRTC%u 提交 gamma 失败: %s\n", crtc, strerror(errno));
            drmModeAtomicFree(req);
            drmModeDestroyPropertyBlob(fd, blob);
            free(lut);
            drmModeFreeObjectProperties(props);
            continue;
        }
        drmModeAtomicFree(req);
        drmModeDestroyPropertyBlob(fd, blob);
        free(lut);
        drmModeFreeObjectProperties(props);
        printf("gamma 已应用: R=%d%% G=%d%% B=%d%% (CRTC%u, %u 项 LUT)\n",
               pct[0], pct[1], pct[2], crtc, n);
        done = 1;
    }

    drmModeFreeResources(res);
    close(fd);
    if (!done) { fprintf(stderr, "没有 CRTC 支持 GAMMA_LUT\n"); return 3; }
    return 0;
}
