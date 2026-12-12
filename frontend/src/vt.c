/* vt —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void vt_set_graphics(int graphics)
{
    const char *devs[] = { "/dev/tty1", "/dev/tty0", NULL };
    for (int i = 0; devs[i]; i++) {
        int fd = open(devs[i], O_RDWR | O_NOCTTY);
        if (fd < 0) continue;
        ioctl(fd, KDSETMODE, graphics ? KD_GRAPHICS : KD_TEXT);
        close(fd);
        return;
    }
}

/* 退出到模拟器前先铺一帧过渡图：DRM 释放瞬间屏幕就是这张图。 */


void paint_splash(void)
{
    if (access("/apps/emulators/z4splash", X_OK) != 0) return;
    if (system("/apps/emulators/z4splash /apps/emulators/splash.png 000000 >/dev/null 2>&1") != 0) { }
}




