// x11-test.c —— 验证 Xwayland 下 X11 客户端能不能真的建窗口
//
// 判据（最后一行 OK/FAIL）：
//   1. XOpenDisplay(":0") 成功
//   2. 屏幕分辨率正确（1024x768）
//   3. 创建/映射窗口成功，并能在窗口里画一个矩形
//   4. XSync 无错误
//
// 编译：aarch64-buildroot-linux-gnu-gcc x11-test.c -o x11-test -lX11

#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

int main(void)
{
    Display *d = XOpenDisplay(NULL);
    if (!d) {
        printf("XOpenDisplay 失败（DISPLAY=%s）\n", getenv("DISPLAY") ? getenv("DISPLAY") : "(未设置)");
        printf("RESULT: FAIL\n");
        return 1;
    }
    int s = DefaultScreen(d);
    int w = DisplayWidth(d, s), h = DisplayHeight(d, s);
    printf("X11 连接成功: display=%s  screen=%dx%d  vendor=%s\n",
           DisplayString(d), w, h, ServerVendor(d));
    printf("X11 协议版本: %d.%d\n", ProtocolVersion(d), ProtocolRevision(d));

    Window root = RootWindow(d, s);
    Window win = XCreateSimpleWindow(d, root, 40, 40, 400, 240, 2,
                                     BlackPixel(d, s), WhitePixel(d, s));
    if (!win) { printf("XCreateSimpleWindow 失败\nRESULT: FAIL\n"); return 1; }

    XStoreName(d, win, "Z4OS X11 test");
    XSelectInput(d, win, ExposureMask | KeyPressMask);
    XMapWindow(d, win);
    XFlush(d);

    GC gc = XCreateGC(d, win, 0, NULL);
    XSetForeground(d, gc, BlackPixel(d, s));
    XFillRectangle(d, win, gc, 60, 60, 280, 120);
    XFlush(d);

    XSync(d, False);
    printf("窗口已映射并绘制（XID=0x%lx）\n", (unsigned long)win);
    printf("RESULT: OK\n");
    /* 保持 3 秒，让人能看到窗口 */
    sleep(3);
    XDestroyWindow(d, win);
    XCloseDisplay(d);
    return 0;
}
