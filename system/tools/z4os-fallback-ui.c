/*
 * z4os-fallback-ui - 兜底 UI（内置在只读系统 P2，几十 KB）
 *
 * 什么时候出现：
 *   - /data/config/frontend.cmd 没有配置
 *   - 配置的程序不存在 / 启动失败
 *   - P3 (/apps) 没挂上
 *
 * 它要保证「屏幕永远不是黑的，而且告诉你为什么」：
 *   - 大标题 Z4OS
 *   - 一行主状态（未配置前端 / 程序不存在 / 前端崩溃退出 rc=N）
 *   - 平台信息（分辨率、模式、可用路径）
 *   - 电量 / 时间
 *   - 底部提示：怎么放前端（/apps/frontend + /data/config/frontend.cmd）
 *
 * 用 SDL2 软件渲染 + KMSDRM：不依赖 GPU 驱动，GPU 出问题时也能显示。
 */
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <unistd.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <ifaddrs.h>
#include <netinet/in.h>
#include <arpa/inet.h>

static char g_msg[256] = "前端未配置";
static char g_detail[256] = "";
static char g_last_err[192] = "";

static void read_state(void)
{
    FILE *f;
    char line[256];

    /* 上一局/上次崩溃 */
    f = fopen("/data/logs/frontend.exit.json", "r");
    if (f) {
        if (fgets(line, sizeof(line), f)) {
            char *rc = strstr(line, "\"rc\":");
            if (rc) snprintf(g_last_err, sizeof(g_last_err), "上次前端退出 rc=%s", rc + 5);
        }
        fclose(f);
    }

    /* 前端配置 */
    f = fopen("/data/config/frontend.cmd", "r");
    if (!f) {
        snprintf(g_msg, sizeof(g_msg), "前端未配置");
        snprintf(g_detail, sizeof(g_detail), "请把前端程序放到 /apps/frontend/ 并写 /data/config/frontend.cmd");
        return;
    }
    if (fgets(line, sizeof(line), f)) {
        line[strcspn(line, "\r\n")] = 0;
        if (line[0] && access(line, X_OK) != 0) {
            snprintf(g_msg, sizeof(g_msg), "前端程序不存在或不可执行");
            snprintf(g_detail, sizeof(g_detail), "%s", line);
        } else {
            snprintf(g_msg, sizeof(g_msg), "前端启动中…");
            snprintf(g_detail, sizeof(g_detail), "%s", line);
        }
    }
    fclose(f);
}

static int battery_pct(void)
{
    FILE *f = fopen("/sys/class/power_supply/battery/capacity", "r");
    int v = -1;
    if (f) { if (fscanf(f, "%d", &v) != 1) v = -1; fclose(f); }
    return v;
}


/* 取 wlan0 的 IPv4（没有则返回 0） */
static int wifi_ip(char *out, size_t n)
{
    struct ifaddrs *ifa, *p;
    out[0] = 0;
    if (getifaddrs(&ifa) != 0) return 0;
    for (p = ifa; p; p = p->ifa_next) {
        if (!p->ifa_addr || p->ifa_addr->sa_family != AF_INET) continue;
        if (strcmp(p->ifa_name, "wlan0") != 0) continue;
        struct sockaddr_in *sin = (struct sockaddr_in *)p->ifa_addr;
        snprintf(out, n, "%s", inet_ntoa(sin->sin_addr));
        break;
    }
    freeifaddrs(ifa);
    return out[0] ? 1 : 0;
}

/* /media/roms 是否挂着 */
static int rom_mounted(void)
{
    FILE *f = fopen("/proc/mounts", "r");
    char line[512];
    int found = 0;
    if (!f) return 0;
    while (fgets(line, sizeof(line), f)) {
        if (strstr(line, " /media/roms ")) { found = 1; break; }
    }
    fclose(f);
    return found;
}

static void draw(SDL_Renderer *ren, TTF_Font *big, TTF_Font *mid, TTF_Font *small,
                 int w, int h, const char *mode)
{
    SDL_SetRenderDrawColor(ren, 12, 16, 24, 255);
    SDL_RenderClear(ren);

    /* 顶部色条 */
    SDL_SetRenderDrawColor(ren, 0, 120, 215, 255);
    SDL_Rect bar = { 0, 0, w, 8 };
    SDL_RenderFillRect(ren, &bar);

    SDL_Color white = { 235, 240, 245, 255 };
    SDL_Color dim = { 140, 150, 165, 255 };
    SDL_Color warn = { 255, 190, 80, 255 };

    int y = 70;
    SDL_Surface *s;
    SDL_Texture *t;
    SDL_Rect d;

#define TEXT(font, str, col, xx, yy)                       \
    do {                                                   \
        s = TTF_RenderUTF8_Blended((font), (str), (col));  \
        if (s) {                                           \
            t = SDL_CreateTextureFromSurface(ren, s);      \
            d.x = (xx); d.y = (yy); d.w = s->w; d.h = s->h;\
            SDL_RenderCopy(ren, t, NULL, &d);              \
            SDL_DestroyTexture(t); SDL_FreeSurface(s);     \
        }                                                  \
    } while (0)

    TEXT(big, "Z4OS", white, 60, y - 20);
    y += 100;
    TEXT(mid, g_msg, warn, 60, y);
    y += 60;
    if (g_detail[0]) { TEXT(small, g_detail, dim, 60, y); y += 50; }
    if (g_last_err[0]) { TEXT(small, g_last_err, dim, 60, y); y += 50; }

    y += 20;
    char info[256];
    snprintf(info, sizeof(info), "屏幕 %dx%d  模式 %s", w, h, mode);
    TEXT(small, info, dim, 60, y);
    y += 44;

    char ip[64];
    int has_ip = wifi_ip(ip, sizeof(ip));
    snprintf(info, sizeof(info), "网络 %s   ROM 卡 %s",
             has_ip ? ip : "未连接", rom_mounted() ? "已挂载" : "未插");
    TEXT(small, info, has_ip ? dim : warn, 60, y);
    y += 40;

    int bp = battery_pct();
    time_t now = time(NULL);
    struct tm tmv;
    localtime_r(&now, &tmv);
    char tstr[64];
    strftime(tstr, sizeof(tstr), "%Y-%m-%d %H:%M:%S", &tmv);
    if (bp >= 0)
        snprintf(info, sizeof(info), "电量 %d%%   %s", bp, tstr);
    else
        snprintf(info, sizeof(info), "%s", tstr);
    TEXT(small, info, dim, 60, y);

    TEXT(small, "前端放 /apps/frontend/ ，配置写 /data/config/frontend.cmd ，模式写 /data/config/frontend.mode",
         dim, 60, h - 70);
#undef TEXT
}

int main(int argc, char **argv)
{
    int once = (argc > 1 && strcmp(argv[1], "--once") == 0);

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "fallback-ui: SDL_Init 失败: %s\n", SDL_GetError());
        return 1;
    }

    SDL_Window *win = SDL_CreateWindow("Z4OS", SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                       1024, 768, SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN);
    if (!win) { fprintf(stderr, "fallback-ui: 窗口失败: %s\n", SDL_GetError()); return 1; }

    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    SDL_Renderer *ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "fallback-ui: 渲染器失败: %s\n", SDL_GetError()); return 1; }

    int w = 1024, h = 768;
    SDL_GetRendererOutputSize(ren, &w, &h);

    TTF_Init();
    TTF_Font *big = NULL, *mid = NULL, *small = NULL;
    const char *paths[] = {
        "/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc",
        "/usr/share/fonts/dejavu/DejaVuSans.ttf",
        NULL
    };
    for (int i = 0; paths[i]; i++) {
        if (!big)   big   = TTF_OpenFont(paths[i], 72);
        if (!mid)   mid   = TTF_OpenFont(paths[i], 34);
        if (!small) small = TTF_OpenFont(paths[i], 22);
    }
    if (!big || !mid || !small) {
        fprintf(stderr, "fallback-ui: 字体加载失败，退化为纯色块\n");
    }

    char mode[32] = "kmsdrm";
    FILE *mm = fopen("/data/config/frontend.mode", "r");
    if (mm) { if (fgets(mode, sizeof(mode), mm)) mode[strcspn(mode, "\r\n")] = 0; fclose(mm); }

    printf("fallback-ui: 启动（%dx%d, mode=%s）\n", w, h, mode);
    fflush(stdout);

    int running = 1;
    Uint32 last = 0;
    while (running) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT || e.type == SDL_KEYDOWN) running = 0;
        }
        if (SDL_GetTicks() - last > 1000) {
            read_state();
            last = SDL_GetTicks();
        }
        if (big && mid && small) draw(ren, big, mid, small, w, h, mode);
        else {
            SDL_SetRenderDrawColor(ren, 20, 24, 32, 255);
            SDL_RenderClear(ren);
        }
        SDL_RenderPresent(ren);
        if (once) break;
        SDL_Delay(200);
    }

    if (big) TTF_CloseFont(big);
    if (mid) TTF_CloseFont(mid);
    if (small) TTF_CloseFont(small);
    TTF_Quit();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}
