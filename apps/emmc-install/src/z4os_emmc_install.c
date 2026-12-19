/* z4os-emmc-install — install the current TF Z4OS system to internal eMMC.
 *
 * Safety model (see README.md):
 *   - Refuses unless booted from the TF system card (/dev/mmcblk1) with the exact
 *     Z4OS 4-partition GPT layout.
 *   - Target must be the standard 7,733,248-sector eMMC (/dev/mmcblk0), unmounted,
 *     unused, non-read-only; opened O_RDWR|O_EXCL for the write.
 *   - External power (AC/USB) required; rechecked at arming and by installer child;
 *     loss during write is shown as a prominent warning and logged.
 *   - Two-step confirmation with a 1.5 s A-hold before any write.
 *   - Source /data and /apps are frozen (FIFREEZE); /boot is remounted read-only.
 *   - UI parent + installer child (PR_SET_PDEATHSIG). Child always thaws/remounts
 *     rw on abort/failure/signal; run.sh has an extra thaw fallback.
 *   - Full 3,959,422,976-byte write, fsync + BLKFLSBUF, full read-back compare,
 *     then eMMC-sized GPT rebuild (source entries/GUIDs/MBR bootstrap preserved)
 *     and target GPT/MBR read-back validation. Success is reported only after all.
 *
 * Build: apps/emmc-install/build.sh (cross aarch64; SDL2 + SDL2_ttf, no Python).
 */
#define _GNU_SOURCE
#include <SDL.h>
#include <SDL_ttf.h>
#include <linux/input.h>
#include <linux/fs.h>
#include <sys/ioctl.h>
#include <sys/prctl.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include "emmc_gpt.h"

#ifndef FIFREEZE
#define FIFREEZE _IOWR('X', 119, int)
#endif
#ifndef FITHAW
#define FITHAW _IOWR('X', 120, int)
#endif
#ifndef BLKROGET
#define BLKROGET _IO(0x12, 94)
#endif
#ifndef BLKFLSBUF
#define BLKFLSBUF _IO(0x12, 97)
#endif

#define SRC_DISK "/dev/mmcblk1"
#define DST_DISK "/dev/mmcblk0"
#define SRC_ROOT "/dev/mmcblk1p2"
#define SRC_BOOT "/dev/mmcblk1p1"
#define SRC_APPS "/dev/mmcblk1p3"
#define SRC_DATA "/dev/mmcblk1p4"
#define GAMEPAD_DEV "/dev/input/event3"
#define FALLBACK_PAD_DEV "/dev/input/event2"
#define KEY_A_CODE 305
#define KEY_B_CODE 304
#define IO_CHUNK (4ULL * 1024ULL * 1024ULL)
#define HOLD_MS 1500

/* ------------------------------------------------------------------ utils */

static FILE *g_log;
static char g_log_path[512] = "/tmp/z4os-emmc-install.log";

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static void log_line(const char *fmt, ...)
{
    char ts[32];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(ts, sizeof ts, "%Y-%m-%d %H:%M:%S", &tm);
    FILE *f = g_log ? g_log : stderr;
    fprintf(f, "%s ", ts);
    va_list ap;
    va_start(ap, fmt);
    vfprintf(f, fmt, ap);
    va_end(ap);
    fputc('\n', f);
    fflush(f);
}

static int read_sys_int(const char *path, int *out)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int v = 0;
    int ok = fscanf(f, "%d", &v) == 1;
    fclose(f);
    if (!ok) return -1;
    *out = v;
    return 0;
}

/* ------------------------------------------------------------------ power */

typedef struct {
    int ac, usb, cap;
    int present;
    char status[32];
} PowerInfo;

static void power_read(PowerInfo *p)
{
    memset(p, 0, sizeof *p);
    if (read_sys_int("/sys/class/power_supply/ac/online", &p->ac) != 0) p->ac = 0;
    if (read_sys_int("/sys/class/power_supply/usb/online", &p->usb) != 0) p->usb = 0;
    if (read_sys_int("/sys/class/power_supply/battery/capacity", &p->cap) != 0) p->cap = -1;
    p->status[0] = 0;
    FILE *f = fopen("/sys/class/power_supply/battery/status", "r");
    if (f) { if (fgets(p->status, sizeof p->status, f)) { char *n = strchr(p->status, '\n'); if (n) *n = 0; } fclose(f); }
    p->present = (p->ac == 1) || (p->usb == 1);
}

static const char *power_source_name(const PowerInfo *p)
{
    if (p->ac == 1) return "AC 电源";
    if (p->usb == 1) return "USB 供电";
    return "未接外接电源";
}

/* ------------------------------------------------------------------ mounts & occupancy */

static int mount_source_of(const char *mountpoint, char *out, size_t outsz)
{
    FILE *f = fopen("/proc/mounts", "r");
    if (!f) return -1;
    char line[1024];
    int found = -1;
    while (fgets(line, sizeof line, f)) {
        char dev[512], mp[512], rest[256];
        if (sscanf(line, "%511s %511s %255[^\n]", dev, mp, rest) < 2) continue;
        if (strcmp(mp, mountpoint) == 0) {
            size_t l = strlen(dev);
            if (outsz) {
                if (l >= outsz) l = outsz - 1;
                memcpy(out, dev, l);
                out[l] = 0;
            }
            found = 0;
            break;
        }
    }
    fclose(f);
    return found;
}

/* Any mounted filesystem whose source is on the eMMC? */
static int target_has_mount(char *detail, size_t n)
{
    FILE *f = fopen("/proc/mounts", "r");
    if (!f) return 0;
    char line[1024];
    int hit = 0;
    while (fgets(line, sizeof line, f)) {
        char dev[512], mp[512];
        if (sscanf(line, "%511s %511s", dev, mp) != 2) continue;
        if (strncmp(dev, DST_DISK, strlen(DST_DISK)) == 0) {
            if (detail && n) snprintf(detail, n, "%.100s 挂载在 %.100s", dev, mp);
            hit = 1; break;
        }
    }
    fclose(f);
    return hit;
}

static int target_in_swaps(char *detail, size_t n)
{
    FILE *f = fopen("/proc/swaps", "r");
    if (!f) return 0;
    char line[512];
    int hit = 0;
    while (fgets(line, sizeof line, f)) {
        if (strstr(line, "mmcblk0")) {
            if (detail && n) snprintf(detail, n, "%.200s", line);
            hit = 1; break;
        }
    }
    fclose(f);
    return hit;
}

static int target_holders(char *detail, size_t n)
{
    DIR *d = opendir("/sys/block/mmcblk0/holders");
    if (!d) return 0;
    struct dirent *e;
    int hit = 0;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        if (detail && n) snprintf(detail, n, "%s", e->d_name);
        hit = 1; break;
    }
    closedir(d);
    return hit;
}

/* Scan /proc/<pid>/fd for open descriptors on the eMMC disk/partitions. */
static int target_open_by_other(char *detail, size_t n)
{
    DIR *pd = opendir("/proc");
    if (!pd) return 0;
    struct dirent *pe;
    int hit = 0;
    pid_t self = getpid();
    while (!hit && (pe = readdir(pd))) {
        if (pe->d_name[0] < '0' || pe->d_name[0] > '9') continue;
        pid_t pid = (pid_t)atoi(pe->d_name);
        if (pid == self) continue;
        char fddir[64];
        snprintf(fddir, sizeof fddir, "/proc/%d/fd", (int)pid);
        DIR *fd = opendir(fddir);
        if (!fd) continue;
        struct dirent *fe;
        while ((fe = readdir(fd))) {
            if (fe->d_name[0] == '.') continue;
            char link[512];
            snprintf(link, sizeof link, "%s/%s", fddir, fe->d_name);
            char tgt[512];
            ssize_t r = readlink(link, tgt, sizeof tgt - 1);
            if (r <= 0) continue;
            tgt[r] = 0;
            if (strncmp(tgt, DST_DISK, strlen(DST_DISK)) == 0 &&
                strncmp(tgt, "/dev/mmcblk0boot", 17) != 0) {
                char comm[64] = "?";
                char cp[256];
                snprintf(cp, sizeof cp, "/proc/%d/comm", (int)pid);
                FILE *cf = fopen(cp, "r");
                if (cf) { if (fgets(comm, sizeof comm, cf)) { char *nl = strchr(comm, '\n'); if (nl) *nl = 0; } fclose(cf); }
                if (detail && n) snprintf(detail, n, "pid %d (%.24s) 打开了 %.120s", (int)pid, comm, tgt);
                hit = 1;
                break;
            }
        }
        closedir(fd);
    }
    closedir(pd);
    return hit;
}

/* ------------------------------------------------------------------ preflight */

typedef struct {
    int static_ok;
    char err[768];
    char root_dev[64], boot_dev[64], apps_dev[64], data_dev[64];
    uint64_t src_sectors, dst_sectors;
    GptInfo gpt;
} Preflight;

static void pf_set_err(Preflight *pf, const char *fmt, ...)
{
    pf->static_ok = 0;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(pf->err, sizeof pf->err, fmt, ap);
    va_end(ap);
    log_line("PREFLIGHT_FAIL: %s", pf->err);
}

static uint64_t block_sectors(const char *name)
{
    char p[128];
    snprintf(p, sizeof p, "/sys/block/%s/size", name);
    FILE *f = fopen(p, "r");
    if (!f) return 0;
    unsigned long long v = 0;
    int ok = fscanf(f, "%llu", &v) == 1;
    fclose(f);
    return ok ? (uint64_t)v : 0;
}

/* Read-only structural preflight (no writes, no freeze, no target open for write). */
static int preflight_static(Preflight *pf)
{
    memset(pf, 0, sizeof *pf);
    pf->static_ok = 1;
    char err[512] = "";
    if (mount_source_of("/", pf->root_dev, sizeof pf->root_dev) != 0) {
        pf_set_err(pf, "无法读取根挂载信息（/proc/mounts）");
        return -1;
    }
    mount_source_of("/boot", pf->boot_dev, sizeof pf->boot_dev);
    mount_source_of("/apps", pf->apps_dev, sizeof pf->apps_dev);
    mount_source_of("/data", pf->data_dev, sizeof pf->data_dev);

    if (strncmp(pf->root_dev, "/dev/mmcblk0", 12) == 0) {
        pf_set_err(pf, "当前系统是从内置 eMMC 启动的（root=%s），不能再写 eMMC。请插入 TF 系统卡并从 TF 启动后运行本工具。", pf->root_dev);
        return -1;
    }
    if (strcmp(pf->root_dev, SRC_ROOT) != 0 ||
        strcmp(pf->boot_dev, SRC_BOOT) != 0 ||
        strcmp(pf->apps_dev, SRC_APPS) != 0 ||
        strcmp(pf->data_dev, SRC_DATA) != 0) {
        pf_set_err(pf, "当前系统不是标准的 TF Z4OS 布局（root=%s boot=%s apps=%s data=%s；期望 mmcblk1p1..p4）。为安全起见拒绝写入。",
                   pf->root_dev, pf->boot_dev[0] ? pf->boot_dev : "?", pf->apps_dev[0] ? pf->apps_dev : "?", pf->data_dev[0] ? pf->data_dev : "?");
        return -1;
    }

    struct stat st_src, st_dst;
    if (stat(SRC_DISK, &st_src) != 0 || !S_ISBLK(st_src.st_mode)) {
        pf_set_err(pf, "找不到源 TF 设备 %s", SRC_DISK); return -1;
    }
    if (stat(DST_DISK, &st_dst) != 0 || !S_ISBLK(st_dst.st_mode)) {
        pf_set_err(pf, "找不到目标 eMMC 设备 %s", DST_DISK); return -1;
    }
    if (st_src.st_rdev == st_dst.st_rdev) {
        pf_set_err(pf, "源设备与目标设备相同，拒绝写入"); return -1;
    }
    if (access("/sys/block/mmcblk0boot0", F_OK) != 0 || access("/sys/block/mmcblk0boot1", F_OK) != 0) {
        pf_set_err(pf, "%s 不像内置 eMMC（缺少 boot0/boot1），为安全起见拒绝写入", DST_DISK); return -1;
    }
    pf->src_sectors = block_sectors("mmcblk1");
    pf->dst_sectors = block_sectors("mmcblk0");
    if (pf->dst_sectors < Z4OS_LAYOUT_SECTORS) {
        pf_set_err(pf, "eMMC 容量不足：实际 %llu 扇区（%.2f GiB）；Z4OS 标准布局至少需要 7,733,248 扇区（3776 MiB），无法安装。",
                   (unsigned long long)pf->dst_sectors, (double)pf->dst_sectors * 512.0 / 1073741824.0);
        return -1;
    }
    if (pf->dst_sectors > 0x100000000ULL) {
        pf_set_err(pf, "eMMC 容量过大（%llu 扇区），超出本工具支持范围", (unsigned long long)pf->dst_sectors);
        return -1;
    }
    if (pf->src_sectors < Z4OS_LAYOUT_SECTORS) {
        pf_set_err(pf, "源 TF 容量不足（%llu 扇区）；无法提供 Z4OS 标准分区布局（至少需要 7,733,248 扇区）",
                   (unsigned long long)pf->src_sectors);
        return -1;
    }

    char detail[256] = "";
    if (target_has_mount(detail, sizeof detail)) {
        pf_set_err(pf, "eMMC 或其分区正被挂载（%s），拒绝写入", detail); return -1;
    }
    if (target_in_swaps(detail, sizeof detail)) {
        pf_set_err(pf, "eMMC 正被用作 swap（%s）", detail); return -1;
    }
    if (target_holders(detail, sizeof detail)) {
        pf_set_err(pf, "eMMC 正被内核其他驱动占用（holder: %s）", detail); return -1;
    }
    if (target_open_by_other(detail, sizeof detail)) {
        pf_set_err(pf, "eMMC 正被其它进程打开（%s），拒绝写入", detail); return -1;
    }

    int fd = open(SRC_DISK, O_RDONLY | O_CLOEXEC);
    if (fd < 0) { pf_set_err(pf, "无法读取源 TF 磁盘 %s: %s", SRC_DISK, strerror(errno)); return -1; }
    if (gpt_check_source_fd(fd, pf->src_sectors, pf->dst_sectors, &pf->gpt, err, sizeof err) != 0) {
        close(fd);
        pf_set_err(pf, "源 TF 的 GPT 校验失败：%s", err); return -1;
    }
    close(fd);

    int tfd = open(DST_DISK, O_RDONLY | O_CLOEXEC);
    if (tfd < 0) { pf_set_err(pf, "无法只读打开 eMMC %s: %s", DST_DISK, strerror(errno)); return -1; }
    int ro = 0;
    if (ioctl(tfd, BLKROGET, &ro) == 0 && ro != 0) {
        close(tfd);
        pf_set_err(pf, "eMMC 处于只读状态，无法写入"); return -1;
    }
    close(tfd);

    log_line("PREFLIGHT_OK src=%s sectors=%llu dst=%s sectors=%llu gpt=Z4OS-4part",
             SRC_DISK, (unsigned long long)pf->src_sectors, DST_DISK, (unsigned long long)pf->dst_sectors);
    return 0;
}

/* ------------------------------------------------------------------ small UI toolkit */

typedef struct { int x, y, w, h; } Box;

static const SDL_Color C_BG     = { 13, 17, 23, 255 };
static const SDL_Color C_SURF   = { 22, 28, 38, 255 };
static const SDL_Color C_PANEL  = { 31, 39, 52, 255 };
static const SDL_Color C_BORDER = { 52, 64, 82, 255 };
static const SDL_Color C_TXT    = { 238, 242, 248, 255 };
static const SDL_Color C_MUTED  = { 150, 162, 180, 255 };
static const SDL_Color C_DIM    = { 100, 112, 130, 255 };
static const SDL_Color C_ACC    = { 77, 163, 255, 255 };
static const SDL_Color C_GREEN  = { 57, 217, 138, 255 };
static const SDL_Color C_YELLOW = { 255, 200, 87, 255 };
static const SDL_Color C_RED    = { 255, 107, 107, 255 };
static const SDL_Color C_FOCUS  = { 28, 45, 68, 255 };

static TTF_Font *f_title, *f_h2, *f_body, *f_small;
static SDL_Renderer *g_ren;

static void set_color(SDL_Color c) { SDL_SetRenderDrawColor(g_ren, c.r, c.g, c.b, c.a); }
static void fill_box(Box b, SDL_Color c) { set_color(c); SDL_Rect r = { b.x, b.y, b.w, b.h }; SDL_RenderFillRect(g_ren, &r); }
static void frame_box(Box b, SDL_Color c, int t)
{
    fill_box((Box){ b.x, b.y, b.w, t }, c);
    fill_box((Box){ b.x, b.y + b.h - t, b.w, t }, c);
    fill_box((Box){ b.x, b.y, t, b.h }, c);
    fill_box((Box){ b.x + b.w - t, b.y, t, b.h }, c);
}
static void panel_box(Box b, SDL_Color fill, SDL_Color border, int t)
{
    fill_box(b, fill);
    frame_box(b, border, t);
}

static int text_w(TTF_Font *f, const char *s)
{
    int w = 0, h = 0;
    if (!s || !*s) return 0;
    if (TTF_SizeUTF8(f, s, &w, &h) != 0) return 0;
    return w;
}

static void text_at(TTF_Font *f, const char *s, int x, int y, SDL_Color c)
{
    if (!s || !*s) return;
    SDL_Surface *su = TTF_RenderUTF8_Blended(f, s, c);
    if (!su) return;
    SDL_Texture *tx = SDL_CreateTextureFromSurface(g_ren, su);
    if (tx) {
        SDL_Rect d = { x, y, su->w, su->h };
        SDL_RenderCopy(g_ren, tx, NULL, &d);
        SDL_DestroyTexture(tx);
    }
    SDL_FreeSurface(su);
}

static void text_center(TTF_Font *f, const char *s, int cx, int y, SDL_Color c)
{
    text_at(f, s, cx - text_w(f, s) / 2, y, c);
}
static void text_right(TTF_Font *f, const char *s, int rx, int y, SDL_Color c)
{
    text_at(f, s, rx - text_w(f, s), y, c);
}

/* UTF-8 aware wrap; draws up to maxlines, returns lines drawn. */
static int text_wrap(TTF_Font *f, const char *s, int x, int y, int maxw, int lineh, SDL_Color c, int maxlines)
{
    char line[1024];
    size_t li = 0;
    int lines = 0;
    const unsigned char *p = (const unsigned char *)s;
    while (*p && lines < maxlines) {
        if (*p == '\n') {
            line[li] = 0;
            text_at(f, line, x, y, c);
            y += lineh; lines++; li = 0; p++;
            continue;
        }
        int clen = (*p < 0x80) ? 1 : ((*p < 0xE0) ? 2 : ((*p < 0xF0) ? 3 : 4));
        if (li + (size_t)clen + 1 >= sizeof line) break;
        memcpy(line + li, p, (size_t)clen);
        line[li + (size_t)clen] = 0;
        if (li > 0 && text_w(f, line) > maxw) {
            line[li] = 0;
            text_at(f, line, x, y, c);
            y += lineh; lines++; li = 0;
            continue;
        }
        li += (size_t)clen;
        p += clen;
    }
    if (li > 0 && lines < maxlines) {
        line[li] = 0;
        text_at(f, line, x, y, c);
        lines++;
    }
    return lines;
}

/* Right-aligned footer buttons, returns start x. */
static void footer_buttons(const char *k1, const char *l1, int e1, SDL_Color c1,
                           const char *k2, const char *l2, int e2, SDL_Color c2)
{
    int kw = 28, gap = 10, pad = 30;
    int w1 = k1 ? kw + gap + text_w(f_body, l1) + pad * 2 - 14 : 0;
    int w2 = k2 ? kw + gap + text_w(f_body, l2) + pad * 2 - 14 : 0;
    int total = w1 + (w1 && w2 ? 20 : 0) + w2;
    int x = (1024 - total) / 2;
    Box b;
    if (w1) {
        b = (Box){ x, 696, w1, 44 };
        panel_box(b, e1 ? C_FOCUS : C_SURF, e1 ? c1 : C_BORDER, 2);
        Box kb = { b.x + 16, b.y + 9, 28, 26 };
        panel_box(kb, e1 ? c1 : C_BORDER, e1 ? c1 : C_BORDER, 1);
        text_at(f_small, k1, kb.x + (28 - text_w(f_small, k1)) / 2, kb.y + 4, e1 ? C_BG : C_DIM);
        text_at(f_body, l1, kb.x + 28 + 10, b.y + 9, e1 ? C_TXT : C_DIM);
        x += w1 + 20;
    }
    if (w2) {
        b = (Box){ x, 696, w2, 44 };
        panel_box(b, e2 ? C_FOCUS : C_SURF, e2 ? c2 : C_BORDER, 2);
        Box kb = { b.x + 16, b.y + 9, 28, 26 };
        panel_box(kb, e2 ? c2 : C_BORDER, e2 ? c2 : C_BORDER, 1);
        text_at(f_small, k2, kb.x + (28 - text_w(f_small, k2)) / 2, kb.y + 4, e2 ? C_BG : C_DIM);
        text_at(f_body, l2, kb.x + 28 + 10, b.y + 9, e2 ? C_TXT : C_DIM);
    }
}

static void draw_header(const char *title, const char *subtitle)
{
    fill_box((Box){ 0, 0, 1024, 768 }, C_BG);
    text_at(f_title, title, 56, 26, C_TXT);
    text_at(f_body, subtitle, 58, 84, C_MUTED);
    text_right(f_small, "Z4OS · eMMC 安装工具", 968, 44, C_DIM);
    fill_box((Box){ 56, 120, 912, 1 }, C_BORDER);
}

/* ------------------------------------------------------------------ UI model & screens */

typedef enum { MODE_PREFLIGHT, MODE_ARMING, MODE_RUNNING, MODE_SUCCESS, MODE_FAILURE, MODE_FATAL } UiMode;

typedef struct {
    UiMode mode;
    Preflight pf;
    PowerInfo power;
    int arm_percent;
    int phase;              /* 0 validate, 1 freeze, 2 write, 3 flush, 4 verify, 5 gpt */
    int percent;
    char msg[160];
    char detail[192];
    int stalled;
    int stall_sec;
    long long elapsed_ms;
    char err[768];
    char logpath[512];
} UiModel;

static const char *kPhaseNames[6] = {
    "验证系统", "冻结数据", "写入 eMMC", "刷新缓存", "整盘校验", "适配并检查 GPT"
};

static void draw_phase_chip(int idx, int phase, int done_all)
{
    int col = idx % 3, row = idx / 3;
    int x = 88 + col * 300;
    int y = 158 + row * 92;
    int complete = done_all || idx < phase;
    int active = (idx == phase) && !done_all;
    SDL_Color dot = complete ? C_GREEN : (active ? C_YELLOW : C_DIM);
    fill_box((Box){ x, y + 5, 18, 18 }, dot);
    text_at(f_body, kPhaseNames[idx], x + 30, y, (complete || active) ? C_TXT : C_MUTED);
    text_at(f_small, complete ? "完成" : (active ? "进行中" : "等待"), x + 30, y + 30,
            complete ? C_GREEN : (active ? C_YELLOW : C_DIM));
}

static void render_preflight(const UiModel *m)
{
    draw_header("写入 eMMC", "将当前 TF 系统完整克隆到内置 eMMC");
    panel_box((Box){ 56, 136, 912, 176 }, C_SURF, C_BORDER, 2);
    const char *labels[4] = { "源系统", "目标磁盘", "克隆容量", "分区布局" };
    char vals[4][256];
    snprintf(vals[0], sizeof vals[0], "TF 系统卡 %s（当前启动）", SRC_DISK);
    if (m->pf.dst_sectors == Z4OS_LAYOUT_SECTORS)
        snprintf(vals[1], sizeof vals[1], "内置 eMMC %s · 3776 MiB", DST_DISK);
    else
        snprintf(vals[1], sizeof vals[1], "内置 eMMC %s · %.2f GiB", DST_DISK,
                 (double)m->pf.dst_sectors * 512.0 / 1073741824.0);
    snprintf(vals[2], sizeof vals[2], "3,959,422,976 字节（标准布局 3776 MiB）");
    snprintf(vals[3], sizeof vals[3], "boot / system / apps / data（全部克隆）");
    for (int i = 0; i < 4; i++) {
        int y = 156 + i * 37;
        text_at(f_small, labels[i], 84, y + 2, C_MUTED);
        text_at(f_body, vals[i], 236, y - 1, C_TXT);
    }

    panel_box((Box){ 56, 322, 912, 106 }, (SDL_Color){ 34, 28, 16, 255 }, C_YELLOW, 2);
    text_at(f_h2, "eMMC 将被完整覆盖", 84, 334, C_YELLOW);
    text_at(f_body, "eMMC 内现有系统与全部数据将被替换，无法恢复。", 84, 370, C_TXT);
    text_at(f_small, "TF 系统卡不会被修改；写入/校验期间必须保持外接电源、不要拔插 TF 卡或 ROM 卡。", 84, 402, C_MUTED);

    panel_box((Box){ 56, 438, 912, 220 }, C_SURF, C_BORDER, 2);
    text_at(f_h2, "安全预检", 84, 450, C_TXT);
    int y = 488;
    int pwr_ok = m->power.present;
    const char *pwr_val = pwr_ok ? power_source_name(&m->power) : "未连接 — 请接上外接电源";
    text_at(f_small, "外接电源", 84, y, C_MUTED);
    text_at(f_body, pwr_val, 236, y - 3, pwr_ok ? C_GREEN : C_YELLOW);
    char batt[128];
    if (m->power.cap >= 0) snprintf(batt, sizeof batt, "电池 %d%%%s%s", m->power.cap,
                                    m->power.status[0] ? " · " : "", m->power.status);
    else snprintf(batt, sizeof batt, "电池状态不可用");
    text_right(f_small, batt, 940, y + 2, pwr_ok ? C_MUTED : C_YELLOW);
    y += 35;
    if (m->pf.static_ok) {
        text_at(f_small, "eMMC 状态", 84, y, C_MUTED);
        text_at(f_body, "未挂载 · 未被占用 · 非只读", 236, y - 3, C_GREEN);
        y += 35;
        text_at(f_small, "源系统", 84, y, C_MUTED);
        char s[256];
        snprintf(s, sizeof s, "TF %s · GPT 与 4 分区校验通过", SRC_DISK);
        text_at(f_body, s, 236, y - 3, C_GREEN);
        y += 35;
        text_at(f_small, "目标容量", 84, y, C_MUTED);
        if (m->pf.dst_sectors == Z4OS_LAYOUT_SECTORS)
            snprintf(s, sizeof s, "7,733,248 扇区 · 3776 MiB（标准 eMMC）");
        else
            snprintf(s, sizeof s, "%llu 扇区 · %.2f GiB（≥ 最小 3776 MiB，GPT 按实际容量适配）",
                     (unsigned long long)m->pf.dst_sectors, (double)m->pf.dst_sectors * 512.0 / 1073741824.0);
        text_at(f_body, s, 236, y - 3, C_GREEN);
    } else {
        text_at(f_small, "预检结果", 84, y, C_MUTED);
        text_at(f_body, "未通过 — 请查看错误详情", 236, y - 3, C_RED);
    }

    if (!pwr_ok) {
        text_center(f_small, "请接上外接电源（工具会自动检测）；未接电源时不能开始写入。", 512, 670, C_YELLOW);
        footer_buttons("A", "确认开始", 0, C_GREEN, "B", "返回前端", 1, C_ACC);
    } else {
        footer_buttons("A", "确认开始", 1, C_GREEN, "B", "返回前端", 1, C_ACC);
    }
}

static void render_arming(const UiModel *m)
{
    draw_header("再次确认", "写入开始后不能取消，直到整盘回读校验完成");
    panel_box((Box){ 56, 148, 912, 350 }, C_SURF, C_YELLOW, 3);
    text_center(f_title, "请按住 A 键 1.5 秒开始", 512, 180, C_TXT);
    text_center(f_body, "不要关闭电源，不要拔插 TF 系统卡 / ROM 卡", 512, 246, C_YELLOW);
    fill_box((Box){ 160, 304, 704, 24 }, C_PANEL);
    int w = 704 * m->arm_percent / 100;
    if (w > 0) fill_box((Box){ 160, 304, w, 24 }, C_YELLOW);
    char pct[32];
    snprintf(pct, sizeof pct, "%d%%", m->arm_percent);
    text_center(f_h2, pct, 512, 344, C_TXT);
    text_center(f_small, "提前松开 A 将取消并返回预检", 512, 404, C_MUTED);
    text_center(f_small, "eMMC 原内容将不可恢复；TF 卡保持不动", 512, 440, C_DIM);

    footer_buttons("B", "取消并返回", 1, C_ACC, NULL, NULL, 0, C_ACC);
}

static void render_running(const UiModel *m)
{
    draw_header("正在写入 eMMC", "全程禁止断电或拔出 TF 系统卡 / ROM 卡");
    int done_all = (m->phase >= 6);
    int phase = m->phase < 0 ? 0 : (m->phase > 5 ? 5 : m->phase);
    panel_box((Box){ 56, 134, 912, 278 }, C_SURF, C_BORDER, 2);
    for (int i = 0; i < 6; i++) draw_phase_chip(i, done_all ? 6 : phase, done_all);

    text_at(f_h2, m->msg[0] ? m->msg : "准备中…", 88, 432, C_YELLOW);
    fill_box((Box){ 88, 474, 848, 24 }, C_PANEL);
    int pct = m->percent;
    if (pct < 0) pct = 0;
    if (pct > 100) pct = 100;
    int w = 848 * pct / 100;
    if (w > 0) fill_box((Box){ 88, 474, w, 24 }, C_GREEN);
    char pb[32];
    snprintf(pb, sizeof pb, "%d%%", pct);
    text_at(f_h2, pb, 88, 514, C_TXT);
    text_at(f_small, m->detail[0] ? m->detail : " ", 190, 524, C_MUTED);

    char status[256];
    if (m->stalled) {
        snprintf(status, sizeof status, "设备仍在处理 I/O… 已 %d 秒未更新进度（这是正常的落盘等待，请勿断电）", m->stall_sec);
        text_at(f_body, status, 88, 574, C_YELLOW);
    } else {
        static const char *dots[3] = { "·", "··", "···" };
        int d = (int)((m->elapsed_ms / 350) % 3);
        snprintf(status, sizeof status, "工具运行中%s  已用 %02d:%02d", dots[d],
                 (int)(m->elapsed_ms / 60000), (int)((m->elapsed_ms / 1000) % 60));
        text_at(f_body, status, 88, 574, C_GREEN);
    }
    if (!m->power.present) {
        text_at(f_body, "⚠ 外接电源已断开！请立即重新接上（继续写入中）", 88, 610, C_RED);
    } else {
        char pwr[128];
        snprintf(pwr, sizeof pwr, "外接电源：%s%s%s", power_source_name(&m->power),
                 m->power.cap >= 0 ? " · 电池 " : "", m->power.cap >= 0 ? "" : "");
        if (m->power.cap >= 0) {
            char b[64];
            snprintf(b, sizeof b, "%d%%", m->power.cap);
            strncat(pwr, b, sizeof pwr - strlen(pwr) - 1);
        }
        text_at(f_small, pwr, 88, 616, C_MUTED);
    }
    text_at(f_small, "进度来自实际写入 / 回读字节数（不用缓存假进度，也不跳格）", 88, 654, C_DIM);
    text_at(f_small, "正在运行… 本工具写入期间不响应取消；中止/失败时不会显示成功。", 88, 678, C_DIM);
    char lp[600];
    snprintf(lp, sizeof lp, "详细日志：%s", m->logpath[0] ? m->logpath : "(未设置)");
    text_at(f_small, lp, 88, 708, C_DIM);
}

static void render_result(const UiModel *m, int success, int fatal)
{
    const char *title = success ? "写入完成" : (fatal ? "无法写入 eMMC" : "写入失败");
    const char *sub = success ? "整盘回读校验与 eMMC GPT 检查均已通过"
                    : (fatal ? "预检未通过，未对 eMMC 做任何写入" : "TF 系统卡未被修改，可继续从 TF 使用");
    SDL_Color accent = success ? C_GREEN : (fatal ? C_RED : C_YELLOW);
    draw_header(title, sub);
    panel_box((Box){ 56, 150, 912, 360 }, C_SURF, accent, 3);
    int y = 184;
    if (success) {
        const char *lines[] = {
            "当前 TF 系统已完整克隆到内置 eMMC（boot / system / apps / data）。",
            "请先关机，再拔出 TF 系统卡（BOOT / Z4OS-APPS / Z4OS-DATA 那张）。",
            "然后重新开机：系统将从内置 eMMC 启动；ROM 卡可保留。",
            "eMMC 内原有系统与数据已被覆盖；TF 卡保留可作救援盘。",
        };
        for (int i = 0; i < 4; i++) { y += text_wrap(i == 0 ? f_h2 : f_body, lines[i], 90, y, 840, i == 0 ? 38 : 34, i == 0 ? C_TXT : C_MUTED, 2) * (i == 0 ? 38 : 34); if (i == 0) y += 8; }
        fill_box((Box){ 88, 408, 848, 1 }, C_BORDER);
        text_at(f_body, "接下来：A 关机 → 拔出 TF 系统卡 → 开机从 eMMC 启动", 90, 422, C_GREEN);
        text_at(f_small, "保持 TF 卡插入时仍会优先从 TF 启动；TF 卡可继续作救援盘。", 90, 460, C_DIM);
    } else {
        const char *detail = m->err[0] ? m->err : (fatal ? "预检未通过" : "写入或校验未完成");
        y += text_wrap(f_body, detail, 90, y, 840, 34, C_TXT, 4) * 34 + 14;
        const char *hint1 = fatal ? "请确认从 TF 系统卡启动标准 Z4OS，eMMC 容量 ≥ 3776 MiB 且未被占用。"
                                  : "eMMC 可能处于未完成状态：请勿从 eMMC 启动，保持 TF 卡插入。";
        const char *hint2 = fatal ? "TF 系统卡未受影响，可继续正常使用。"
                                  : "可重新运行本工具重试：会重新完整写入并校验。";
        y += text_wrap(f_body, hint1, 90, y, 840, 34, C_YELLOW, 2) * 34;
        y += text_wrap(f_small, hint2, 90, y, 840, 30, C_MUTED, 2) * 30;
        y += 12;
        char lp[600];
        snprintf(lp, sizeof lp, "详细日志：%s", m->logpath[0] ? m->logpath : "(未设置)");
        text_at(f_small, lp, 90, y, C_DIM);
    }
    if (success) {
        footer_buttons("A", "关机", 1, C_GREEN, "B", "返回前端", 1, C_ACC);
    } else {
        footer_buttons("A", "重新检查", 1, C_ACC, "B", "返回前端", 1, C_ACC);
    }
    (void)title;
}

static void render_model(const UiModel *m)
{
    switch (m->mode) {
    case MODE_PREFLIGHT: render_preflight(m); break;
    case MODE_ARMING: render_arming(m); break;
    case MODE_RUNNING: render_running(m); break;
    case MODE_SUCCESS: render_result(m, 1, 0); break;
    case MODE_FAILURE: render_result(m, 0, 0); break;
    case MODE_FATAL: render_result(m, 0, 1); break;
    }
}

/* ------------------------------------------------------------------ install child messages */

typedef struct {
    int phase;
    int percent;
    char msg[160];
    char detail[192];
    int done;
    int ok;
    char err[768];
} InstallMsg;

static int msg_write(int fd, const InstallMsg *m)
{
    const uint8_t *p = (const uint8_t *)m;
    size_t left = sizeof *m;
    while (left) {
        ssize_t n = write(fd, p, left);
        if (n < 0) { if (errno == EINTR) continue; return -1; }
        if (n == 0) return -1;
        p += (size_t)n; left -= (size_t)n;
    }
    return 0;
}

static void child_progress(int wfd, int phase, int percent, const char *msg, const char *detail)
{
    InstallMsg m;
    memset(&m, 0, sizeof m);
    m.phase = phase; m.percent = percent;
    snprintf(m.msg, sizeof m.msg, "%s", msg ? msg : "");
    snprintf(m.detail, sizeof m.detail, "%s", detail ? detail : "");
    if (msg_write(wfd, &m) != 0) { /* parent gone; abort via PDEATHSIG anyway */ }
    log_line("PHASE=%d PERCENT=%d %s%s%s", phase, percent, msg ? msg : "",
             (detail && detail[0]) ? " | " : "", detail ? detail : "");
}

/* ------------------------------------------------------------------ freeze/thaw */

static int freeze_path(const char *mp)
{
    int fd = open(mp, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) { log_line("freeze open %s: %s", mp, strerror(errno)); return -1; }
    int r = ioctl(fd, FIFREEZE, 0);
    int e = errno;
    close(fd);
    if (r != 0) errno = e;
    return r;
}

static int thaw_path(const char *mp)
{
    int fd = open(mp, O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) { log_line("thaw open %s: %s", mp, strerror(errno)); return -1; }
    int r = ioctl(fd, FITHAW, 0);
    int e = errno;
    close(fd);
    if (r != 0) errno = e;
    return r;
}

static int child_restore(int *boot_ro, int *data_frozen, int *apps_frozen)
{
    int ok = 1;
    if (*boot_ro) {
        if (system("/bin/mount -o remount,rw /boot >/dev/null 2>&1") != 0) {
            usleep(200000);
            if (system("/bin/mount -o remount,rw /boot >/dev/null 2>&1") != 0) {
                log_line("ERROR: remount /boot rw failed: %s", strerror(errno)); ok = 0;
            }
        }
        *boot_ro = 0;
    }
    if (*apps_frozen) {
        if (thaw_path("/apps") != 0) {
            log_line("WARN: thaw /apps failed: %s; retrying", strerror(errno));
            usleep(200000);
            if (thaw_path("/apps") != 0) { log_line("ERROR: thaw /apps failed: %s", strerror(errno)); ok = 0; }
        }
        *apps_frozen = 0;
    }
    if (*data_frozen) {
        if (thaw_path("/data") != 0) {
            log_line("WARN: thaw /data failed: %s; retrying", strerror(errno));
            usleep(200000);
            if (thaw_path("/data") != 0) { log_line("ERROR: thaw /data failed: %s", strerror(errno)); ok = 0; }
        }
        *data_frozen = 0;
    }
    sync();
    return ok;
}

/* ------------------------------------------------------------------ IO helpers */

static int pread_full(int fd, void *buf, size_t len, uint64_t off)
{
    uint8_t *p = (uint8_t *)buf;
    while (len) {
        ssize_t n = pread(fd, p, len, (off_t)off);
        if (n < 0) { if (errno == EINTR) continue; return -1; }
        if (n == 0) { errno = EIO; return -1; }
        p += (size_t)n; off += (uint64_t)n; len -= (size_t)n;
    }
    return 0;
}

static int pwrite_full(int fd, const void *buf, size_t len, uint64_t off)
{
    const uint8_t *p = (const uint8_t *)buf;
    while (len) {
        ssize_t n = pwrite(fd, p, len, (off_t)off);
        if (n < 0) { if (errno == EINTR) continue; return -1; }
        if (n == 0) { errno = EIO; return -1; }
        p += (size_t)n; off += (uint64_t)n; len -= (size_t)n;
    }
    return 0;
}

static void make_detail(char *out, size_t n, const char *verb, uint64_t done, long long elapsed_ms)
{
    double sec = elapsed_ms > 0 ? (double)elapsed_ms / 1000.0 : 0.001;
    double mbps = ((double)done / 1048576.0) / sec;
    snprintf(out, n, "%s %.2f / %.2f GiB · %.1f MB/s", verb,
             (double)done / 1073741824.0, (double)Z4OS_COPY_BYTES / 1073741824.0, mbps);
}

/* ------------------------------------------------------------------ installer child */

static volatile sig_atomic_t g_child_abort;
static void child_signal(int sig) { (void)sig; g_child_abort = 1; }

/* Runs in the forked child. Returns exit status; caller _exit()s. */
static int run_install_child(int wfd)
{
    int rc = 1;
    int dst = -1, src = -1;
    uint8_t *buf = NULL, *buf2 = NULL;
    int boot_ro = 0, data_frozen = 0, apps_frozen = 0;
    uint64_t target_sectors = 0;
    char err[768] = "";
    int phase = 0;
    int last_log_pct = -1;

    prctl(PR_SET_PDEATHSIG, SIGTERM);
    if (getppid() == 1) return 1;
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = child_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    /* Reopen the log in append mode: parent/child share the same path but must
     * not share a stdio buffer across fork. */
    if (g_log && g_log != stderr) fclose(g_log);
    g_log = fopen(g_log_path, "a");
    if (!g_log) g_log = stderr;
    g_child_abort = 0;

    log_line("INSTALL_CHILD start pid=%d ppid=%d", (int)getpid(), (int)getppid());

#define FAIL(...) do { snprintf(err, sizeof err, __VA_ARGS__); goto fail; } while (0)

    phase = 0;
    child_progress(wfd, 0, 0, "验证系统与目标…", "复查源 TF、eMMC 占用与 GPT");
    Preflight pf;
    if (preflight_static(&pf) != 0) FAIL("%s", pf.err);
    {
        PowerInfo pw;
        power_read(&pw);
        if (!pw.present) FAIL("外接电源未连接（请接上电源适配器后再试）");
    }
    if (g_child_abort) FAIL("已中止（收到终止信号）");
    child_progress(wfd, 0, 100, "系统与目标校验通过", "准备冻结源数据");

    /* Exclusive target open: kernel-level guarantee nobody else mounts/uses it. */
    dst = open(DST_DISK, O_RDWR | O_EXCL | O_CLOEXEC);
    if (dst < 0) {
        if (errno == EBUSY) FAIL("eMMC 正被占用（挂载或其它进程使用中），拒绝写入");
        FAIL("无法独占打开 eMMC %s（%s），拒绝写入", DST_DISK, strerror(errno));
    }
    {
        uint64_t dsz = 0;
        if (ioctl(dst, BLKGETSIZE64, &dsz) != 0 || dsz % 512 != 0 || dsz < Z4OS_COPY_BYTES)
            FAIL("eMMC 容量校验失败（读到 %llu 字节，至少需要 %llu 字节 / 7,733,248 扇区）",
                 (unsigned long long)dsz, (unsigned long long)Z4OS_COPY_BYTES);
        target_sectors = dsz / 512;
        log_line("INSTALL_CHILD target=%s sectors=%llu (layout=%llu)", DST_DISK,
                 (unsigned long long)target_sectors, (unsigned long long)Z4OS_LAYOUT_SECTORS);
        int ro = 0;
        if (ioctl(dst, BLKROGET, &ro) == 0 && ro != 0) FAIL("eMMC 处于只读状态，无法写入");
    }
    src = open(SRC_DISK, O_RDONLY | O_CLOEXEC);
    if (src < 0) FAIL("无法打开源 TF 磁盘 %s: %s", SRC_DISK, strerror(errno));
    {
        uint64_t ssz = 0;
        if (ioctl(src, BLKGETSIZE64, &ssz) != 0 || ssz / 512 != pf.src_sectors)
            FAIL("源 TF 容量在启动后发生变化，拒绝写入");
    }

    phase = 1;
    child_progress(wfd, 1, 0, "冻结源数据…", "sync + FIFREEZE /data、/apps；/boot 只读");
    sync();
    if (freeze_path("/data") != 0) FAIL("冻结 /data 失败: %s（未写入 eMMC）", strerror(errno));
    data_frozen = 1;
    if (freeze_path("/apps") != 0) FAIL("冻结 /apps 失败: %s（未写入 eMMC）", strerror(errno));
    apps_frozen = 1;
    if (system("/bin/mount -o remount,ro /boot >/dev/null 2>&1") == 0) {
        boot_ro = 1;
    } else {
        log_line("WARN: /boot remount ro failed; relying on sync + no writers");
    }
    sync();
    if (g_child_abort) FAIL("已中止（收到终止信号，未写入 eMMC）");
    child_progress(wfd, 1, 100, "源数据已冻结", "写入与校验期间 TF 数据保持不变");

    phase = 2;
    buf = (uint8_t *)malloc((size_t)IO_CHUNK);
    buf2 = (uint8_t *)malloc((size_t)IO_CHUNK);
    if (!buf || !buf2) FAIL("内存不足，无法分配 IO 缓冲区");
    (void)posix_fadvise(src, 0, 0, POSIX_FADV_SEQUENTIAL);
    (void)posix_fadvise(dst, 0, 0, POSIX_FADV_SEQUENTIAL);

    {
        uint64_t off = 0;
        long long t0 = now_ms();
        char detail[192];
        child_progress(wfd, 2, 0, "正在写入 eMMC…", "0.00 / 3.69 GiB");
        while (off < Z4OS_COPY_BYTES) {
            if (g_child_abort) FAIL("已中止（收到终止信号），eMMC 可能未写完；请保持 TF 卡并重新运行本工具");
            size_t n = (size_t)((Z4OS_COPY_BYTES - off < IO_CHUNK) ? (Z4OS_COPY_BYTES - off) : IO_CHUNK);
            if (pread_full(src, buf, n, off) != 0)
                FAIL("读取 TF 失败（偏移 0x%llx）: %s", (unsigned long long)off, strerror(errno));
            if (pwrite_full(dst, buf, n, off) != 0)
                FAIL("写入 eMMC 失败（偏移 0x%llx）: %s", (unsigned long long)off, strerror(errno));
            off += n;
            int pct = (int)((off * 100ULL) / Z4OS_COPY_BYTES);
            make_detail(detail, sizeof detail, "已写", off, now_ms() - t0);
            child_progress(wfd, 2, pct, "正在写入 eMMC…", detail);
            if (pct / 10 != last_log_pct / 10) {
                last_log_pct = pct;
                log_line("WRITE_PROGRESS %d%% (%llu / %llu bytes)", pct,
                         (unsigned long long)off, (unsigned long long)Z4OS_COPY_BYTES);
            }
        }
        log_line("COPY_DONE bytes=%llu elapsed_ms=%lld", (unsigned long long)off, now_ms() - t0);
    }

    phase = 3;
    child_progress(wfd, 3, 0, "刷新 eMMC 缓存…", "fsync + 丢弃块设备缓存，确保回读来自 eMMC 介质");
    if (fsync(dst) != 0) FAIL("fsync eMMC 失败: %s", strerror(errno));
    sync();
    if (ioctl(dst, BLKFLSBUF, 0) != 0) FAIL("目标块设备缓存失效失败（BLKFLSBUF）: %s；无法保证回读来自介质", strerror(errno));
    child_progress(wfd, 3, 100, "缓存已刷新", "开始整盘回读校验");

    phase = 4;
    {
        uint64_t off = 0;
        long long t0 = now_ms();
        char detail[192];
        child_progress(wfd, 4, 0, "整盘回读校验…", "0.00 / 3.69 GiB");
        while (off < Z4OS_COPY_BYTES) {
            if (g_child_abort) FAIL("已中止（整盘校验阶段停止）；eMMC 可能未通过校验，请保持 TF 卡并重新运行本工具");
            size_t n = (size_t)((Z4OS_COPY_BYTES - off < IO_CHUNK) ? (Z4OS_COPY_BYTES - off) : IO_CHUNK);
            if (pread_full(src, buf, n, off) != 0)
                FAIL("校验时读取 TF 失败（偏移 0x%llx）: %s", (unsigned long long)off, strerror(errno));
            if (pread_full(dst, buf2, n, off) != 0)
                FAIL("校验时读取 eMMC 失败（偏移 0x%llx）: %s", (unsigned long long)off, strerror(errno));
            if (memcmp(buf, buf2, n) != 0) {
                size_t di = 0;
                while (di < n && buf[di] == buf2[di]) di++;
                uint64_t bad = off + (uint64_t)di;
                FAIL("整盘回读校验失败：偏移 0x%llx（扇区 %llu）处不一致（eMMC 与 TF 不同）",
                     (unsigned long long)bad, (unsigned long long)(bad / 512));
            }
            off += n;
            int pct = (int)((off * 100ULL) / Z4OS_COPY_BYTES);
            make_detail(detail, sizeof detail, "已核对", off, now_ms() - t0);
            child_progress(wfd, 4, pct, "整盘回读校验…", detail);
            if (pct / 10 != last_log_pct / 10) {
                last_log_pct = pct;
                log_line("VERIFY_PROGRESS %d%% (%llu / %llu bytes)", pct,
                         (unsigned long long)off, (unsigned long long)Z4OS_COPY_BYTES);
            }
        }
        log_line("VERIFY_DONE bytes=%llu elapsed_ms=%lld", (unsigned long long)off, now_ms() - t0);
        child_progress(wfd, 4, 100, "整盘回读校验通过", "3,959,422,976 字节逐字节一致");
    }

    phase = 5;
    child_progress(wfd, 5, 0, "适配并检查 GPT…", "保留 entries / 分区 GUID / 磁盘 GUID / MBR 引导区，仅改 eMMC 尺寸相关字段");
    if (gpt_build_target_fd(dst, &pf.gpt, target_sectors, err, sizeof err) != 0) goto fail;
    if (fsync(dst) != 0) FAIL("fsync 目标 GPT 失败: %s", strerror(errno));
    sync();
    if (ioctl(dst, BLKFLSBUF, 0) != 0) FAIL("目标块设备缓存失效失败（GPT 回读前）: %s", strerror(errno));
    if (gpt_check_target_fd(dst, target_sectors, &pf.gpt, err, sizeof err) != 0) goto fail;
    child_progress(wfd, 5, 100, "eMMC GPT 校验通过", "写入与校验全部完成");

    if (g_child_abort) FAIL("已中止（完成前收到终止信号）；请保持 TF 卡并重新运行本工具");
    if (!child_restore(&boot_ro, &data_frozen, &apps_frozen))
        FAIL("写入与校验已完成，但源分区解冻 / 恢复 /boot 可写失败；请立即重启（TF 卡仍是救援盘）");

    free(buf); free(buf2); buf = buf2 = NULL;
    if (dst >= 0) close(dst);
    if (src >= 0) close(src);
    log_line("INSTALL_SUCCESS");
    {
        InstallMsg m;
        memset(&m, 0, sizeof m);
        m.phase = 6; m.percent = 100; m.done = 1; m.ok = 1;
        snprintf(m.msg, sizeof m.msg, "写入并校验完成");
        msg_write(wfd, &m);
    }
    rc = 0;
    goto out;

fail:
    {
        int saved = errno;
        /* Always thaw / remount rw even on failure/abort. */
        if (!child_restore(&boot_ro, &data_frozen, &apps_frozen))
            log_line("ERROR: restore after failure also failed (reboot recommended)");
        if (!err[0]) snprintf(err, sizeof err, "安装失败（errno=%d: %s）", saved, strerror(saved));
        log_line("INSTALL_FAIL: %s", err);
        {
            InstallMsg m;
            memset(&m, 0, sizeof m);
            m.phase = phase; m.percent = 0; m.done = 1; m.ok = 0;
            snprintf(m.msg, sizeof m.msg, "写入失败");
            snprintf(m.err, sizeof m.err, "%s", err);
            msg_write(wfd, &m);
        }
    }

out:
    if (buf) free(buf);
    if (buf2) free(buf2);
    if (dst >= 0) close(dst);
    if (src >= 0) close(src);
    return rc;
#undef FAIL
}

/* ------------------------------------------------------------------ input (gamepad evdev) */

typedef struct {
    int fd;
    int a, b;
} Input;

static void input_open(Input *in)
{
    memset(in, 0, sizeof *in);
    in->fd = open(GAMEPAD_DEV, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (in->fd < 0) in->fd = open(FALLBACK_PAD_DEV, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    log_line("input: %s fd=%d", in->fd >= 0 ? "opened" : "UNAVAILABLE", in->fd);
}

static void input_close(Input *in)
{
    if (in->fd >= 0) close(in->fd);
    in->fd = -1;
}

static void input_pump(Input *in, int *a_press, int *b_press)
{
    *a_press = 0; *b_press = 0;
    if (in->fd < 0) return;
    struct input_event ev[32];
    ssize_t n;
    while ((n = read(in->fd, ev, sizeof ev)) > 0) {
        int cnt = (int)(n / (ssize_t)sizeof(ev[0]));
        for (int i = 0; i < cnt; i++) {
            if (ev[i].type != EV_KEY) continue;
            int down = ev[i].value != 0;
            if (ev[i].code == KEY_A_CODE) {
                if (ev[i].value == 1 && !in->a) *a_press = 1;
                in->a = down;
            } else if (ev[i].code == KEY_B_CODE) {
                if (ev[i].value == 1 && !in->b) *b_press = 1;
                in->b = down;
            }
        }
    }
}

/* ------------------------------------------------------------------ lock */

#define LOCK_DIR "/tmp/z4os-emmc-install.lock"

static int lock_acquire(char *err, size_t errsz)
{
    for (int attempt = 0; attempt < 2; attempt++) {
        if (mkdir(LOCK_DIR, 0700) == 0) {
            char p[128];
            snprintf(p, sizeof p, "%s/pid", LOCK_DIR);
            FILE *f = fopen(p, "w");
            if (f) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }
            log_line("LOCK acquired pid=%d", (int)getpid());
            return 0;
        }
        char p[128];
        snprintf(p, sizeof p, "%s/pid", LOCK_DIR);
        int pid = -1;
        FILE *f = fopen(p, "r");
        if (f) { if (fscanf(f, "%d", &pid) != 1) pid = -1; fclose(f); }
        if (pid > 1 && kill(pid, 0) == 0) {
            snprintf(err, errsz, "另一个写入 eMMC 的工具正在运行（pid %d）；请等它结束或重启设备后再试。", pid);
            log_line("LOCK busy pid=%d", pid);
            return -1;
        }
        unlink(p);
        rmdir(LOCK_DIR);
        log_line("LOCK stale removed pid=%d", pid);
    }
    snprintf(err, errsz, "无法获取安装锁（%s）", LOCK_DIR);
    return -1;
}

static void lock_release(void)
{
    char p[128];
    snprintf(p, sizeof p, "%s/pid", LOCK_DIR);
    int pid = -1;
    FILE *f = fopen(p, "r");
    if (f) { if (fscanf(f, "%d", &pid) != 1) pid = -1; fclose(f); }
    if (pid == (int)getpid()) {
        unlink(p);
        rmdir(LOCK_DIR);
        log_line("LOCK released pid=%d", (int)getpid());
    }
}

/* Best-effort fallback used by parent if the child exits abnormally. */
static void emergency_thaw(void)
{
    (void)system("/usr/sbin/fsfreeze --unfreeze /data >/dev/null 2>&1");
    (void)system("/usr/sbin/fsfreeze --unfreeze /apps >/dev/null 2>&1");
    (void)system("/bin/mount -o remount,rw /boot >/dev/null 2>&1");
    sync();
    log_line("EMERGENCY_THAW attempted");
}

/* ------------------------------------------------------------------ fonts */

static int load_fonts(void)
{
    const char *cands[] = {
        "/data/fonts/ui.ttf", "/data/fonts/ui.ttc",
        "/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf", NULL
    };
    const char *path = NULL;
    for (int i = 0; cands[i]; i++) if (access(cands[i], R_OK) == 0) { path = cands[i]; break; }
    if (!path) { log_line("FONT: no usable CJK font found"); return -1; }
    f_title = TTF_OpenFontIndex(path, 42, 0);
    f_h2 = TTF_OpenFontIndex(path, 26, 0);
    f_body = TTF_OpenFontIndex(path, 21, 0);
    f_small = TTF_OpenFontIndex(path, 18, 0);
    if (!f_title || !f_h2 || !f_body || !f_small) {
        log_line("FONT: open %s failed: %s", path, TTF_GetError());
        return -1;
    }
    log_line("FONT: %s", path);
    return 0;
}

static void free_fonts(void)
{
    if (f_title) TTF_CloseFont(f_title);
    if (f_h2) TTF_CloseFont(f_h2);
    if (f_body) TTF_CloseFont(f_body);
    if (f_small) TTF_CloseFont(f_small);
    f_title = f_h2 = f_body = f_small = NULL;
}

/* ------------------------------------------------------------------ preview (BMP, no DRM) */

static void preview_logpath(UiModel *m)
{
    snprintf(m->logpath, sizeof m->logpath, "/media/roms/APPS/Z4OS-EMMC-Install/emmc-install.log");
}

static int preview_render(SDL_Surface *su, const char *dir, const char *name, const UiModel *m)
{
    render_model(m);
    SDL_RenderPresent(g_ren);
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (SDL_SaveBMP(su, path) != 0) { log_line("preview save %s failed: %s", path, SDL_GetError()); return -1; }
    log_line("PREVIEW_SAVED %s", path);
    return 0;
}

static int run_preview(const char *dir)
{
    /* No video subsystem needed: render to an in-memory surface with the SDL
     * software renderer (Buildroot SDL2 has no dummy video driver). */
    setenv("SDL_VIDEODRIVER", "dummy", 1);
    if (SDL_Init(0) != 0) { fprintf(stderr, "SDL_Init: %s\n", SDL_GetError()); return 1; }
    if (TTF_Init() != 0) { fprintf(stderr, "TTF_Init: %s\n", TTF_GetError()); return 1; }
    if (load_fonts() != 0) return 1;
    mkdir(dir, 0755);
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, 1024, 768, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!su) { fprintf(stderr, "surface: %s\n", SDL_GetError()); return 1; }
    g_ren = SDL_CreateSoftwareRenderer(su);
    if (!g_ren) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); return 1; }

    UiModel m;
    memset(&m, 0, sizeof m);
    preview_logpath(&m);
    m.pf.static_ok = 1;
    m.pf.src_sectors = 60698624;
    m.pf.dst_sectors = Z4OS_LAYOUT_SECTORS;
    snprintf(m.pf.root_dev, sizeof m.pf.root_dev, "%s", SRC_ROOT);
    m.power = (PowerInfo){ .ac = 1, .usb = 0, .cap = 82, .present = 1, .status = "Charging" };
    m.mode = MODE_PREFLIGHT;
    preview_render(su, dir, "01-preflight-ok.bmp", &m);

    /* Generality: a larger eMMC (e.g. 64 GB class, 124,735,488 sectors) */
    m.pf.dst_sectors = 124735488ULL;
    preview_render(su, dir, "01b-preflight-ok-large-emmc.bmp", &m);
    m.pf.dst_sectors = Z4OS_LAYOUT_SECTORS;

    m.power = (PowerInfo){ .ac = 0, .usb = 0, .cap = 25, .present = 0, .status = "Discharging" };
    preview_render(su, dir, "02-preflight-nopower.bmp", &m);

    m.power = (PowerInfo){ .ac = 1, .usb = 0, .cap = 82, .present = 1, .status = "Charging" };
    m.mode = MODE_ARMING; m.arm_percent = 62;
    preview_render(su, dir, "03-arming.bmp", &m);

    m.mode = MODE_RUNNING; m.phase = 2; m.percent = 46; m.elapsed_ms = 88000; m.stalled = 0;
    snprintf(m.msg, sizeof m.msg, "正在写入 eMMC…");
    snprintf(m.detail, sizeof m.detail, "已写 1.70 / 3.69 GiB · 19.8 MB/s");
    preview_render(su, dir, "04-writing.bmp", &m);

    m.elapsed_ms = 94000; m.stalled = 1; m.stall_sec = 6; m.phase = 2; m.percent = 46;
    snprintf(m.msg, sizeof m.msg, "正在写入 eMMC…");
    preview_render(su, dir, "05-writing-stall.bmp", &m);

    m.phase = 3; m.percent = 100; m.elapsed_ms = 95000; m.stalled = 1; m.stall_sec = 5;
    snprintf(m.msg, sizeof m.msg, "刷新 eMMC 缓存…");
    snprintf(m.detail, sizeof m.detail, "fsync + 丢弃块设备缓存，确保回读来自 eMMC 介质");
    preview_render(su, dir, "06-flushing-stall.bmp", &m);

    m.phase = 4; m.percent = 63; m.elapsed_ms = 28000; m.stalled = 0;
    snprintf(m.msg, sizeof m.msg, "整盘回读校验…");
    snprintf(m.detail, sizeof m.detail, "已核对 2.32 / 3.69 GiB · 84.0 MB/s");
    preview_render(su, dir, "07-verifying.bmp", &m);

    m.mode = MODE_FAILURE;
    snprintf(m.err, sizeof m.err, "整盘回读校验失败：偏移 0x5a3c1000（扇区 3690368）处不一致（eMMC 与 TF 不同）");
    preview_render(su, dir, "08-failure.bmp", &m);

    m.mode = MODE_FATAL;
    snprintf(m.err, sizeof m.err, "当前系统是从内置 eMMC 启动的（root=/dev/mmcblk0p2），不能再写 eMMC。请插入 TF 系统卡并从 TF 启动后运行本工具。");
    preview_render(su, dir, "09-fatal.bmp", &m);

    m.mode = MODE_SUCCESS; m.err[0] = 0;
    preview_render(su, dir, "10-success.bmp", &m);

    SDL_DestroyRenderer(g_ren); g_ren = NULL;
    SDL_FreeSurface(su);
    free_fonts();
    TTF_Quit();
    SDL_Quit();
    printf("PREVIEW_DONE %s\n", dir);
    return 0;
}

/* ------------------------------------------------------------------ --check */

static int run_check(void)
{
    Preflight pf;
    int ok = preflight_static(&pf) == 0;
    PowerInfo pw;
    power_read(&pw);
    printf("Z4OS eMMC installer --check\n");
    printf("root=%s boot=%s apps=%s data=%s\n", pf.root_dev[0] ? pf.root_dev : "?",
           pf.boot_dev[0] ? pf.boot_dev : "?", pf.apps_dev[0] ? pf.apps_dev : "?", pf.data_dev[0] ? pf.data_dev : "?");
    printf("source=%s sectors=%llu copy_bytes=%llu\n", SRC_DISK, (unsigned long long)pf.src_sectors, (unsigned long long)Z4OS_COPY_BYTES);
    printf("target=%s sectors=%llu expected=%llu\n", DST_DISK, (unsigned long long)pf.dst_sectors, (unsigned long long)Z4OS_LAYOUT_SECTORS);
    if (ok) {
        printf("gpt=OK partitions=boot,system,apps,data entries=%u entry_size=%u crc=%08x\n",
               pf.gpt.entries_count, pf.gpt.entry_size, pf.gpt.entries_crc);
        printf("target_idle=OK unmounted=true open_by_others=false holders=empty\n");
        printf("source_gpt_backup=OK primary==backup entries\n");
    } else {
        printf("error=%s\n", pf.err);
    }
    printf("power: ac=%d usb=%d present=%d battery=%d%% status=%s\n", pw.ac, pw.usb, pw.present, pw.cap, pw.status);
    if (!ok) { printf("RESULT=FAIL\n"); return 1; }
    if (!pw.present) { printf("RESULT=NEED_POWER\n"); return 2; }
    printf("RESULT=READY\n");
    return 0;
}

/* ------------------------------------------------------------------ interactive UI */

static volatile sig_atomic_t g_sig;
static void parent_signal(int sig) { (void)sig; g_sig = 1; }

static int start_child(int *rfd_out, pid_t *pid_out)
{
    int pfd[2];
    if (pipe(pfd) != 0) { log_line("pipe failed: %s", strerror(errno)); return -1; }
    fflush(NULL);
    pid_t pid = fork();
    if (pid < 0) { log_line("fork failed: %s", strerror(errno)); close(pfd[0]); close(pfd[1]); return -1; }
    if (pid == 0) {
        close(pfd[0]);
        int rc = run_install_child(pfd[1]);
        close(pfd[1]);
        _exit(rc);
    }
    close(pfd[1]);
    int fl = fcntl(pfd[0], F_GETFL, 0);
    if (fl >= 0) (void)fcntl(pfd[0], F_SETFL, fl | O_NONBLOCK);
    *rfd_out = pfd[0];
    *pid_out = pid;
    log_line("UI: child spawned pid=%d", (int)pid);
    return 0;
}

static int do_poweroff(void)
{
    log_line("POWEROFF requested");
    sync();
    int rc = system("systemctl poweroff >/dev/null 2>&1");
    if (rc != 0) rc = system("poweroff >/dev/null 2>&1");
    if (rc != 0) {
        log_line("POWEROFF failed rc=%d", rc);
        return -1;
    }
    return 0;
}

static int run_ui(void)
{
    if (g_log_path[0]) g_log = fopen(g_log_path, "a");
    if (!g_log) g_log = stderr;
    log_line("=== Z4OS eMMC install UI start pid=%d ===", (int)getpid());

    UiModel m;
    memset(&m, 0, sizeof m);
    preview_logpath(&m);
    snprintf(m.logpath, sizeof m.logpath, "%s", g_log_path[0] ? g_log_path : "/tmp/z4os-emmc-install.log");

    char lerr[256] = "";
    int lock_ok = lock_acquire(lerr, sizeof lerr) == 0;
    int have_lock = lock_ok;
    const char *shot_path = getenv("Z4OS_EMMC_SHOT");
    int shot_done = 0;
    preflight_static(&m.pf);
    power_read(&m.power);
    if (!m.pf.static_ok) {
        m.mode = MODE_FATAL;
        snprintf(m.err, sizeof m.err, "%s", m.pf.err);
    } else {
        m.mode = MODE_PREFLIGHT;
    }
    if (!lock_ok) {
        m.mode = MODE_FATAL;
        snprintf(m.err, sizeof m.err, "%s", lerr);
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) { log_line("SDL_Init: %s", SDL_GetError()); if (g_log != stderr) fclose(g_log); return 1; }
    if (TTF_Init() != 0) { log_line("TTF_Init: %s", TTF_GetError()); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    if (load_fonts() != 0) {
        log_line("FATAL: no font; cannot show UI");
        TTF_Quit(); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    SDL_Window *win = SDL_CreateWindow("z4os-emmc-install", 0, 0, 1024, 768,
                                       SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    if (!win) { log_line("SDL_CreateWindow: %s", SDL_GetError()); free_fonts(); TTF_Quit(); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    g_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_ren) g_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!g_ren) { log_line("SDL_CreateRenderer: %s", SDL_GetError()); SDL_DestroyWindow(win); free_fonts(); TTF_Quit(); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    SDL_ShowCursor(SDL_DISABLE);

    Input in;
    input_open(&in);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = parent_signal;
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);

    pid_t child = -1;
    int rfd = -1;
    int child_done = 0;
    InstallMsg latest;
    memset(&latest, 0, sizeof latest);
    long long last_power = 0, last_msg_ms = 0, run_start = 0;
    long long arm_start = 0;
    int arm_need_release = 0;
    int quit = 0, exit_code = 0;
    int got_a = 0, got_b = 0;

    while (!g_sig && !quit) {
        long long now = now_ms();
        SDL_Event e;
        while (SDL_PollEvent(&e)) { /* ignore window/keyboard events; gamepad is evdev */ }
        input_pump(&in, &got_a, &got_b);
        if (now - last_power >= 300) {
            power_read(&m.power);
            last_power = now;
        }

        if (m.mode == MODE_RUNNING) {
            if (rfd >= 0) {
                InstallMsg msg;
                ssize_t n;
                while ((n = read(rfd, &msg, sizeof msg)) == (ssize_t)sizeof msg) {
                    latest = msg;
                    last_msg_ms = now_ms();
                    if (msg.done) child_done = 1;
                }
                if (latest.msg[0] || latest.done) {
                    m.phase = latest.phase;
                    m.percent = latest.percent;
                    if (latest.msg[0]) snprintf(m.msg, sizeof m.msg, "%s", latest.msg);
                    if (latest.detail[0]) snprintf(m.detail, sizeof m.detail, "%s", latest.detail);
                }
            }
            m.elapsed_ms = now - run_start;
            long long age = now - last_msg_ms;
            m.stalled = (age > 3000 && m.phase >= 2 && m.phase <= 5);
            m.stall_sec = (int)(age / 1000);

            if (child_done || (child > 0 && waitpid(child, NULL, WNOHANG) == child)) {
                int st = 0;
                if (child_done) { waitpid(child, &st, 0); }
                else {
                    /* Child died without sending a final message. */
                    waitpid(child, &st, 0);
                    latest.done = 1; latest.ok = 0;
                    snprintf(latest.err, sizeof latest.err, "安装进程异常退出（状态 %d）；eMMC 可能未写完，请保持 TF 卡并重新运行本工具。", st);
                }
                if (rfd >= 0) { close(rfd); rfd = -1; }
                child = -1;
                emergency_thaw();
                m.err[0] = 0;
                if (latest.ok) {
                    m.mode = MODE_SUCCESS;
                    log_line("UI: install SUCCESS");
                } else {
                    m.mode = MODE_FAILURE;
                    snprintf(m.err, sizeof m.err, "%s", latest.err[0] ? latest.err : "写入或校验未完成");
                    log_line("UI: install FAILURE: %s", m.err);
                }
                child_done = 0;
            }
        } else if (m.mode == MODE_PREFLIGHT) {
            if (got_b) { quit = 1; }
            else if (got_a && m.pf.static_ok && m.power.present) {
                m.mode = MODE_ARMING;
                arm_start = 0; m.arm_percent = 0;
                arm_need_release = in.a;
            }
        } else if (m.mode == MODE_ARMING) {
            if (got_b) { m.mode = MODE_PREFLIGHT; arm_start = 0; m.arm_percent = 0; }
            else if (!in.a) {
                arm_need_release = 0;
                if (arm_start) { arm_start = 0; m.arm_percent = 0; m.mode = MODE_PREFLIGHT; }
            } else if (!arm_need_release) {
                if (!arm_start) arm_start = now;
                long long held = now - arm_start;
                int pct = (int)(held * 100 / HOLD_MS);
                if (pct > 100) pct = 100;
                m.arm_percent = pct;
                if (pct >= 100) {
                    /* Final rechecks right before spawning the writer. */
                    power_read(&m.power);
                    if (!m.power.present) {
                        snprintf(m.err, sizeof m.err, "外接电源已断开，已取消开始；请接上电源后重试。");
                        m.mode = MODE_PREFLIGHT;
                        arm_start = 0; m.arm_percent = 0;
                    } else {
                        memset(&latest, 0, sizeof latest);
                        m.phase = 0; m.percent = 0; m.msg[0] = 0; m.detail[0] = 0;
                        m.err[0] = 0; m.elapsed_ms = 0; m.stalled = 0; m.stall_sec = 0;
                        if (start_child(&rfd, &child) != 0) {
                            m.mode = MODE_FAILURE;
                            snprintf(m.err, sizeof m.err, "无法启动安装子进程：%s", strerror(errno));
                        } else {
                            m.mode = MODE_RUNNING;
                            run_start = now;
                            last_msg_ms = now;
                        }
                        arm_start = 0; m.arm_percent = 0;
                    }
                }
            }
        } else if (m.mode == MODE_SUCCESS) {
            if (got_a) {
                if (do_poweroff() != 0) {
                    m.mode = MODE_FAILURE;
                    snprintf(m.err, sizeof m.err, "关机命令执行失败；请手动长按电源键关机，然后拔出 TF 系统卡并从 eMMC 启动。");
                } else {
                    sleep(2);
                    quit = 1;
                }
            } else if (got_b) { quit = 1; }
        } else if (m.mode == MODE_FAILURE || m.mode == MODE_FATAL) {
            if (got_b) quit = 1;
            else if (got_a) {
                if (!have_lock) {
                    if (lock_acquire(lerr, sizeof lerr) == 0) have_lock = 1;
                }
                if (have_lock) {
                    preflight_static(&m.pf);
                    power_read(&m.power);
                    if (m.pf.static_ok) { m.mode = MODE_PREFLIGHT; m.err[0] = 0; }
                    else { m.mode = MODE_FATAL; snprintf(m.err, sizeof m.err, "%s", m.pf.err); }
                }
            }
        }

        render_model(&m);
        if (shot_path && shot_path[0] && !shot_done) {
            /* Test hook: save one real KMS-rendered frame and exit (no device writes). */
            shot_done = 1;
            uint32_t *pix = (uint32_t *)malloc(1024u * 768u * 4u);
            if (pix && SDL_RenderReadPixels(g_ren, NULL, SDL_PIXELFORMAT_ARGB8888, pix, 1024 * 4) == 0) {
                SDL_Surface *su = SDL_CreateRGBSurfaceWithFormatFrom(pix, 1024, 768, 32, 1024 * 4, SDL_PIXELFORMAT_ARGB8888);
                if (su) {
                    if (SDL_SaveBMP(su, shot_path) == 0) log_line("SHOT saved %s", shot_path);
                    else log_line("SHOT save failed: %s", SDL_GetError());
                    SDL_FreeSurface(su);
                }
            } else {
                log_line("SHOT read failed: %s", SDL_GetError());
            }
            free(pix);
            quit = 1;
        }
        SDL_RenderPresent(g_ren);
        SDL_Delay(16);
    }

    if (g_sig) {
        exit_code = 130;
        log_line("UI: signal received, aborting");
        if (child > 0) {
            kill(child, SIGTERM);
            int waited = 0;
            while (waited < 10000) {
                int st = 0;
                pid_t r = waitpid(child, &st, WNOHANG);
                if (r == child) { child = -1; break; }
                usleep(100000);
                waited += 100;
            }
            if (child > 0) { kill(child, SIGKILL); waitpid(child, NULL, 0); child = -1; }
            emergency_thaw();
        }
    }
    if (child > 0) { kill(child, SIGTERM); waitpid(child, NULL, 0); child = -1; emergency_thaw(); }
    if (rfd >= 0) close(rfd);
    if (have_lock) lock_release();
    input_close(&in);
    SDL_DestroyRenderer(g_ren); g_ren = NULL;
    SDL_DestroyWindow(win);
    free_fonts();
    TTF_Quit();
    SDL_Quit();
    log_line("=== UI exit code=%d ===", exit_code);
    if (g_log && g_log != stderr) fclose(g_log);
    g_log = NULL;
    return exit_code;
}

/* ------------------------------------------------------------------ main */

static void usage(void)
{
    printf("Z4OS eMMC installer\n"
           "  (no args)            interactive UI (KMSDRM): clone current TF Z4OS system to eMMC\n"
           "  --check              read-only preflight check; exit 0 ready, 2 need external power, 1 fail\n"
           "  --preview <dir>      render UI states to BMP files (no device writes)\n"
           "  --help               this help\n");
}

int main(int argc, char **argv)
{
    const char *env = getenv("Z4OS_EMMC_LOG");
    if (env && env[0]) snprintf(g_log_path, sizeof g_log_path, "%s", env);
    if (argc >= 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) { usage(); return 0; }
    if (argc >= 2 && !strcmp(argv[1], "--check")) return run_check();
    if (argc >= 2 && !strcmp(argv[1], "--preview")) return run_preview(argc >= 3 ? argv[2] : "/tmp/z4os-emmc-preview");
    return run_ui();
}
