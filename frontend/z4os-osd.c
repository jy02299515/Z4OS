/*
 * z4os-osd — 全局唯一 OSD 守护（sway layer-shell overlay）+ IPC 客户端
 *
 * 统一版（2026-12-23 v0.3.6，取代 per-session 初版）：
 *   - 常驻 daemon：`z4os-osd --daemon`（UI/z4run/z4watch 用 osd_ensure_daemon() 双 fork 拉起，
 *     单实例；socket /run/z4os/osd.sock；ppid=1，跨 UI→游戏→UI 的 sway 会话重启自动重连）。
 *   - 只自动监听 /data/config/volume（z4os-volkeyd 仍是唯一音量键处理者，本程序只读文件）。
 *     亮度 OSD 不再随背光变化自动出现（2026-12-23 用户要求暂不使用该关联）；保留 IPC `bright N`
 *     与 `--send "bright 70"` / `--render-png --kind bright` 手动调用，需要时再启用关联。
 *   - 接受 IPC 命令（一行一条）：
 *       toast save_ok|load_ok|no_state|save_fail|load_fail   z4run 即时存档/读档反馈（1.5s）
 *       hint disc                                           多碟游戏启动提示（4s：SELECT+R1 打开换盘列表）
 *       discmenu <sel> <cur> <label1>\t<label2>...          换盘列表弹窗（z4run 控制；A 确认/B 取消由 z4run 处理）
 *       discmenu close                                      关闭换盘列表
 *       vol <0-100> | bright <0-100>                        显式显示（vol 平时看文件即可；bright 仅手动）
 *   - 全屏透明 overlay layer（anchors 4 边、exclusive_zone 0），空 input region +
 *     keyboard_interactivity=0 → 不抢焦点、不挡手柄/触摸/鼠标；output=NULL。
 *   - 样式统一：音量/亮度 = 底部居中 300×58 紧凑圆角卡片（15px 绝对像素、墨迹居中）+ 进度条，
 *     2s 自动隐藏；存档/读档 toast = 顶部居中 420×84 圆角卡片、文案沿用原 PNG（1.5s）。
 *     同时有多个事件时各自计时、互不覆盖；过期后整面透明隐藏。
 *   - 调试：
 *       z4os-osd --send "toast save_ok"     向守护发命令（不需要 WAYLAND env）
 *       z4os-osd --render-png FILE [--kind vol|bright|save_ok|load_ok|no_state|save_fail|load_fail]
 *                              [--value N] [--size WxH]   主机预览（不连 Wayland）
 *   - 任何失败（Wayland 断开/无 socket/字体缓存）都不影响游戏/UI；非 sway 栈由调用方保留原 OSD。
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
#include <sys/socket.h>
#include <sys/file.h>
#include <sys/un.h>
#include <wayland-client.h>
#include <cairo/cairo.h>
#include <pango/pangocairo.h>
#include <fontconfig/fontconfig.h>
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
#include "osd_client.h"

#define OSD_W 300
#define OSD_H 58
#define OSD_RADIUS 14
#define OSD_MARGIN_BOTTOM 78
#define TOAST_W 420
#define TOAST_H 84
#define TOAST_RADIUS 20
#define TOAST_MARGIN_TOP_DIV 14      /* 与旧 z4run toast 位置一致：oh/14 */
#define VOL_MS 2000
#define TOAST_MS 1500
#define HINT_W 720
#define HINT_H 128
#define HINT_RADIUS 24
#define DISC_HINT_MS 4000
#define MENU_W 620
#define MENU_ROW 44
#define MENU_TITLE 48
#define MENU_FOOT 40
#define MENU_MAX 8
#define POLL_MS 100
#define VOL_CFG "/data/config/volume"

/* theme.h：C_PANEL 0x1c2231 / C_CARD2 0x252b3d / C_ACC 0x6ec0e6 / C_TXT 0xeaeef5 */
#define COL_PANEL 0x1c2231u
#define COL_CARD2 0x252b3du
#define COL_ACC   0x6ec0e6u
#define COL_TXT   0xeaeef5u

enum { OSD_VOL = 1, OSD_BRIGHT = 2 };

static int listen_fd = -1;
static int lock_fd = -1;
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
static volatile sig_atomic_t g_stop;
static int dirty;
static int wl_need_teardown;
static int show_kind, show_value;
static long long show_until;
static char toast_name[32];
static long long toast_until;
static long long hint_until;
static int dm_open, dm_sel, dm_cur, dm_n;
static char dm_labels[MENU_MAX][96];
static int last_vol = -1;
static long long next_wl_try;
static const char *g_prog = "z4os-osd";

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
    fprintf(stderr, "%s: ", g_prog);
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

/* ---------- 语言（OSD 守护常驻跨 UI 重启；每次按 settings.json 的 lang 实时取） ----------
 * 优先级：Z4OS_OSD_LANG / Z4OS_LANG（测试/PNG 生成）> /data/config/settings.json "lang"；
 * 仅 "en-US"/"en" 为英文，其余中文。改语言不需重启 OSD daemon。 */
static int osd_en(void)
{
    const char *e = getenv("Z4OS_OSD_LANG");
    if (!e || !e[0]) e = getenv("Z4OS_LANG");
    if (e && e[0]) return !strcmp(e, "en-US") || !strcmp(e, "en_US") || !strcmp(e, "en");
    FILE *f = fopen("/data/config/settings.json", "rb");
    if (!f) return 0;
    char b[1024];
    size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    b[n] = 0;
    const char *p = strstr(b, "\"lang\"");
    if (!p) return 0;
    p = strchr(p, ':');
    if (!p) return 0;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return 0;
    p++;
    return !strncmp(p, "en-US", 5) || !strncmp(p, "en_US", 5) || (p[0] == 'e' && p[1] == 'n' && p[2] == '"');
}

/* ---------- 文案 ---------- */
static const char *toast_text(const char *name)
{
    if (osd_en()) {
        if (!strcmp(name, "save_ok")) return "State saved";
        if (!strcmp(name, "load_ok")) return "State loaded";
        if (!strcmp(name, "no_state")) return "No save state";
        if (!strcmp(name, "save_fail")) return "Save failed";
        if (!strcmp(name, "load_fail")) return "Load failed";
        return NULL;
    }
    if (!strcmp(name, "save_ok")) return "即时存档成功";
    if (!strcmp(name, "load_ok")) return "即时读档成功";
    if (!strcmp(name, "no_state")) return "没有即时存档";
    if (!strcmp(name, "save_fail")) return "存档失败";
    if (!strcmp(name, "load_fail")) return "读档失败";
    return NULL;
}

/* ---------- cairo 绘制（统一样式） ---------- */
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

static void draw_panel(cairo_t *cr, double x, double y, double w, double h, double r)
{
    rrect(cr, x - 2.0, y + 3.0, w + 4.0, h + 2.0, r + 2.0);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.35);
    cairo_fill(cr);
    rrect(cr, x, y, w, h, r);
    set_hex(cr, COL_PANEL, 1.0);
    cairo_fill_preserve(cr);
    cairo_set_source_rgba(cr, 1.0, 1.0, 1.0, 0.07);
    cairo_set_line_width(cr, 1.0);
    cairo_stroke(cr);
}

/* 主 OSD 字体：与主 UI 相同的 apps 内置 Noto Sans SC Medium 500（经 fontconfig app font 注册，
 * 不改系统 fontconfig）；文件缺失时回退系统 wqy-zenhei 等。 */
#define OSD_FONT_FILE "/apps/assets/fonts/NotoSansSC-Medium.ttf"
static int g_have_ui_font;

static void register_ui_font(void)
{
    if (g_have_ui_font) return;
    if (access(OSD_FONT_FILE, R_OK) != 0) return;
    FcConfig *cfg = FcConfigGetCurrent();
    if (cfg && FcConfigAppFontAddFile(cfg, (const FcChar8 *)OSD_FONT_FILE)) {
        g_have_ui_font = 1;
        fprintf(stderr, "%s: ui font: %s\n", g_prog, OSD_FONT_FILE);
    } else {
        fprintf(stderr, "%s: ui font: register %s failed; falling back to wqy\n", g_prog, OSD_FONT_FILE);
    }
}

/* 统一文字绘制（Pango；设备优先 Noto Sans SC Medium，回退 wqy-zenhei / Droid Sans Fallback 等） */
static void draw_text(cairo_t *cr, const char *text, double x, double y,
                      double size, int center, double *out_w, double *out_h)
{
    register_ui_font();
    PangoLayout *layout = pango_cairo_create_layout(cr);
    PangoFontDescription *fd = pango_font_description_new();
    pango_font_description_set_family(fd,
        g_have_ui_font
            ? "Noto Sans SC, WenQuanYi Zen Hei, Droid Sans Fallback, Noto Sans CJK SC, DejaVu Sans, sans-serif"
            : "WenQuanYi Zen Hei, Droid Sans Fallback, Noto Sans CJK SC, DejaVu Sans, sans-serif");
    /* 注意：Pango set_size 是“点”(pt)，会按 96dpi 放大 1.333 倍；UI 原 OSD 的 TTF 用 15px。
     * 用 absolute size（像素）才能和 UI 字形大小一致，避免字偏大偏下压到进度条。 */
    pango_font_description_set_absolute_size(fd, (int)(size * PANGO_SCALE));
    pango_font_description_set_weight(fd, g_have_ui_font ? PANGO_WEIGHT_MEDIUM : PANGO_WEIGHT_NORMAL);
    pango_layout_set_font_description(layout, fd);
    pango_layout_set_text(layout, text, -1);
    /* 用“墨迹”extents 定位：Pango 的 line box 有额外上下留白，按 line box 居中会让字实际偏低 */
    PangoRectangle ink;
    memset(&ink, 0, sizeof(ink));
    pango_layout_get_pixel_extents(layout, &ink, NULL);
    int tw = ink.width, th = ink.height;
    double tx = center ? (x - (ink.x + ink.width / 2.0)) : (x - ink.x);
    double ty = center ? (y - (ink.y + ink.height / 2.0)) : (y - ink.y);
    set_hex(cr, COL_TXT, 1.0);
    cairo_move_to(cr, tx, ty);
    pango_cairo_show_layout(cr, layout);
    g_object_unref(layout);
    pango_font_description_free(fd);
    if (out_w) *out_w = tw;
    if (out_h) *out_h = th;
}

/* 音量/亮度卡片 300×72（与 UI draw_volume_osd 同布局/配色） */
static void draw_card(cairo_t *cr, double x, double y, int kind, int value)
{
    value = clamp100(value);
    draw_panel(cr, x, y, OSD_W, OSD_H, OSD_RADIUS);
    char label[48];
    snprintf(label, sizeof(label), "%s %d%%",
             kind == OSD_BRIGHT ? (osd_en() ? "Brightness" : "亮度") : (osd_en() ? "Volume" : "音量"), value);
    draw_text(cr, label, x + 20.0, y + 10.0, 15.0, 0, NULL, NULL);

    double tx = x + 20.0, ty = y + 36.0, twbar = OSD_W - 40.0, thbar = 8.0;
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

/* 即时存档/读档 toast 420×84（文案/位置沿用 z4run 原 PNG 提示） */
static void draw_toast(cairo_t *cr, double x, double y, const char *text)
{
    draw_panel(cr, x, y, TOAST_W, TOAST_H, TOAST_RADIUS);
    draw_text(cr, text, x + TOAST_W / 2.0, y + TOAST_H / 2.0, 20.0, 1, NULL, NULL);
}

/* 多碟游戏启动提示 720×128：标题 26px + 换盘快捷键 22px（2026-12-30 用户要求加大、4s） */
static void draw_disc_hint(cairo_t *cr, double x, double y)
{
    draw_panel(cr, x, y, HINT_W, HINT_H, HINT_RADIUS);
    draw_text(cr, osd_en() ? "Multi-disc game" : "多碟游戏",
              x + 32.0, y + 24.0, 26.0, 0, NULL, NULL);
    draw_text(cr, osd_en() ? "SELECT + R1  Open disc menu" : "SELECT + R1  打开换盘列表",
              x + 32.0, y + 68.0, 22.0, 0, NULL, NULL);
}

/* 换盘列表弹窗（居中选择列表：当前盘标记 + 选中高亮 + 操作提示） */
static void draw_disc_menu(cairo_t *cr)
{
    if (!dm_open || dm_n <= 0) return;
    int w = MENU_W;
    int h = MENU_TITLE + dm_n * MENU_ROW + MENU_FOOT + 14;
    double x = (buf_w - w) / 2.0;
    double y = (buf_h - h) / 2.0;
    draw_panel(cr, x, y, w, h, 20.0);
    draw_text(cr, osd_en() ? "Swap Disc" : "切换光盘", x + 28.0, y + 22.0, 20.0, 0, NULL, NULL);
    for (int i = 0; i < dm_n; i++) {
        double ry = y + MENU_TITLE + i * MENU_ROW;
        if (i == dm_sel) {
            rrect(cr, x + 14.0, ry - 2.0, w - 28.0, MENU_ROW - 6.0, 12.0);
            set_hex(cr, COL_CARD2, 1.0);
            cairo_fill(cr);
            rrect(cr, x + 14.0, ry + 4.0, 4.0, MENU_ROW - 18.0, 2.0);
            set_hex(cr, COL_ACC, 1.0);
            cairo_fill(cr);
        }
        char label[160];
        snprintf(label, sizeof(label), "%.90s%s", dm_labels[i],
                 (i == dm_cur) ? (osd_en() ? "  · Current" : "  · 当前") : "");
        draw_text(cr, label, x + 34.0, ry + 10.0, 17.0, 0, NULL, NULL);
    }
    draw_text(cr, osd_en() ? "↑↓ Select    A Confirm    B Cancel" : "↑↓ 选择    A 确认    B 取消",
              x + 28.0, y + h - 32.0, 15.0, 0, NULL, NULL);
}

static void draw_and_commit(void)
{
    if (!display || !configured || !buffer || !shm_data) return;
    long long now = now_ms();
    cairo_surface_t *cs = cairo_image_surface_create_for_data(
        (unsigned char *)shm_data, CAIRO_FORMAT_ARGB32, buf_w, buf_h, buf_stride);
    cairo_t *cr = cairo_create(cs);
    cairo_set_operator(cr, CAIRO_OPERATOR_SOURCE);
    cairo_set_source_rgba(cr, 0.0, 0.0, 0.0, 0.0);
    cairo_paint(cr);
    if (show_until && now < show_until) {
        draw_card(cr, (buf_w - OSD_W) / 2.0, buf_h - OSD_MARGIN_BOTTOM - OSD_H,
                  show_kind ? show_kind : OSD_VOL, show_value);
    }
    if (toast_until && now < toast_until) {
        const char *t = toast_text(toast_name);
        if (t) draw_toast(cr, (buf_w - TOAST_W) / 2.0, buf_h / TOAST_MARGIN_TOP_DIV, t);
    }
    if (hint_until && now < hint_until) {
        draw_disc_hint(cr, (buf_w - HINT_W) / 2.0, buf_h / TOAST_MARGIN_TOP_DIV);
    }
    if (dm_open) draw_disc_menu(cr);
    cairo_destroy(cr);
    cairo_surface_flush(cs);
    cairo_surface_destroy(cs);
    wl_surface_damage_buffer(surface, 0, 0, buf_w, buf_h);
    wl_surface_attach(surface, buffer, 0, 0);
    wl_surface_commit(surface);
    wl_display_flush(display);
    dirty = 0;
}

static void show_value_kind(int kind, int value)
{
    show_kind = kind;
    show_value = clamp100(value);
    show_until = now_ms() + VOL_MS;
    logmsg("show %s=%d", kind == OSD_BRIGHT ? "brightness" : "volume", show_value);
    dirty = 1;
}

static void show_toast(const char *name)
{
    if (!toast_text(name)) { logmsg("unknown toast: %s", name ? name : "(null)"); return; }
    snprintf(toast_name, sizeof(toast_name), "%s", name);
    toast_until = now_ms() + TOAST_MS;
    logmsg("toast %s (%s)", name, toast_text(name));
    dirty = 1;
}

/* 多碟启动提示：由 z4run 在进入多碟游戏后发一次，4s 自动隐藏 */
static void show_disc_hint(void)
{
    hint_until = now_ms() + DISC_HINT_MS;
    logmsg("hint disc (%dms)", DISC_HINT_MS);
    dirty = 1;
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
    if (h < 1) h = 1;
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

static void on_configure(void *data, struct zwlr_layer_surface_v1 *ls,
                         uint32_t serial, uint32_t width, uint32_t height)
{
    (void)data;
    zwlr_layer_surface_v1_ack_configure(ls, serial);
    int w = (int)width, h = (int)height;
    if (w <= 0) w = 1280;
    if (h <= 0) h = 720;
    if (ensure_buffer(w, h) != 0) { wl_need_teardown = 1; return; }
    configured = 1;
    dirty = 1;
    logmsg("configured %dx%d (fullscreen overlay; empty input region, keyboard none)", w, h);
}

static void on_closed(void *data, struct zwlr_layer_surface_v1 *ls)
{
    (void)data;
    (void)ls;
    logmsg("layer surface closed; will reconnect");
    wl_need_teardown = 1;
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

static void osd_wl_teardown(void)
{
    destroy_buffer();
    if (layer_surface) { zwlr_layer_surface_v1_destroy(layer_surface); layer_surface = NULL; }
    if (surface) { wl_surface_destroy(surface); surface = NULL; }
    if (layer_shell) { zwlr_layer_shell_v1_destroy(layer_shell); layer_shell = NULL; }
    if (shm) { wl_shm_destroy(shm); shm = NULL; }
    if (compositor) { wl_compositor_destroy(compositor); compositor = NULL; }
    if (display) { wl_display_disconnect(display); display = NULL; }
    configured = 0;
    wl_need_teardown = 0;
}

/* 尝试连当前 sway（WAYLAND_DISPLAY，必要时扫描 /run/z4os/wayland-*）并建全屏 overlay */
static int try_wayland_connect(void)
{
    if (!getenv("XDG_RUNTIME_DIR")) setenv("XDG_RUNTIME_DIR", "/run/z4os", 1);
    display = wl_display_connect(NULL);
    if (!display) {
        glob_t g;
        if (glob("/run/z4os/wayland-*", 0, NULL, &g) == 0) {
            for (size_t i = 0; i < g.gl_pathc; i++) {
                const char *p = g.gl_pathv[i];
                const char *base = strrchr(p, '/');
                base = base ? base + 1 : p;
                if (strstr(base, ".lock")) continue;
                setenv("WAYLAND_DISPLAY", base, 1);
                display = wl_display_connect(NULL);
                if (display) break;
            }
            globfree(&g);
        }
    }
    if (!display) return -1;

    struct wl_registry *reg = wl_display_get_registry(display);
    wl_registry_add_listener(reg, &registry_listener, NULL);
    if (wl_display_roundtrip(display) < 0) { osd_wl_teardown(); return -1; }
    if (!compositor || !shm || !layer_shell) {
        logmsg("missing globals (compositor=%p shm=%p layer_shell=%p)", (void *)compositor, (void *)shm, (void *)layer_shell);
        osd_wl_teardown();
        return -1;
    }
    surface = wl_compositor_create_surface(compositor);
    if (!surface) { osd_wl_teardown(); return -1; }
    layer_surface = zwlr_layer_shell_v1_get_layer_surface(layer_shell, surface, NULL,
        ZWLR_LAYER_SHELL_V1_LAYER_OVERLAY, "z4os-osd");
    if (!layer_surface) { osd_wl_teardown(); return -1; }
    zwlr_layer_surface_v1_add_listener(layer_surface, &layer_listener, NULL);
    /* 全屏透明面：可同时画顶部 toast 与底部音量卡；空 input region + keyboard none */
    zwlr_layer_surface_v1_set_size(layer_surface, 0, 0);
    zwlr_layer_surface_v1_set_anchor(layer_surface,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
        ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
    zwlr_layer_surface_v1_set_exclusive_zone(layer_surface, 0);
    zwlr_layer_surface_v1_set_margin(layer_surface, 0, 0, 0, 0);
    /* 旧版 wlr-layer-shell v1 无枚举：0 = none（不抢键盘/焦点） */
    zwlr_layer_surface_v1_set_keyboard_interactivity(layer_surface, 0);
    struct wl_region *empty = wl_compositor_create_region(compositor);
    if (empty) {
        wl_surface_set_input_region(surface, empty);
        wl_region_destroy(empty);
    }
    wl_surface_commit(surface);
    if (wl_display_roundtrip(display) < 0) { osd_wl_teardown(); return -1; }
    if (!configured && wl_display_roundtrip(display) < 0) { osd_wl_teardown(); return -1; }
    if (!configured) { logmsg("no configure received; will retry"); osd_wl_teardown(); return -1; }
    dirty = 1;
    logmsg("connected wayland; surface ready");
    return 0;
}

/* ---------- 守护 socket ---------- */
static void handle_line(char *line)
{
    while (*line == ' ' || *line == '\t') line++;
    size_t n = strlen(line);
    while (n > 0 && (line[n - 1] == '\r' || line[n - 1] == '\n' || line[n - 1] == ' ' || line[n - 1] == '\t')) line[--n] = 0;
    if (!n) return;
    if (!strncmp(line, "toast ", 6)) {
        char *p = line + 6;
        while (*p == ' ') p++;
        show_toast(p);
    } else if (!strncmp(line, "discmenu ", 9)) {
        if (!strcmp(line, "discmenu close")) {
            dm_open = 0;
            dirty = 1;
            logmsg("discmenu close");
        } else {
            char *p = line + 9;
            int sel = (int)strtol(p, &p, 10);
            int cur = (int)strtol(p, &p, 10);
            int n = 0;
            while (*p) {
                while (*p == ' ' || *p == '\t') p++;
                if (!*p) break;
                char *e = strchr(p, '\t');
                size_t len = e ? (size_t)(e - p) : strlen(p);
                if (n < MENU_MAX) {
                    if (len >= sizeof(dm_labels[n])) len = sizeof(dm_labels[n]) - 1;
                    memcpy(dm_labels[n], p, len);
                    dm_labels[n][len] = 0;
                    n++;
                }
                if (!e) break;
                p = e + 1;
            }
            if (n > 0) {
                dm_n = n;
                dm_sel = sel < 0 ? 0 : (sel >= n ? n - 1 : sel);
                dm_cur = cur < 0 ? 0 : (cur >= n ? n - 1 : cur);
                dm_open = 1;
                dirty = 1;
                logmsg("discmenu sel=%d cur=%d n=%d", dm_sel, dm_cur, dm_n);
            }
        }
    } else if (!strcmp(line, "hint disc")) {
        show_disc_hint();
    } else if (!strncmp(line, "vol ", 4)) {
        show_value_kind(OSD_VOL, atoi(line + 4));
    } else if (!strncmp(line, "bright ", 7)) {
        show_value_kind(OSD_BRIGHT, atoi(line + 7));
    } else {
        logmsg("unknown command: %s", line);
    }
}

static void accept_clients(void)
{
    for (;;) {
        int c = accept(listen_fd, NULL, NULL);
        if (c < 0) break;
        char buf[2048];
        size_t used = 0;
        for (;;) {
            ssize_t n = read(c, buf + used, sizeof(buf) - 1 - used);
            if (n > 0) {
                used += (size_t)n;
                if (used >= sizeof(buf) - 1) break;
            } else {
                if (n < 0 && errno == EINTR) continue;
                break;
            }
        }
        close(c);
        buf[used] = 0;
        char *save = NULL;
        for (char *tok = strtok_r(buf, "\n", &save); tok; tok = strtok_r(NULL, "\n", &save))
            handle_line(tok);
    }
}

static int listen_open(void)
{
    mkdir("/run/z4os", 0755);
    /* 单实例用 flock 锁（connect+bind 有竞态）；锁随进程退出自动释放 */
    lock_fd = open("/run/z4os/osd.lock", O_RDWR | O_CREAT | O_CLOEXEC, 0666);
    if (lock_fd < 0) { logmsg("lock open failed: %s", strerror(errno)); return -1; }
    if (flock(lock_fd, LOCK_EX | LOCK_NB) != 0) {
        logmsg("another instance is already running (lock)");
        close(lock_fd); lock_fd = -1;
        return -2;
    }
    if (osd_available()) { logmsg("another instance is already running"); close(lock_fd); lock_fd = -1; return -2; }
    unlink(Z4OS_OSD_SOCK_PATH);
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_NONBLOCK | SOCK_CLOEXEC, 0);
    if (fd < 0) { logmsg("socket failed: %s", strerror(errno)); return -1; }
    struct sockaddr_un a;
    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    snprintf(a.sun_path, sizeof(a.sun_path), "%s", Z4OS_OSD_SOCK_PATH);
    if (bind(fd, (struct sockaddr *)&a, sizeof(a)) != 0) {
        logmsg("bind %s failed: %s", Z4OS_OSD_SOCK_PATH, strerror(errno));
        close(fd);
        return -1;
    }
    chmod(Z4OS_OSD_SOCK_PATH, 0666);
    if (listen(fd, 16) != 0) { logmsg("listen failed: %s", strerror(errno)); close(fd); unlink(Z4OS_OSD_SOCK_PATH); return -1; }
    return fd;
}

/* ---------- 主机预览（不连 Wayland） ---------- */
static int render_png(const char *path, const char *kind, int value, int cw, int ch)
{
    if (cw < OSD_W + 8) cw = OSD_W + 8;
    if (ch < OSD_H + OSD_MARGIN_BOTTOM + 8) ch = OSD_H + OSD_MARGIN_BOTTOM + 8;
    int stride = cairo_format_stride_for_width(CAIRO_FORMAT_ARGB32, cw);
    unsigned char *data = calloc((size_t)stride * (size_t)ch, 1);
    if (!data) return 1;
    cairo_surface_t *cs = cairo_image_surface_create_for_data(data, CAIRO_FORMAT_ARGB32, cw, ch, stride);
    cairo_t *cr = cairo_create(cs);
    cairo_pattern_t *pat = cairo_pattern_create_linear(0, 0, 0, ch);
    cairo_pattern_add_color_stop_rgb(pat, 0.0, 0.12, 0.15, 0.21);
    cairo_pattern_add_color_stop_rgb(pat, 1.0, 0.05, 0.07, 0.10);
    cairo_set_source(cr, pat);
    cairo_paint(cr);
    cairo_pattern_destroy(pat);
    const char *t = toast_text(kind);
    if (t) draw_toast(cr, (cw - TOAST_W) / 2.0, ch / TOAST_MARGIN_TOP_DIV, t);
    else draw_card(cr, (cw - OSD_W) / 2.0, ch - OSD_MARGIN_BOTTOM - OSD_H,
                   strcmp(kind, "bright") == 0 ? OSD_BRIGHT : OSD_VOL, value);
    cairo_destroy(cr);
    cairo_surface_flush(cs);
    cairo_status_t st = cairo_surface_write_to_png(cs, path);
    cairo_surface_destroy(cs);
    free(data);
    if (st != CAIRO_STATUS_SUCCESS) {
        fprintf(stderr, "%s: write png failed: %s\n", g_prog, cairo_status_to_string(st));
        return 1;
    }
    fprintf(stderr, "%s: wrote %s (%dx%d, kind=%s value=%d)\n", g_prog, path, cw, ch, kind, value);
    return 0;
}

static void usage(void)
{
    fprintf(stderr,
        "usage: z4os-osd --daemon                 (常驻全局 OSD 守护；通常由 UI/z4watch/z4run 自动拉起)\n"
        "       z4os-osd --send \"toast save_ok\"    (向守护发命令；也支持 hint disc / discmenu ... / vol N / bright N)\n"
        "       z4os-osd --render-png FILE [--kind vol|bright|save_ok|load_ok|no_state|save_fail|load_fail]\n"
        "                              [--value N] [--size WxH]\n");
}

static void on_sig(int sig)
{
    (void)sig;
    g_stop = 1;
}

int main(int argc, char **argv)
{
    int daemon_mode = 0;
    const char *png = NULL;
    const char *send_cmd = NULL;
    char send_cmd_buf[512] = {0};
    const char *kind = "vol";
    int value = 60;
    int cw = 1280, ch = 720;
    const char *prog = strrchr(argv[0], '/');
    g_prog = prog ? prog + 1 : argv[0];

    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--daemon") == 0) daemon_mode = 1;
        else if (strcmp(argv[i], "--send") == 0) {
            if (i + 1 >= argc) { usage(); return 2; }
            send_cmd_buf[0] = 0;
            for (int j = i + 1; j < argc; j++) {
                if (j > i + 1) strncat(send_cmd_buf, " ", sizeof(send_cmd_buf) - strlen(send_cmd_buf) - 1);
                strncat(send_cmd_buf, argv[j], sizeof(send_cmd_buf) - strlen(send_cmd_buf) - 1);
            }
            send_cmd = send_cmd_buf;
            i = argc;
        }
        else if (strcmp(argv[i], "--render-png") == 0 && i + 1 < argc) png = argv[++i];
        else if (strcmp(argv[i], "--kind") == 0 && i + 1 < argc) kind = argv[++i];
        else if (strcmp(argv[i], "--value") == 0 && i + 1 < argc) value = atoi(argv[++i]);
        else if (strcmp(argv[i], "--size") == 0 && i + 1 < argc) {
            if (sscanf(argv[++i], "%dx%d", &cw, &ch) != 2) { usage(); return 2; }
        }
        else if (strcmp(argv[i], "--help") == 0 || strcmp(argv[i], "-h") == 0) { usage(); return 0; }
        else { usage(); return 2; }
    }

    if (send_cmd) {
        if (osd_send(send_cmd) != 0) {
            fprintf(stderr, "%s: cannot send to daemon (%s): %s\n", g_prog, Z4OS_OSD_SOCK_PATH, strerror(errno));
            return 1;
        }
        return 0;
    }
    if (png) return render_png(png, kind, value, cw, ch);
    if (!daemon_mode) { usage(); return 2; }

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);
    signal(SIGPIPE, SIG_IGN);

    listen_fd = listen_open();
    if (listen_fd == -2) return 0;
    if (listen_fd < 0) return 1;
    if (!getenv("XDG_RUNTIME_DIR")) setenv("XDG_RUNTIME_DIR", "/run/z4os", 1);

    last_vol = read_volume();
    logmsg("daemon start (pid %d) socket=%s", (int)getpid(), Z4OS_OSD_SOCK_PATH);

    next_wl_try = 0;
    while (!g_stop) {
        long long now = now_ms();
        if (!display && now >= next_wl_try) {
            if (try_wayland_connect() != 0) next_wl_try = now_ms() + 250;
        }

        int need_teardown = 0;
        int prepared = 0;
        struct pollfd pfds[2];
        int nf = 0, li = -1, wi = -1;
        if (listen_fd >= 0) {
            pfds[nf].fd = listen_fd;
            pfds[nf].events = POLLIN;
            pfds[nf].revents = 0;
            li = nf++;
        }
        if (display) {
            while (wl_display_prepare_read(display) != 0) {
                if (wl_display_dispatch_pending(display) < 0) { need_teardown = 1; break; }
            }
            if (!need_teardown) {
                prepared = 1;
                wl_display_flush(display);
                pfds[nf].fd = wl_display_get_fd(display);
                pfds[nf].events = POLLIN;
                pfds[nf].revents = 0;
                wi = nf++;
            }
        }
        int pr = poll(pfds, (nfds_t)nf, POLL_MS);
        if (prepared) {
            if (pr > 0 && (pfds[wi].revents & POLLIN)) {
                if (wl_display_read_events(display) < 0) need_teardown = 1;
            } else {
                wl_display_cancel_read(display);
            }
        }
        if (display && !need_teardown) {
            if (wl_display_dispatch_pending(display) < 0) need_teardown = 1;
            if (wl_display_get_error(display) != 0) need_teardown = 1;
            if (wi >= 0 && (pfds[wi].revents & (POLLHUP | POLLERR))) need_teardown = 1;
        }
        if (pr > 0 && li >= 0 && (pfds[li].revents & POLLIN)) accept_clients();
        if (wl_need_teardown) need_teardown = 1;
        if (need_teardown && display) {
            osd_wl_teardown();
            next_wl_try = now_ms() + 200;
        }

        int v = read_volume();
        if (v >= 0) {
            if (last_vol >= 0 && v != last_vol) show_value_kind(OSD_VOL, v);
            last_vol = v;
        }
        now = now_ms();
        if (show_until && now >= show_until) { show_until = 0; dirty = 1; }
        if (toast_until && now >= toast_until) { toast_until = 0; dirty = 1; }
        if (hint_until && now >= hint_until) { hint_until = 0; dirty = 1; }
        if (dirty && display && configured) draw_and_commit();
    }

    osd_wl_teardown();
    if (listen_fd >= 0) close(listen_fd);
    unlink(Z4OS_OSD_SOCK_PATH);
    if (lock_fd >= 0) close(lock_fd);
    logmsg("daemon exit");
    return 0;
}
