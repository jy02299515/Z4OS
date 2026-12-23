/*
 * z4os-splash —— Z4OS 开机画面
 *
 * 直接画 /dev/fb0（fbdev），无 SDL / 无 libdrm 依赖，可静态链接进 initramfs。
 * 画面：纯黑底 + "Z4OS" 文字（4 蓝色、ZOS 白色）+ Win11 风格旋转环。
 *
 * 蒙版数据由 tools/gen-splash-assets.py 生成（splash_assets.h），
 * 几何全部按比例，运行时按 fb 实际分辨率缩放 —— 换 16:9 屏幕不用改代码。
 *
 * 用法：
 *   z4os-splash --static              画一帧静态图后退出（initramfs 用）
 *   z4os-splash --animate             动画直到 /run/z4os/frontend.started 或超时
 *   z4os-splash --dump out.raw        把一帧写成原始 BGRA（宿主机预览用）
 *   --timeout N                       动画最长秒数（默认 25）
 *   --fb /dev/fb0                     指定 framebuffer
 */
#define _GNU_SOURCE
#include <errno.h>
#include <glob.h>
#include <fcntl.h>
#include <linux/fb.h>
#include <linux/kd.h>
#include <math.h>
#include <signal.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "splash_assets.h"

/* ── 布局比例（与生成器一致）───────────────────────────── */
#define TEXT_Y_RATIO   0.44f   /* 文字视觉中心（屏高比例） */
#define RING_GAP_RATIO 0.150f  /* 环中心距文字底部（屏高比例） */
#define RING_R_RATIO   0.039f  /* 环半径（屏高比例） */
#define RING_DOTS      12
#define RING_PERIOD_S  1.25    /* 环转一圈的秒数 */

#define READY_FILE "/run/z4os/frontend.started"

typedef struct {
    int fd;
    uint8_t *mem;
    size_t len;
    int w, h, bpp;
    int lw, lh, rot;   /* logical (post-rotation) dims + DT panel rotation */
    uint32_t stride;
} fb_t;

static volatile sig_atomic_t g_stop = 0;
static void on_sig(int s) { (void)s; g_stop = 1; }

static void die(const char *m)
{
    fprintf(stderr, "z4os-splash: %s: %s\n", m, strerror(errno));
    exit(1);
}

/* ─────────────── framebuffer ─────────────── */
/* 把 VT 切到图形模式：fbcon 从此不再绘制，控制台输出不会盖掉画面。
 * 返回的 fd 故意不关闭 —— 进程退出后 VT 仍停在图形模式，交给前端接管 DRM。 */
static int vt_graphics(void)
{
    int fd = open("/dev/tty0", O_RDWR | O_NOCTTY);
    if (fd < 0)
        return -1;
    if (ioctl(fd, KDSETMODE, KD_GRAPHICS) < 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static int dt_panel_rotation(void)
{
    glob_t g;
    int rot = 0;
    if (glob("/sys/firmware/devicetree/base/*/panel@*/rotation", 0, NULL, &g) == 0 && g.gl_pathc > 0) {
        FILE *f = fopen(g.gl_pathv[0], "rb");
        if (f) {
            unsigned char b[4];
            if (fread(b, 1, 4, f) == 4)
                rot = ((int)b[0] << 24) | ((int)b[1] << 16) | ((int)b[2] << 8) | b[3];
            fclose(f);
        }
    }
    globfree(&g);
    return rot;
}

/* XF55H: DT rotation=90 -> logical 1280x720 (same as sway transform) ; others rot=0 */
static void fb_setup_logical(fb_t *fb)
{
    fb->rot = dt_panel_rotation();
    fb->lw = fb->w; fb->lh = fb->h;
    if ((fb->rot == 90 || fb->rot == 270) && fb->w > 0 && fb->h > 0) { fb->lw = fb->h; fb->lh = fb->w; }
}

static void fb_open_headless(fb_t *fb, int w, int h)
{
    fb->fd = -1;
    fb->w = w; fb->h = h; fb->bpp = 32; fb->rot = 0; fb->lw = w; fb->lh = h;
    fb->stride = (uint32_t)w * 4;
    fb->len = (size_t)fb->stride * h;
    fb->mem = calloc(1, fb->len);
    if (!fb->mem) die("calloc headless");
}

static void fb_open(fb_t *fb, const char *path)
{
    struct fb_var_screeninfo vi;
    struct fb_fix_screeninfo fi;

    fb->fd = open(path, O_RDWR);
    if (fb->fd < 0)
        die(path);
    if (ioctl(fb->fd, FBIOGET_VSCREENINFO, &vi) < 0)
        die("FBIOGET_VSCREENINFO");
    if (ioctl(fb->fd, FBIOGET_FSCREENINFO, &fi) < 0)
        die("FBIOGET_FSCREENINFO");

    fb->w = vi.xres;
    fb->h = vi.yres;
    fb->bpp = vi.bits_per_pixel;
    fb->stride = fi.line_length;
    fb->len = fi.smem_len;

    fb->mem = mmap(NULL, fb->len, PROT_READ | PROT_WRITE, MAP_SHARED, fb->fd, 0);
    if (fb->mem == MAP_FAILED)
        die("mmap fb");
    fb_setup_logical(fb);
}

static inline void put_px(fb_t *fb, int x, int y, uint32_t rgb)
{
    if (x < 0 || y < 0 || x >= fb->lw || y >= fb->lh)
        return;
    int px = x, py = y;
    if (fb->rot == 90) { px = fb->w - 1 - y; py = x; }
    else if (fb->rot == 270) { px = y; py = fb->h - 1 - x; }
    else if (fb->rot == 180) { px = fb->w - 1 - x; py = fb->h - 1 - y; }
    uint8_t *p = fb->mem + (size_t)py * fb->stride + (size_t)px * (fb->bpp / 8);
    uint8_t r = (rgb >> 16) & 0xff, g = (rgb >> 8) & 0xff, b = rgb & 0xff;
    if (fb->bpp == 32) {
        p[0] = b; p[1] = g; p[2] = r; p[3] = 0;
    } else if (fb->bpp == 16) {
        uint16_t v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3);
        memcpy(p, &v, 2);
    }
}

static void fb_clear(fb_t *fb, uint32_t rgb)
{
    for (int y = 0; y < fb->lh; y++)
        for (int x = 0; x < fb->lw; x++)
            put_px(fb, x, y, rgb);
}

/* ─────────────── 文字蒙版 ─────────────── */
/* 返回文字区域（用于算环的位置）：写入 *tx,*ty,*tw,*th */
static void draw_wordmark(fb_t *fb, int *tx, int *ty, int *tw, int *th)
{
    int dst_w = (int)(SA_NW * fb->lw + 0.5f);
    int dst_h = (int)(SA_NH * fb->lh + 0.5f);
    int dst_x = (int)(SA_NX * fb->lw + 0.5f);
    int dst_y = (int)(SA_NY * fb->lh + 0.5f);

    *tx = dst_x; *ty = dst_y; *tw = dst_w; *th = dst_h;

    int exact = (dst_w == SA_BW && dst_h == SA_BH);
    for (int y = 0; y < dst_h; y++) {
        int sy = exact ? y : y * SA_BH / dst_h;
        for (int x = 0; x < dst_w; x++) {
            int sx = exact ? x : x * SA_BW / dst_w;
            int i = sy * SA_BW + sx;
            int cov = (i & 1) ? (sa_cov[i >> 1] & 0x0f)
                              : (sa_cov[i >> 1] >> 4);
            if (!cov)
                continue;
            int is_blue = (sa_col[i >> 3] >> (i & 7)) & 1;
            uint32_t base = is_blue ? 0x0078ff : 0xffffff;
            int r = (base >> 16) & 0xff, g = (base >> 8) & 0xff, b = base & 0xff;
            r = r * cov / 15; g = g * cov / 15; b = b * cov / 15;
            put_px(fb, dst_x + x, dst_y + y, (uint32_t)r << 16 | g << 8 | b);
        }
    }
}

/* ─────────────── 旋转环 ─────────────── */
static void draw_ring(fb_t *fb, int cx, int cy, int r, double phase)
{
    int pad = r + 24;
    /* 先清掉环所在方框（黑底） */
    for (int y = cy - pad; y <= cy + pad; y++)
        for (int x = cx - pad; x <= cx + pad; x++)
            put_px(fb, x, y, 0x000000);

    for (int i = 0; i < RING_DOTS; i++) {
        double t = (double)i / (RING_DOTS - 1);         /* 0=头 1=尾 */
        double ang = phase - t * 6.28318530718 * 0.75;  /* 彗尾拖在后面 → 视觉上顺时针（同 Win11） */
        double px = cx + r * cos(ang);
        double py = cy + r * sin(ang);
        double alpha = 1.0 - t * 0.92;
        double dotr = r * (0.14 + 0.087 * (1.0 - t));
        uint32_t c = (uint32_t)(235 * alpha) << 16 |
                     (uint32_t)(240 * alpha) << 8 |
                     (uint32_t)(248 * alpha);
        for (int y = (int)(py - dotr); y <= (int)(py + dotr); y++)
            for (int x = (int)(px - dotr); x <= (int)(px + dotr); x++) {
                double dx = x - px, dy = y - py;
                if (dx * dx + dy * dy <= dotr * dotr)
                    put_px(fb, x, y, c);
            }
    }
}

/* ─────────────── 充电模式屏幕 (2026-12-24) ─────────────── */
static int read_int_file(const char *path, int def)
{
    FILE *f = fopen(path, "r");
    if (!f) return def;
    int v = def;
    if (fscanf(f, "%d", &v) != 1) v = def;
    fclose(f);
    return v;
}

static void fill_rect(fb_t *fb, int x, int y, int w, int h, uint32_t c)
{
    for (int j = y; j < y + h; j++)
        for (int i = x; i < x + w; i++) put_px(fb, i, j, c);
}

/* 7-segment digit */
static const unsigned char segs[10] = {0x3f,0x06,0x5b,0x4f,0x66,0x6d,0x7d,0x07,0x7f,0x6f};
static void draw_digit(fb_t *fb, int x, int y, int w, int h, int t, int d)
{
    unsigned char s = segs[d & 15];
    if (s & 0x01) fill_rect(fb, x, y, w, t, 0xffffff);
    if (s & 0x02) fill_rect(fb, x + w - t, y, t, h / 2, 0xffffff);
    if (s & 0x04) fill_rect(fb, x + w - t, y + h / 2, t, h / 2, 0xffffff);
    if (s & 0x08) fill_rect(fb, x, y + h - t, w, t, 0xffffff);
    if (s & 0x10) fill_rect(fb, x, y + h / 2, t, h / 2, 0xffffff);
    if (s & 0x20) fill_rect(fb, x, y, t, h / 2, 0xffffff);
    if (s & 0x40) fill_rect(fb, x, y + h / 2 - t / 2, w, t, 0xffffff);
}

static void draw_pct_glyph(fb_t *fb, int x, int y, int w, int h, int t)
{
    int b = w / 3;
    fill_rect(fb, x, y, b, b, 0xffffff);
    fill_rect(fb, x + w - b, y + h - b, b, b, 0xffffff);
    for (int i = 0; i < h; i++) {
        int px = x + w - 1 - (int)((long)i * (w - b) / h);
        fill_rect(fb, px, y + i, t, 1, 0xffffff);
    }
}

static void draw_charge_static(fb_t *fb, int cap)
{
    fb_clear(fb, 0x000000);
    int bh = fb->lh * 24 / 100, bw = bh * 22 / 10;
    int bx = (fb->lw - bw) / 2, by = fb->lh * 42 / 100 - bh / 2;
    int t = bh / 14; if (t < 3) t = 3;
    /* battery outline + nub */
    fill_rect(fb, bx, by, bw, t, 0xffffff);
    fill_rect(fb, bx, by + bh - t, bw, t, 0xffffff);
    fill_rect(fb, bx, by, t, bh, 0xffffff);
    fill_rect(fb, bx + bw - t, by, t, bh, 0xffffff);
    fill_rect(fb, bx + bw + t / 2, by + bh / 4, bw / 16, bh / 2, 0xffffff);
    /* fill */
    int fw = (bw - 4 * t) * cap / 100;
    if (fw < 0) fw = 0;
    if (fw > bw - 4 * t) fw = bw - 4 * t;
    fill_rect(fb, bx + 2 * t, by + 2 * t, fw, bh - 4 * t, 0x22cc44);
    /* percentage centered inside the battery */
    char buf[16];
    int n = snprintf(buf, sizeof buf, "%d", cap);
    int dh = bh * 58 / 100, dw = dh / 2, tt = dh / 8; if (tt < 2) tt = 2;
    int total = n * (dw + tt) + tt + dh;      /* digits + gap + % glyph width */
    int x0 = (fb->lw - total) / 2, y0 = by + (bh - dh) / 2;
    for (int i = 0; i < n; i++) draw_digit(fb, x0 + i * (dw + tt), y0, dw, dh, tt, buf[i] - '0');
    draw_pct_glyph(fb, x0 + n * (dw + tt) + tt, y0, dh, dh, tt);
}

static void draw_charge_anim(fb_t *fb, double el)
{
    int bh = fb->lh * 24 / 100;
    int cy = fb->lh * 42 / 100 + bh / 2 + fb->lh * 8 / 100;
    int r = fb->lh * 3 / 100; if (r < 10) r = 10;
    draw_ring(fb, fb->lw / 2, cy, r, -1.5707963 + 6.28318530718 * el / 1.5);
}

static double now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

static void msleep(int ms)
{
    struct timespec ts = { ms / 1000, (long)(ms % 1000) * 1000000L };
    nanosleep(&ts, NULL);
}

int main(int argc, char **argv)
{
    const char *fbpath = "/dev/fb0";
    int hl_w = 0, hl_h = 0;
    const char *dump = NULL;
    int animate = 0, timeout = 25, charge = 0;

    for (int i = 1; i < argc; i++) {
        if (!strcmp(argv[i], "--static")) animate = 0;
        else if (!strcmp(argv[i], "--animate")) animate = 1;
        else if (!strcmp(argv[i], "--charge")) charge = 1;
        else if (!strcmp(argv[i], "--dump") && i + 1 < argc) dump = argv[++i];
        else if (!strcmp(argv[i], "--timeout") && i + 1 < argc) timeout = atoi(argv[++i]);
        else if (!strcmp(argv[i], "--fb") && i + 1 < argc) fbpath = argv[++i];
        else if (!strcmp(argv[i], "--headless") && i + 2 < argc) { hl_w = atoi(argv[++i]); hl_h = atoi(argv[++i]); }
        else {
            fprintf(stderr, "用法: %s [--static|--animate] [--timeout N] [--dump FILE] [--fb PATH]\n", argv[0]);
            return 2;
        }
    }

    fb_t fb;
    if (hl_w > 0 && hl_h > 0)
        fb_open_headless(&fb, hl_w, hl_h);
    else
        fb_open(&fb, fbpath);
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    int vtfd = (hl_w > 0) ? -1 : vt_graphics();
    (void)vtfd;

    if (charge) {
        double t0 = now_s();
        int lastcap = -1;
        while (!g_stop) {
            double el = now_s() - t0;
            if (el > timeout) break;
            int cap = read_int_file("/sys/class/power_supply/battery/capacity", 0);
            if (cap < 0) cap = 0;
            if (cap > 100) cap = 100;
            if (cap != lastcap) { draw_charge_static(&fb, cap); lastcap = cap; }
            draw_charge_anim(&fb, el);
            msleep(50);
        }
        return 0;
    }

    fb_clear(&fb, 0x000000);

    int tx, ty, tw, th;
    draw_wordmark(&fb, &tx, &ty, &tw, &th);

    int cx = fb.lw / 2;
    int cy = ty + th + (int)(RING_GAP_RATIO * fb.lh);
    int r = (int)(RING_R_RATIO * fb.lh);
    draw_ring(&fb, cx, cy, r, -1.5707963);

    if (dump) {
        FILE *f = fopen(dump, "wb");
        if (f) {
            for (int y = 0; y < fb.h; y++)
                for (int x = 0; x < fb.w; x++) {
                    uint8_t *p = fb.mem + (size_t)y * fb.stride + (size_t)x * (fb.bpp / 8);
                    uint8_t bgra[4] = { p[0], p[1], p[2], 255 };
                    fwrite(bgra, 1, 4, f);
                }
            fclose(f);
        }
        return 0;
    }

    if (!animate)
        return 0;

    double t0 = now_s();
    while (!g_stop) {
        double el = now_s() - t0;
        if (el > timeout)
            break;
        if (access(READY_FILE, F_OK) == 0)
            break;
        draw_ring(&fb, cx, cy, r, -1.5707963 + 6.28318530718 * el / RING_PERIOD_S);
        msleep(33);
    }
    return 0;
}
