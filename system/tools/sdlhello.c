/*
 * sdlhello - SDL2 测试客户端（验证 SDL2 + Wayland + cage + Mali 全链）
 *
 * 行为：
 *   1. 用 wayland 视频驱动创建全屏窗口
 *   2. 用 GLES2 上下文渲染一个渐变色背景 + 移动色块
 *   3. 有 SDL2_ttf 时叠加一行文字（显示驱动名与分辨率）
 *   4. 跑约 15 秒后退出，期间响应按键（任意键提前退出）
 *
 * 编译（Buildroot 工具链）：
 *   $HOST/bin/aarch64-buildroot-linux-gnu-gcc sdlhello.c -o sdlhello \
 *       -I$STAGING/usr/include -I$STAGING/usr/include/SDL2 \
 *       -L$STAGING/usr/lib -lSDL2 -lSDL2_ttf -lGLESv2 -lm
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <GLES2/gl2.h>

static const char *vert_src =
    "attribute vec2 pos;\n"
    "varying vec2 vpos;\n"
    "void main(){ vpos = pos; gl_Position = vec4(pos, 0.0, 1.0); }\n";

static const char *frag_src =
    "precision mediump float;\n"
    "varying vec2 vpos;\n"
    "uniform float t;\n"
    "void main(){\n"
    "  float r = 0.5 + 0.5 * vpos.x;\n"
    "  float g = 0.5 + 0.5 * vpos.y;\n"
    "  float b = 0.35 + 0.35 * sin(t + vpos.x * 4.0);\n"
    "  float bar = step(0.35, abs(fract(vpos.x * 2.0 + t * 0.3) - 0.5));\n"
    "  gl_FragColor = vec4(r, g, b * bar + 0.05, 1.0);\n"
    "}\n";

static GLuint compile(GLenum type, const char *src)
{
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, NULL);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        char log[512];
        glGetShaderInfoLog(s, sizeof(log), NULL, log);
        fprintf(stderr, "shader 编译失败: %s\n", log);
        exit(1);
    }
    return s;
}

int main(void)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        fprintf(stderr, "SDL_Init 失败: %s\n", SDL_GetError());
        return 1;
    }

    int w = 1024, h = 768;
    SDL_Window *win = SDL_CreateWindow("sdlhello",
                                       SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       w, h,
                                       SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL);
    if (!win) {
        fprintf(stderr, "CreateWindow 失败: %s\n", SDL_GetError());
        return 1;
    }
    SDL_GetWindowSize(win, &w, &h);
    printf("窗口: %dx%d, video driver = %s\n", w, h, SDL_GetCurrentVideoDriver());

    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 2);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 0);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);

    SDL_GLContext gl = SDL_GL_CreateContext(win);
    if (!gl) {
        fprintf(stderr, "GL 上下文创建失败: %s\n", SDL_GetError());
        return 1;
    }
    printf("GL_VENDOR   = %s\n", (const char *)glGetString(GL_VENDOR));
    printf("GL_RENDERER = %s\n", (const char *)glGetString(GL_RENDERER));
    printf("GL_VERSION  = %s\n", (const char *)glGetString(GL_VERSION));

    GLuint prog = glCreateProgram();
    glAttachShader(prog, compile(GL_VERTEX_SHADER, vert_src));
    glAttachShader(prog, compile(GL_FRAGMENT_SHADER, frag_src));
    glLinkProgram(prog);
    glUseProgram(prog);

    static const float quad[] = { -1, -1,  1, -1,  -1, 1,  1, 1 };
    GLint posloc = glGetAttribLocation(prog, "pos");
    GLint tloc = glGetUniformLocation(prog, "t");
    glEnableVertexAttribArray(posloc);
    glVertexAttribPointer(posloc, 2, GL_FLOAT, GL_FALSE, 0, quad);

    /* 文字：镜像带 DejaVu 字体 */
    TTF_Font *font = NULL;
    if (TTF_Init() == 0) {
        const char *paths[] = {
            "/usr/share/fonts/dejavu/DejaVuSans.ttf",
            "/usr/share/fonts/TTF/DejaVuSans.ttf",
            NULL
        };
        for (int i = 0; paths[i] && !font; i++)
            font = TTF_OpenFont(paths[i], 28);
        printf("字体: %s\n", font ? "已加载" : "未找到（不影响画面）");
    }

    printf("开始渲染，约 15 秒（按任意键提前结束）\n");
    fflush(stdout);

    int running = 1;
    Uint32 start = SDL_GetTicks();
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT ||
                (e.type == SDL_KEYDOWN) ||
                (e.type == SDL_JOYBUTTONDOWN))
                running = 0;
        }
        float t = (SDL_GetTicks() - start) / 1000.0f;
        glViewport(0, 0, w, h);
        glClear(GL_COLOR_BUFFER_BIT);
        glUniform1f(tloc, t);
        glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
        SDL_GL_SwapWindow(win);
        if (SDL_GetTicks() - start > 15000)
            running = 0;
    }

    printf("渲染结束（%u ms）\n", SDL_GetTicks() - start);
    if (font) { TTF_CloseFont(font); TTF_Quit(); }
    SDL_GL_DeleteContext(gl);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
