// z4os-idle.c —— 空闲管理：关屏 → 挂起
//
// 为什么需要：系统原本没有任何空闲策略，用户忘记关机就会亮屏跑一夜（实测耗光电池）。
//   前端 settings.json 的 standby 只是 UI 层待机，不省电；真正的省电必须系统挂起。
//
// 策略（/data/config/idle_screen、idle_suspend、suspend_on_ac；运行中热加载）：
//   idle_screen=120        空闲多少秒关背光（0=禁用）
//   idle_suspend=600       空闲多少秒挂起（0=禁用）
//   suspend_on_ac=0        插着充电时是否也挂起（默认不挂起，只关屏）
//
// 抑制条件（任一成立就不挂起）：
//   - /data/config/launch.json 存在（游戏即将/正在运行）
//   - 前端不在跑且没有兜底 UI（避免把正在启动的系统挂起）
//
// 依赖：/sys/class/backlight/*/brightness、/usr/bin/z4os-power
// 日志：/data/logs/idle.log
//
// 编译：aarch64-buildroot-linux-gnu-gcc z4os-idle.c -o z4os-idle

#define _GNU_SOURCE
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <dirent.h>
#include <errno.h>
#include <poll.h>
#include <time.h>
#include <sys/stat.h>
#include <linux/input.h>

#define MAXFD 48

static int ifd[MAXFD];
static int nifd = 0;
static int screen_off = 0;
static int saved_bl = -1;
static char bl_path[256] = {0};

static long now_s(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (long)ts.tv_sec;
}

static long read_long(const char *path, long def)
{
    FILE *f = fopen(path, "r");
    if (!f) return def;
    long v = def;
    if (fscanf(f, "%ld", &v) != 1) v = def;
    fclose(f);
    return v;
}

static void find_backlight(void)
{
    DIR *d = opendir("/sys/class/backlight");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        snprintf(bl_path, sizeof(bl_path),
                 "/sys/class/backlight/%s/brightness", e->d_name);
        if (access(bl_path, W_OK) == 0) break;
        bl_path[0] = 0;
    }
    closedir(d);
}

static void set_backlight(int v)
{
    if (!bl_path[0]) return;
    FILE *f = fopen(bl_path, "w");
    if (!f) return;
    fprintf(f, "%d\n", v);
    fclose(f);
}

static void logmsg(const char *fmt, ...)
{
    FILE *f = fopen("/data/logs/idle.log", "a");
    if (!f) return;
    va_list ap;
    va_start(ap, fmt);
    char ts[32];
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    strftime(ts, sizeof(ts), "%F %T", &tm);
    fprintf(f, "[%s] ", ts);
    vfprintf(f, fmt, ap);
    fputc('\n', f);
    va_end(ap);
    fclose(f);
}

static void open_inputs(void)
{
    DIR *d = opendir("/dev/input");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && nifd < MAXFD) {
        if (strncmp(e->d_name, "event", 5) != 0) continue;
        char p[300];
        snprintf(p, sizeof(p), "/dev/input/%s", e->d_name);
        int fd = open(p, O_RDONLY | O_NONBLOCK);
        if (fd >= 0) ifd[nifd++] = fd;
    }
    closedir(d);
}


static int frontend_running(void)
{
    return system("pidof z4os-ui >/dev/null 2>&1") == 0 ||
           system("pidof z4os-fallback-ui >/dev/null 2>&1") == 0;
}

int main(void)
{
    long idle_screen = read_long("/data/config/idle_screen", 120);
    long idle_suspend = read_long("/data/config/idle_suspend", 600);
    long suspend_on_ac = read_long("/data/config/suspend_on_ac", 0);

    find_backlight();
    open_inputs();
    if (nifd == 0) {
        fprintf(stderr, "z4os-idle: 没有 /dev/input/event*，退出\n");
        return 1;
    }
    logmsg("start: screen=%lds suspend=%lds on_ac=%ld bl=%s fds=%d",
           idle_screen, idle_suspend, suspend_on_ac,
           bl_path[0] ? bl_path : "(none)", nifd);

    long last = now_s();
    int suspended = 0;


    for (;;) {
        struct pollfd pfd[MAXFD];
        for (int i = 0; i < nifd; i++) {
            pfd[i].fd = ifd[i];
            pfd[i].events = POLLIN;
            pfd[i].revents = 0;
        }
        int r = poll(pfd, nifd, 1000);
        int active = 0;
        if (r > 0) {
            for (int i = 0; i < nifd; i++) {
                if (!(pfd[i].revents & POLLIN)) continue;
                struct input_event ev;
                while (read(ifd[i], &ev, sizeof(ev)) == (ssize_t)sizeof(ev)) {
                    if (ev.type == EV_KEY) {
                        active = 1;
                    } else if (ev.type == EV_REL) {
                        if (ev.value != 0) active = 1;
                    } else if (ev.type == EV_ABS) {
                        /* 2026-12-23 摇杆死区：|value|<=100 视为中位噪声（AIS 的 ABS_RY 会偶发 -108 之类漂移）。
                         * ABS_HAT0X/Y 是 ±1 的 d-pad，值为非 0 仍算活动。 */
                        if (ev.code == ABS_HAT0X || ev.code == ABS_HAT0Y) {
                            if (ev.value) active = 1;
                        } else if (ev.value > 100 || ev.value < -100) {
                            active = 1;
                        }
                    }
                }
            }
        } else if (r < 0 && errno != EINTR) {
            usleep(200000);
        }

        long t = now_s();
        if (active) {
            last = t;
            if (screen_off) {
                set_backlight(saved_bl > 0 ? saved_bl : 200);
                screen_off = 0;
                suspended = 0;
                logmsg("activity: backlight restored to %d", saved_bl);
            }
            continue;
        }

        long idle = t - last;

        /* 配置热加载：前端里改「待机时间」后无需重启 z4os-idle 即生效。
         * 旧版只在 main() 启动时读一次 → AIS 一直用开机时的 300s，改成 30 分钟也没用。 */
        {
            static long cfg_t = 0;
            if (t - cfg_t >= 2 || cfg_t == 0) {
                cfg_t = t;
                long ns = read_long("/data/config/idle_screen", idle_screen);
                long nsu = read_long("/data/config/idle_suspend", idle_suspend);
                long nac = read_long("/data/config/suspend_on_ac", suspend_on_ac);
                if (ns != idle_screen || nsu != idle_suspend || nac != suspend_on_ac) {
                    idle_screen = ns; idle_suspend = nsu; suspend_on_ac = nac;
                    logmsg("config reload: screen=%lds suspend=%lds on_ac=%ld",
                           idle_screen, idle_suspend, suspend_on_ac);
                    /* 已关屏时把待机改成「永不/更长」→ 立即恢复背光 */
                    if (screen_off && idle_screen > 0 && (idle < idle_screen || ns <= 0)) {
                        set_backlight(saved_bl > 0 ? saved_bl : 200);
                        screen_off = 0;
                        logmsg("config reload: backlight restored to %d", saved_bl);
                    }
                }
            }
        }

        if (!screen_off && idle_screen > 0 && idle >= idle_screen) {
            /* 游戏 / APPS 工具（含 eMMC 工具）运行时前端不在跑：不要因“无输入”关屏。
             * 旧版只对 suspend 做了这个判断 → eMMC 写盘 5 分钟无输入就黑屏。 */
            if (!frontend_running()) {
                last = t;
                continue;
            }
            saved_bl = (int)read_long(bl_path, 200);
            if (saved_bl <= 0) saved_bl = 200;
            set_backlight(0);
            screen_off = 1;
            logmsg("idle %lds: backlight off (saved %d)", idle, saved_bl);
        }

        if (!suspended && idle_suspend > 0 && idle >= idle_suspend) {
            if (!frontend_running()) {
                last = t;
                continue;
            }
            if (suspend_on_ac == 0 && read_long("/sys/class/power_supply/ac/online", 0) == 1) {
                last = t;   /* 充电中不挂起 */
                continue;
            }
            logmsg("idle %lds: suspend", idle);
            system("/usr/bin/z4os-power suspend >/dev/null 2>&1");
            /* 2026-12-23: resume 后不论有没有输入事件都要回到可再次待机的状态。
             * 旧逻辑 suspended=1 只有输入事件才清 → 非输入事件唤醒后永远不再挂起。 */
            suspended = 0;
            last = now_s();
            if (screen_off) {
                set_backlight(saved_bl > 0 ? saved_bl : 200);
                screen_off = 0;
                logmsg("resume: backlight restored to %d", saved_bl);
            }
        }
    }
    return 0;
}
