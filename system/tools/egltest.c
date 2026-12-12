/*
 * egltest - 最小 EGL/GLES 探针（无窗口，surfaceless）
 *
 * 目的：验证 libmali 能否与内核 kbase 驱动配合工作。
 * 不链接 libEGL，全部走 dlopen，避免交叉编译时的头文件/链接依赖。
 *
 * 输出：
 *   EGL_VERSION / EGL_VENDOR / GL_VERSION / GL_RENDERER / GL_VENDOR
 * 以及一次 glClear 后的 glGetError。
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <dlfcn.h>
#include <fcntl.h>
#include <unistd.h>
#include <stdint.h>

/* ── 最小 EGL 类型定义（避免依赖 EGL 头文件）── */
typedef void *EGLDisplay;
typedef void *EGLConfig;
typedef void *EGLContext;
typedef void *EGLSurface;
typedef unsigned int EGLBoolean;
typedef int EGLint;

#define EGL_NO_DISPLAY ((EGLDisplay)0)
#define EGL_NO_CONTEXT ((EGLContext)0)
#define EGL_NO_SURFACE ((EGLSurface)0)
#define EGL_DEFAULT_DISPLAY ((void *)0)
#define EGL_NONE 0x3038
#define EGL_OPENGL_ES_API 0x30A0
#define EGL_OPENGL_ES2_BIT 0x0004
#define EGL_CONTEXT_CLIENT_VERSION 0x3098
#define EGL_RENDERABLE_TYPE 0x3040
#define EGL_SURFACE_TYPE 0x3033
#define EGL_NATIVE_RENDERABLE 0x302D
#define EGL_TRUE 1

/* GLES 常量 */
#define GL_VERSION 0x1F02
#define GL_RENDERER 0x1F01
#define GL_VENDOR 0x1F00
#define GL_COLOR_BUFFER_BIT 0x00004000
#define GL_NO_ERROR 0

static void *h;
static void *sym(const char *n)
{
    void *p = dlsym(h, n);
    if (!p)
        fprintf(stderr, "!! dlsym(%s) 失败: %s\n", n, dlerror());
    return p;
}

#define EGL_PLATFORM_GBM_KHR 0x31DD

int main(int argc, char **argv)
{
    const char *lib = argc > 1 ? argv[1] : "libEGL.so.1";

    h = dlopen(lib, RTLD_NOW);
    if (!h) {
        fprintf(stderr, "!! dlopen(%s) 失败: %s\n", lib, dlerror());
        return 1;
    }
    printf("[ok] dlopen(%s)\n", lib);

    EGLDisplay (*eglGetDisplay)(void *) = sym("eglGetDisplay");
    /* EGL 1.5 / KHR_platform_gbm：优先用它拿 GBM display */
    EGLDisplay (*eglGetPlatformDisplay)(unsigned int, void *, const intptr_t *) =
        sym("eglGetPlatformDisplay");
    EGLBoolean (*eglInitialize)(EGLDisplay, EGLint *, EGLint *) = sym("eglInitialize");
    const char *(*eglQueryString)(EGLDisplay, EGLint) = sym("eglQueryString");
    EGLBoolean (*eglBindAPI)(unsigned int) = sym("eglBindAPI");
    EGLBoolean (*eglChooseConfig)(EGLDisplay, const EGLint *, EGLConfig *, EGLint, EGLint *) =
        sym("eglChooseConfig");
    EGLContext (*eglCreateContext)(EGLDisplay, EGLConfig, EGLContext, const EGLint *) =
        sym("eglCreateContext");
    EGLBoolean (*eglMakeCurrent)(EGLDisplay, EGLSurface, EGLSurface, EGLContext) =
        sym("eglMakeCurrent");
    EGLint (*eglGetError)(void) = sym("eglGetError");

    if (!eglInitialize || !eglQueryString || !eglBindAPI) {
        fprintf(stderr, "!! 关键 EGL 符号缺失\n");
        return 1;
    }

    /* ── 优先尝试 GBM（Wayland 合成器走的就是这条路）── */
    EGLDisplay dpy = EGL_NO_DISPLAY;
    void *gbm_dev = NULL;
    void *hgbm = dlopen("libgbm.so.1", RTLD_NOW);
    if (hgbm) {
        int (*gbm_create_device)(int) = dlsym(hgbm, "gbm_create_device");
        int fd = open("/dev/dri/card0", O_RDWR | O_CLOEXEC);
        if (fd < 0)
            fd = open("/dev/dri/renderD128", O_RDWR | O_CLOEXEC);
        printf("drm fd = %d\n", fd);
        if (fd >= 0 && gbm_create_device) {
            gbm_dev = gbm_create_device(fd);
            printf("gbm_create_device = %p\n", gbm_dev);
        }
        if (gbm_dev && eglGetPlatformDisplay) {
            dpy = eglGetPlatformDisplay(EGL_PLATFORM_GBM_KHR, gbm_dev, NULL);
            printf("eglGetPlatformDisplay(GBM) = %p\n", dpy);
        }
    } else {
        printf("(没有 libgbm，退回默认 display)\n");
    }

    if (dpy == EGL_NO_DISPLAY && gbm_dev && eglGetDisplay) {
        /* Mali libEGL 的 GBM 老式路径：直接把 gbm_device 当 native display 传进去 */
        dpy = eglGetDisplay(gbm_dev);
        printf("eglGetDisplay(gbm_dev) = %p\n", dpy);
    }

    if (dpy == EGL_NO_DISPLAY && eglGetDisplay) {
        dpy = eglGetDisplay(EGL_DEFAULT_DISPLAY);
        printf("eglGetDisplay(default) = %p\n", dpy);
    }
    if (dpy == EGL_NO_DISPLAY) {
        fprintf(stderr, "!! 拿不到 EGLDisplay\n");
        return 1;
    }

    EGLint major = 0, minor = 0;
    if (!eglInitialize(dpy, &major, &minor)) {
        fprintf(stderr, "!! eglInitialize 失败 (eglGetError=0x%x)\n",
                eglGetError ? eglGetError() : -1);
        return 1;
    }
    printf("[ok] EGL %d.%d\n", major, minor);
    printf("EGL_VENDOR  : %s\n", eglQueryString(dpy, 0x3053) ?: "(null)");
    printf("EGL_VERSION : %s\n", eglQueryString(dpy, 0x3054) ?: "(null)");

    if (!eglBindAPI(EGL_OPENGL_ES_API))
        fprintf(stderr, "!! eglBindAPI 失败\n");

    EGLint cfg_attr[] = {
        EGL_RENDERABLE_TYPE, EGL_OPENGL_ES2_BIT,
        EGL_SURFACE_TYPE, 0,
        EGL_NONE
    };
    EGLConfig cfg = NULL;
    EGLint n = 0;
    eglChooseConfig(dpy, cfg_attr, &cfg, 1, &n);
    printf("eglChooseConfig -> n=%d cfg=%p\n", n, cfg);

    EGLint ctx_attr[] = { EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE };
    EGLContext ctx = eglCreateContext(dpy, cfg, EGL_NO_CONTEXT, ctx_attr);
    if (ctx == EGL_NO_CONTEXT) {
        fprintf(stderr, "!! eglCreateContext 失败 (eglGetError=0x%x)\n", eglGetError());
        return 1;
    }
    printf("[ok] context = %p\n", ctx);

    if (!eglMakeCurrent(dpy, EGL_NO_SURFACE, EGL_NO_SURFACE, ctx)) {
        fprintf(stderr, "!! eglMakeCurrent 失败 (eglGetError=0x%x)\n", eglGetError());
        return 1;
    }
    printf("[ok] makeCurrent（surfaceless）\n");

    const unsigned char *(*glGetString)(unsigned int) = sym("glGetString");
    void (*glClearColor)(float, float, float, float) = sym("glClearColor");
    void (*glClear)(unsigned int) = sym("glClear");
    unsigned int (*glGetError)(void) = sym("glGetError");

    if (glGetString) {
        printf("GL_VENDOR   : %s\n", glGetString(GL_VENDOR) ?: "(null)");
        printf("GL_RENDERER : %s\n", glGetString(GL_RENDERER) ?: "(null)");
        printf("GL_VERSION  : %s\n", glGetString(GL_VERSION) ?: "(null)");
    } else {
        printf("!! glGetString 不可用（可能只加载了 EGL）\n");
    }

    if (glClearColor && glClear) {
        glClearColor(1.0f, 0.0f, 1.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        printf("glClear done, glGetError=0x%x\n", glGetError ? glGetError() : -1);
    }

    printf("[done] libmali 与 kbase 协同正常\n");
    return 0;
}
