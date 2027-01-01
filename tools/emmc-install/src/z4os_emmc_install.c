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
#include <sys/statvfs.h>

#include "emmc_gpt.h"
#include "emmc_sha256.h"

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
#define BACKUP_DIR "/media/roms/EMMC-BACKUP"
#define BACKUP_IMG "/media/roms/EMMC-BACKUP/emmc-system.img"
#define BACKUP_META "/media/roms/EMMC-BACKUP/emmc-system.info"
#define BACKUP_EXTRA_FREE (256ULL * 1024ULL * 1024ULL)

/* ------------------------------------------------------------------ utils */

static FILE *g_log;
static char g_log_path[512] = "/tmp/z4os-emmc-install.log";


/* ------------------------------------------------------------------ i18n
 * 英文 UI：中文源串作 key，运行时词典 /apps/emmc-install/emmc.en-US.txt
 * （Z4OS_EMMC_I18N 可覆盖，host --preview 用）；缺词/缺词典回退中文。
 * 语言：Z4OS_EMMC_LANG > Z4OS_LANG > /data/config/settings.json 的 lang；
 * 仅 en-US / en_US / en 为英文。工具每次启动读一次（由 UI 拉起，无需重启切换）。
 */
#define EMMC_I18N_MAX 420
static int g_i18n_en;
static int g_i18n_n;
static char *g_i18n_key[EMMC_I18N_MAX];
static char *g_i18n_val[EMMC_I18N_MAX];

static int i18n_is_en(const char *e)
{
    return e && e[0] && (!strcmp(e, "en-US") || !strcmp(e, "en_US") || !strcmp(e, "en"));
}

static int i18n_detect_en(void)
{
    const char *e = getenv("Z4OS_EMMC_LANG");
    if (!e || !e[0]) e = getenv("Z4OS_LANG");
    if (e && e[0]) return i18n_is_en(e);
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

static void i18n_init(void)
{
    g_i18n_n = 0;
    g_i18n_en = i18n_detect_en();
    if (!g_i18n_en) return;
    const char *path = getenv("Z4OS_EMMC_I18N");
    if (!path || !path[0]) path = "/apps/emmc-install/emmc.en-US.txt";
    FILE *f = fopen(path, "r");
    if (!f) return;             /* 缺词典：T() 回退中文 */
    char line[2048];
    while (g_i18n_n < EMMC_I18N_MAX && fgets(line, sizeof line, f)) {
        size_t l = strlen(line);
        while (l && (line[l - 1] == '\n' || line[l - 1] == '\r')) line[--l] = 0;
        if (!line[0] || line[0] == '#') continue;
        /* 词典格式：key<TAB>value（key 可能含 =，如 "备份文件大小 = ..."/root=...）；
         * 兼容旧 key=value（无 TAB 时）。key 不做 trim。 */
        char *sep = strchr(line, '\t');
        if (!sep) sep = strchr(line, '=');
        if (!sep) continue;
        *sep = 0;
        const char *k = line, *v = sep + 1;
        if (!k[0] || !v[0]) continue;
        g_i18n_key[g_i18n_n] = strdup(k);
        g_i18n_val[g_i18n_n] = strdup(v);
        if (g_i18n_key[g_i18n_n] && g_i18n_val[g_i18n_n]) g_i18n_n++;
    }
    fclose(f);
    if (getenv("Z4OS_EMMC_I18N_DEBUG")) fprintf(stderr, "i18n: en=%d entries=%d path=%s\n", g_i18n_en, g_i18n_n, path);
}

static const char *T(const char *zh)
{
    if (!zh) return "";
    if (!g_i18n_en || g_i18n_n <= 0) return zh;
    for (int i = 0; i < g_i18n_n; i++)
        if (!strcmp(g_i18n_key[i], zh)) return g_i18n_val[i];
    if (getenv("Z4OS_EMMC_I18N_DEBUG")) fprintf(stderr, "i18n MISS: %s\n", zh);
    return zh;
}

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
    if (p->ac == 1) return T("AC 电源");
    if (p->usb == 1) return T("USB 供电");
    return T("未接外接电源");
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
            if (detail && n) snprintf(detail, n, T("%.100s 挂载在 %.100s"), dev, mp);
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
                if (detail && n) snprintf(detail, n, T("pid %d (%.24s) 打开了 %.120s"), (int)pid, comm, tgt);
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
        pf_set_err(pf, T("无法读取根挂载信息（/proc/mounts）"));
        return -1;
    }
    mount_source_of("/boot", pf->boot_dev, sizeof pf->boot_dev);
    mount_source_of("/apps", pf->apps_dev, sizeof pf->apps_dev);
    mount_source_of("/data", pf->data_dev, sizeof pf->data_dev);

    if (strncmp(pf->root_dev, "/dev/mmcblk0", 12) == 0) {
        pf_set_err(pf, T("当前系统是从内置 eMMC 启动的（root=%s），不能再写 eMMC。请插入 TF 系统卡并从 TF 启动后运行本工具。"), pf->root_dev);
        return -1;
    }
    if (strcmp(pf->root_dev, SRC_ROOT) != 0 ||
        strcmp(pf->boot_dev, SRC_BOOT) != 0 ||
        strcmp(pf->apps_dev, SRC_APPS) != 0 ||
        strcmp(pf->data_dev, SRC_DATA) != 0) {
        pf_set_err(pf, T("当前系统不是标准的 TF Z4OS 布局（root=%s boot=%s apps=%s data=%s；期望 mmcblk1p1..p4）。为安全起见拒绝写入。"),
                   pf->root_dev, pf->boot_dev[0] ? pf->boot_dev : "?", pf->apps_dev[0] ? pf->apps_dev : "?", pf->data_dev[0] ? pf->data_dev : "?");
        return -1;
    }

    struct stat st_src, st_dst;
    if (stat(SRC_DISK, &st_src) != 0 || !S_ISBLK(st_src.st_mode)) {
        pf_set_err(pf, T("找不到源 TF 设备 %s"), SRC_DISK); return -1;
    }
    if (stat(DST_DISK, &st_dst) != 0 || !S_ISBLK(st_dst.st_mode)) {
        pf_set_err(pf, T("找不到目标 eMMC 设备 %s"), DST_DISK); return -1;
    }
    if (st_src.st_rdev == st_dst.st_rdev) {
        pf_set_err(pf, T("源设备与目标设备相同，拒绝写入")); return -1;
    }
    if (access("/sys/block/mmcblk0boot0", F_OK) != 0 || access("/sys/block/mmcblk0boot1", F_OK) != 0) {
        pf_set_err(pf, T("%s 不像内置 eMMC（缺少 boot0/boot1），为安全起见拒绝写入"), DST_DISK); return -1;
    }
    pf->src_sectors = block_sectors("mmcblk1");
    pf->dst_sectors = block_sectors("mmcblk0");
    if (pf->dst_sectors < Z4OS_LAYOUT_SECTORS) {
        pf_set_err(pf, T("eMMC 容量不足：实际 %llu 扇区（%.2f GiB）；Z4OS 标准布局至少需要 7,733,248 扇区（3776 MiB），无法安装。"),
                   (unsigned long long)pf->dst_sectors, (double)pf->dst_sectors * 512.0 / 1073741824.0);
        return -1;
    }
    if (pf->dst_sectors > 0x100000000ULL) {
        pf_set_err(pf, T("eMMC 容量过大（%llu 扇区），超出本工具支持范围"), (unsigned long long)pf->dst_sectors);
        return -1;
    }
    if (pf->src_sectors < Z4OS_LAYOUT_SECTORS) {
        pf_set_err(pf, T("源 TF 容量不足（%llu 扇区）；无法提供 Z4OS 标准分区布局（至少需要 7,733,248 扇区）"),
                   (unsigned long long)pf->src_sectors);
        return -1;
    }

    char detail[256] = "";
    if (target_has_mount(detail, sizeof detail)) {
        pf_set_err(pf, T("eMMC 或其分区正被挂载（%s），拒绝写入"), detail); return -1;
    }
    if (target_in_swaps(detail, sizeof detail)) {
        pf_set_err(pf, T("eMMC 正被用作 swap（%s）"), detail); return -1;
    }
    if (target_holders(detail, sizeof detail)) {
        pf_set_err(pf, T("eMMC 正被内核其他驱动占用（holder: %s）"), detail); return -1;
    }
    if (target_open_by_other(detail, sizeof detail)) {
        pf_set_err(pf, T("eMMC 正被其它进程打开（%s），拒绝写入"), detail); return -1;
    }

    int fd = open(SRC_DISK, O_RDONLY | O_CLOEXEC);
    if (fd < 0) { pf_set_err(pf, T("无法读取源 TF 磁盘 %s: %s"), SRC_DISK, strerror(errno)); return -1; }
    /* V67+ images on larger TF cards use a compact GPT that only describes the
     * fixed 3.77GiB Z4OS layout (backup GPT at LBA layout-1), leaving the rest
     * of the card outside GPT. Older cards had a full-card GPT (backup at the
     * TF tail). Accept both; the clone/verify range is always 3.77GiB. */
    if (gpt_check_source_fd(fd, pf->src_sectors, pf->dst_sectors, &pf->gpt, err, sizeof err) != 0) {
        char err2[512] = "";
        if (gpt_check_source_fd(fd, Z4OS_LAYOUT_SECTORS, pf->dst_sectors, &pf->gpt, err2, sizeof err2) == 0) {
            log_line("PREFLIGHT: source TF uses compact 3.77GiB GPT layout (backup at %llu) on %llu-sector card",
                     (unsigned long long)(Z4OS_LAYOUT_SECTORS - 1), (unsigned long long)pf->src_sectors);
        } else {
            close(fd);
            pf_set_err(pf, T("源 TF 的 GPT 校验失败：%s（紧凑 3.77GiB 布局校验也失败：%s）"), err, err2);
            return -1;
        }
    }
    close(fd);

    int tfd = open(DST_DISK, O_RDONLY | O_CLOEXEC);
    if (tfd < 0) { pf_set_err(pf, T("无法只读打开 eMMC %s: %s"), DST_DISK, strerror(errno)); return -1; }
    int ro = 0;
    if (ioctl(tfd, BLKROGET, &ro) == 0 && ro != 0) {
        close(tfd);
        pf_set_err(pf, T("eMMC 处于只读状态，无法写入")); return -1;
    }
    close(tfd);

    log_line("PREFLIGHT_OK src=%s sectors=%llu dst=%s sectors=%llu gpt=Z4OS-4part",
             SRC_DISK, (unsigned long long)pf->src_sectors, DST_DISK, (unsigned long long)pf->dst_sectors);
    return 0;
}

/* ------------------------------------------------------------------ generic backup metadata / preflight */

/* Generic preflight for backup/restore: tool must run from the TF card, eMMC must be
 * offline/idle. The eMMC content may be ANY system (we do not inspect its partitions). */
static int preflight_generic_base(Preflight *pf)
{
    memset(pf, 0, sizeof *pf);
    pf->static_ok = 0;
    char root[128] = "";
    if (mount_source_of("/", root, sizeof root) != 0) {
        pf_set_err(pf, T("无法识别当前根文件系统设备"));
        return -1;
    }
    snprintf(pf->root_dev, sizeof pf->root_dev, "%s", root);
    if (strncmp(root, "/dev/mmcblk0", 12) == 0) {
        pf_set_err(pf, T("当前系统是从内置 eMMC 启动的（root=%s），不能备份/还原 eMMC；请从 TF 系统卡启动后运行。"), root);
        return -1;
    }
    if (strncmp(root, "/dev/mmcblk1", 12) != 0) {
        pf_set_err(pf, T("当前系统不是从 TF 系统卡启动的（root=%s），为安全起见拒绝。"), root);
        return -1;
    }
    struct stat st_src, st_dst;
    if (stat(SRC_DISK, &st_src) != 0) { pf_set_err(pf, T("找不到源 TF 设备 %s"), SRC_DISK); return -1; }
    if (stat(DST_DISK, &st_dst) != 0) { pf_set_err(pf, T("找不到目标 eMMC 设备 %s"), DST_DISK); return -1; }
    if (st_src.st_rdev == st_dst.st_rdev) { pf_set_err(pf, T("源设备与目标设备相同，拒绝")); return -1; }
    if (access("/sys/block/mmcblk0boot0", F_OK) != 0 || access("/sys/block/mmcblk0boot1", F_OK) != 0) {
        pf_set_err(pf, T("%s 不像内置 eMMC（缺少 boot0/boot1），为安全起见拒绝"), DST_DISK); return -1;
    }
    pf->src_sectors = block_sectors("mmcblk1");
    pf->dst_sectors = block_sectors("mmcblk0");
    if (pf->dst_sectors == 0) { pf_set_err(pf, T("无法读取 eMMC 容量")); return -1; }
    char detail[256] = "";
    if (target_has_mount(detail, sizeof detail)) {
        pf_set_err(pf, T("eMMC 仍被挂载（%s），请从 TF 启动、不挂载 eMMC 后再运行"), detail); return -1;
    }
    if (target_in_swaps(detail, sizeof detail)) { pf_set_err(pf, T("eMMC 正被用作 swap（%s）"), detail); return -1; }
    if (target_holders(detail, sizeof detail)) { pf_set_err(pf, T("eMMC 正被内核其他驱动占用（holder: %s）"), detail); return -1; }
    if (target_open_by_other(detail, sizeof detail)) {
        pf_set_err(pf, T("eMMC 正被其它进程打开（%s），拒绝"), detail); return -1;
    }
    int tfd = open(DST_DISK, O_RDONLY | O_CLOEXEC);
    if (tfd < 0) { pf_set_err(pf, T("无法只读打开 eMMC %s: %s"), DST_DISK, strerror(errno)); return -1; }
    int ro = 0;
    if (ioctl(tfd, BLKROGET, &ro) == 0 && ro != 0) {
        close(tfd);
        pf_set_err(pf, T("eMMC 处于只读状态，无法备份/还原")); return -1;
    }
    close(tfd);
    pf->static_ok = 1;
    log_line("GENERIC_PREFLIGHT_OK root=%s src=%s dst=%s sectors=%llu", root, SRC_DISK, DST_DISK,
             (unsigned long long)pf->dst_sectors);
    return 0;
}

typedef struct {
    int ok;
    char created[32];
    char sha256[65];
    uint64_t bytes;
    uint64_t emmc_sectors;
} BackupMeta;

static uint64_t rom_free_bytes(void)
{
    struct statvfs st;
    if (statvfs("/media/roms", &st) != 0) return 0;
    return (uint64_t)st.f_bavail * (uint64_t)st.f_frsize;
}

/* Read/validate ROM-card backup metadata (v2: whole-eMMC raw image) + image file size. */
static int backup_meta_read(BackupMeta *bm, char *err, size_t errsz)
{
    memset(bm, 0, sizeof *bm);
    FILE *f = fopen(BACKUP_META, "r");
    if (!f) { if (err && errsz) snprintf(err, errsz, T("备份元数据不存在（%s）"), BACKUP_META); return -1; }
    char line[512];
    int fmt_ok = 0, sha_ok = 0, size_ok = 0;
    while (fgets(line, sizeof line, f)) {
        char *nl = strchr(line, '\n'); if (nl) *nl = 0;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "format")) fmt_ok = !strcmp(v, "z4os-emmc-backup-v2");
        else if (!strcmp(k, "bytes")) bm->bytes = strtoull(v, NULL, 10);
        else if (!strcmp(k, "emmc_sectors")) bm->emmc_sectors = strtoull(v, NULL, 10);
        else if (!strcmp(k, "created")) snprintf(bm->created, sizeof bm->created, "%.31s", v);
        else if (!strcmp(k, "sha256")) {
            size_t l = strlen(v);
            int hexok = (l == 64);
            for (size_t i = 0; hexok && i < l; i++) if (!((v[i] >= '0' && v[i] <= '9') || (v[i] >= 'a' && v[i] <= 'f'))) hexok = 0;
            if (hexok) { snprintf(bm->sha256, sizeof bm->sha256, "%s", v); sha_ok = 1; }
        }
    }
    fclose(f);
    size_ok = bm->emmc_sectors > 0 && bm->bytes == bm->emmc_sectors * 512ULL;
    struct stat st;
    int img_ok = stat(BACKUP_IMG, &st) == 0 && S_ISREG(st.st_mode) && size_ok &&
                 (uint64_t)st.st_size == bm->bytes;
    if (!fmt_ok || !sha_ok || !size_ok || !img_ok) {
        if (err && errsz) snprintf(err, errsz, T("备份文件/元数据不完整或损坏（%s）"), BACKUP_IMG);
        return -1;
    }
    bm->ok = 1;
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

/* KMS rotation (2026-12-24, XF55H): SDL2 kmsdrm has no sway transform / no rotation,
 * and RK3562 VOP2 supports no ROTATE_90/270. Keep the 1024x768 UI layout, draw to a
 * 1024x768 render-target texture, then SDL_RenderCopyEx(rotation) into the native
 * fullscreen window (rotation 90/270 -> native 720x1280; 0/180 -> 1024x768).
 * rotation comes from /run/z4os/platform.json screen.rotation (XF=90; AIS/NGP=0).
 * Gamepad-only input (evdev), so no pointer coordinate mapping is needed. */
static int g_rot;                 /* 0/90/180/270 (0 = legacy direct path) */
static int g_win_w = 1024, g_win_h = 768;
static SDL_Texture *g_target;     /* 1024x768 render target when g_rot != 0 */
static void set_color(SDL_Color c);   /* defined below, used by present_frame */

/* Parse an integer field inside platform.json's "screen" object. */
static int platform_screen_int_file(const char *buf, const char *key, int *out)
{
    const char *sc = strstr(buf, "\"screen\"");
    if (!sc) return -1;
    sc = strchr(sc, '{');
    if (!sc) return -1;
    const char *end = strchr(sc, '}');
    if (!end) return -1;
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(sc, pat);
    if (!p || p > end) return -1;
    p += strlen(pat);
    p = strchr(p, ':');
    if (!p || p > end) return -1;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    char *ep = NULL;
    long v = strtol(p, &ep, 10);
    if (ep == p) return -1;
    *out = (int)v;
    return 0;
}

static void display_rotation_init(void)
{
    g_rot = 0; g_win_w = 1024; g_win_h = 768; g_target = NULL;
    FILE *f = fopen("/run/z4os/platform.json", "rb");
    if (!f) {
        log_line("DISPLAY: platform.json missing; rotation=0 window=1024x768");
        return;
    }
    char buf[8192];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    int rot = 0, nw = 0, nh = 0;
    if (platform_screen_int_file(buf, "rotation", &rot) != 0) rot = 0;
    platform_screen_int_file(buf, "native_w", &nw);
    platform_screen_int_file(buf, "native_h", &nh);
    if (rot == 90 || rot == 270) {
        if (nw < 320 || nh < 240 || nw > 4096 || nh > 4096) {
            log_line("DISPLAY: rotation=%d but native_w/h invalid (%dx%d); rotation disabled", rot, nw, nh);
            return;
        }
        g_rot = rot;
        g_win_w = nw;
        g_win_h = nh;
        log_line("DISPLAY: KMS rotation=%d window=%dx%d target=1024x768", g_rot, g_win_w, g_win_h);
    } else if (rot == 180) {
        g_rot = 180;
        g_win_w = 1024;
        g_win_h = 768;
        log_line("DISPLAY: KMS rotation=180 window=1024x768 target=1024x768");
    } else {
        log_line("DISPLAY: rotation=%d window=1024x768 (legacy direct render)", rot);
    }
}

/* Flush the current frame to the window, rotating the 1024x768 target if needed. */
static void present_frame(void)
{
    if (g_target && g_rot) {
        SDL_SetRenderTarget(g_ren, NULL);
        set_color(C_BG);
        SDL_RenderClear(g_ren);
        SDL_Rect dst;
        if (g_rot == 90 || g_rot == 270) {
            /* SDL_RenderCopyEx 的 dstrect 是“旋转前”的矩形，绕中心旋转：
             * XF 窗口 720x1280、目标 1024x768 → 旋转前 dst 必须宽高对调并居中
             * (x=-280,y=280,w=1280,h=720)，旋转 90° 后正好铺满 720x1280；否则会被裁切。 */
            dst.x = (g_win_w - g_win_h) / 2;
            dst.y = (g_win_h - g_win_w) / 2;
            dst.w = g_win_h;
            dst.h = g_win_w;
        } else {
            dst.x = 0; dst.y = 0; dst.w = g_win_w; dst.h = g_win_h;
        }
        if (SDL_RenderCopyEx(g_ren, g_target, NULL, &dst, (double)g_rot, NULL, SDL_FLIP_NONE) != 0)
            log_line("ROTATE: SDL_RenderCopyEx failed: %s", SDL_GetError());
    }
    SDL_RenderPresent(g_ren);
}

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
    /* 只读自检：Z4OS_EMMC_CHECK_OVERFLOW=1 时记录超出 56..968 安全区的单行文案（--preview 用） */
    if (getenv("Z4OS_EMMC_CHECK_OVERFLOW")) {
        int tw = text_w(f, s);
        if (x < 56 || x + tw > 968) log_line("OVERFLOW x=%d w=%d right=%d y=%d: %s", x, tw, x + tw, y, s);
    }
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
            if (g_i18n_en) {
                /* 英文：优先在最后一个空格处断行，避免把 eMMC/ROM 等单词拆开；
                 * 空格后的内容（含当前字符）留到下一行。中文模式仍走原逐字断行。 */
                char *sp = NULL;
                for (char *q = line + li - 1; q > line; q--) if (*q == ' ') { sp = q; break; }
                if (sp && sp > line) {
                    char tail[1024];
                    size_t keep = (size_t)(sp - line);
                    snprintf(tail, sizeof tail, "%s", sp + 1);
                    line[keep] = 0;
                    text_at(f, line, x, y, c);
                    y += lineh; lines++; li = 0;
                    size_t tl = strlen(tail);
                    if (tl + 1 < sizeof line) { memcpy(line, tail, tl + 1); li = tl; }
                    p += clen;
                    continue;
                }
            }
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
    if (subtitle && subtitle[0]) text_at(f_body, subtitle, 58, 84, C_MUTED);
    text_right(f_small, T("Z4OS · eMMC 工具"), 968, 44, C_DIM);
    fill_box((Box){ 56, 120, 912, 1 }, C_BORDER);
}

/* ------------------------------------------------------------------ UI model & screens */

typedef enum { MODE_MENU, MODE_PREFLIGHT, MODE_BACKUP_CONFIRM, MODE_RESTORE_CONFIRM,
               MODE_ARMING, MODE_RUNNING, MODE_SUCCESS, MODE_FAILURE, MODE_FATAL } UiMode;
enum { TASK_INSTALL = 0, TASK_BACKUP = 1, TASK_RESTORE = 2 };

static const char *const kPhasesInstall[6] = {
    "验证系统", "冻结数据", "写入 eMMC", "刷新缓存", "整盘校验", "适配并检查 GPT"
};
static const char *const kPhasesBackup[5] = {
    "验证系统", "读取 EMMC 并写入备份", "校验备份", "写入元数据", "完成检查"
};
static const char *const kPhasesRestore[6] = {
    "验证系统", "校验备份", "写入 eMMC", "刷新缓存", "整盘校验", "完成检查"
};

typedef struct {
    UiMode mode;
    int task;
    int menu_sel;
    int return_mode;
    const char *const *phase_names;
    int nphases;
    int backup_exists;
    int backup_dest_present;
    uint64_t backup_bytes;
    uint64_t backup_sectors;
    char backup_created[32];
    char backup_sha[65];
    uint64_t rom_free_bytes;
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

static void backup_info_refresh(UiModel *m)
{
    BackupMeta bm; char e[128];
    m->rom_free_bytes = rom_free_bytes();
    m->backup_exists = backup_meta_read(&bm, e, sizeof e) == 0;
    if (m->backup_exists) {
        snprintf(m->backup_created, sizeof m->backup_created, "%s", bm.created);
        snprintf(m->backup_sha, sizeof m->backup_sha, "%s", bm.sha256);
        m->backup_bytes = bm.bytes;
        m->backup_sectors = bm.emmc_sectors;
    } else {
        m->backup_created[0] = 0; m->backup_sha[0] = 0; m->backup_bytes = 0;
    }
    struct stat st;
    m->backup_dest_present = stat(BACKUP_IMG, &st) == 0;
}

/* task_preflight: install uses strict Z4OS layout validation; backup/restore are
 * generic (any original eMMC system / partition layout, whole-disk raw image). */
static int task_preflight(UiModel *m)
{
    m->err[0] = 0;
    int pr = (m->task == TASK_INSTALL) ? preflight_static(&m->pf) : preflight_generic_base(&m->pf);
    if (pr != 0) {
        snprintf(m->err, sizeof m->err, "%s", m->pf.err);
        return -1;
    }
    backup_info_refresh(m);
    char err[512] = "";
    if (m->task == TASK_BACKUP) {
        if (access("/media/roms", W_OK) != 0) {
            snprintf(m->err, sizeof m->err, "%s", T("未检测到可写的 ROM 卡（/media/roms）；请插好 ROM 卡后重试。"));
            m->pf.static_ok = 0; log_line("BACKUP_PREFLIGHT_FAIL: %s", m->err); return -1;
        }
        uint64_t emmc_bytes = m->pf.dst_sectors * 512ULL;
        struct stat st;
        uint64_t old_bytes = stat(BACKUP_IMG, &st) == 0 ? (uint64_t)st.st_size : 0;
        uint64_t need = emmc_bytes + old_bytes + BACKUP_EXTRA_FREE;
        if (m->rom_free_bytes < need) {
            snprintf(m->err, sizeof m->err, T("ROM 卡可用空间不足（可用 %.2f GiB，需要 ≥ %.2f GiB；备份整盘 eMMC 需 %.2f GiB，已有备份时需同时容纳新旧备份）"),
                     (double)m->rom_free_bytes / 1073741824.0, (double)need / 1073741824.0,
                     (double)emmc_bytes / 1073741824.0);
            m->pf.static_ok = 0; log_line("BACKUP_PREFLIGHT_FAIL: %s", m->err); return -1;
        }
    } else if (m->task == TASK_RESTORE) {
        BackupMeta bm;
        if (backup_meta_read(&bm, err, sizeof err) != 0) {
            if (access(BACKUP_IMG, F_OK) != 0)
                snprintf(m->err, sizeof m->err, T("没有找到 EMMC 备份（%s）；请先在主菜单执行「备份 EMMC 系统到 ROM 卡」。"), BACKUP_IMG);
            else
                snprintf(m->err, sizeof m->err, "%s", err);
            m->pf.static_ok = 0; log_line("RESTORE_PREFLIGHT_FAIL: %s", m->err); return -1;
        }
        if (bm.emmc_sectors != m->pf.dst_sectors || bm.bytes != m->pf.dst_sectors * 512ULL) {
            snprintf(m->err, sizeof m->err, T("备份来自 %llu 扇区 eMMC（%llu 字节），当前 eMMC 为 %llu 扇区（%llu 字节）；整盘原样还原要求容量完全一致，未写入 eMMC。"),
                     (unsigned long long)bm.emmc_sectors, (unsigned long long)bm.bytes,
                     (unsigned long long)m->pf.dst_sectors, (unsigned long long)(m->pf.dst_sectors * 512ULL));
            m->pf.static_ok = 0; log_line("RESTORE_PREFLIGHT_FAIL: %s", m->err); return -1;
        }
    }
    log_line("TASK_PREFLIGHT_OK task=%d src=%s dst=%s backup=%d free=%llu", m->task, SRC_DISK, DST_DISK,
             m->backup_exists, (unsigned long long)m->rom_free_bytes);
    return 0;
}

static void draw_phase_chip(int idx, int phase, int done_all, const char *const *names, int n)
{
    if (idx < 0 || idx >= n) return;
    int col = idx % 3, row = idx / 3;
    int x = 88 + col * 300;
    int y = 558 + row * 0; /* unused: grid drawn inside render_running card */
    (void)x; (void)y;
    int complete = done_all || idx < phase;
    int active = (idx == phase) && !done_all;
    SDL_Color dot = complete ? C_GREEN : (active ? C_YELLOW : C_DIM);
    int gx = 88 + col * 300;
    int gy = 158 + row * 92;
    fill_box((Box){ gx, gy + 5, 18, 18 }, dot);
    text_at(f_body, T(names[idx]), gx + 30, gy, (complete || active) ? C_TXT : C_MUTED);
    text_at(f_small, complete ? T("完成") : (active ? T("进行中") : T("等待")), gx + 30, gy + 30,
            complete ? C_GREEN : (active ? C_YELLOW : C_DIM));
}

static void render_preflight(const UiModel *m)
{
    draw_header(T("写入 eMMC"), T("把当前 TF 系统写入内置 eMMC，作为兜底快照"));
    panel_box((Box){ 56, 136, 912, 176 }, C_SURF, C_BORDER, 2);
    const char *labels[4] = { T("源系统"), T("目标磁盘"), T("克隆容量"), T("分区布局") };
    char vals[4][256];
    snprintf(vals[0], sizeof vals[0], T("TF 系统卡 %s（当前启动）"), SRC_DISK);
    if (m->pf.dst_sectors == Z4OS_LAYOUT_SECTORS)
        snprintf(vals[1], sizeof vals[1], T("内置 eMMC %s · 3776 MiB"), DST_DISK);
    else
        snprintf(vals[1], sizeof vals[1], T("内置 eMMC %s · %.2f GiB"), DST_DISK,
                 (double)m->pf.dst_sectors * 512.0 / 1073741824.0);
    snprintf(vals[2], sizeof vals[2], "%s", T("3,959,422,976 字节（标准布局 3776 MiB）"));
    snprintf(vals[3], sizeof vals[3], "%s", T("boot / system / apps / data（全部克隆）"));
    for (int i = 0; i < 4; i++) {
        int y = 156 + i * 37;
        text_at(f_small, labels[i], 84, y + 2, C_MUTED);
        text_at(f_body, vals[i], 236, y - 1, C_TXT);
    }

    panel_box((Box){ 56, 322, 912, 106 }, (SDL_Color){ 34, 28, 16, 255 }, C_YELLOW, 2);
    text_at(f_h2, T("eMMC 将被完整覆盖"), 84, 334, C_YELLOW);
    text_at(f_body, T("eMMC 内现有系统与全部数据将被替换，无法恢复。"), 84, 370, C_TXT);
    text_at(f_small, T("TF 系统卡不会被修改；写入/校验期间必须保持外接电源、不要拔插 TF 卡或 ROM 卡。"), 84, 402, C_MUTED);

    panel_box((Box){ 56, 438, 912, 220 }, C_SURF, C_BORDER, 2);
    text_at(f_h2, T("安全预检"), 84, 450, C_TXT);
    int y = 488;
    int pwr_ok = m->power.present;
    const char *pwr_val = pwr_ok ? power_source_name(&m->power) : T("未连接 — 请接上外接电源");
    text_at(f_small, T("外接电源"), 84, y, C_MUTED);
    text_at(f_body, pwr_val, 236, y - 3, pwr_ok ? C_GREEN : C_YELLOW);
    char batt[128];
    if (m->power.cap >= 0) snprintf(batt, sizeof batt, T("电池 %d%%%s%s"), m->power.cap,
                                    m->power.status[0] ? " · " : "", m->power.status);
    else snprintf(batt, sizeof batt, "%s", T("电池状态不可用"));
    text_right(f_small, batt, 940, y + 2, pwr_ok ? C_MUTED : C_YELLOW);
    y += 35;
    if (m->pf.static_ok) {
        text_at(f_small, T("eMMC 状态"), 84, y, C_MUTED);
        text_at(f_body, T("未挂载 · 未被占用 · 非只读"), 236, y - 3, C_GREEN);
        y += 35;
        text_at(f_small, T("源系统"), 84, y, C_MUTED);
        char s[256];
        snprintf(s, sizeof s, T("TF %s · GPT 与 4 分区校验通过"), SRC_DISK);
        text_at(f_body, s, 236, y - 3, C_GREEN);
        y += 35;
        text_at(f_small, T("目标容量"), 84, y, C_MUTED);
        if (m->pf.dst_sectors == Z4OS_LAYOUT_SECTORS)
            snprintf(s, sizeof s, "%s", T("7,733,248 扇区 · 3776 MiB（标准 eMMC）"));
        else
            snprintf(s, sizeof s, T("%llu 扇区 · %.2f GiB（≥ 最小 3776 MiB，GPT 按实际容量适配）"),
                     (unsigned long long)m->pf.dst_sectors, (double)m->pf.dst_sectors * 512.0 / 1073741824.0);
        text_at(f_body, s, 236, y - 3, C_GREEN);
    } else {
        text_at(f_small, T("预检结果"), 84, y, C_MUTED);
        text_at(f_body, T("未通过 — 请查看错误详情"), 236, y - 3, C_RED);
    }

    if (!pwr_ok) {
        text_center(f_small, T("请接上外接电源（工具会自动检测）；未接电源时不能开始写入。"), 512, 670, C_YELLOW);
        footer_buttons("A", T("确认开始"), 0, C_GREEN, "B", T("返回主菜单"), 1, C_ACC);
    } else {
        footer_buttons("A", T("确认开始"), 1, C_GREEN, "B", T("返回主菜单"), 1, C_ACC);
    }
}

static void render_menu(const UiModel *m)
{
    draw_header(T("Z4OS eMMC 工具"), NULL);
    const char *titles[3] = { T("写入系统到 EMMC"), T("备份 EMMC 系统到 ROM 卡"), T("还原备份系统") };
    const char *descs[3] = {
        T("把当前 TF 系统写入 eMMC（全量写入 + 整盘校验）"),
        T("把 eMMC 当前系统保存为 ROM 卡备份镜像（约 3.69 GiB，SHA-256 校验）"),
        T("把 ROM 卡备份镜像写回 eMMC（覆盖 eMMC 现有系统与数据）")
    };
    for (int i = 0; i < 3; i++) {
        int y = 142 + i * 126;
        int sel = (m->menu_sel == i);
        Box b = { 56, y, 912, 110 };
        panel_box(b, sel ? C_FOCUS : C_SURF, sel ? C_ACC : C_BORDER, sel ? 3 : 2);
        Box num = { 84, y + 34, 42, 42 };
        panel_box(num, sel ? C_ACC : C_PANEL, sel ? C_ACC : C_BORDER, 2);
        char n[8];
        snprintf(n, sizeof n, "%d", i + 1);
        text_center(f_h2, n, 84 + 21, y + 40, sel ? C_BG : C_MUTED);
        text_at(f_h2, titles[i], 146, y + 20, sel ? C_TXT : C_MUTED);
        text_at(f_small, descs[i], 146, y + 63, sel ? C_TXT : C_DIM);
        if (sel) text_right(f_small, "▶", 944, y + 20, C_ACC);
    }
    panel_box((Box){ 56, 524, 912, 104 }, C_SURF, C_BORDER, 2);
    char line[512];
    if (m->backup_exists) {
        snprintf(line, sizeof line, T("已找到备份 · %s · %.2f GiB（SHA-256 完整）"),
                 m->backup_created[0] ? m->backup_created : T("时间未知"), (double)m->backup_bytes / 1073741824.0);
        text_at(f_body, line, 84, 538, C_GREEN);
    } else {
        text_at(f_body, T("尚无备份（可先备份 EMMC 系统）"), 84, 538, C_MUTED);
    }
    if (m->rom_free_bytes > 0)
        snprintf(line, sizeof line, T("备份位置：%s   ROM 卡可用 %.2f GiB"), BACKUP_IMG,
                 (double)m->rom_free_bytes / 1073741824.0);
    else
        snprintf(line, sizeof line, T("备份位置：%s   ROM 卡不可用？"), BACKUP_IMG);
    text_at(f_small, line, 84, 584, C_DIM);
    text_center(f_small, T("十字键 上下选择    A 进入    B 退出"), 512, 664, C_MUTED);
    footer_buttons("A", T("进入"), 1, C_ACC, "B", T("退出"), 1, C_ACC);
}

/* Generic confirm page for backup / restore (install uses its own render_preflight). */
static void render_confirm_page(const UiModel *m, const char *title, const char *subtitle,
                                const char *rlabels[4], const char *rvals[4],
                                const char *wtitle, const char *wline, const char *wsmall,
                                const char *clabels[3], const char *cvals[3],
                                const char *a_label, const char *extra_hint)
{
    draw_header(title, subtitle);
    panel_box((Box){ 56, 136, 912, 176 }, C_SURF, C_BORDER, 2);
    for (int i = 0; i < 4; i++) {
        int y = 156 + i * 37;
        text_at(f_small, rlabels[i], 84, y + 2, C_MUTED);
        text_at(f_body, rvals[i], 236, y - 1, C_TXT);
    }
    panel_box((Box){ 56, 322, 912, 106 }, (SDL_Color){ 34, 28, 16, 255 }, C_YELLOW, 2);
    text_at(f_h2, wtitle, 84, 334, C_YELLOW);
    text_at(f_body, wline, 84, 370, C_TXT);
    text_at(f_small, wsmall, 84, 402, C_MUTED);

    panel_box((Box){ 56, 438, 912, 220 }, C_SURF, C_BORDER, 2);
    text_at(f_h2, T("安全预检"), 84, 450, C_TXT);
    int y = 488;
    int pwr_ok = m->power.present;
    text_at(f_small, T("外接电源"), 84, y, C_MUTED);
    text_at(f_body, pwr_ok ? power_source_name(&m->power) : T("未连接 — 请接上外接电源"), 236, y - 3,
            pwr_ok ? C_GREEN : C_YELLOW);
    char batt[128];
    if (m->power.cap >= 0) snprintf(batt, sizeof batt, T("电池 %d%%%s%s"), m->power.cap,
                                    m->power.status[0] ? " · " : "", m->power.status);
    else snprintf(batt, sizeof batt, "%s", T("电池状态不可用"));
    text_right(f_small, batt, 940, y + 2, pwr_ok ? C_MUTED : C_YELLOW);
    for (int i = 0; i < 3; i++) {
        y += 35;
        text_at(f_small, clabels[i], 84, y, C_MUTED);
        text_at(f_body, cvals[i], 236, y - 3, C_GREEN);
    }
    if (!pwr_ok) {
        text_center(f_small, T("请接上外接电源（工具会自动检测）；未接电源时不能开始。"), 512, 670, C_YELLOW);
        footer_buttons("A", a_label, 0, C_GREEN, "B", T("返回主菜单"), 1, C_ACC);
    } else {
        if (extra_hint && extra_hint[0]) text_center(f_small, extra_hint, 512, 670, C_YELLOW);
        footer_buttons("A", a_label, 1, C_GREEN, "B", T("返回主菜单"), 1, C_ACC);
    }
}

static void fmt_cap(uint64_t bytes, char *out, size_t n)
{
    if (bytes >= 1073741824ULL) snprintf(out, n, "%.2f GiB", (double)bytes / 1073741824.0);
    else snprintf(out, n, "%.2f MiB", (double)bytes / 1048576.0);
}

static void render_backup_confirm(const UiModel *m)
{
    uint64_t bytes = m->pf.dst_sectors * 512ULL;
    char cap[32], v0[128], v2[128], v3[220], vfree[240];
    fmt_cap(bytes, cap, sizeof cap);
    snprintf(v0, sizeof v0, T("内置 eMMC %s · %s（整盘）"), DST_DISK, cap);
    snprintf(v2, sizeof v2, T("%llu 字节（%s）"), (unsigned long long)bytes, cap);
    if (m->backup_exists) {
        char ocap[32]; fmt_cap(m->backup_bytes, ocap, sizeof ocap);
        snprintf(v3, sizeof v3, T("%s · %s（新备份校验通过后才替换）"),
                 m->backup_created[0] ? m->backup_created : T("已有备份"), ocap);
    } else {
        snprintf(v3, sizeof v3, "%s", T("尚无备份（新建）"));
    }
    struct stat st;
    uint64_t old_bytes = stat(BACKUP_IMG, &st) == 0 ? (uint64_t)st.st_size : 0;
    uint64_t need = bytes + old_bytes + BACKUP_EXTRA_FREE;
    snprintf(vfree, sizeof vfree, T("可用 %.2f GiB ≥ 需要 %.2f GiB"), (double)m->rom_free_bytes / 1073741824.0,
             (double)need / 1073741824.0);
    const char *rl[4] = { T("源系统"), T("目标文件"), T("备份大小"), T("已有备份") };
    const char *rv[4] = { v0, BACKUP_IMG, v2, v3 };
    const char *cl[3] = { T("启动来源"), T("eMMC 状态"), T("ROM 空间") };
    const char *cv[3] = { T("TF 启动（eMMC 离线）"), T("未挂载 · 未被占用 · 可读（任意系统）"), vfree };
    render_confirm_page(m, T("备份 EMMC 系统到 ROM 卡"), T("把内置 eMMC 原系统整盘备份到 ROM 卡（任意系统/分区布局）"),
                        rl, rv, T("将保存 EMMC 整盘备份到 ROM 卡"),
                        T("备份原 EMMC 系统（任意系统/布局）；不改 eMMC/TF；旧备份在新备份通过校验前不变。"),
                        T("备份文件大小 = eMMC 实际容量；请确保 ROM 卡空间足够，期间保持电源与 ROM 卡。"),
                        cl, cv, T("开始备份"), "");
}

static void render_restore_confirm(const UiModel *m)
{
    char v1[64], v2[200], v3[128], bcap[32], tcap[32];
    snprintf(v1, sizeof v1, "%s", m->backup_created[0] ? m->backup_created : T("未知"));
    fmt_cap(m->backup_bytes, bcap, sizeof bcap);
    snprintf(v2, sizeof v2, T("%llu 字节（%s）· 源 eMMC %llu 扇区"),
             (unsigned long long)m->backup_bytes, bcap, (unsigned long long)m->backup_sectors);
    fmt_cap(m->pf.dst_sectors * 512ULL, tcap, sizeof tcap);
    snprintf(v3, sizeof v3, T("内置 eMMC /dev/mmcblk0 · %s"), tcap);
    const char *rl[4] = { T("备份文件"), T("备份时间"), T("备份大小"), T("目标磁盘") };
    const char *rv[4] = { BACKUP_IMG, v1, v2, v3 };
    char vok[160];
    snprintf(vok, sizeof vok, T("与备份一致（%llu 扇区）· 未挂载占用非只读"), (unsigned long long)m->pf.dst_sectors);
    const char *cl[3] = { T("启动来源"), T("备份文件"), T("目标容量") };
    const char *cv[3] = { T("TF 启动（eMMC 离线）"), T("存在 · 元数据完整（SHA-256 写入前校验）"), vok };
    render_confirm_page(m, T("还原备份系统"), T("把 ROM 卡上的整盘备份原样写回内置 eMMC"),
                        rl, rv, T("eMMC 将被备份覆盖"),
                        T("eMMC 内现有系统与全部数据将被替换，无法恢复。"),
                        T("TF 系统卡不会被修改；备份 SHA-256 将在写入前校验，不通过绝不写 eMMC。"),
                        cl, cv, T("开始还原"), "");
}

static void render_arming(const UiModel *m)
{
    const char *act = (m->task == TASK_BACKUP) ? T("备份") : (m->task == TASK_RESTORE ? T("还原") : T("写入"));
    char sub[160], head[160], bottom[160];
    if (m->task == TASK_BACKUP)
        snprintf(sub, sizeof sub, "%s", T("备份开始后不能取消，直到备份校验完成"));
    else
        snprintf(sub, sizeof sub, T("%s开始后不能取消，直到整盘回读校验完成"), act);
    snprintf(head, sizeof head, T("请按住 A 键 1.5 秒开始%s"), act);
    if (m->task == TASK_BACKUP)
        snprintf(bottom, sizeof bottom, "%s", T("旧备份在新备份校验通过前保持不变；TF 卡保持不动"));
    else
        snprintf(bottom, sizeof bottom, "%s", T("eMMC 原内容将不可恢复；TF 卡保持不动"));
    draw_header(T("再次确认"), sub);
    panel_box((Box){ 56, 148, 912, 350 }, C_SURF, C_YELLOW, 3);
    text_center(f_title, head, 512, 180, C_TXT);
    text_center(f_body, T("不要关闭电源，不要拔插 TF 系统卡 / ROM 卡"), 512, 246, C_YELLOW);
    fill_box((Box){ 160, 304, 704, 24 }, C_PANEL);
    int w = 704 * m->arm_percent / 100;
    if (w > 0) fill_box((Box){ 160, 304, w, 24 }, C_YELLOW);
    char pct[32];
    snprintf(pct, sizeof pct, "%d%%", m->arm_percent);
    text_center(f_h2, pct, 512, 344, C_TXT);
    text_center(f_small, T("提前松开 A 将取消并返回上一页"), 512, 404, C_MUTED);
    text_center(f_small, bottom, 512, 440, C_DIM);
    footer_buttons("B", T("取消并返回"), 1, C_ACC, NULL, NULL, 0, C_ACC);
}

static void render_running(const UiModel *m)
{
    const char *title, *sub;
    if (m->task == TASK_BACKUP) { title = T("正在备份 EMMC 到 ROM 卡"); sub = T("全程禁止断电或拔出 ROM 卡 / TF 系统卡"); }
    else if (m->task == TASK_RESTORE) { title = T("正在还原备份到 eMMC"); sub = T("全程禁止断电或拔出 TF 系统卡 / ROM 卡"); }
    else { title = T("正在写入 eMMC"); sub = T("全程禁止断电或拔出 TF 系统卡 / ROM 卡"); }
    draw_header(title, sub);
    int done_all = (m->phase >= m->nphases);
    int phase = m->phase < 0 ? 0 : (m->phase > m->nphases - 1 ? m->nphases - 1 : m->phase);
    panel_box((Box){ 56, 134, 912, 278 }, C_SURF, C_BORDER, 2);
    for (int i = 0; i < m->nphases; i++) draw_phase_chip(i, done_all ? m->nphases : phase, done_all, m->phase_names, m->nphases);

    text_at(f_h2, m->msg[0] ? m->msg : T("准备中…"), 88, 432, C_YELLOW);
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
        snprintf(status, sizeof status, T("设备仍在处理 I/O… 已 %d 秒未更新进度（这是正常的落盘/读写等待，请勿断电）"), m->stall_sec);
        text_at(f_body, status, 88, 574, C_YELLOW);
    } else {
        static const char *dots[3] = { "·", "··", "···" };
        int d = (int)((m->elapsed_ms / 350) % 3);
        snprintf(status, sizeof status, T("工具运行中%s  已用 %02d:%02d"), dots[d],
                 (int)(m->elapsed_ms / 60000), (int)((m->elapsed_ms / 1000) % 60));
        text_at(f_body, status, 88, 574, C_GREEN);
    }
    if (!m->power.present) {
        text_at(f_body, T("⚠ 外接电源已断开！请立即重新接上（继续执行中）"), 88, 610, C_RED);
    } else {
        char pwr[160];
        snprintf(pwr, sizeof pwr, T("外接电源：%s"), power_source_name(&m->power));
        if (m->power.cap >= 0) {
            char b[64];
            snprintf(b, sizeof b, T(" · 电池 %d%%"), m->power.cap);
            strncat(pwr, b, sizeof pwr - strlen(pwr) - 1);
        }
        text_at(f_small, pwr, 88, 616, C_MUTED);
    }
    text_at(f_small, T("进度来自实际读取 / 写入 / 回读字节数（不用缓存假进度，也不跳格）"), 88, 654, C_DIM);
    text_at(f_small, T("正在运行… 期间不响应取消；中止/失败时不会显示成功。"), 88, 678, C_DIM);
    char lp[600];
    snprintf(lp, sizeof lp, T("详细日志：%s"), m->logpath[0] ? m->logpath : T("(未设置)"));
    text_at(f_small, lp, 88, 708, C_DIM);
}

static void render_result(const UiModel *m, int success, int fatal)
{
    int task = m->task;
    const char *title, *sub;
    SDL_Color accent = success ? C_GREEN : (fatal ? C_RED : C_YELLOW);
    if (task == TASK_BACKUP) {
        if (success) { title = T("备份完成"); sub = T("EMMC 整盘系统已备份到 ROM 卡并通过校验"); }
        else if (fatal) { title = T("无法备份 EMMC"); sub = T("预检未通过，未对 eMMC / ROM 卡做任何写入"); }
        else { title = T("备份失败"); sub = T("eMMC 与 TF 系统未被修改，旧备份保持不变"); }
    } else if (task == TASK_RESTORE) {
        if (success) { title = T("还原完成"); sub = T("eMMC 已整盘还原为备份系统并通过校验"); }
        else if (fatal) { title = T("无法还原备份"); sub = T("预检未通过，未对 eMMC 做任何写入"); }
        else { title = T("还原失败"); sub = T("TF 系统卡未被修改，可继续从 TF 使用"); }
    } else {
        if (success) { title = T("写入完成"); sub = T("eMMC 兜底快照已写入，整盘回读与 GPT 校验通过"); }
        else if (fatal) { title = T("无法写入 eMMC"); sub = T("预检未通过，未对 eMMC 做任何写入"); }
        else { title = T("写入失败"); sub = T("TF 系统卡未被修改，可继续从 TF 使用"); }
    }
    draw_header(title, sub);
    panel_box((Box){ 56, 150, 912, 360 }, C_SURF, accent, 3);
    int y = 184;
    if (success) {
        const char *lines[4];
        char l1[400], l2[400];
        if (task == TASK_BACKUP) {
            char cap[32];
            fmt_cap(m->backup_bytes, cap, sizeof cap);
            lines[0] = T("EMMC 整盘系统已备份到 ROM 卡并通过 SHA-256 校验。");
            snprintf(l1, sizeof l1, T("备份文件：%s"), BACKUP_IMG);
            snprintf(l2, sizeof l2, T("备份时间：%s · %llu 字节（%s）"),
                     m->backup_created[0] ? m->backup_created : T("未知"),
                     (unsigned long long)m->backup_bytes, cap);
            lines[1] = l1; lines[2] = l2;
            lines[3] = T("备份的是原 EMMC 系统（任意系统/分区布局）；「还原备份系统」可整盘原样写回。");
        } else if (task == TASK_RESTORE) {
            snprintf(l1, sizeof l1, "%s", T("eMMC 已整盘还原为备份系统（原 EMMC 全部内容，逐字节一致）。"));
            snprintf(l2, sizeof l2, T("备份时间：%s；当前仍从 TF 启动，TF 未被修改。"),
                     m->backup_created[0] ? m->backup_created : T("未知"));
            lines[0] = l1; lines[1] = l2;
            lines[2] = T("可关机 → 拔出 TF 系统卡 → 开机从 eMMC 启动验证/兜底。");
            lines[3] = T("eMMC 容量与备份完全一致（整盘原样写回）；TF 后续修改不会自动同步 eMMC。");
        } else {
            lines[0] = T("eMMC 已写入并校验，可作为 TF 系统的兜底快照。");
            lines[1] = T("日常仍在 TF 系统卡上启动和修改；插着 TF 时会优先从 TF 启动。");
            lines[2] = T("需要兜底启动：关机后拔出 TF 系统卡，再开机从 eMMC 启动。");
            lines[3] = T("TF 上的后续修改不会自动同步到 eMMC；改完可再次运行本工具刷新兜底。");
        }
        for (int i = 0; i < 4; i++) {
            int f = (i == 0) ? 38 : 34;
            y += text_wrap(i == 0 ? f_h2 : f_body, lines[i], 90, y, 840, f, i == 0 ? C_TXT : C_MUTED, 2) * f;
            if (i == 0) y += 8;
        }
        fill_box((Box){ 88, 408, 848, 1 }, C_BORDER);
        if (task == TASK_BACKUP) {
            text_at(f_body, T("接下来：A 返回主菜单 · B 返回前端；备份文件可拷到 PC 保存"), 90, 422, C_GREEN);
            text_at(f_small, T("旧备份已在新备份校验通过后被替换；失败时旧备份保持不变。"), 90, 460, C_DIM);
        } else if (task == TASK_RESTORE) {
            text_at(f_body, T("接下来：A 关机 → 拔 TF 系统卡 → 开机从 eMMC 启动（验完插回 TF 日常用）"), 90, 422, C_GREEN);
            text_at(f_small, T("eMMC 原有系统与数据已被备份覆盖；TF 卡未被修改，保留作主系统/救援盘。"), 90, 460, C_DIM);
        } else {
            text_at(f_body, T("接下来：A 关机 → 拔 TF 系统卡 → 开机从 eMMC 启动（验完插回 TF 日常用）"), 90, 422, C_GREEN);
            text_at(f_small, T("eMMC 原有系统与数据已被覆盖；TF 卡保留作主系统/救援盘。"), 90, 460, C_DIM);
        }
    } else {
        const char *detail = m->err[0] ? m->err : (fatal ? T("预检未通过") : T("操作未完成"));
        y += text_wrap(f_body, detail, 90, y, 840, 34, C_TXT, 4) * 34 + 14;
        const char *hint1, *hint2;
        if (fatal) {
            hint1 = T("请确认从 TF 系统卡启动 Z4OS、eMMC 未被占用；备份/还原还需检查 ROM 卡与备份文件（还原要求 eMMC 容量与备份完全一致）。");
            hint2 = T("TF 系统卡未受影响，可继续正常使用。");
        } else if (task == TASK_BACKUP) {
            hint1 = T("旧备份（若存在）保持不变；临时文件已清理；eMMC 与 TF 未被修改。");
            hint2 = T("可重新运行备份重试；无需重新启动设备。");
        } else {
            hint1 = T("eMMC 可能处于未完成状态：请勿从 eMMC 启动，保持 TF 卡插入。");
            hint2 = T("可重新运行本工具重试：会重新完整写入并校验。");
        }
        y += text_wrap(f_body, hint1, 90, y, 840, 34, C_YELLOW, 2) * 34;
        y += text_wrap(f_small, hint2, 90, y, 840, 30, C_MUTED, 2) * 30;
        y += 12;
        char lp[600];
        snprintf(lp, sizeof lp, T("详细日志：%s"), m->logpath[0] ? m->logpath : T("(未设置)"));
        text_at(f_small, lp, 90, y, C_DIM);
    }
    if (success) {
        if (task == TASK_BACKUP) footer_buttons("A", T("返回主菜单"), 1, C_ACC, "B", T("返回前端"), 1, C_ACC);
        else footer_buttons("A", T("关机"), 1, C_GREEN, "B", T("返回主菜单"), 1, C_ACC);
    } else {
        footer_buttons("A", T("重新检查"), 1, C_ACC, "B", T("返回主菜单"), 1, C_ACC);
    }
}

static void render_model(const UiModel *m)
{
    if (g_target) {
        SDL_SetRenderTarget(g_ren, g_target);
        set_color(C_BG);
        SDL_RenderClear(g_ren);
    }
    switch (m->mode) {
    case MODE_MENU: render_menu(m); break;
    case MODE_PREFLIGHT: render_preflight(m); break;
    case MODE_BACKUP_CONFIRM: render_backup_confirm(m); break;
    case MODE_RESTORE_CONFIRM: render_restore_confirm(m); break;
    case MODE_ARMING: render_arming(m); break;
    case MODE_RUNNING: render_running(m); break;
    case MODE_SUCCESS: render_result(m, 1, 0); break;
    case MODE_FAILURE: render_result(m, 0, 0); break;
    case MODE_FATAL: render_result(m, 0, 1); break;
    }
    if (g_target) SDL_SetRenderTarget(g_ren, NULL);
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
    child_progress(wfd, 0, 0, T("验证系统与目标…"), T("复查源 TF、eMMC 占用与 GPT"));
    Preflight pf;
    if (preflight_static(&pf) != 0) FAIL("%s", pf.err);
    {
        PowerInfo pw;
        power_read(&pw);
        if (!pw.present) FAIL("%s", T("外接电源未连接（请接上电源适配器后再试）"));
    }
    if (g_child_abort) FAIL("%s", T("已中止（收到终止信号）"));
    child_progress(wfd, 0, 100, T("系统与目标校验通过"), T("准备冻结源数据"));

    /* Exclusive target open: kernel-level guarantee nobody else mounts/uses it. */
    dst = open(DST_DISK, O_RDWR | O_EXCL | O_CLOEXEC);
    if (dst < 0) {
        if (errno == EBUSY) FAIL("%s", T("eMMC 正被占用（挂载或其它进程使用中），拒绝写入"));
        FAIL(T("无法独占打开 eMMC %s（%s），拒绝写入"), DST_DISK, strerror(errno));
    }
    {
        uint64_t dsz = 0;
        if (ioctl(dst, BLKGETSIZE64, &dsz) != 0 || dsz % 512 != 0 || dsz < Z4OS_COPY_BYTES)
            FAIL(T("eMMC 容量校验失败（读到 %llu 字节，至少需要 %llu 字节 / 7,733,248 扇区）"),
                 (unsigned long long)dsz, (unsigned long long)Z4OS_COPY_BYTES);
        target_sectors = dsz / 512;
        log_line("INSTALL_CHILD target=%s sectors=%llu (layout=%llu)", DST_DISK,
                 (unsigned long long)target_sectors, (unsigned long long)Z4OS_LAYOUT_SECTORS);
        int ro = 0;
        if (ioctl(dst, BLKROGET, &ro) == 0 && ro != 0) FAIL("%s", T("eMMC 处于只读状态，无法写入"));
    }
    src = open(SRC_DISK, O_RDONLY | O_CLOEXEC);
    if (src < 0) FAIL(T("无法打开源 TF 磁盘 %s: %s"), SRC_DISK, strerror(errno));
    {
        uint64_t ssz = 0;
        if (ioctl(src, BLKGETSIZE64, &ssz) != 0 || ssz / 512 != pf.src_sectors)
            FAIL("%s", T("源 TF 容量在启动后发生变化，拒绝写入"));
    }

    phase = 1;
    child_progress(wfd, 1, 0, T("冻结源数据…"), T("sync + FIFREEZE /data、/apps；/boot 只读"));
    sync();
    if (freeze_path("/data") != 0) FAIL(T("冻结 /data 失败: %s（未写入 eMMC）"), strerror(errno));
    data_frozen = 1;
    if (freeze_path("/apps") != 0) FAIL(T("冻结 /apps 失败: %s（未写入 eMMC）"), strerror(errno));
    apps_frozen = 1;
    if (system("/bin/mount -o remount,ro /boot >/dev/null 2>&1") == 0) {
        boot_ro = 1;
    } else {
        log_line("WARN: /boot remount ro failed; relying on sync + no writers");
    }
    sync();
    if (g_child_abort) FAIL("%s", T("已中止（收到终止信号，未写入 eMMC）"));
    child_progress(wfd, 1, 100, T("源数据已冻结"), T("写入与校验期间 TF 数据保持不变"));

    phase = 2;
    buf = (uint8_t *)malloc((size_t)IO_CHUNK);
    buf2 = (uint8_t *)malloc((size_t)IO_CHUNK);
    if (!buf || !buf2) FAIL("%s", T("内存不足，无法分配 IO 缓冲区"));
    (void)posix_fadvise(src, 0, 0, POSIX_FADV_SEQUENTIAL);
    (void)posix_fadvise(dst, 0, 0, POSIX_FADV_SEQUENTIAL);

    {
        uint64_t off = 0;
        long long t0 = now_ms();
        char detail[192];
        child_progress(wfd, 2, 0, T("正在写入 eMMC…"), "0.00 / 3.69 GiB");
        while (off < Z4OS_COPY_BYTES) {
            if (g_child_abort) FAIL("%s", T("已中止（收到终止信号），eMMC 可能未写完；请保持 TF 卡并重新运行本工具"));
            size_t n = (size_t)((Z4OS_COPY_BYTES - off < IO_CHUNK) ? (Z4OS_COPY_BYTES - off) : IO_CHUNK);
            if (pread_full(src, buf, n, off) != 0)
                FAIL(T("读取 TF 失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            if (pwrite_full(dst, buf, n, off) != 0)
                FAIL(T("写入 eMMC 失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            off += n;
            int pct = (int)((off * 100ULL) / Z4OS_COPY_BYTES);
            make_detail(detail, sizeof detail, T("已写"), off, now_ms() - t0);
            child_progress(wfd, 2, pct, T("正在写入 eMMC…"), detail);
            if (pct / 10 != last_log_pct / 10) {
                last_log_pct = pct;
                log_line("WRITE_PROGRESS %d%% (%llu / %llu bytes)", pct,
                         (unsigned long long)off, (unsigned long long)Z4OS_COPY_BYTES);
            }
        }
        log_line("COPY_DONE bytes=%llu elapsed_ms=%lld", (unsigned long long)off, now_ms() - t0);
    }

    phase = 3;
    child_progress(wfd, 3, 0, T("刷新 eMMC 缓存…"), T("fsync + 丢弃块设备缓存，确保回读来自 eMMC 介质"));
    if (fsync(dst) != 0) FAIL(T("fsync eMMC 失败: %s"), strerror(errno));
    sync();
    if (ioctl(dst, BLKFLSBUF, 0) != 0) FAIL(T("目标块设备缓存失效失败（BLKFLSBUF）: %s；无法保证回读来自介质"), strerror(errno));
    child_progress(wfd, 3, 100, T("缓存已刷新"), T("开始整盘回读校验"));

    phase = 4;
    {
        uint64_t off = 0;
        long long t0 = now_ms();
        char detail[192];
        child_progress(wfd, 4, 0, T("整盘回读校验…"), "0.00 / 3.69 GiB");
        while (off < Z4OS_COPY_BYTES) {
            if (g_child_abort) FAIL("%s", T("已中止（整盘校验阶段停止）；eMMC 可能未通过校验，请保持 TF 卡并重新运行本工具"));
            size_t n = (size_t)((Z4OS_COPY_BYTES - off < IO_CHUNK) ? (Z4OS_COPY_BYTES - off) : IO_CHUNK);
            if (pread_full(src, buf, n, off) != 0)
                FAIL(T("校验时读取 TF 失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            if (pread_full(dst, buf2, n, off) != 0)
                FAIL(T("校验时读取 eMMC 失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            if (memcmp(buf, buf2, n) != 0) {
                size_t di = 0;
                while (di < n && buf[di] == buf2[di]) di++;
                uint64_t bad = off + (uint64_t)di;
                FAIL(T("整盘回读校验失败：偏移 0x%llx（扇区 %llu）处不一致（eMMC 与 TF 不同）"),
                     (unsigned long long)bad, (unsigned long long)(bad / 512));
            }
            off += n;
            int pct = (int)((off * 100ULL) / Z4OS_COPY_BYTES);
            make_detail(detail, sizeof detail, T("已核对"), off, now_ms() - t0);
            child_progress(wfd, 4, pct, T("整盘回读校验…"), detail);
            if (pct / 10 != last_log_pct / 10) {
                last_log_pct = pct;
                log_line("VERIFY_PROGRESS %d%% (%llu / %llu bytes)", pct,
                         (unsigned long long)off, (unsigned long long)Z4OS_COPY_BYTES);
            }
        }
        log_line("VERIFY_DONE bytes=%llu elapsed_ms=%lld", (unsigned long long)off, now_ms() - t0);
        child_progress(wfd, 4, 100, T("整盘回读校验通过"), T("3,959,422,976 字节逐字节一致"));
    }

    phase = 5;
    child_progress(wfd, 5, 0, T("适配并检查 GPT…"), T("保留 entries / 分区 GUID / 磁盘 GUID / MBR 引导区，仅改 eMMC 尺寸相关字段"));
    if (gpt_build_target_fd(dst, &pf.gpt, target_sectors, err, sizeof err) != 0) goto fail;
    if (fsync(dst) != 0) FAIL(T("fsync 目标 GPT 失败: %s"), strerror(errno));
    sync();
    if (ioctl(dst, BLKFLSBUF, 0) != 0) FAIL(T("目标块设备缓存失效失败（GPT 回读前）: %s"), strerror(errno));
    if (gpt_check_target_fd(dst, target_sectors, &pf.gpt, err, sizeof err) != 0) goto fail;
    child_progress(wfd, 5, 100, T("eMMC GPT 校验通过"), T("写入与校验全部完成"));

    if (g_child_abort) FAIL("%s", T("已中止（完成前收到终止信号）；请保持 TF 卡并重新运行本工具"));
    if (!child_restore(&boot_ro, &data_frozen, &apps_frozen))
        FAIL("%s", T("写入与校验已完成，但源分区解冻 / 恢复 /boot 可写失败；请立即重启（TF 卡仍是救援盘）"));

    free(buf); free(buf2); buf = buf2 = NULL;
    if (dst >= 0) close(dst);
    if (src >= 0) close(src);
    log_line("INSTALL_SUCCESS");
    {
        InstallMsg m;
        memset(&m, 0, sizeof m);
        m.phase = 6; m.percent = 100; m.done = 1; m.ok = 1;
        snprintf(m.msg, sizeof m.msg, "%s", T("写入并校验完成"));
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
        if (!err[0]) snprintf(err, sizeof err, T("安装失败（errno=%d: %s）"), saved, strerror(saved));
        log_line("INSTALL_FAIL: %s", err);
        {
            InstallMsg m;
            memset(&m, 0, sizeof m);
            m.phase = phase; m.percent = 0; m.done = 1; m.ok = 0;
            snprintf(m.msg, sizeof m.msg, "%s", T("写入失败"));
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

/* ------------------------------------------------------------------ backup / restore child jobs (generic whole-eMMC image) */

static void child_common_setup(const char *who)
{
    prctl(PR_SET_PDEATHSIG, SIGTERM);
    struct sigaction sa;
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = child_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    sigaction(SIGHUP, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);
    if (g_log && g_log != stderr) fclose(g_log);
    g_log = fopen(g_log_path, "a");
    if (!g_log) g_log = stderr;
    g_child_abort = 0;
    log_line("%s start pid=%d ppid=%d", who, (int)getpid(), (int)getppid());
}

/* Hash `bytes` from fd[0..bytes) with progress. Returns 0 ok, -1 I/O, -2 aborted. */
static int sha256_fd_progress(int fd, uint64_t bytes, int wfd, int phase, const char *msg,
                              const char *verb, char hex[65])
{
    uint8_t *buf = (uint8_t *)malloc((size_t)IO_CHUNK);
    if (!buf) { errno = ENOMEM; return -1; }
    Sha256 ctx;
    sha256_init(&ctx);
    uint64_t off = 0;
    long long t0 = now_ms();
    char detail[192];
    int last = -1;
    while (off < bytes) {
        if (g_child_abort) { free(buf); errno = EINTR; return -2; }
        size_t n = (size_t)((bytes - off < IO_CHUNK) ? (bytes - off) : IO_CHUNK);
        if (pread_full(fd, buf, n, off) != 0) { int e = errno; free(buf); errno = e; return -1; }
        sha256_update(&ctx, buf, n);
        off += n;
        int pct = (int)((off * 100ULL) / bytes);
        if (pct != last) {
            last = pct;
            make_detail(detail, sizeof detail, verb, off, now_ms() - t0);
            child_progress(wfd, phase, pct, msg, detail);
        }
    }
    uint8_t d[32];
    sha256_final(&ctx, d);
    sha256_hex(d, hex);
    free(buf);
    return 0;
}

static int backup_write_meta(const char *tmpmeta, const char *sha, uint64_t emmc_sectors,
                             char created[32], char *err, size_t errsz)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(created, 32, "%Y-%m-%d %H:%M:%S", &tm);
    uint64_t bytes = emmc_sectors * 512ULL;
    FILE *f = fopen(tmpmeta, "w");
    if (!f) { if (err && errsz) snprintf(err, errsz, T("无法创建备份元数据文件: %s"), strerror(errno)); return -1; }
    fprintf(f, "format=z4os-emmc-backup-v2\n");
    fprintf(f, "bytes=%llu\n", (unsigned long long)bytes);
    fprintf(f, "emmc_sectors=%llu\n", (unsigned long long)emmc_sectors);
    fprintf(f, "sha256=%s\n", sha);
    fprintf(f, "created=%s\n", created);
    fprintf(f, "tool=z4os-emmc-install\n");
    if (fflush(f) != 0 || fsync(fileno(f)) != 0) {
        int e = errno;
        fclose(f);
        if (err && errsz) snprintf(err, errsz, T("写入备份元数据失败: %s"), strerror(e));
        return -1;
    }
    fclose(f);
    return 0;
}

/* Backup the whole eMMC (any system/partition layout) to ROM card.
 * temp image -> SHA read-back -> metadata -> atomically replace old backup. */
static int run_backup_child(int wfd)
{
    int efd = -1, tfd = -1;
    uint8_t *buf = NULL;
    char err[768] = "";
    char sha_raw[65] = "", sha_read[65] = "";
    char tmpimg[300], tmpmeta[300];
    snprintf(tmpimg, sizeof tmpimg, "%s.tmp", BACKUP_IMG);
    snprintf(tmpmeta, sizeof tmpmeta, "%s.tmp", BACKUP_META);
    char created[32] = "";
    int last_log_pct = -1;

    child_common_setup("BACKUP_CHILD");
    if (getppid() == 1) return 1;

#define FAIL(...) do { snprintf(err, sizeof err, __VA_ARGS__); goto fail; } while (0)

    child_progress(wfd, 0, 0, T("验证系统与备份目标…"), T("复查 TF 启动 / eMMC 状态 / ROM 卡空间"));
    Preflight pf;
    if (preflight_generic_base(&pf) != 0) FAIL("%s", pf.err);
    {
        PowerInfo pw;
        power_read(&pw);
        if (!pw.present) FAIL("%s", T("外接电源未连接（请接上电源适配器后再试）"));
    }
    if (g_child_abort) FAIL("%s", T("已中止（收到终止信号）"));
    if (pf.dst_sectors == 0) FAIL("%s", T("无法读取 eMMC 容量"));
    uint64_t emmc_bytes = pf.dst_sectors * 512ULL;
    if (access("/media/roms", W_OK) != 0) FAIL("%s", T("未检测到可写的 ROM 卡（/media/roms）"));
    if (mkdir(BACKUP_DIR, 0755) != 0 && errno != EEXIST) FAIL(T("无法创建备份目录 %s: %s"), BACKUP_DIR, strerror(errno));
    struct stat bst;
    int had_old = stat(BACKUP_IMG, &bst) == 0;
    uint64_t old_size = had_old ? (uint64_t)bst.st_size : 0;
    uint64_t freeb = rom_free_bytes();
    uint64_t need = emmc_bytes + old_size + BACKUP_EXTRA_FREE;
    if (freeb < need)
        FAIL(T("ROM 卡可用空间不足（可用 %.2f GiB，需要 ≥ %.2f GiB；已有备份时需同时容纳新旧备份）"),
             (double)freeb / 1073741824.0, (double)need / 1073741824.0);

    efd = open(DST_DISK, O_RDONLY | O_CLOEXEC);
    if (efd < 0) FAIL(T("无法只读打开 eMMC %s: %s"), DST_DISK, strerror(errno));
    {
        uint64_t dsz = 0;
        if (ioctl(efd, BLKGETSIZE64, &dsz) != 0 || dsz != emmc_bytes)
            FAIL(T("eMMC 容量在启动后发生变化（读到 %llu 字节，期望 %llu）"), (unsigned long long)dsz,
                 (unsigned long long)emmc_bytes);
    }
    log_line("BACKUP_CHILD src=%s sectors=%llu bytes=%llu had_old=%d old_size=%llu free=%llu", DST_DISK,
             (unsigned long long)pf.dst_sectors, (unsigned long long)emmc_bytes, had_old,
             (unsigned long long)old_size, (unsigned long long)freeb);
    child_progress(wfd, 0, 100, T("系统与备份目标校验通过"), T("整盘读取 eMMC（任意系统/分区布局），不解析分区"));

    tfd = open(tmpimg, O_RDWR | O_CREAT | O_TRUNC | O_CLOEXEC, 0644);
    if (tfd < 0) FAIL(T("无法创建备份临时文件 %s: %s"), tmpimg, strerror(errno));
    buf = (uint8_t *)malloc((size_t)IO_CHUNK);
    if (!buf) FAIL("%s", T("内存不足，无法分配 IO 缓冲区"));
    (void)posix_fadvise(efd, 0, 0, POSIX_FADV_SEQUENTIAL);

    /* phase 1: read full eMMC + write tmp image + SHA-256 of eMMC data */
    {
        Sha256 ctx;
        sha256_init(&ctx);
        uint64_t off = 0;
        long long t0 = now_ms();
        char detail[192];
        child_progress(wfd, 1, 0, T("读取 EMMC 并写入备份…"), "0.00 GiB");
        while (off < emmc_bytes) {
            if (g_child_abort) FAIL("%s", T("已中止（收到终止信号）；旧备份保持不变，临时文件将清理"));
            size_t n = (size_t)((emmc_bytes - off < IO_CHUNK) ? (emmc_bytes - off) : IO_CHUNK);
            if (pread_full(efd, buf, n, off) != 0)
                FAIL(T("读取 eMMC 失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            if (pwrite_full(tfd, buf, n, off) != 0)
                FAIL(T("写入 ROM 卡备份失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            sha256_update(&ctx, buf, n);
            off += n;
            int pct = (int)((off * 100ULL) / emmc_bytes);
            make_detail(detail, sizeof detail, T("已读取"), off, now_ms() - t0);
            child_progress(wfd, 1, pct, T("读取 EMMC 并写入备份…"), detail);
            if (pct / 10 != last_log_pct / 10) {
                last_log_pct = pct;
                log_line("BACKUP_COPY_PROGRESS %d%% (%llu / %llu)", pct, (unsigned long long)off,
                         (unsigned long long)emmc_bytes);
            }
        }
        uint8_t d[32];
        sha256_final(&ctx, d);
        sha256_hex(d, sha_raw);
        log_line("BACKUP_COPY_DONE bytes=%llu elapsed_ms=%lld sha256=%s", (unsigned long long)off,
                 now_ms() - t0, sha_raw);
    }
    if (fsync(tfd) != 0) FAIL(T("fsync 备份文件失败: %s"), strerror(errno));

    /* phase 2: read back tmp image and compare SHA-256 with what was read from eMMC */
    {
        int r = sha256_fd_progress(tfd, emmc_bytes, wfd, 2, T("校验备份…"), T("已校验"), sha_read);
        if (r == -2) FAIL("%s", T("已中止（收到终止信号）；旧备份保持不变，临时文件将清理"));
        if (r != 0) FAIL(T("回读备份文件失败: %s"), strerror(errno));
        if (strcmp(sha_raw, sha_read) != 0)
            FAIL("%s", T("备份回读校验失败：SHA-256 不一致（临时文件未替换旧备份）"));
        child_progress(wfd, 2, 100, T("备份回读校验通过"), T("SHA-256 与 eMMC 读取数据一致"));
    }

    /* phase 3: metadata + replace old backup only after full verification */
    child_progress(wfd, 3, 0, T("写入元数据…"), T("记录 eMMC 容量扇区 / SHA-256 / 时间；校验通过后才替换旧备份"));
    if (fsync(tfd) != 0) FAIL(T("fsync 备份镜像失败: %s"), strerror(errno));
    if (backup_write_meta(tmpmeta, sha_raw, pf.dst_sectors, created, err, sizeof err) != 0) goto fail;
    if (rename(tmpimg, BACKUP_IMG) != 0) {
        if (errno == EEXIST) { unlink(BACKUP_IMG); }
        if (rename(tmpimg, BACKUP_IMG) != 0) FAIL(T("替换备份镜像失败: %s"), strerror(errno));
    }
    if (rename(tmpmeta, BACKUP_META) != 0) {
        if (errno == EEXIST) { unlink(BACKUP_META); }
        if (rename(tmpmeta, BACKUP_META) != 0) FAIL(T("写入备份元数据失败: %s"), strerror(errno));
    }
    log_line("BACKUP_SUCCESS file=%s bytes=%llu emmc_sectors=%llu sha256=%s created=%s", BACKUP_IMG,
             (unsigned long long)emmc_bytes, (unsigned long long)pf.dst_sectors, sha_raw, created);
    child_progress(wfd, 4, 100, T("备份完成并通过校验"), T("整盘镜像 / SHA-256 / 元数据全部通过"));

    free(buf);
    if (efd >= 0) close(efd);
    if (tfd >= 0) close(tfd);
    {
        InstallMsg m;
        memset(&m, 0, sizeof m);
        m.phase = 5; m.percent = 100; m.done = 1; m.ok = 1;
        snprintf(m.msg, sizeof m.msg, "%s", T("备份完成"));
        snprintf(m.detail, sizeof m.detail, "SHA-256 %s", sha_raw);
        snprintf(m.err, sizeof m.err, "%s", created);
        msg_write(wfd, &m);
    }
    return 0;

fail:
    {
        int saved = errno;
        if (!err[0]) snprintf(err, sizeof err, T("备份失败（errno=%d: %s）"), saved, strerror(saved));
        log_line("BACKUP_FAIL: %s", err);
        if (tfd >= 0) close(tfd);
        if (efd >= 0) close(efd);
        unlink(tmpimg);
        unlink(tmpmeta);
        {
            InstallMsg m;
            memset(&m, 0, sizeof m);
            m.phase = 3; m.done = 1; m.ok = 0;
            snprintf(m.msg, sizeof m.msg, "%s", T("备份失败"));
            snprintf(m.err, sizeof m.err, "%s", err);
            msg_write(wfd, &m);
        }
    }
    free(buf);
    return 1;
#undef FAIL
}

/* Restore a ROM-card whole-eMMC backup (any system) to eMMC.
 * Requires target eMMC capacity == backup capacity (exact raw restore; no repartitioning). */
static int run_restore_child(int wfd)
{
    int img = -1, dst = -1;
    uint8_t *buf = NULL;
    char err[768] = "";
    char sha_got[65] = "";
    int last_log_pct = -1;

    child_common_setup("RESTORE_CHILD");
    if (getppid() == 1) return 1;

#define FAIL(...) do { snprintf(err, sizeof err, __VA_ARGS__); goto fail; } while (0)

    child_progress(wfd, 0, 0, T("验证系统与备份…"), T("复查 TF 启动 / eMMC 占用 / 备份元数据"));
    Preflight pf;
    if (preflight_generic_base(&pf) != 0) FAIL("%s", pf.err);
    {
        PowerInfo pw;
        power_read(&pw);
        if (!pw.present) FAIL("%s", T("外接电源未连接（请接上电源适配器后再试）"));
    }
    if (g_child_abort) FAIL("%s", T("已中止（收到终止信号）"));
    BackupMeta bm;
    if (backup_meta_read(&bm, err, sizeof err) != 0) goto fail;
    if (bm.emmc_sectors != pf.dst_sectors || bm.bytes != pf.dst_sectors * 512ULL)
        FAIL(T("备份来自 %llu 扇区 eMMC（%llu 字节），当前 eMMC 为 %llu 扇区；整盘原样还原要求容量完全一致，未写入 eMMC。"),
             (unsigned long long)bm.emmc_sectors, (unsigned long long)bm.bytes, (unsigned long long)pf.dst_sectors);
    img = open(BACKUP_IMG, O_RDONLY | O_CLOEXEC);
    if (img < 0) FAIL(T("无法打开备份镜像 %s: %s"), BACKUP_IMG, strerror(errno));
    struct stat ist;
    if (fstat(img, &ist) != 0 || (uint64_t)ist.st_size != bm.bytes)
        FAIL(T("备份镜像大小异常（期望 %llu 字节）"), (unsigned long long)bm.bytes);

    dst = open(DST_DISK, O_RDWR | O_EXCL | O_CLOEXEC);
    if (dst < 0) {
        if (errno == EBUSY) FAIL("%s", T("eMMC 正被占用（挂载或其它进程使用中），拒绝写入"));
        FAIL(T("无法独占打开 eMMC %s（%s），拒绝写入"), DST_DISK, strerror(errno));
    }
    {
        uint64_t dsz = 0;
        if (ioctl(dst, BLKGETSIZE64, &dsz) != 0 || dsz != bm.bytes)
            FAIL(T("eMMC 容量校验失败（读到 %llu 字节，备份为 %llu 字节）"), (unsigned long long)dsz,
                 (unsigned long long)bm.bytes);
        int ro = 0;
        if (ioctl(dst, BLKROGET, &ro) == 0 && ro != 0) FAIL("%s", T("eMMC 处于只读状态，无法写入"));
        log_line("RESTORE_CHILD target=%s sectors=%llu backup_created=%s", DST_DISK,
                 (unsigned long long)pf.dst_sectors, bm.created);
    }
    child_progress(wfd, 0, 100, T("系统与备份预检通过"), T("开始校验备份完整性（不通过绝不写 eMMC）"));

    /* phase 1: SHA-256 of backup file vs metadata */
    {
        int r = sha256_fd_progress(img, bm.bytes, wfd, 1, T("校验备份 SHA-256…"), T("已校验"), sha_got);
        if (r == -2) FAIL("%s", T("已中止（收到终止信号，未写入 eMMC）"));
        if (r != 0) FAIL(T("读取备份镜像失败: %s"), strerror(errno));
        if (strcmp(sha_got, bm.sha256) != 0)
            FAIL("%s", T("备份文件 SHA-256 与元数据不一致（备份可能损坏；未写入 eMMC）"));
        child_progress(wfd, 1, 100, T("备份校验通过"), T("SHA-256 一致；备份为整盘镜像（任意系统/分区布局）"));
        log_line("RESTORE_BACKUP_OK sha256=%s", bm.sha256);
    }

    /* phase 2: write backup image to eMMC (whole disk) */
    buf = (uint8_t *)malloc((size_t)IO_CHUNK);
    if (!buf) FAIL("%s", T("内存不足，无法分配 IO 缓冲区"));
    {
        uint64_t off = 0;
        long long t0 = now_ms();
        char detail[192];
        child_progress(wfd, 2, 0, T("写入 eMMC…"), "0.00 GiB");
        while (off < bm.bytes) {
            if (g_child_abort) FAIL("%s", T("已中止（收到终止信号），eMMC 可能未写完；请保持 TF 卡并重新运行本工具"));
            size_t n = (size_t)((bm.bytes - off < IO_CHUNK) ? (bm.bytes - off) : IO_CHUNK);
            if (pread_full(img, buf, n, off) != 0)
                FAIL(T("读取备份镜像失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            if (pwrite_full(dst, buf, n, off) != 0)
                FAIL(T("写入 eMMC 失败（偏移 0x%llx）: %s"), (unsigned long long)off, strerror(errno));
            off += n;
            int pct = (int)((off * 100ULL) / bm.bytes);
            make_detail(detail, sizeof detail, T("已写"), off, now_ms() - t0);
            child_progress(wfd, 2, pct, T("写入 eMMC…"), detail);
            if (pct / 10 != last_log_pct / 10) {
                last_log_pct = pct;
                log_line("RESTORE_WRITE_PROGRESS %d%% (%llu / %llu)", pct, (unsigned long long)off,
                         (unsigned long long)bm.bytes);
            }
        }
        log_line("RESTORE_COPY_DONE bytes=%llu elapsed_ms=%lld", (unsigned long long)off, now_ms() - t0);
    }

    /* phase 3: flush cache */
    child_progress(wfd, 3, 0, T("刷新 eMMC 缓存…"), T("fsync + 丢弃块设备缓存，确保回读来自 eMMC 介质"));
    if (fsync(dst) != 0) FAIL(T("fsync eMMC 失败: %s"), strerror(errno));
    sync();
    if (ioctl(dst, BLKFLSBUF, 0) != 0) FAIL(T("目标块设备缓存失效失败（BLKFLSBUF）: %s"), strerror(errno));
    child_progress(wfd, 3, 100, T("缓存已刷新"), T("开始整盘回读校验"));

    /* phase 4: read-back SHA of eMMC equals backup SHA */
    {
        int r = sha256_fd_progress(dst, bm.bytes, wfd, 4, T("整盘回读校验…"), T("已核对"), sha_got);
        if (r == -2) FAIL("%s", T("已中止（整盘校验阶段停止）；eMMC 可能未通过校验，请保持 TF 卡并重新运行本工具"));
        if (r != 0) FAIL(T("校验时读取 eMMC 失败: %s"), strerror(errno));
        if (strcmp(sha_got, bm.sha256) != 0)
            FAIL("%s", T("整盘回读校验失败：eMMC 回读 SHA-256 与备份不一致（eMMC 未通过校验，请勿从 eMMC 启动）"));
        child_progress(wfd, 4, 100, T("整盘回读校验通过"), T("SHA-256 与备份一致（整盘逐字节校验）"));
    }

    /* phase 5: final check (raw restore keeps backup's own partition table/bootloader untouched) */
    child_progress(wfd, 5, 100, T("完成检查"), T("整盘原样还原：未修改备份中的分区表 / 引导区"));
    if (g_child_abort) FAIL("%s", T("已中止（完成前收到终止信号）；请保持 TF 卡并重新运行本工具"));
    log_line("RESTORE_SUCCESS bytes=%llu emmc_sectors=%llu sha256=%s", (unsigned long long)bm.bytes,
             (unsigned long long)bm.emmc_sectors, bm.sha256);
    {
        InstallMsg m;
        memset(&m, 0, sizeof m);
        m.phase = 6; m.percent = 100; m.done = 1; m.ok = 1;
        snprintf(m.msg, sizeof m.msg, "%s", T("还原完成"));
        snprintf(m.detail, sizeof m.detail, "SHA-256 %s", bm.sha256);
        snprintf(m.err, sizeof m.err, "%s", bm.created);
        msg_write(wfd, &m);
    }
    free(buf);
    if (img >= 0) close(img);
    if (dst >= 0) close(dst);
    return 0;

fail:
    {
        int saved = errno;
        if (!err[0]) snprintf(err, sizeof err, T("还原失败（errno=%d: %s）"), saved, strerror(saved));
        log_line("RESTORE_FAIL: %s", err);
        free(buf);
        if (img >= 0) close(img);
        if (dst >= 0) close(dst);
        {
            InstallMsg m;
            memset(&m, 0, sizeof m);
            m.phase = 2; m.done = 1; m.ok = 0;
            snprintf(m.msg, sizeof m.msg, "%s", T("还原失败"));
            snprintf(m.err, sizeof m.err, "%s", err);
            msg_write(wfd, &m);
        }
    }
    return 1;
#undef FAIL
}


/* Read /run/z4os/platform.json -> input.<key> (gamepad/power/volume). 0 = ok. */
static int platform_input_path(const char *key, char *out, size_t outsz)
{
    FILE *f = fopen("/run/z4os/platform.json", "rb");
    if (!f) return -1;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    const char *in = strstr(buf, "\"input\"");
    if (!in) return -1;
    in = strchr(in, '{');
    if (!in) return -1;
    const char *end = strchr(in, '}');
    if (!end) return -1;
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(in, pat);
    if (!p || p > end) return -1;
    p += strlen(pat);
    p = strchr(p, ':');
    if (!p || p > end) return -1;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return -1;
    p++;
    const char *q = strchr(p, '"');
    if (!q || q > end) return -1;
    size_t l = (size_t)(q - p);
    if (l == 0 || l >= outsz) return -1;
    memcpy(out, p, l);
    out[l] = 0;
    return 0;
}

/* ------------------------------------------------------------------ input (gamepad evdev) */

typedef struct {
    int fd;
    int a, b, up, down;
} Input;

static void input_open(Input *in)
{
    memset(in, 0, sizeof *in);
    char path[128] = "";
    if (platform_input_path("gamepad", path, sizeof path) != 0 || !path[0])
        snprintf(path, sizeof path, "%s", GAMEPAD_DEV);
    in->fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (in->fd < 0 && strcmp(path, FALLBACK_PAD_DEV) != 0) {
        log_line("input: open %s failed (%s), fallback %s", path, strerror(errno), FALLBACK_PAD_DEV);
        snprintf(path, sizeof path, "%s", FALLBACK_PAD_DEV);
        in->fd = open(path, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    }
    log_line("input: %s %s fd=%d", in->fd >= 0 ? "opened" : "UNAVAILABLE", path, in->fd);
}

static void input_close(Input *in)
{
    if (in->fd >= 0) close(in->fd);
    in->fd = -1;
}

static void input_pump(Input *in, int *a_press, int *b_press, int *up_press, int *down_press)
{
    *a_press = 0; *b_press = 0; *up_press = 0; *down_press = 0;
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
            } else if (ev[i].code == 103 || ev[i].code == 544) {
                if (ev[i].value == 1 && !in->up) *up_press = 1;
                in->up = down;
            } else if (ev[i].code == 108 || ev[i].code == 545) {
                if (ev[i].value == 1 && !in->down) *down_press = 1;
                in->down = down;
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
            snprintf(err, errsz, T("另一个写入 eMMC 的工具正在运行（pid %d）；请等它结束或重启设备后再试。"), pid);
            log_line("LOCK busy pid=%d", pid);
            return -1;
        }
        unlink(p);
        rmdir(LOCK_DIR);
        log_line("LOCK stale removed pid=%d", pid);
    }
    snprintf(err, errsz, T("无法获取安装锁（%s）"), LOCK_DIR);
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
        "/apps/assets/fonts/NotoSansSC-Medium.ttf",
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
    snprintf(m->logpath, sizeof m->logpath, "/run/z4os/emmc-install.log");
}

static int preview_render(SDL_Surface *su, const char *dir, const char *name, const UiModel *m)
{
    render_model(m);
    present_frame();
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", dir, name);
    if (SDL_SaveBMP(su, path) != 0) { log_line("preview save %s failed: %s", path, SDL_GetError()); return -1; }
    log_line("PREVIEW_SAVED %s", path);
    return 0;
}

static int run_preview(const char *dir)
{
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
    m.task = TASK_INSTALL;
    m.phase_names = kPhasesInstall;
    m.nphases = 6;
    m.power = (PowerInfo){ .ac = 1, .usb = 0, .cap = 82, .present = 1, .status = "Charging" };
    m.backup_exists = 1;
    m.backup_bytes = Z4OS_COPY_BYTES;
    m.backup_sectors = Z4OS_LAYOUT_SECTORS;
    snprintf(m.backup_created, sizeof m.backup_created, "2026-12-19 23:40:00");
    snprintf(m.backup_sha, sizeof m.backup_sha, "0123456789abcdef0123456789abcdef0123456789abcdef0123456789abcdef");
    m.rom_free_bytes = 22ULL * 1024ULL * 1024ULL * 1024ULL;

    /* --- main menu --- */
    m.mode = MODE_MENU; m.menu_sel = 0;
    preview_render(su, dir, "00-menu.bmp", &m);
    m.menu_sel = 1; m.backup_exists = 0;
    preview_render(su, dir, "00b-menu-no-backup.bmp", &m);
    m.backup_exists = 1; m.menu_sel = 0;

    /* --- install flow (existing) --- */
    m.mode = MODE_PREFLIGHT;
    preview_render(su, dir, "01-preflight-ok.bmp", &m);
    m.pf.dst_sectors = 124735488ULL;
    preview_render(su, dir, "01b-preflight-ok-large-emmc.bmp", &m);
    m.pf.dst_sectors = Z4OS_LAYOUT_SECTORS;
    m.power = (PowerInfo){ .ac = 0, .usb = 0, .cap = 25, .present = 0, .status = "Discharging" };
    preview_render(su, dir, "02-preflight-nopower.bmp", &m);
    m.power = (PowerInfo){ .ac = 1, .usb = 0, .cap = 82, .present = 1, .status = "Charging" };
    m.mode = MODE_ARMING; m.arm_percent = 62;
    preview_render(su, dir, "03-arming.bmp", &m);
    m.mode = MODE_RUNNING; m.phase = 2; m.percent = 46; m.elapsed_ms = 88000; m.stalled = 0;
    snprintf(m.msg, sizeof m.msg, "%s", T("正在写入 eMMC…"));
    snprintf(m.detail, sizeof m.detail, "%s", T("已写 1.70 / 3.69 GiB · 19.8 MB/s"));
    preview_render(su, dir, "04-writing.bmp", &m);
    m.elapsed_ms = 94000; m.stalled = 1; m.stall_sec = 6; m.phase = 2; m.percent = 46;
    snprintf(m.msg, sizeof m.msg, "%s", T("正在写入 eMMC…"));
    preview_render(su, dir, "05-writing-stall.bmp", &m);
    m.phase = 3; m.percent = 100; m.elapsed_ms = 95000; m.stalled = 1; m.stall_sec = 5;
    snprintf(m.msg, sizeof m.msg, "%s", T("刷新 eMMC 缓存…"));
    snprintf(m.detail, sizeof m.detail, "%s", T("fsync + 丢弃块设备缓存，确保回读来自 eMMC 介质"));
    preview_render(su, dir, "06-flushing-stall.bmp", &m);
    m.phase = 4; m.percent = 63; m.elapsed_ms = 28000; m.stalled = 0;
    snprintf(m.msg, sizeof m.msg, "%s", T("整盘回读校验…"));
    snprintf(m.detail, sizeof m.detail, "%s", T("已核对 2.32 / 3.69 GiB · 84.0 MB/s"));
    preview_render(su, dir, "07-verifying.bmp", &m);
    m.mode = MODE_FAILURE;
    snprintf(m.err, sizeof m.err, "%s", T("整盘回读校验失败：偏移 0x5a3c1000（扇区 3690368）处不一致（eMMC 与 TF 不同）"));
    preview_render(su, dir, "08-failure.bmp", &m);
    m.mode = MODE_FATAL;
    snprintf(m.err, sizeof m.err, "%s", T("当前系统是从内置 eMMC 启动的（root=/dev/mmcblk0p2），不能写入 eMMC。请插入 TF 系统卡并从 TF 启动后运行本工具。"));
    preview_render(su, dir, "09-fatal.bmp", &m);
    m.mode = MODE_SUCCESS; m.err[0] = 0;
    preview_render(su, dir, "10-success.bmp", &m);

    /* --- backup confirm / restore confirm --- */
    m.task = TASK_BACKUP; m.mode = MODE_BACKUP_CONFIRM;
    m.pf.dst_sectors = Z4OS_LAYOUT_SECTORS;
    m.backup_exists = 1; m.backup_bytes = Z4OS_COPY_BYTES; m.backup_sectors = Z4OS_LAYOUT_SECTORS;
    m.rom_free_bytes = 22ULL * 1024ULL * 1024ULL * 1024ULL;
    preview_render(su, dir, "11-backup-confirm.bmp", &m);

    /* generality: e.g. an 8 GB-class original eMMC (15,000,000 sectors = 7.15 GiB), no backup yet */
    m.pf.dst_sectors = 15000000ULL;
    m.backup_exists = 0;
    m.rom_free_bytes = 25ULL * 1024ULL * 1024ULL * 1024ULL;
    preview_render(su, dir, "11b-backup-confirm-8g-emmc.bmp", &m);

    m.task = TASK_RESTORE; m.mode = MODE_RESTORE_CONFIRM;
    m.pf.dst_sectors = Z4OS_LAYOUT_SECTORS;
    m.backup_exists = 1; m.backup_bytes = Z4OS_COPY_BYTES; m.backup_sectors = Z4OS_LAYOUT_SECTORS;
    m.rom_free_bytes = 22ULL * 1024ULL * 1024ULL * 1024ULL;
    preview_render(su, dir, "12-restore-confirm.bmp", &m);

    /* --- backup running / success --- */
    m.task = TASK_BACKUP; m.phase_names = kPhasesBackup; m.nphases = 5;
    m.mode = MODE_RUNNING; m.phase = 1; m.percent = 42; m.elapsed_ms = 115000; m.stalled = 0;
    snprintf(m.msg, sizeof m.msg, "%s", T("读取 EMMC 并写入备份…"));
    snprintf(m.detail, sizeof m.detail, "%s", T("已读取 1.55 / 3.69 GiB · 18.4 MB/s"));
    preview_render(su, dir, "13-backup-running.bmp", &m);
    m.mode = MODE_SUCCESS;
    snprintf(m.backup_created, sizeof m.backup_created, "2026-12-19 23:40:00");
    preview_render(su, dir, "14-backup-success.bmp", &m);

    /* --- restore running / success --- */
    m.task = TASK_RESTORE; m.phase_names = kPhasesRestore; m.nphases = 6;
    m.mode = MODE_RUNNING; m.phase = 2; m.percent = 55; m.elapsed_ms = 132000; m.stalled = 0;
    snprintf(m.msg, sizeof m.msg, "%s", T("写入 eMMC…"));
    snprintf(m.detail, sizeof m.detail, "%s", T("已写 2.03 / 3.69 GiB · 19.2 MB/s"));
    preview_render(su, dir, "15-restore-running.bmp", &m);
    m.mode = MODE_SUCCESS;
    preview_render(su, dir, "16-restore-success.bmp", &m);

    /* --- failures / fatal --- */
    m.task = TASK_BACKUP; m.mode = MODE_FAILURE;
    snprintf(m.err, sizeof m.err, "%s", T("写入 ROM 卡备份失败（偏移 0x40000000）: No space left on device（旧备份保持不变，临时文件已清理）"));
    preview_render(su, dir, "17-backup-failure.bmp", &m);
    m.task = TASK_RESTORE; m.mode = MODE_FAILURE;
    snprintf(m.err, sizeof m.err, "%s", T("整盘回读校验失败：eMMC 回读 SHA-256 与备份不一致（eMMC 未通过校验，请勿从 eMMC 启动）"));
    preview_render(su, dir, "18-restore-failure.bmp", &m);
    m.task = TASK_RESTORE; m.mode = MODE_FATAL;
    snprintf(m.err, sizeof m.err, "%s", T("没有找到 EMMC 备份（/media/roms/EMMC-BACKUP/emmc-system.img）；请先在主菜单执行「备份 EMMC 系统到 ROM 卡」。"));
    preview_render(su, dir, "19-restore-fatal-no-backup.bmp", &m);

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

static int start_child(int task, int *rfd_out, pid_t *pid_out)
{
    int pfd[2];
    if (pipe(pfd) != 0) { log_line("pipe failed: %s", strerror(errno)); return -1; }
    fflush(NULL);
    pid_t pid = fork();
    if (pid < 0) { log_line("fork failed: %s", strerror(errno)); close(pfd[0]); close(pfd[1]); return -1; }
    if (pid == 0) {
        close(pfd[0]);
        int rc;
        if (task == TASK_BACKUP) rc = run_backup_child(pfd[1]);
        else if (task == TASK_RESTORE) rc = run_restore_child(pfd[1]);
        else rc = run_install_child(pfd[1]);
        close(pfd[1]);
        _exit(rc);
    }
    close(pfd[1]);
    int fl = fcntl(pfd[0], F_GETFL, 0);
    if (fl >= 0) (void)fcntl(pfd[0], F_SETFL, fl | O_NONBLOCK);
    *rfd_out = pfd[0];
    *pid_out = pid;
    log_line("UI: child spawned pid=%d task=%d", (int)pid, task);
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

static UiMode mode_for_task(int task)
{
    if (task == TASK_BACKUP) return MODE_BACKUP_CONFIRM;
    if (task == TASK_RESTORE) return MODE_RESTORE_CONFIRM;
    return MODE_PREFLIGHT;
}

static void set_task_phases(UiModel *m)
{
    if (m->task == TASK_BACKUP) { m->phase_names = kPhasesBackup; m->nphases = 5; }
    else if (m->task == TASK_RESTORE) { m->phase_names = kPhasesRestore; m->nphases = 6; }
    else { m->phase_names = kPhasesInstall; m->nphases = 6; }
}

static int run_ui(void)
{
    if (g_log_path[0]) g_log = fopen(g_log_path, "a");
    if (!g_log) g_log = stderr;
    log_line("=== Z4OS eMMC tool UI start pid=%d ===", (int)getpid());

    UiModel m;
    memset(&m, 0, sizeof m);
    preview_logpath(&m);
    snprintf(m.logpath, sizeof m.logpath, "%s", g_log_path[0] ? g_log_path : "/tmp/z4os-emmc-install.log");
    m.menu_sel = 0;
    m.task = TASK_INSTALL;
    m.phase_names = kPhasesInstall;
    m.nphases = 6;
    backup_info_refresh(&m);

    char lerr[256] = "";
    int lock_ok = lock_acquire(lerr, sizeof lerr) == 0;
    int have_lock = lock_ok;
    const char *shot_path = getenv("Z4OS_EMMC_SHOT");
    int shot_done = 0;
    power_read(&m.power);
    if (lock_ok) {
        m.mode = MODE_MENU;
    } else {
        m.mode = MODE_FATAL;
        snprintf(m.err, sizeof m.err, "%s", lerr);
    }

    if (SDL_Init(SDL_INIT_VIDEO) != 0) { log_line("SDL_Init: %s", SDL_GetError()); if (g_log != stderr) fclose(g_log); return 1; }
    if (TTF_Init() != 0) { log_line("TTF_Init: %s", TTF_GetError()); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    if (load_fonts() != 0) { log_line("load_fonts failed"); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    display_rotation_init();
    SDL_Window *win = SDL_CreateWindow("z4os-emmc-install", 0, 0, g_win_w, g_win_h,
                                       SDL_WINDOW_FULLSCREEN | SDL_WINDOW_BORDERLESS);
    if (!win) { log_line("SDL_CreateWindow: %s", SDL_GetError()); free_fonts(); TTF_Quit(); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    g_ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_ren) g_ren = SDL_CreateRenderer(win, -1, 0);
    if (!g_ren) { log_line("SDL_CreateRenderer: %s", SDL_GetError()); SDL_DestroyWindow(win); free_fonts(); TTF_Quit(); SDL_Quit(); if (g_log != stderr) fclose(g_log); return 1; }
    if (g_rot) {
        g_target = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, 1024, 768);
        if (g_target) {
            SDL_SetTextureBlendMode(g_target, SDL_BLENDMODE_NONE);
            log_line("ROTATE: target 1024x768 -> window %dx%d angle=%d dst_pre=(%d,%d,%d,%d)", g_win_w, g_win_h, g_rot, (g_rot == 90 || g_rot == 270) ? (g_win_w - g_win_h) / 2 : 0, (g_rot == 90 || g_rot == 270) ? (g_win_h - g_win_w) / 2 : 0, (g_rot == 90 || g_rot == 270) ? g_win_h : g_win_w, (g_rot == 90 || g_rot == 270) ? g_win_w : g_win_h);
        } else {
            log_line("ROTATE: create target failed: %s; UI will render unrotated in %dx%d", SDL_GetError(), g_win_w, g_win_h);
            g_rot = 0;
        }
    }
    SDL_ShowCursor(SDL_DISABLE);
    log_line("MENU ready: task=0(install)/1(backup)/2(restore); backup_exists=%d", m.backup_exists);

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
    int got_a = 0, got_b = 0, got_up = 0, got_down = 0;
#ifdef EMC_AUTO_TEST
    int auto_task = -1;
    const char *at = getenv("Z4OS_EMMC_AUTO_TASK");
    if (at && !strcmp(at, "backup")) auto_task = TASK_BACKUP;
    else if (at && !strcmp(at, "restore")) auto_task = TASK_RESTORE;
    else if (at && !strcmp(at, "install")) auto_task = TASK_INSTALL;
    if (auto_task >= 0) log_line("AUTO_TEST enabled: task=%d (TEST BUILD ONLY)", auto_task);
#endif

    while (!g_sig && !quit) {
        long long now = now_ms();
        SDL_Event e;
        while (SDL_PollEvent(&e)) { /* ignore window/keyboard events; gamepad is evdev */ }
        input_pump(&in, &got_a, &got_b, &got_up, &got_down);
#ifdef EMC_AUTO_TEST
        if (auto_task >= 0) {
            if (m.mode == MODE_MENU) { m.menu_sel = auto_task; got_a = 1; }
            else if (m.mode == MODE_PREFLIGHT || m.mode == MODE_BACKUP_CONFIRM || m.mode == MODE_RESTORE_CONFIRM) {
                if (m.power.present) got_a = 1;
            } else if (m.mode == MODE_ARMING) {
                in.a = 1; arm_need_release = 0;
                if (!arm_start) arm_start = now - HOLD_MS - 10;
            } else if (m.mode == MODE_SUCCESS) {
                log_line("AUTO_TEST: success -> quit"); exit_code = 0; quit = 1;
            } else if (m.mode == MODE_FAILURE || m.mode == MODE_FATAL) {
                log_line("AUTO_TEST: failed -> quit"); exit_code = 1; quit = 1;
            }
        }
#endif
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
            m.stalled = (age > 3000 && m.phase >= 1 && m.phase < m.nphases);
            m.stall_sec = (int)(age / 1000);

            if (child_done || (child > 0 && waitpid(child, NULL, WNOHANG) == child)) {
                int st = 0;
                if (child_done) { waitpid(child, &st, 0); }
                else {
                    waitpid(child, &st, 0);
                    latest.done = 1; latest.ok = 0;
                    if (m.task == TASK_BACKUP)
                        snprintf(latest.err, sizeof latest.err, T("备份进程异常退出（状态 %d）；旧备份保持不变，eMMC / TF 未被修改。可重新运行本工具重试。"), st);
                    else
                        snprintf(latest.err, sizeof latest.err, T("任务进程异常退出（状态 %d）；eMMC 可能未写完，请保持 TF 卡并重新运行本工具。"), st);
                }
                if (rfd >= 0) { close(rfd); rfd = -1; }
                child = -1;
                emergency_thaw();
                m.err[0] = 0;
                if (latest.ok) {
                    if (m.task == TASK_BACKUP) backup_info_refresh(&m);
                    m.mode = MODE_SUCCESS;
                    log_line("UI: task=%d SUCCESS", m.task);
                } else {
                    m.mode = MODE_FAILURE;
                    snprintf(m.err, sizeof m.err, "%s", latest.err[0] ? latest.err : T("操作未完成"));
                    log_line("UI: task=%d FAILURE: %s", m.task, m.err);
                }
                child_done = 0;
            }
        } else if (m.mode == MODE_MENU) {
            if (got_up) m.menu_sel = (m.menu_sel + 2) % 3;
            if (got_down) m.menu_sel = (m.menu_sel + 1) % 3;
            if (got_b) {
                quit = 1;
            } else if (got_a) {
                m.task = m.menu_sel;
                m.err[0] = 0;
                power_read(&m.power);
                if (!have_lock) {
                    if (lock_acquire(lerr, sizeof lerr) == 0) have_lock = 1;
                    else { m.mode = MODE_FATAL; snprintf(m.err, sizeof m.err, "%s", lerr); }
                }
                if (have_lock) {
                    if (task_preflight(&m) == 0) {
                        set_task_phases(&m);
                        m.mode = mode_for_task(m.task);
                        log_line("UI: menu select task=%d -> mode=%d", m.task, (int)m.mode);
                    } else {
                        m.mode = MODE_FATAL;
                        log_line("UI: menu select task=%d preflight FAIL: %s", m.task, m.err);
                    }
                }
            }
        } else if (m.mode == MODE_PREFLIGHT || m.mode == MODE_BACKUP_CONFIRM || m.mode == MODE_RESTORE_CONFIRM) {
            if (got_b) {
                m.mode = MODE_MENU;
                m.err[0] = 0;
                backup_info_refresh(&m);
            } else if (got_a && m.pf.static_ok && m.power.present) {
                m.return_mode = (int)m.mode;
                m.mode = MODE_ARMING;
                arm_start = 0; m.arm_percent = 0;
                arm_need_release = in.a;
            }
        } else if (m.mode == MODE_ARMING) {
            if (got_b) {
                m.mode = (UiMode)m.return_mode; arm_start = 0; m.arm_percent = 0;
            } else if (!in.a) {
                arm_need_release = 0;
                if (arm_start) { arm_start = 0; m.arm_percent = 0; m.mode = (UiMode)m.return_mode; }
            } else if (!arm_need_release) {
                if (!arm_start) arm_start = now;
                long long held = now - arm_start;
                int pct = (int)(held * 100 / HOLD_MS);
                if (pct > 100) pct = 100;
                m.arm_percent = pct;
                if (pct >= 100) {
                    power_read(&m.power);
                    if (!m.power.present) {
                        m.mode = MODE_FAILURE;
                        snprintf(m.err, sizeof m.err, "%s", T("外接电源已断开，已取消开始；请接上电源后重试。"));
                        log_line("UI: arming aborted: power lost");
                        arm_start = 0; m.arm_percent = 0;
                    } else {
                        memset(&latest, 0, sizeof latest);
                        m.phase = 0; m.percent = 0; m.msg[0] = 0; m.detail[0] = 0;
                        m.err[0] = 0; m.elapsed_ms = 0; m.stalled = 0; m.stall_sec = 0;
                        set_task_phases(&m);
                        if (start_child(m.task, &rfd, &child) != 0) {
                            m.mode = MODE_FAILURE;
                            snprintf(m.err, sizeof m.err, T("无法启动任务子进程：%s"), strerror(errno));
                        } else {
                            m.mode = MODE_RUNNING;
                            run_start = now;
                            last_msg_ms = now;
                            log_line("UI: task=%d RUNNING start", m.task);
                        }
                        arm_start = 0; m.arm_percent = 0;
                    }
                }
            }
        } else if (m.mode == MODE_SUCCESS) {
            if (m.task == TASK_BACKUP) {
                if (got_a) {
                    m.mode = MODE_MENU;
                    backup_info_refresh(&m);
                } else if (got_b) {
                    quit = 1;
                }
            } else {
                if (got_a) {
                    if (do_poweroff() != 0) {
                        m.mode = MODE_FAILURE;
                        snprintf(m.err, sizeof m.err, "%s", T("关机命令执行失败；请手动长按电源键关机，然后拔出 TF 系统卡并从 eMMC 启动。"));
                    } else {
                        sleep(2);
                        quit = 1;
                    }
                } else if (got_b) {
                    m.mode = MODE_MENU;
                    backup_info_refresh(&m);
                }
            }
        } else if (m.mode == MODE_FAILURE || m.mode == MODE_FATAL) {
            if (got_b) {
                m.mode = MODE_MENU;
                m.err[0] = 0;
                backup_info_refresh(&m);
            } else if (got_a) {
                if (!have_lock) {
                    if (lock_acquire(lerr, sizeof lerr) == 0) have_lock = 1;
                    else { m.mode = MODE_FATAL; snprintf(m.err, sizeof m.err, "%s", lerr); }
                }
                if (have_lock) {
                    power_read(&m.power);
                    m.err[0] = 0;
                    if (task_preflight(&m) == 0) {
                        set_task_phases(&m);
                        m.mode = mode_for_task(m.task);
                    } else {
                        m.mode = MODE_FATAL;
                    }
                }
            }
        }

        render_model(&m);
        if (shot_path && shot_path[0] && !shot_done) {
            shot_done = 1;
            uint32_t *pix = (uint32_t *)malloc(1024u * 768u * 4u);
            int shot_rd = -1;
            if (g_target) SDL_SetRenderTarget(g_ren, g_target);
            if (pix) shot_rd = SDL_RenderReadPixels(g_ren, NULL, SDL_PIXELFORMAT_ARGB8888, pix, 1024 * 4);
            if (g_target) SDL_SetRenderTarget(g_ren, NULL);
            if (pix && shot_rd == 0) {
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
        present_frame();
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
    if (g_i18n_en) {
        printf("Z4OS eMMC tool\n"
               "  (no args)            interactive UI (KMSDRM): Main menu -> Write system to eMMC / Back up eMMC to ROM card / Restore backup\n"
               "  --check              read-only install preflight check; exit 0 ready, 2 need external power, 1 fail\n"
               "  --preview <dir>      render UI states to BMP files (no device writes)\n"
               "  --help               this help\n"
               "Backup paths: %s (disk image) + %s (metadata)\n", BACKUP_IMG, BACKUP_META);
    } else {
        printf("Z4OS eMMC 工具\n"
               "  (no args)            interactive UI (KMSDRM): 主菜单 → 写入系统到 eMMC / 备份 EMMC 系统到 ROM 卡 / 还原备份系统\n"
               "  --check              read-only install preflight check; exit 0 ready, 2 need external power, 1 fail\n"
               "  --preview <dir>      render UI states to BMP files (no device writes)\n"
               "  --help               this help\n"
               "备份路径：%s（整盘镜像）+ %s（元数据）\n", BACKUP_IMG, BACKUP_META);
    }
}

int main(int argc, char **argv)
{
    i18n_init();
    const char *env = getenv("Z4OS_EMMC_LOG");
    if (env && env[0]) snprintf(g_log_path, sizeof g_log_path, "%s", env);
    if (argc >= 2 && (!strcmp(argv[1], "--help") || !strcmp(argv[1], "-h"))) { usage(); return 0; }
    if (argc >= 2 && !strcmp(argv[1], "--check")) return run_check();
    if (argc >= 2 && !strcmp(argv[1], "--preview")) return run_preview(argc >= 3 ? argv[2] : "/tmp/z4os-emmc-preview");
    return run_ui();
}
