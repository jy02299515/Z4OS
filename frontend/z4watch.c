/* z4watch —— 给独立模拟器套一层「退出组合键」守护
 *
 * 用法: z4watch <命令> [参数...]
 *
 * - 启动子进程，把 stdin/stdout/stderr 原样继承
 * - 读 /run/z4os/platform.json 的 input.gamepad（多机型；读不到回退 /dev/input/event3）：
 *   SELECT(314) + START(315) 同时按下 → SIGTERM 子进程，3 秒内没退出再 SIGKILL
 * - 子进程退出后，z4watch 以相同退出码退出（让 supervisor 正确判断）
 * - 调试：Z4WATCH_DEVICE 覆盖输入设备；Z4WATCH_PLATFORM_JSON 覆盖 platform.json 路径
 *
 * 2026-12-23 修复：旧版写死 /dev/input/event3，AIS gamepad=event5（event3 是音量键），
 * 导致所有走 z4watch 的独立模拟器（PSP/DC/Ymir/3DS/PS2/Wii/DSperate/Flash/NW.js/PortMaster…）
 * SELECT+START 退出失效；改为与 z4run/z4os-volkeyd 一样读 platform.json。
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <errno.h>
#include <sys/wait.h>
#include <poll.h>
#include <linux/input.h>
#include <sys/prctl.h>
#include <sys/stat.h>

static pid_t g_child;
static pid_t g_osd = -1;
static volatile int g_stop;

static void on_sig(int s) { (void)s; g_stop = 1; }

/* ===== z4os-osd：sway 会话内全局音量/亮度 OSD =====
 * 只覆盖独立模拟器/Moonlight/Port（z4watch 启动的会话）；UI/z4run 继续用原有 OSD，
 * 避免双 OSD；KMS 栈不启用。OSD 失败不影响游戏。
 * 2026-12-23 v0.3.6：layer-shell overlay，见 frontend/z4os-osd.c */
static void osd_stop(void)
{
    if (g_osd <= 0) return;
    kill(g_osd, SIGTERM);
    for (int i = 0; i < 30; i++) {
        int st;
        pid_t w = waitpid(g_osd, &st, WNOHANG);
        if (w == g_osd) { g_osd = -1; return; }
        usleep(10000);
    }
    kill(g_osd, SIGKILL);
    waitpid(g_osd, NULL, 0);
    g_osd = -1;
}

static void osd_start(void)
{
    const char *stack = getenv("Z4OS_STACK");
    const char *wd = getenv("WAYLAND_DISPLAY");
    if (!stack || strcmp(stack, "sway") != 0) return;
    if (!wd || !wd[0]) return;
    if (access("/apps/frontend/z4os-osd", X_OK) != 0) return;
    mkdir("/run/z4os/cache", 0755);   /* fontconfig 可写缓存（rootfs 只读；避免 No writable cache directories） */
    pid_t p = fork();
    if (p < 0) return;
    if (p == 0) {
        prctl(PR_SET_PDEATHSIG, SIGTERM);
        setenv("XDG_CACHE_HOME", "/run/z4os/cache", 1);
        int lf = open("/data/logs/osd.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf < 0) lf = open("/tmp/z4os-osd.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) { dup2(lf, 1); dup2(lf, 2); if (lf > 2) close(lf); }
        execl("/apps/frontend/z4os-osd", "z4os-osd", (char *)NULL);
        _exit(127);
    }
    g_osd = p;
    fprintf(stderr, "z4watch: OSD 已启动 (pid %d)\n", (int)p);
}

/* 取手柄 evdev 路径：Z4WATCH_DEVICE 覆盖 → platform.json input.gamepad → 回退 event3 */
static int gamepad_from_platform(char *out, size_t outsz)
{
    const char *env = getenv("Z4WATCH_DEVICE");
    if (env && env[0]) { snprintf(out, outsz, "%s", env); return 0; }
    const char *pj = getenv("Z4WATCH_PLATFORM_JSON");
    if (!pj || !pj[0]) pj = "/run/z4os/platform.json";
    FILE *f = fopen(pj, "r");
    if (!f) return -1;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    const char *in = strstr(buf, "\"input\"");
    if (!in) return -1;
    in = strchr(in, '{');
    if (!in) return -1;
    const char *end = strchr(in, '}');
    if (!end) return -1;
    const char *p = strstr(in, "\"gamepad\"");
    if (!p || p > end) return -1;
    p += strlen("\"gamepad\"");
    p = strchr(p, ':');
    if (!p || p > end) return -1;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return -1;
    p++;
    const char *q = strchr(p, '"');
    if (!q || q > end) return -1;
    size_t l = (size_t)(q - p);
    if (l == 0 || l >= outsz || strncmp(p, "/dev/input/", 11) != 0) return -1;
    memcpy(out, p, l);
    out[l] = 0;
    return 0;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: z4watch <cmd> [args...]\n");
        return 2;
    }
    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    pid_t pid = fork();
    if (pid < 0) { perror("fork"); return 1; }
    if (pid == 0) {
        execvp(argv[1], &argv[1]);
        perror("execvp");
        _exit(127);
    }
    g_child = pid;
    fprintf(stderr, "z4watch: 已启动 %s (pid %d)，SELECT+START 退出\n", argv[1], (int)pid);
    osd_start();

    char dev[128] = {0};
    if (gamepad_from_platform(dev, sizeof(dev)) != 0)
        snprintf(dev, sizeof(dev), "%s", "/dev/input/event3");
    int fd = open(dev, O_RDONLY | O_NONBLOCK);
    if (fd < 0) fprintf(stderr, "z4watch: 打不开手柄 %s，退出键不可用\n", dev);
    else fprintf(stderr, "z4watch: 退出键监听 %s（SELECT+START）\n", dev);

    int sel = 0, sta = 0;
    int status = 0;
    int killed = 0;
    unsigned kill_at = 0;

    for (;;) {
        int w = waitpid(g_child, &status, WNOHANG);
        if (w == g_child) break;
        if (g_stop) { kill(g_child, SIGTERM); g_stop = 0; killed = 1; kill_at = 0; }

        if (fd >= 0) {
            struct input_event ev[32];
            ssize_t n;
            while ((n = read(fd, ev, sizeof(ev))) > 0) {
                int cnt = (int)(n / sizeof(ev[0]));
                for (int i = 0; i < cnt; i++) {
                    if (ev[i].type != EV_KEY) continue;
                    int down = ev[i].value != 0;
                    if (ev[i].code == 314) sel = down;
                    else if (ev[i].code == 315) sta = down;
                }
            }
            if (sel && sta && !killed) {
                fprintf(stderr, "z4watch: SELECT+START → 结束模拟器\n");
                kill(g_child, SIGTERM);
                killed = 1;
                kill_at = 0;
            }
        }
        if (killed) {
            if (kill_at == 0) kill_at = 1;
            else {
                /* 3 秒后强杀 */
                static int t;
                if (++t > 300) { kill(g_child, SIGKILL); }
            }
        }
        struct pollfd p = { fd, POLLIN, 0 };
        poll(&p, fd >= 0 ? 1 : 0, 10);
    }

    osd_stop();
    if (WIFEXITED(status)) {
        int rc = WEXITSTATUS(status);
        fprintf(stderr, "z4watch: 子进程退出 rc=%d\n", rc);
        return rc;
    }
    fprintf(stderr, "z4watch: 子进程被信号终止\n");
    return 1;
}
