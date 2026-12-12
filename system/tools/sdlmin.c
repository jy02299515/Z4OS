/* sdlmin - 逐步定位 SDL2 + Wayland 崩溃点 */
#include <stdio.h>
#include <SDL2/SDL.h>

#define STEP(msg) do { fprintf(stderr, "[STEP] %s\n", msg); fflush(stderr); } while (0)

int main(void)
{
    STEP("1. SDL_Init(VIDEO)");
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "  FAIL: %s\n", SDL_GetError());
        return 1;
    }
    fprintf(stderr, "  OK driver = %s\n", SDL_GetCurrentVideoDriver());

    STEP("2. CreateWindow (non-GL)");
    SDL_Window *w = SDL_CreateWindow("sdlmin", 0, 0, 1024, 768,
                                     SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    if (!w) { fprintf(stderr, "  FAIL: %s\n", SDL_GetError()); return 1; }
    STEP("  OK window");

    STEP("3. SDL_GetWindowSurface");
    SDL_Surface *s = SDL_GetWindowSurface(w);
    if (!s) { fprintf(stderr, "  FAIL: %s\n", SDL_GetError()); return 1; }
    fprintf(stderr, "  OK surface %dx%d bpp=%d\n", s->w, s->h, s->format->BitsPerPixel);

    STEP("4. 填充颜色");
    SDL_FillRect(s, NULL, SDL_MapRGB(s->format, 200, 40, 40));
    STEP("  OK fill");

    STEP("5. SDL_UpdateWindowSurface");
    if (SDL_UpdateWindowSurface(w) != 0) { fprintf(stderr, "  FAIL: %s\n", SDL_GetError()); return 1; }
    STEP("  OK update");

    STEP("6. 保持 6 秒");
    for (int i = 0; i < 60; i++) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) { }
        SDL_FillRect(s, NULL, SDL_MapRGB(s->format, (i * 4) % 256, 40, 160));
        SDL_UpdateWindowSurface(w);
        SDL_Delay(100);
    }
    STEP("7. 全部通过，退出");
    SDL_DestroyWindow(w);
    SDL_Quit();
    return 0;
}
