/*
 * sdlui - SDL2 软件渲染 UI 测试（Z4OS 前端推荐路线）
 *
 * 为什么用软件渲染：
 *   libmali 的用户态 EGL 在同一进程内既要被合成器用、又要给客户端用时会拿不到
 *   EGL display（SDL 报 "Could not get EGL display"），而 UI 前端只需要 2D
 *   贴图 + 文字，软件渲染在 A53 上跑 1024x768 完全够，且不依赖 GPU 驱动版本。
 *
 * 验证内容：
 *   - SDL2 wayland 视频后端 + SDL_Renderer（software）
 *   - SDL2_ttf 文字（DejaVu）
 *   - 手柄/键盘事件
 *   - 15 秒后自动退出（按任意键提前退）
 */
#include <stdio.h>
#include <string.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>

int main(void)
{
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_JOYSTICK) != 0) {
        fprintf(stderr, "SDL_Init 失败: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("sdlui", SDL_WINDOWPOS_CENTERED,
                                       SDL_WINDOWPOS_CENTERED, 1024, 768,
                                       SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    if (!win) {
        fprintf(stderr, "CreateWindow 失败: %s\n", SDL_GetError());
        return 1;
    }
    printf("窗口创建成功，video driver = %s\n", SDL_GetCurrentVideoDriver());

    /* 明确要求软件渲染，避免落回 GL 路径 */
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) {
        fprintf(stderr, "CreateRenderer 失败: %s\n", SDL_GetError());
        return 1;
    }
    SDL_RendererInfo info;
    SDL_GetRendererInfo(ren, &info);
    printf("渲染器 = %s (flags=0x%x)\n", info.name, info.flags);

    int w = 1024, h = 768;
    SDL_GetRendererOutputSize(ren, &w, &h);
    printf("输出尺寸 = %dx%d\n", w, h);

    /* 字体 */
    TTF_Init();
    const char *paths[] = {
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/dejavu/DejaVuSans-Bold.ttf",
        NULL
    };
    TTF_Font *font = NULL;
    for (int i = 0; paths[i] && !font; i++)
        font = TTF_OpenFont(paths[i], 40);
    printf("字体 = %s\n", font ? "已加载" : "未找到");

    SDL_Color white = { 255, 255, 255, 255 };
    char line[128];
    snprintf(line, sizeof(line), "Z4OS  SDL2 %dx%d  %s", w, h, info.name);

    printf("开始渲染 15 秒（按任意键退出）\n");
    fflush(stdout);

    Uint32 start = SDL_GetTicks();
    int running = 1, frame = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT || e.type == SDL_KEYDOWN || e.type == SDL_JOYBUTTONDOWN)
                running = 0;
        }

        /* 渐变背景：用横条渐变模拟（软件渲染很便宜） */
        for (int y = 0; y < h; y += 4) {
            Uint8 r = (Uint8)(y * 255 / h);
            Uint8 g = (Uint8)((frame * 3 + y) % 256);
            Uint8 b = (Uint8)(128 + 127 * ((y / 4 + frame) % 2));
            SDL_SetRenderDrawColor(ren, r, g, b, 255);
            SDL_Rect row = { 0, y, w, 4 };
            SDL_RenderFillRect(ren, &row);
        }

        /* 移动方块 + 文字 */
        SDL_SetRenderDrawColor(ren, 255, 255, 255, 255);
        SDL_Rect box = { (frame * 12) % (w - 120), h / 2 - 60, 120, 120 };
        SDL_RenderFillRect(ren, &box);

        if (font) {
            SDL_Surface *surf = TTF_RenderUTF8_Blended(font, line, white);
            if (surf) {
                SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, surf);
                SDL_Rect dst = { 40, 40, surf->w, surf->h };
                SDL_RenderCopy(ren, tex, NULL, &dst);
                SDL_DestroyTexture(tex);
                SDL_FreeSurface(surf);
            }
            const char *hint = "Z4OS SDL2 UI test - press any key";
            SDL_Surface *s2 = TTF_RenderUTF8_Blended(font, hint, white);
            if (s2) {
                SDL_Texture *t2 = SDL_CreateTextureFromSurface(ren, s2);
                SDL_Rect d2 = { 40, h - 80, s2->w, s2->h };
                SDL_RenderCopy(ren, t2, NULL, &d2);
                SDL_DestroyTexture(t2);
                SDL_FreeSurface(s2);
            }
        }

        SDL_RenderPresent(ren);
        SDL_Delay(33);                 /* ~30fps */
        frame++;
        if (SDL_GetTicks() - start > 15000)
            running = 0;
    }

    printf("渲染结束，共 %d 帧，用时 %u ms\n", frame, SDL_GetTicks() - start);
    if (font) TTF_CloseFont(font);
    TTF_Quit();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
