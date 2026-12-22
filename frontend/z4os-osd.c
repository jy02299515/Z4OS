/*
 * z4os-osd — sway 会话内的全局音量/亮度 OSD（layer-shell overlay）
 *
 * 设计（2026-12-23，v0.3.6 批次）：
 *   - 由 z4watch 在独立模拟器/Moonlight/Port 等 sway 游戏会话里 fork 拉起，
 *     游戏退出即回收；UI/z4run 保留各自原有 OSD（不重复显示）；KMS 栈不启用。
 *   - sway overlay layer：贴底、全宽透明面、空 input region + keyboard none，
 *     不抢焦点、不阻挡手柄/触摸/鼠标；不抢 DRM/Wayland 焦点。
 *   - 外观与 z4os-ui 既有音量 OSD 一致：300x72 圆角卡片、左上「音量 NN%」、
 *     下方 8px 进度条；亮度同理「亮度 NN%」。颜色取 theme.h（PANEL/CARD2/ACC/TXT）。
 *   - 音量只监听 /data/config/volume（z4os-volkeyd 仍是唯一音量键处理者）；
 *     亮度只监听背光 sysfs 数值变化（/data/config/brightness 兜底；无亮度键）。
 *   - 变化后显示 2 秒自动隐藏（attach 全透明 buffer，surface 常驻）；
 *   - 用法：
 *       z4os-osd                    常驻监听（正常由 z4watch 拉起）
 *       z4os-osd --test [--seconds N] [--value N]   启动即显示 N 秒（真机验证/截图）
 *       z4os-osd --render-png FILE [--kind vol|bright] [--value N] --size WxH
 *                                   主机渲染预览（不连 Wayland）
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <stdarg.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <glob.h>
#include <limits.h>
#include <math.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <wayland-client.h>
#include <cairo/cairo.h>
#include <pango/pangocairo.h>
#include "wlr-layer-shell-unstable-v1-client-protocol.h"

#define OSD_W 300
#define OSD_H 72
#define OSD_RADIUS 16
#define OSD_MARGIN_BOTTOM 78
#define SHOW_MS 2000
#define POLL_MS 100
#define VOL_CFG "/data/config/volume"
#define BRIGHT_CFG "/data/config/brightness"

/* theme.h：C_PANEL 0x1c2231 / C_CARD2 0x252b3d / C_ACC 0x6ec0e6 / C_TXT 0xeaeef5 */
#define COL_PANEL 0x1c2231u
#define COL_CARD2 0x252b3du
#define COL_ACC   0x6ec0e6u
#define COL_TXT   0xeaeef5u

enum { OSD_NONE = 0, OSD_VOL = 1, OSD_BRIGHT = 2 };

static struct wl_display *display;
static struct wl_compositor *compositor;
static struct wl_shm *shm;
static struct zwlr_layer_shell_v1 *layer_shell;
static struct wl_surface *surface;
static struct zwlr_layer_surface_v1 *layer_surface;
static struct wl_buffer *buffer;
static void *shm_data;
static size_t shm_size;
static int buf_w, buf_h, buf_stride;
static int configured;
static int running = 1;
static volatile sig_atomic_t g_stop;
static int show_kind, show_value;
static long long show_until;
static int test_mode;
static long long test_until;

/* ---------- 小工具 ---------- */
static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void logmsg(const char *fmt, ...)
{
    va_list ap;
    fprintf(stderr, "z4os-osd: ");
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
    fputc('\n', stderr);
    fflush(stderr);
}

static int read_int_file(const char *path, int *out)
{
    FILE *f = fopen(path, "r");
    int v;
    if (!f) return -1;
    if (fscanf(f, "%d", &v) != 1) { fclose(f); return -1; }
    fclose(f);
    *out = v;
    return 0;
}

static int clamp100(int v)
{
    if (v < 0) return 0;
    if (v > 100) return 100;
    return v;
}

static int read_volume(void)
{
    int v = 0;
    if (read_int_file(VOL_CFG, &v) != 0) return -1;
    return clamp100(v);
}

/* 背光 sysfs 实际百分比；没有背光时退回 /data/config/brightness；都没有 -1 */
static int read_brightness(void)
{
    glob_t g;
    int result = -1;
    if (glob("/sys/class/backlight/*/brightness", 0, NULL, &g) == 0) {
        for (size_t i = 0; i < g.gl_pathc; i++) {
            const char *bp = g.gl_pathv[i];
            char mp[PATH_MAX];
            int raw = 0, max = 0;
            const char *slash = strrchr(bp, '/');
            size_t dlen = slash ? (size_t)(slash - bp) : 0;
            if (dlen + 20 >= sizeof(mp)) continue;
            snprintf(mp, sizeof(mp), "%.*s/max_brightness", (int)dlen, bp);
            if (read_int_file(bp, &raw) != 0 || read_int_file(mp, &max) != 0 || max <= 0) continue;
            if (raw < 0) raw = 0;
            if (raw > max) raw = max;
            result = (raw * 100 + max / 2) / max;
            break;
        }
        globfree(&g);
    }
    if (result < 0) {
        int v = 0;
        if (read_int_file(BRIGHT_CFG, &v) == 0) result = clamp100(v);
    }
    return result;
}

/* ---------- cairo 绘制 ---------- */
static void set_hex(cairo_t *cr, unsigned rgb, double a)
{
    cairo_set_source_rgba(cr,
        (double)((rgb >> 16) & 0xff) / 255.0,
        (double)((rgb >> 8) & 0xff) / 255.0,
        (double)(rgb & 0xff) / 255.0, a);
}

static void rrect(cairo_t *cr, double x, double y, double w, double h, double r)
{
    if (w <= 0 || h <= 0) return;
    if (r > w / 2.0) r = w / 2.0;
    if (r > h / 2.0) r = h / 2.0;
    cairo_new_sub_path(cr);
    cairo_arc(cr, x + w - r, y + r, r, -M_PI / 2.0, 0.0);
    cairo_arc(cr, x + w - r, y + h - r, r, 0.0, M_PI / 2.0);
    cairo_arc(cr, x + r, y + h - r, r, M_PI / 2.0, M_PI);
    cairo_arc(cr, x + r, y + r, r, M_PI, 3.0 * M_PI / 2.0);
    cairo_close_path(cr);
}

/* 画 300x72 卡片（与 z4os-ui draw_volume_osd 同布局/配色） */
static void draw_card(cairo_t *cr, double x, double y, int kind, int value)
{
    value = clamp100(value);
    double w = OSD_W, h = OSD_H;

    /* 轻微投影 */
    rrect(cr, x - 2.0, y + 3.0, w + 4.0, h + 2.0, OSD_RADIUS + 2.0);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
    cairo_fill(cr);

    /* 卡片底 + 细边 */
    rrect(cr, x, y, w, h, OSD_RADIUS);
    set_hex(cr, COL_PANEL, 1.0);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);

    /* 文案：与 UI 一致「音量 NN%」/「亮度 NN%」，字体走 fontconfig（设备 wqy-zenhei / 主机回退） */
    char label[48];
    snprintf(label, sizeof(label), "%s %d%%", kind == OSD_BRIGHT ? "亮度" : "音量", value);
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_family(fd,
        "WenQuanYi Zen Hei, Droid Sans Fallback, Noto Sans CJK SC, DejaVu Sans, sans-serif");
    pango_font_description_set_size(fd, 15 * PANGO_SCALE);
    pango_font_description_set_weight(fd, PANGO_WEIGHT_NORMAL);
    pango_layout_set_font_description(layout, fd);
    pango_layout_set_text(layout, label, -1);
    int th = 0, tw = 0;
    pango_layout_get_pixel_size(layout, &tw, &th);
    (void)tw;
    set_hex(cr, COL_TXT, 1.0);
    cairo_move_to(cr, x + 20.0, y + 24.0 - th / 2.0);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    pango_font_description_free(fd);

    /* 进度条：底 260x8 r4；填充取主题浅蓝 #6ec0e6 */
    double tx = x + 20.0, ty = y + 44.0, twbar = w - 40.0, thbar = 8.0;
    rrect(cr, tx, ty, twbar, thbar, thbar / 2.0);
    set_hex(cr, COL_CARD2, 1.0);
    cairo_fill(cr);
    if (value > 0) {
        double fw = twbar * (double)value / 100.0;
        if (fw < thbar) fw = thbar;
        rrect(cr, tx, ty, fw, thbar, thbar / 2.0);
        set_hex(cr, COL_ACC, 1.0);
        cairo_fill(cr);
    }
}

/* ---------- Wayland / layer-shell ---------- */
static void destroy_buffer(void)
{
    if (buffer) { wl_buffer_destroy(buffer); buffer = NULL; }
    if (shm_data) { munmap(shm_data, shm_size); shm_data = NULL; }
    shm_size = 0;
    buf_w = buf_h = buf_stride = 0;
}

static int ensure_buffer(int w, int h)
{
    if (w < 1) w = 1;
    if (h < 1) h = OSD_H;
    if (buffer && buf_w == w && buf_h == h) return 0;
    destroy_buffer();
    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, w);
    if (stride <= 0) return -1;
    size_t size = (size_t)stride * (size_t)h;
    int fd = memfd_create("z4os-osd", MFD_CLOEXEC);
    if (fd < 0) {
        char tmpl[] = "/dev/shm/z4os-osd-XXXXXX";
        fd = mkstemp(tmpl);
        if (fd >= 0) unlink(tmpl);
    }
    if (fd < 0) { logmsg("shm fd failed: %s", strerror(errno)); return -1; }
    if (ftruncate(fd, (off_t)size) < 0) { close(fd); logmsg("ftruncate failed: %s", strerror(errno)); return -1; }
    void *data = mmap(NULL, size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    if (data == MAP_FAILED) { close(fd); logmsg("mmap failed: %s", strerror(errno)); return -1; }
    struct wl_shm_pool *pool = wl_shm_create_pool(shm, fd, (int)size);
    close(fd);
    if (!pool) { munmap(data, size); logmsg("shm pool failed"); return -1; }
    buffer = wl_shm_pool_create_buffer(pool, 0, w, h, stride, WL_SHM_FORMAT_ARGB8888);
    wl_shm_pool_destroy(pool);
    if (!buffer) { munmap(data, size); logmsg("shm buffer failed"); return -1; }
    shm_data = data;
    shm_size = size;
    buf_w = w;
    buf_h = h;
    buf_stride = stride;
    return 0;
}

static void draw_and_commit(void)
{
    if (!configured || !buffer || !shm_data) return;
    int showing = test_mode || (show_until && now_ms() < show_until);
    cairo_surface_t *cs = cairo_image_surface_create_for_data(
        (unsigned char *)shm_data, CAIRO_FORMAT_ARGB32, buf_w, buf_h, buf_stride);
    cairo_t *cr = cairo_create(cs);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);
    if (showing) {
        int kind = show_kind ? show_kind : OSD_VOL;
        draw_card(cr, (buf_w - OSD_W) / 2.0, (buf_h - OSD_H) / 2.0, kind, show_value);
    }
    cairo_destroy(cr);
    cairo_surface_flush(cs);
    cairo_surface_destroy(cs);
    wl_surface_damage_buffer(surface, 0, 0, buf_w, buf_h);
    wl_surface_attach(surface, buffer, 0, 0);
    wl_surface_commit(surface);
    wl_display_flush(display);
}

static void show_value_kind(int kind, int value)
{
    show_kind = kind;
    show_value = clamp100(value);
    show_until = now_ms() + SHOW_MS;
    logmsg("show %s=%d", kind == OSD_BRIGHT ? "brightness" : "volume", show_value);
    draw_and_commit();
}

static void on_configure(void *data, struct zwlr_layer_surface_v1 *ls,
                         uint32_t serial, uint32_t width, uint32_t height)
{
    (void)data;
    zwlr_layer_surface_v1_ack_configure(ls, serial);
    int w = (int)width;
    int h = (int)height;
    if (w <= 0) w = 1280;
    if (h <= 0 || h > 256) h = OSD_H;
    if (ensure_buffer(w, h) != 0) { running = 0; return; }
    configured = 1;
    logmsg("configured %dx%d (anchor=bottom full-width, margin=%d)", w, h, OSD_MARGIN_BOTTOM);
    draw_and_commit();
}

static void on_closed(void *data, struct zwlr_layer_surface_v1 *ls)
{
    (void)data;
    (void)ls;
    logmsg("layer surface closed");
    running = 0;
    g_stop = 1;
}

static const struct zwlr_layer_surface_v1_listener layer_listener = {
    .configure = on_configure,
    .closed = on_closed,
};

static void on_global(void *data, struct wl_registry *reg, uint32_t name,
                      const char *iface, uint32_t version)
{
    (void)data;
    if (strcmp(iface, wl_compositor_interface.name) == 0)
        compositor = wl_registry_bind(reg, name, &wl_compositor_interface, version < 4 ? version : 4);
    else if (strcmp(iface, wl_shm_interface.name) == 0)
        shm = wl_registry_bind(reg, name, &wl_shm_interface, 1);
    else if (strcmp(iface, zwlr_layer_shell_v1_interface.name) == 0)
        layer_shell = wl_registry_bind(reg, name, &zwlr_layer_shell_v1_interface, 1);
}

static void on_global_remove(void *data, struct wl_registry *reg, uint32_t name)
{
    (void)data;
    (void)reg;
    (void)name;
}

static const struct wl_registry_listener registry_listener = {
    .global = on_global,
    .global_remove = on_global_remove,
};

static int osd_init(void)
{
    display = wl_display_connect(NULL);
    if (!display) {
        logmsg("cannot connect to wayland (WAYLAND_DISPLAY=%s)", getenv("WAYLAND_DISPLAY") ? getenv("WAYLAND_DISPLAY") : "(unset)");
        return -1;
    }
    struct wl_registry *reg = wl_display_get_registry(display);
    wl_registry_add_listener(reg, &registry_listener, NULL);
    wl_display_roundtrip(display);
    if (!compositor || !shm || !layer_shell) {
        logmsg("missing globals (compositor=%p shm=%p layer_shell=%p)", (void *)compositor, (void *)shm, (void *)layer_shell);
        return -1;
    }
    surface = wl_compositor_create_surface(compositor);
    if (!surface) { logmsg("create surface failed"); return -1; }
    layer_surface = zwlr_layer_shell_v1_get_layer_surface(layer_shell, surface, NULL,
        ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "z4os-osd");
    if (!layer_surface) { logmsg("get_layer_surface failed"); return -1; }
    zwlr_layer_surface_v1_add_listener(layer_surface, &layer_listener, NULL);
    zwlr_layer_surface_v1_set_size(layer_surface, 0, OSD_H);
    zwlr_layer_surface_v1_set_anchor(layer_surface,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
        ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT |
        ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
    zwlr_layer_surface_v1_set_exclusive_zone(layer_surface, 0);
    zwlr_layer_surface_v1_set_margin(layer_surface, 0, 0, OSD_MARGIN_BOTTOM, 0);
    /* 旧版 wlr-layer-shell v1 没有枚举：0 = none（不抢键盘/焦点） */
    zwlr_layer_surface_v1_set_keyboard_interactivity(layer_surface, 0);
    /* 空 input region：触摸/鼠标点击穿透，不影响游戏 */
    struct wl_region *empty = wl_compositor_create_region(compositor);
    if (empty) {
        wl_surface_set_input_region(surface, empty);
        wl_region_destroy(empty);
    }
    wl_surface_commit(surface);
    wl_display_roundtrip(display);
    if (!configured) wl_display_roundtrip(display);
    if (!configured) { logmsg("no configure received"); return -1; }
    return 0;
}

static void osd_fini(void)
{
    destroy_buffer();
    if (layer_surface) { zwlr_layer_surface_v1_destroy(layer_surface); layer_surface = NULL; }
    if (surface) { wl_surface_destroy(surface); surface = NULL; }
    if (layer_shell) { zwlr_layer_shell_v1_destroy(layer_shell); layer_shell = NULL; }
    if (shm) { wl_shm_destroy(shm); shm = NULL; }
    if (compositor) { wl_compositor_destroy(compositor); compositor = NULL; }
    if (display) { wl_display_disconnect(display); display = NULL; }
}

/* ---------- 主机预览（不连 Wayland） ---------- */
static int render_png(const char *path, int kind, int value, int cw, int ch)
{
    if (cw < OSD_W + 8) cw = OSD_W + 8;
    if (ch < OSD_H + OSD_MARGIN_BOTTOM + 8) ch = OSD_H + OSD_MARGIN_BOTTOM + 8;
    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, cw);
    unsigned char *data = calloc((size_t)stride * (size_t)ch, 1);
    if (!data) return 1;
    cairo_surface_t *cs = cairo_image_surface_create_for_data(data, CAIRO_FORMAT_ARGB32, cw, ch, stride);
    cairo_t *cr = cairo_create(cs);
    /* 深色模拟游戏画面，仅用于看 OSD 位置/对比 */
    cairo_pattern_t *pat = cairo_pattern_create_linear(0, 0, 0, ch);
    cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.12, 0.15, 0.21);
    cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.05, 0.07, 0.10);
    cairo_set_source(cr, pat);
    cairo_paint(cr);
    cairo_pattern_destroy(pat);
    draw_card(cr, (cw - OSD_W) / 2.0, ch - OSD_MARGIN_BOTTOM - OSD_H, kind, value);
    cairo_destroy(cr);
    cairo_surface_flush(cs);
    cairo_status_t st = cairo_surface_write_to_png(cs, path);
    cairo_surface_destroy(cs);
    free(data);
    if (st != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "z4os-osd: write png failed: %s\n", cairo_status_to_string(st));
        return 1;
    }
    fprintf(stderr, "z4os-osd: wrote %s (%dx%d, kind=%s value=%d)\n", path, cw, ch,
            kind == OSD_BRIGHT ? "bright" : "vol", value);
    return 0;
}

static void usage(void)
{
    fprintf(stderr,
        "usage: z4os-osd [--test] [--seconds N] [--value N]\n"
        "       z4os-osd --render-png FILE [--kind vol|bright] [--value N] [--size WxH]\n");
}

static void on_sig(int sig)
{
    (void)sig;
    g_stop = 1;
}

int main(int argc, char **argv)
{
    const char *png = NULL;
    int kind = OSD_VOL;
    int value = -1;
    int seconds = 3;
    int cw = 1280, ch = 720;

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--test") == 0) test_mode = 1;
        else if (strcmp(argv[i], "--seconds") == 0 && i + 1 < argc) seconds = atoi(argv[++i]);
        else if (strcmp(argv[i], "--value") == 0 && i + 1 < argc) value = atoi(argv[++i]);
        else if (strcmp(argv[i], "--kind") == 0 && i + 1 < argc) {
            i++;
            if (strcmp(argv[i], "bright") == 0 || strcmp(argv[i], "brightness") == 0) kind = OSD_BRIGHT;
            else kind = OSD_VOL;
        }
        else if (strcmp(argv[i], "--render-png") == 0 && i + 1 < argc) png = argv[++i];
        else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &cw, &ch) != 2) { usage(); return 2; }
        }
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { usage(); return 0; }
        else { usage(); return 2; }
    }

    if (png) {
        if (value < 0) value = kind == OSD_BRIGHT ? 80 : 60;
        return render_png(png, kind, value, cw, ch);
    }

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    if (test_mode) {
        if (seconds < 1) seconds = 1;
        if (seconds > 60) seconds = 60;
        if (value < 0) value = kind == OSD_BRIGHT ? read_brightness() : read_volume();
        if (value < 0) value = kind == OSD_BRIGHT ? 80 : 50;
        show_kind = kind;
        show_value = clamp100(value);
        show_until = now_ms() + (long long)seconds * 1000;
        test_until = show_until;
    }

    if (osd_init() != 0) { osd_fini(); return 1; }
    logmsg("ready (pid %d)", (int)getpid());

    int last_vol = test_mode ? -1 : read_volume();
    int last_bright = test_mode ? -1 : read_brightness();

    while (running && !g_stop) {
        long long now = now_ms();
        if (test_mode && now >= test_until) break;
        int timeout = POLL_MS;
        if (test_mode) {
            long long rem = test_until - now;
            if (rem < 0) rem = 0;
            if (rem < timeout) timeout = (int)rem;
        }

        while (wl_display_prepare_read(display) != 0) {
            if (wl_display_dispatch_pending(display) < 0) { running = 0; break; }
        }
        if (!running) break;
        wl_display_flush(display);

        struct pollfd pfd;
        pfd.fd = wl_display_get_fd(display);
        pfd.events = POLLIN;
        pfd.revents = 0;
        int pr = poll(&pfd, 1, timeout);
        if (pr > 0 && (pfd.revents & POLLIN)) {
            if (wl_display_read_events(display) < 0) { running = 0; break; }
        } else {
            wl_display_cancel_read(display);
        }
        if (wl_display_dispatch_pending(display) < 0) { running = 0; break; }
        if (wl_display_get_error(display) != 0) { running = 0; break; }

        now = now_ms();
        if (!test_mode) {
            int v = read_volume();
            if (v >= 0) {
                if (last_vol >= 0 && v != last_vol) show_value_kind(OSD_VOL, v);
                last_vol = v;
            }
            int b = read_brightness();
            if (b >= 0) {
                if (last_bright >= 0 && b != last_bright) show_value_kind(OSD_BRIGHT, b);
                last_bright = b;
            }
            if (show_until && now >= show_until) {
                show_until = 0;
                logmsg("hide");
                draw_and_commit();
            }
        }
    }

    logmsg("exit (running=%d stop=%d)", running, (int)g_stop);
    osd_fini();
    return 0;
}
