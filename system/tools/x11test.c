/*
 * x11test - XWayland 验证客户端
 *
 * 用最原始的 Xlib 直接创建窗口并画图，不做任何额外依赖：
 *   - 连 DISPLAY（应为 XWayland 的 :0）
 *   - 建 640x480 窗口，填色、画方框、写文字
 *   - 响应 Expose，10 秒后自动退出
 *
 * 编译（Buildroot 工具链，链接 libX11）：
 *   $HOST/bin/aarch64-buildroot-linux-gnu-gcc x11test.c -o x11test \
 *       -I$STAGING/usr/include -L$STAGING/usr/lib -lX11
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <X11/Xlib.h>
#include <X11/Xutil.h>

int main(int argc, char **argv)
{
    int secs = (argc > 1) ? atoi(argv[1]) : 10;

    Display *d = XOpenDisplay(NULL);
    if (!d) {
        fprintf(stderr, "X11: 无法打开 DISPLAY='%s'\n",
                getenv("DISPLAY") ? getenv("DISPLAY") : "(未设置)");
        return 1;
    }
    printf("X11: 已连接 server='%s' vendor='%s' version=%d.%d screens=%d\n",
           ServerVendor(d), ServerVendor(d),
           ProtocolVersion(d), VendorRelease(d), ScreenCount(d));

    int scr = DefaultScreen(d);
    Window root = RootWindow(d, scr);
    int w = 640, h = 480;

    Window win = XCreateSimpleWindow(d, root, 50, 50, w, h, 4,
                                     WhitePixel(d, scr), BlackPixel(d, scr));
    XStoreName(d, win, "Z4OS XWayland Test");
    XSelectInput(d, win, ExposureMask | KeyPressMask | StructureNotifyMask);
    XMapWindow(d, win);
    XFlush(d);
    printf("X11: 窗口已创建 %dx%d 并 map\n", w, h);

    GC gc = XCreateGC(d, win, 0, NULL);
    XSetForeground(d, gc, WhitePixel(d, scr));

    const char *msg = "Z4OS XWayland OK";
    XFontStruct *font = XLoadQueryFont(d, "fixed");
    if (font) XSetFont(d, gc, font->fid);

    time_t end = time(NULL) + secs;
    int frames = 0;
    while (time(NULL) < end) {
        while (XPending(d)) {
            XEvent ev;
            XNextEvent(d, &ev);
            if (ev.type == KeyPress) { end = 0; break; }
            if (ev.type == Expose) {
                /* 渐变背景 */
                for (int y = 0; y < h; y += 2) {
                    unsigned long c = ((y * 255 / h) << 16) | 0x0040a0;
                    XSetForeground(d, gc, c);
                    XDrawLine(d, win, gc, 0, y, w, y);
                }
                XSetForeground(d, gc, WhitePixel(d, scr));
                XDrawRectangle(d, win, gc, 20, 20, w - 40, h - 40);
                XDrawString(d, win, gc, 40, h / 2, msg, (int)strlen(msg));
                XFlush(d);
                frames++;
            }
        }
        usleep(33000);
    }

    printf("X11: 结束，处理 %d 次 Expose\n", frames);
    if (font) XFreeFont(d, font);
    XFreeGC(d, gc);
    XDestroyWindow(d, win);
    XCloseDisplay(d);
    return 0;
}
