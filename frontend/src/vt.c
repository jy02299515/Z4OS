/* vt —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* Sway/wlroots 在会话切换时会绕过 KD_GRAPHICS，让 fbcon 把内核日志画到屏幕，
 * 覆盖过渡图（Sway 下表现为闪一下 + 大片 dmesg 文字）。解绑 frame buffer console
 * （只解绑 name 含 "frame buffer" 的 vtconsole；串口/日志不受影响，重启自动恢复），
 * 由每次 UI 启动调用 vt_set_graphics(1) 时执行；不依赖 rootfs/系统配置改动。 */
/* UI 每次启动清零 fb0：防止旧 z4splash/旧过渡图残留在 Sway↔fbdev 交接时被内核显示出来
 * （clean 基线实测：所有背景机制关闭后，/dev/fb0 里旧 splash 仍会在交接时闪出）。 */
static void vt_clear_fb0(void)
{
    int fd = open("/dev/fb0", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return;
    static char z[65536];
    size_t total = 0;
    while (total < 16u * 1024u * 1024u) {
        ssize_t w = write(fd, z, sizeof z);
        if (w <= 0) break;
        total += (size_t)w;
    }
    close(fd);
}

static void vt_unbind_fbcon(void)
{
    for (int i = 0; i < 8; i++) {
        char np[96], bp[96], nm[64];
        snprintf(np, sizeof np, "/sys/class/vtconsole/vtcon%d/name", i);
        snprintf(bp, sizeof bp, "/sys/class/vtconsole/vtcon%d/bind", i);
        FILE *f = fopen(np, "r");
        if (!f) continue;
        nm[0] = 0;
        if (!fgets(nm, sizeof nm, f)) { fclose(f); continue; }
        fclose(f);
        if (!strstr(nm, "frame buffer")) continue;
        FILE *w = fopen(bp, "w");
        if (w) { fputs("0\n", w); fclose(w); }
    }
}

void vt_set_graphics(int graphics)
{
    if (graphics) { vt_unbind_fbcon(); vt_clear_fb0(); }
    const char *devs[] = { "/dev/tty1", "/dev/tty0", NULL };
    for (int i = 0; devs[i]; i++) {
        int fd = open(devs[i], O_RDWR | O_NOCTTY);
        if (fd < 0) continue;
        ioctl(fd, KDSETMODE, graphics ? KD_GRAPHICS : KD_TEXT);
        close(fd);
        return;
    }
}

/* Sway 会话的背景层过渡图（launch.sh 也内嵌同一段）：
 * 在 Sway 会话里用 swaymsg 把背景设为 splash.png；前端/游戏全屏窗口盖住它。
 * 前端退出瞬间旧 Sway 露出 splash；新 Sway 的 launch.sh 开头再设 splash；
 * 游戏/应用首帧盖住 → 从前端最后一帧到游戏第一帧都由过渡图覆盖。
 * 注意：sway-ipc socket 可能同时存在旧会话的 stale 文件，逐个试到当前可用的。 */
const char *sway_bg_sh(void)
{
    /* 仅用于「旧 Sway」：前端退出前把当前会话背景设为 splash（最新 socket 优先，快）。 */
    return "if [ \"${Z4OS_STACK:-}\" = \"sway\" ] && [ -x /usr/bin/swaymsg ] && [ -r /apps/emulators/splash.png ]; then "
           "for zs in $(ls -t /run/z4os/sway-ipc.*.sock 2>/dev/null); do [ -S \"$zs\" ] || continue; "
           "if SWAYSOCK=\"$zs\" /usr/bin/swaymsg -t get_version >/dev/null 2>&1; then "
           "SWAYSOCK=\"$zs\" /usr/bin/swaymsg output '*' bg /apps/emulators/splash.png fit >/dev/null 2>&1 && break; "
           "fi; done; fi\n";
}

void sway_splash_bg(void)
{
    const char *st = getenv("Z4OS_STACK");
    if (!st || strcmp(st, "sway") != 0) return;
    if (access("/usr/bin/swaymsg", X_OK) != 0 || access("/apps/emulators/splash.png", R_OK) != 0) return;
    /* 让下一次 Sway 从第一帧就带 splash：bind tracked z4os-sway wrapper（配置里 output * bg splash fit）。
     * rootfs 只读，仅本次开机有效；失败不影响旧逻辑。 */
    if (access("/apps/emulators/z4os-sway", X_OK) == 0) {
        (void)!system("grep -q ' /usr/bin/z4os-sway ' /proc/mounts || mount --bind /apps/emulators/z4os-sway /usr/bin/z4os-sway 2>/dev/null");
    }
    (void)!system(sway_bg_sh());   /* 旧 Sway 背景 → splash */
    usleep(80000);                 /* 等 swaybg 画一帧再让 UI 退出 */
}

/* 退出到模拟器前先铺一帧过渡图：DRM 释放瞬间屏幕就是这张图。
 * Sway：先改当前会话背景层（上面），再写 fb0（KMS 回退沿用）；KMS 仍靠 z4splash。 */
void paint_splash(void)
{
    /* 最小一致方案：旧 Sway 背景 → splash；新 Sway 由 bind 的 wrapper 配置首帧 splash。
     * 不写 z4splash/fb0、不在 launch.sh 设背景（避免 swaybg 重启/闪帧）；UI 启动清 fb0 防残留。 */
    sway_splash_bg();
}




