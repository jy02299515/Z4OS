/*
 * gles-info.c —— 打印当前 EGL/GLES 驱动的版本与关键扩展（用于对比不同 libmali blob）
 * 用 SDL2 + kmsdrm 开一个窗口拿上下文；跑 3 秒退出。
 */
#include <SDL2/SDL.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <GLES3/gl3.h>

int main(void)
{
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        printf("SDL_Init 失败: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 2);
    SDL_Window *w = SDL_CreateWindow("gles-info", 0, 0, 640, 480,
                                     SDL_WINDOW_OPENGL | SDL_WINDOW_SHOWN);
    if (!w) { printf("CreateWindow 失败: %s\n", SDL_GetError()); return 1; }
    SDL_GLContext c = SDL_GL_CreateContext(w);
    if (!c) { printf("CreateContext 失败: %s\n", SDL_GetError()); return 1; }

    typedef const GLubyte *(*getstr_t)(GLenum);
    typedef const GLubyte *(*getstr_i_t)(GLenum, GLuint);
    typedef void (*getint_t)(GLenum, GLint *);
    getstr_t gs = (getstr_t)SDL_GL_GetProcAddress("glGetString");
    getstr_i_t gsi = (getstr_i_t)SDL_GL_GetProcAddress("glGetStringi");
    getint_t gi = (getint_t)SDL_GL_GetProcAddress("glGetIntegerv");

    printf("VENDOR   = %s\n", gs ? gs(GL_VENDOR) : "?");
    printf("RENDERER = %s\n", gs ? gs(GL_RENDERER) : "?");
    printf("VERSION  = %s\n", gs ? gs(GL_VERSION) : "?");
    printf("GLSL     = %s\n", gs ? gs(GL_SHADING_LANGUAGE_VERSION) : "?");

    if (gsi && gi) {
        GLint n = 0;
        gi(GL_NUM_EXTENSIONS, &n);
        printf("扩展数   = %d\n", n);
        const char *keys[] = {
            "GL_EXT_buffer_storage",
            "GL_EXT_shader_framebuffer_fetch",
            "GL_ARM_shader_framebuffer_fetch",
            "GL_ARM_shader_framebuffer_fetch_depth_stencil",
            "GL_EXT_multisampled_render_to_texture",
            "GL_KHR_debug",
            "GL_EXT_texture_filter_anisotropic",
            "GL_OES_texture_float_linear",
            "GL_EXT_EGL_image_storage",
            "GL_EXT_disjoint_timer_query",
            NULL,
        };
        for (int k = 0; keys[k]; k++) {
            int found = 0;
            for (GLint i = 0; i < n; i++) {
                const char *e = (const char *)gsi(GL_EXTENSIONS, i);
                if (e && !strcmp(e, keys[k])) { found = 1; break; }
            }
            printf("  %-48s %s\n", keys[k], found ? "有" : "-");
        }
    } else {
        const char *ext = (const char *)gs(GL_EXTENSIONS);
        printf("扩展串长度 = %u\n", (unsigned)(ext ? strlen(ext) : 0));
    }

    /* 全量导出扩展（Z4OS_GLES_ALL=1），方便和其它 blob 做 diff */
    if (gsi && gi && getenv("Z4OS_GLES_ALL")) {
        GLint n2 = 0;
        gi(GL_NUM_EXTENSIONS, &n2);
        for (GLint i = 0; i < n2; i++) {
            const char *e = (const char *)gsi(GL_EXTENSIONS, i);
            if (e) printf("EXT %s\n", e);
        }
    }

    /* 简单渲染一帧确认可用 */
    glClearColor(0.1f, 0.1f, 0.2f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    SDL_GL_SwapWindow(w);
    printf("SWAP OK\n");
    SDL_GL_DeleteContext(c);
    SDL_DestroyWindow(w);
    SDL_Quit();
    return 0;
}
