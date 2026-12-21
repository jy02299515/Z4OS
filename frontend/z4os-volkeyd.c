/* z4os-volkeyd —— 全局音量键唯一处理者（2026-12-19）
 *
 * 统一架构：
 *   - 本守护是唯一读取音量键 evdev（KEY_VOLUMEDOWN/UP 114/115）的进程：
 *     按住 400ms 后每 120ms 调一步（±5），调 z4os-volume set（PipeWire 默认 sink；
 *     mono 模式下默认 sink = z4os_mono_sink）并落盘 /data/config/volume。
 *   - 前端 z4os-ui 与 z4run 不再读音量键：只轮询 /data/config/volume，值变化时
 *     更新 UI 状态 / 弹各自现有 OSD（前端画条+文字；z4run 显示预渲染 PNG）。
 *   - 独立模拟器（PPSSPP / Flycast / Ymir / Azahar / PS2 ...）与 Moonlight 串流：
 *     由本守护调 PipeWire sink 音量 → 生效；它们不画 OSD（不配合画不了，全局 OSD 需抢
 *     DRM/Wayland 图层，不可靠）。
 *   - 当前镜像：前端启动时 vol_daemon_spawn() 拉起本守护（rootfs 只读，不能装 systemd 单元）；
 *     下次镜像可启用 z4os-volkeyd.service 开机常驻（pidfile 单实例，与前端拉起不冲突）。
 *   - 单实例：/run/z4os/z4os-volkeyd.pid。
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <time.h>
#include <poll.h>
#include <linux/input.h>

#define DEFAULT_DEV "/dev/input/event2"
#define KEY_VOL_DOWN 114
#define KEY_VOL_UP   115
#define VOL_STEP     5
#define INITIAL_MS   400
#define REPEAT_MS    120

static volatile sig_atomic_t g_stop;

static void on_signal(int sig) { (void)sig; g_stop = 1; }

static long long now_ms(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long long)ts.tv_sec * 1000 + ts.tv_nsec / 1000000;
}

static int read_volume(void)
{
    int v = -1;
    FILE *f = fopen("/data/config/volume", "r");
    if (f) {
        if (fscanf(f, "%d", &v) != 1) v = -1;
        fclose(f);
    }
    if (v < 0 || v > 100) v = 50;
    return v;
}

static void set_volume(int v)
{
    char cmd[160];
    if (access("/usr/bin/z4os-volume", X_OK) == 0)
        snprintf(cmd, sizeof(cmd), "/usr/bin/z4os-volume set %d >/dev/null 2>&1", v);
    else
        snprintf(cmd, sizeof(cmd), "z4os-volume set %d >/dev/null 2>&1", v);
    if (system(cmd) != 0) { /* 失败不退出：下次按键再试 */ }
    fprintf(stderr, "z4os-volkeyd: 音量 %d%%\n", v);
}

static void step_volume(int delta)
{
    int v = read_volume() + delta;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    set_volume(v);
}

static int read_pid(const char *path)
{
    int p = -1;
    FILE *f = fopen(path, "r");
    if (f) {
        if (fscanf(f, "%d", &p) != 1) p = -1;
        fclose(f);
    }
    return p;
}

static int pid_is_volkeyd(int pid)
{
    if (pid <= 1) return 0;
    char path[64];
    snprintf(path, sizeof(path), "/proc/%d/comm", pid);
    FILE *f = fopen(path, "r");
    if (!f) return 0;
    char b[64];
    int ok = fgets(b, sizeof(b), f) && strncmp(b, "z4os-volkeyd", 12) == 0;
    fclose(f);
    return ok;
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

int main(int argc, char **argv)
{
    /* Prefer platform.json input.volume (AIS: event1; NGP45H: event2); fall back to argv/default. */
    char pdev[128] = "";
    for (int i = 0; i < 150 && !pdev[0]; i++) {
        if (platform_input_path("volume", pdev, sizeof pdev) == 0 && pdev[0]) break;
        if (access("/run/z4os/platform.json", F_OK) == 0) break;
        usleep(100000);
    }
    const char *dev = pdev[0] ? pdev : ((argc > 1 && argv[1][0]) ? argv[1] : DEFAULT_DEV);
    fprintf(stderr, "z4os-volkeyd: dev=%s (platform.json=%s)\n", dev, pdev[0] ? "yes" : "no");
    const char *pidfile = (access("/run/z4os", W_OK) == 0) ? "/run/z4os/z4os-volkeyd.pid"
                                                            : "/tmp/z4os-volkeyd.pid";
    {
        int old = read_pid(pidfile);
        if (pid_is_volkeyd(old)) {
            fprintf(stderr, "z4os-volkeyd: already running pid=%d\n", old);
            return 0;
        }
    }

    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = on_signal;
    sigaction(SIGTERM, &sa, NULL);
    sigaction(SIGINT, &sa, NULL);
    signal(SIGHUP, SIG_IGN);

    int fd = open(dev, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
    if (fd < 0) {
        fprintf(stderr, "z4os-volkeyd: open %s: %s\n", dev, strerror(errno));
        return 1;
    }
    {
        FILE *pf = fopen(pidfile, "w");
        if (pf) { fprintf(pf, "%d\n", (int)getpid()); fclose(pf); }
    }
    fprintf(stderr, "z4os-volkeyd: start dev=%s pid=%d\n", dev, (int)getpid());

    int held = 0, delta = 0;
    long long next = 0;
    while (!g_stop) {
        struct pollfd pfd = { fd, POLLIN, 0 };
        int pr = poll(&pfd, 1, 20);
        if (pr > 0 && (pfd.revents & POLLHUP) && !(pfd.revents & POLLIN))
            usleep(20000);   /* 仅测试用 FIFO 无写端时避免忙等；真实 evdev 不会 POLLHUP */
        if (pr > 0 && (pfd.revents & POLLIN)) {
            struct input_event ev[32];
            ssize_t n;
            while ((n = read(fd, ev, sizeof(ev))) > 0) {
                int cnt = (int)(n / (ssize_t)sizeof(ev[0]));
                for (int i = 0; i < cnt; i++) {
                    if (ev[i].type != EV_KEY) continue;
                    if (ev[i].code != KEY_VOL_DOWN && ev[i].code != KEY_VOL_UP) continue;
                    if (ev[i].value == 1) {
                        held = ev[i].code;
                        delta = (ev[i].code == KEY_VOL_UP) ? VOL_STEP : -VOL_STEP;
                        next = now_ms() + INITIAL_MS;
                        step_volume(delta);
                    } else if (ev[i].value == 0) {
                        if (held == ev[i].code) held = 0;
                    }
                    /* value==2（驱动 repeat）忽略：由本守护统一连发，避免双计 */
                }
            }
        }
        if (held && now_ms() >= next) {
            next = now_ms() + REPEAT_MS;
            step_volume(delta);
        }
    }
    close(fd);
    {
        int p = read_pid(pidfile);
        if (p == (int)getpid()) unlink(pidfile);
    }
    return 0;
}
