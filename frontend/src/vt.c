/* vt —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* Sway/wlroots 在会话切换时会绕过 KD_GRAPHICS，让 fbcon 把内核日志画到屏幕，
 * 覆盖过渡图（Sway 下表现为闪一下 + 大片 dmesg 文字）。解绑 frame buffer console
 * （只解绑 name 含 "frame buffer" 的 vtconsole；串口/日志不受影响，重启自动恢复），
 * 由每次 UI 启动调用 vt_set_graphics(1) 时执行；不依赖 rootfs/系统配置改动。 */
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
    if (graphics) vt_unbind_fbcon();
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
    return "if [ \"${Z4OS_STACK:-}\" = \"sway\" ] && [ -x /usr/bin/swaymsg ] && [ -r /apps/emulators/splash.png ]; then "
           "for zs in /run/z4os/sway-ipc.*.sock; do [ -S \"$zs\" ] || continue; "
           "if SWAYSOCK=\"$zs\" /usr/bin/swaymsg -t get_version >/dev/null 2>&1; then "
           "SWAYSOCK=\"$zs\" /usr/bin/swaymsg output '*' bg /apps/emulators/splash.png fit >/dev/null 2>&1 && break; "
           "fi; done; fi\n";
}

void sway_splash_bg(void)
{
    const char *st = getenv("Z4OS_STACK");
    if (!st || strcmp(st, "sway") != 0) return;
    if (access("/usr/bin/swaymsg", X_OK) != 0 || access("/apps/emulators/splash.png", R_OK) != 0) return;
    /* 让下一次 Sway（新游戏会话/重启前端）从第一帧就带 splash 背景：
     * tracked z4os-sway wrapper 在生成的 sway 配置里追加 output * bg splash fit；
     * rootfs 是只读 squashfs，用 bind-mount 覆盖 /usr/bin/z4os-sway（仅本次开机；
     * 重启后原 wrapper 启动首个前端会话，UI 首次退出/重启前再绑）。失败不影响旧逻辑。 */
    if (access("/apps/emulators/z4os-sway", X_OK) == 0) {
        (void)!system("grep -q ' /usr/bin/z4os-sway ' /proc/mounts || mount --bind /apps/emulators/z4os-sway /usr/bin/z4os-sway 2>/dev/null");
    }
    (void)!system(sway_bg_sh());
    usleep(80000);   /* 等 swaybg 画出一帧再让 UI 退出，避免旧 Sway 露黑底 */
}

/* 退出到模拟器前先铺一帧过渡图：DRM 释放瞬间屏幕就是这张图。
 * Sway：先改当前会话背景层（上面），再写 fb0（KMS 回退沿用）；KMS 仍靠 z4splash。 */
void paint_splash(void)
{
    const char *st = getenv("Z4OS_STACK");
    int sway = st && strcmp(st, "sway") == 0;
    if (sway) {
        sway_splash_bg();
        /* Sway 下过渡图只走背景层，不再写旧 z4splash/fb0（避免两套重复/闪烁）。
         * 只有目标确实是 KMS 独占（eMMC 工具：system=emmc + needs=kms）才额外写 fb0。 */
        int emmc_kms = 0;
        FILE *f = fopen("/data/config/launch.json", "r");
        if (f) {
            char b[1024];
            size_t n = fread(b, 1, sizeof b - 1, f);
            fclose(f);
            b[n] = 0;
            if (strstr(b, "\"system\":\"emmc\"") || strstr(b, "\"system\": \"emmc\"")) emmc_kms = 1;
        }
        if (!emmc_kms) return;
    }
    if (access("/apps/emulators/z4splash", X_OK) != 0) return;
    if (system("/apps/emulators/z4splash /apps/emulators/splash.png 000000 >/dev/null 2>&1") != 0) { }
}




