// drmgamma —— 探测/设置 Rockchip VOP2 的硬件伽马表（DRM GAMMA_LUT）
//
// 用法:
//   drmgamma -l              列出 CRTC 属性（找 GAMMA_LUT / GAMMA_LUT_SIZE）
//   drmgamma -s warm|cool|off|invert   应用一个简单 LUT（需要独占 DRM）
//
// 说明:
//   VOP2 每个视频口有 1024 项 LUT，每项 RGB 各 16 位 → 可做通道独立的伽马/色温调整。
//   这是**硬件**查表，不是 shader 后处理。
//
// 注意: 必须在没有别的进程持有 DRM master 时用（先 systemctl stop z4os-frontend）。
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

static const char *prop_name(int fd, drmModeObjectProperties *props, uint32_t id)
{
    for (uint32_t i = 0; i < props->count_props; i++) {
        drmModePropertyRes *p = drmModeGetProperty(fd, props->props[i]);
        if (!p) continue;
        if (p->prop_id == id) {
            static char buf[64];
            snprintf(buf, sizeof(buf), "%s", p->name);
            drmModeFreeProperty(p);
            return buf;
        }
        drmModeFreeProperty(p);
    }
    return "?";
}

int main(int argc, char **argv)
{
    int do_list = 0;
    const char *preset = NULL;
    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "-l")) do_list = 1;
        else if (!strcmp(argv[i], "-s") && i + 1 < argc) preset = argv[++i];
    }

    int fd = open("/dev/dri/card0", O_RDWR);
    if (fd < 0) { perror("open /dev/dri/card0"); return 1; }

    drmModeRes *res = drmModeGetResources(fd);
    if (!res) { perror("drmModeGetResources"); return 1; }
    printf("CRTC 数量: %d\n", res->count_crtcs);

    for (int c = 0; c < res->count_crtcs; c++) {
        drmModeObjectProperties *props =
            drmModeObjectGetProperties(fd, res->crtcs[c], DRM_MODE_OBJECT_CRTC);
        if (!props) continue;
        printf("CRTC[%d] id=%u  属性 %u 个\n", c, res->crtcs[c], props->count_props);
        for (uint32_t i = 0; i < props->count_props; i++) {
            drmModePropertyRes *p = drmModeGetProperty(fd, props->props[i]);
            if (!p) continue;
            if (do_list) {
                printf("   %-20s id=%u flags=0x%x val=%llu",
                       p->name, p->prop_id, p->flags,
                       (unsigned long long)props->prop_values[i]);
                if (p->flags & DRM_MODE_PROP_RANGE && p->count_values >= 2)
                    printf("  range=[%llu..%llu]",
                           (unsigned long long)p->values[0],
                           (unsigned long long)p->values[1]);
                printf("\n");
            }
            /* 重点看这两个 */
            if (!strcmp(p->name, "GAMMA_LUT") || !strcmp(p->name, "GAMMA_LUT_SIZE"))
                printf("   >>> %s = %llu\n", p->name,
                       (unsigned long long)props->prop_values[i]);
            drmModeFreeProperty(p);
        }
        drmModeFreeObjectProperties(props);
    }

    if (preset) {
        /* 应用一个简单 LUT 证明可写 */
        if (drmSetMaster(fd) != 0) {
            fprintf(stderr, "drmSetMaster 失败（别的进程持有 DRM？先停前端）: %s\n",
                    strerror(errno));
            return 2;
        }
        drmModeObjectProperties *props =
            drmModeObjectGetProperties(fd, res->crtcs[0], DRM_MODE_OBJECT_CRTC);
        uint32_t lut_prop = 0, lut_size = 0;
        for (uint32_t i = 0; i < props->count_props; i++) {
            drmModePropertyRes *p = drmModeGetProperty(fd, props->props[i]);
            if (!p) continue;
            if (!strcmp(p->name, "GAMMA_LUT")) lut_prop = p->prop_id;
            if (!strcmp(p->name, "GAMMA_LUT_SIZE"))
                lut_size = (uint32_t)props->prop_values[i];
            drmModeFreeProperty(p);
        }
        printf("GAMMA_LUT prop=%u size=%u\n", lut_prop, lut_size);
        if (!lut_prop || !lut_size) { fprintf(stderr, "没有 GAMMA_LUT\n"); return 3; }

        size_t bytes = (size_t)lut_size * sizeof(struct drm_color_lut);
        struct drm_color_lut *lut = calloc(1, bytes);
        for (uint32_t i = 0; i < lut_size; i++) {
            uint32_t v = i * 0xffff / (lut_size - 1);
            uint32_t r = v, g = v, b = v;
            if (!strcmp(preset, "warm")) b = v * 70 / 100;          /* 减蓝 → 偏暖 */
            else if (!strcmp(preset, "cool")) r = v * 80 / 100;     /* 减红 → 偏冷 */
            else if (!strcmp(preset, "invert")) {
                /* 故意夸张，肉眼一定看得出 */
                r = v; g = v / 3; b = 0xffff - v;
            }
            lut[i].red = r; lut[i].green = g; lut[i].blue = b; lut[i].reserved = 0;
        }
        uint32_t blob = 0;
        if (drmModeCreatePropertyBlob(fd, lut, bytes, &blob) != 0) {
            perror("CreatePropertyBlob"); return 4;
        }
        drmModeAtomicReq *req = drmModeAtomicAlloc();
        drmModeAtomicAddProperty(req, res->crtcs[0], lut_prop, blob);
        int ret = drmModeAtomicCommit(fd, req, 0, NULL);
        printf("atomic commit (%s): %s\n", preset, ret == 0 ? "OK" : strerror(errno));
        drmModeAtomicFree(req);
        free(lut);
        drmDropMaster(fd);
        if (ret != 0) return 5;
    }

    drmModeFreeResources(res);
    close(fd);
    return 0;
}
