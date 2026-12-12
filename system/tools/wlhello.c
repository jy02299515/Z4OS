/*
 * wlhello - 最小 Wayland 客户端（用于验证 Z4OS 合成器）
 *
 * 做的事：
 *   1. 连 Wayland 显示
 *   2. 绑定 wl_compositor / wl_shm / xdg_wm_base
 *   3. 创建全屏 xdg_toplevel，用 wl_shm 缓冲区填纯色
 *   4. 绘制若干次（做一点动画：颜色渐变），然后退出
 *
 * 用途：cage 起来后跑 `cage -- /usr/bin/wlhello`，屏幕上应出现彩色窗口，
 *       说明 DRM + Mali + wlroots + 客户端整条链是通的。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/mman.h>
#include <fcntl.h>
#include <errno.h>

#include <wayland-client.h>
#include "xdg-shell-client-protocol.h"

static struct wl_display *display;
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct xdg_wm_base *wm_base;
static struct wl_surface *surface;
static struct xdg_surface *xdg_surf;
static struct xdg_toplevel *toplevel;
static int width = 640, height = 480;
static int need_draw = 0;
static int configured = 0;

static void wm_ping(void *d, struct xdg_wm_base *b, uint32_t serial)
{
    (void)d;
    xdg_wm_base_pong(b, serial);
}

static const struct xdg_wm_base_listener wm_listener = { wm_ping };

static void xdg_surf_configure(void *d, struct xdg_surface *s, uint32_t serial)
{
    (void)d;
    xdg_surface_ack_configure(s, serial);
    configured = 1;
    need_draw = 1;
}

static const struct xdg_surface_listener surf_listener = { xdg_surf_configure };

static void top_configure(void *d, struct xdg_toplevel *t, int32_t w, int32_t h,
                          struct wl_array *states)
{
    (void)d; (void)t; (void)states;
    if (w > 0) width = w;
    if (h > 0) height = h;
    need_draw = 1;
}

static void top_close(void *d, struct xdg_toplevel *t)
{
    (void)d; (void)t;
    exit(0);
}

static const struct xdg_toplevel_listener top_listener = { top_configure, top_close };

static void shm_format(void *d, struct wl_shm *s, uint32_t fmt)
{
    (void)d; (void)s; (void)fmt;
}

static const struct wl_shm_listener shm_listener = { shm_format };

static void registry_global(void *d, struct wl_registry *reg, uint32_t name,
                            const char *iface, uint32_t ver)
{
    (void)d;
    if (!strcmp(iface, "wl_compositor"))
        compositor = wl_registry_bind(reg, name, &wl_compositor_interface, 4);
    else if (!strcmp(iface, "wl_shm"))
        shm = wl_registry_bind(reg, name, &wl_shm_interface, 1);
    else if (!strcmp(iface, "xdg_wm_base")) {
        wm_base = wl_registry_bind(reg, name, &xdg_wm_base_interface, 1);
        xdg_wm_base_add_listener(wm_base, &wm_listener, NULL);
    }
}

static void registry_remove(void *d, struct wl_registry *r, uint32_t name)
{
    (void)d; (void)r; (void)name;
}

static const struct wl_registry_listener reg_listener = { registry_global, registry_remove };

static int create_shm_file(size_t size)
{
    char tpl[] = "/tmp/wlhello-XXXXXX";
    int fd = mkstemp(tpl);
    if (fd < 0)
        return -1;
    unlink(tpl);
    if (ftruncate(fd, size) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static void draw(uint32_t frame)
{
    int stride = width * 4;
    size_t size = (size_t)stride * height;
    int fd = create_shm_file(size);
    if (fd < 0) {
        fprintf(stderr, "wlhello: shm 创建失败: %s\n", strerror(errno));
        return;
    }
    uint32_t *data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED) {
        close(fd);
        return;
    }

    /* 渐变色 + 移动的竖条，方便肉眼确认是在刷新 */
    for (int y = 0; y < height; y++) {
        for (int x = 0; x < width; x++) {
            unsigned r = (x * 255) / (width ? width : 1);
            unsigned g = (y * 255) / (height ? height : 1);
            unsigned b = ((frame * 8 + x) % 256);
            data[y * width + x] = (0xffu << 24) | (r << 16) | (g << 8) | b;
        }
    }

    struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, size);
    struct wl_buffer *buf = wl_shm_pool_create_buffer(pool, 0, width, height,
                                                      stride, WL_SHM_FORMAT_XRGB8888);
    wl_shm_pool_destroy(pool);
    munmap(data, size);
    close(fd);

    wl_surface_attach(surface, buf, 0, 0);
    wl_surface_damage_buffer(surface, 0, 0, width, height);
    wl_surface_commit(surface);
    wl_buffer_destroy(buf);
}

int main(void)
{
    display = wl_display_connect(NULL);
    if (!display) {
        fprintf(stderr, "wlhello: 连不上 Wayland 显示（WAYLAND_DISPLAY=%s）\n",
                getenv("WAYLAND_DISPLAY") ?: "(unset)");
        return 1;
    }
    printf("wlhello: 已连接 Wayland\n");

    struct wl_registry *reg = wl_display_get_registry(display);
    wl_registry_add_listener(reg, &reg_listener, NULL);
    wl_display_roundtrip(display);
    wl_display_roundtrip(display);

    if (!compositor || !shm || !wm_base) {
        fprintf(stderr, "wlhello: 缺少必要全局对象 (compositor=%p shm=%p wm=%p)\n",
                (void *)compositor, (void *)shm, (void *)wm_base);
        return 1;
    }
    wl_shm_add_listener(shm, &shm_listener, NULL);

    surface = wl_compositor_create_surface(compositor);
    xdg_surf = xdg_wm_base_get_xdg_surface(wm_base, surface);
    xdg_surface_add_listener(xdg_surf, &surf_listener, NULL);
    toplevel = xdg_surface_get_toplevel(xdg_surf);
    xdg_toplevel_add_listener(toplevel, &top_listener, NULL);
    xdg_toplevel_set_title(toplevel, "wlhello");
    wl_surface_commit(surface);

    printf("wlhello: 窗口已创建 %dx%d，开始绘制\n", width, height);
    for (int i = 0; i < 400; i++) {           /* 约 20 秒动画 */
        wl_display_dispatch_pending(display);
        if (configured && need_draw) {
            need_draw = 0;
            draw(i);
        }
        wl_display_roundtrip(display);
        usleep(50000);
    }
    printf("wlhello: 完成\n");
    return 0;
}
