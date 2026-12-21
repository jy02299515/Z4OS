/* ports —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void port_find_script(const char *dir, const char *launch,
                             char *out, size_t n)
{
    out[0] = 0;
    if (launch && launch[0]) {
        snprintf(out, n, "%s/%s", dir, launch);
        if (access(out, R_OK) == 0) return;
        out[0] = 0;
    }
    snprintf(out, n, "%s/launch.sh", dir);
    if (access(out, R_OK) == 0) return;
    out[0] = 0;
    DIR *d = opendir(dir);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        size_t l = strlen(e->d_name);
        if (e->d_name[0] == '.' || l < 4) continue;
        if (strcasecmp(e->d_name + l - 3, ".sh") != 0) continue;
        snprintf(out, n, "%s/%s", dir, e->d_name);
        break;
    }
    closedir(d);
}


void add_port_dir(const char *dir, const char *dirname, const char *sys)
{
    LibraryState *z4s_lib = library_state();
    char cfg[512], buf[2048];
    snprintf(cfg, sizeof(cfg), "%s/config.json", dir);
    buf[0] = 0;
    FILE *f = fopen(cfg, "r");
    if (f) {
        size_t n = fread(buf, 1, sizeof(buf) - 1, f);
        buf[n] = 0;
        fclose(f);
    }
    char label[64] = "", icon[128] = "", launch[128] = "", needs[16] = "";
    json_field(buf, "label", label, sizeof(label));
    json_field(buf, "icon", icon, sizeof(icon));
    json_field(buf, "launch", launch, sizeof(launch));
    json_field(buf, "needs", needs, sizeof(needs));

    char script[400];
    port_find_script(dir, launch, script, sizeof(script));
    if (!script[0]) return;                 /* 没有启动脚本 → 不是可启动项 */

    if (z4s_lib->ngames >= MAX_GAMES) return;
    if (!library_games_ensure(z4s_lib->ngames + 1)) return;
    Game *g = &z4s_lib->games[z4s_lib->ngames];
    snprintf(g->rom, sizeof(g->rom), "%s", script);
    snprintf(g->sys, sizeof(g->sys), "%s", sys);
    snprintf(g->eng, sizeof(g->eng), "%s", sys);
    {
        char disp[256];
        utf8_display(label[0] ? label : dirname, disp, sizeof(disp));
        ccpy(g->name, sizeof(g->name), disp);
    }
    g->img[0] = 0;
    if (icon[0]) {
        if (icon[0] == '/') snprintf(g->img, sizeof(g->img), "%s", icon);
        else snprintf(g->img, sizeof(g->img), "%s/%s", dir, icon);
        if (access(g->img, R_OK) != 0) g->img[0] = 0;
    }
    if (!g->img[0]) {
        char p2[512];
        snprintf(p2, sizeof(p2), "%s/icon.png", dir);
        if (access(p2, R_OK) == 0) snprintf(g->img, sizeof(g->img), "%s", p2);
    }
    snprintf(g->needs_hint, sizeof(g->needs_hint), "%s", needs[0] ? needs : "kms");
    z4s_lib->ngames++;
}

/* 扫描一个目录下的所有子目录（Ports / APPS 共用） */
/* PortMaster 约定：启动脚本直接放在 ports/ 根目录（如 Celeste.sh），数据在同名子目录里。
 * 这类入口也要算作一个游戏：名字取脚本名（去掉 .sh），封面取同目录同名 .png。 */

void add_port_script(const char *script, const char *stem, const char *base)
{
    LibraryState *z4s_lib = library_state();
    if (z4s_lib->ngames >= MAX_GAMES) return;
    for (int i = 0; i < z4s_lib->ngames; i++)
        if (!strcasecmp(z4s_lib->games[i].name, stem)) return;      /* 与目录型重名则跳过 */
    Game *g = &z4s_lib->games[z4s_lib->ngames];
    snprintf(g->rom, sizeof(g->rom), "%s", script);
    snprintf(g->sys, sizeof(g->sys), "port");
    snprintf(g->eng, sizeof(g->eng), "port");
    snprintf(g->name, sizeof(g->name), "%s", stem);
    g->img[0] = 0;
    static const char *exts[] = { "png", "jpg", "PNG", "JPG" };
    char p[400];
    for (int k = 0; k < 4 && !g->img[0]; k++) {            /* ports/<名>.png */
        snprintf(p, sizeof(p), "%s/%s.%s", base, stem, exts[k]);
        if (access(p, R_OK) == 0) snprintf(g->img, sizeof(g->img), "%s", p);
    }
    for (int k = 0; k < 4 && !g->img[0]; k++) {            /* ports/<名>/media/<名>.png */
        snprintf(p, sizeof(p), "%s/%s/media/%s.%s", base, stem, stem, exts[k]);
        if (access(p, R_OK) == 0) snprintf(g->img, sizeof(g->img), "%s", p);
    }
    snprintf(g->needs_hint, sizeof(g->needs_hint), "%s", "kms");   /* PM 移植游戏实测走 kms 最稳 */
    z4s_lib->ngames++;
}


void scan_port_dirs(const char *base, const char *sys, const char **skip)
{
    DIR *d = opendir(base);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        int skipped = 0;
        for (int i = 0; skip && skip[i]; i++)
            if (!strcasecmp(e->d_name, skip[i])) { skipped = 1; break; }
        if (skipped) continue;
        char dir[400];
        snprintf(dir, sizeof(dir), "%s/%s", base, e->d_name);
        struct stat st;
        if (stat(dir, &st) != 0) continue;
        if (S_ISREG(st.st_mode)) {
            /* 根目录的 *.sh = PortMaster 启动脚本入口 */
            size_t l = strlen(e->d_name);
            if (l > 3 && !strcasecmp(e->d_name + l - 3, ".sh")) {
                char stem[128];
                snprintf(stem, sizeof(stem), "%s", e->d_name);
                stem[l - 3] = 0;
                add_port_script(dir, stem, base);
            }
            continue;
        }
        if (!S_ISDIR(st.st_mode)) continue;
        add_port_dir(dir, e->d_name, sys);
    }
    closedir(d);
}

/* 图标纹理：先裁掉四周透明边（很多 PNG 图标带留白，等比缩放永远填不满），
 * 再拉伸铺满卡片。按路径缓存。 */


SDL_Texture *icon_fill_tex(const char *path)
{
    LibraryState *z4s_lib = library_state();
    if (!path || !path[0]) return NULL;
    for (int i = 0; i < z4s_lib->nicc; i++)
        if (!strcmp(z4s_lib->icc[i].path, path)) return z4s_lib->icc[i].t;
    if (z4s_lib->nicc >= (int)(sizeof(z4s_lib->icc)/sizeof(z4s_lib->icc[0]))) return NULL;
    int w = 0, h = 0, n = 0;
    unsigned char *data = stbi_load(path, &w, &h, &n, 4);
    if (!data || w <= 0 || h <= 0) { if (data) stbi_image_free(data); return NULL; }
    /* 不透明包围盒（alpha > 8） */
    int minx = w, miny = h, maxx = -1, maxy = -1;
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            unsigned char a = data[((size_t)y * w + x) * 4 + 3];
            if (a > 8) {
                if (x < minx) minx = x;
                if (x > maxx) maxx = x;
                if (y < miny) miny = y;
                if (y > maxy) maxy = y;
            }
        }
    }
    if (maxx < minx || maxy < miny) { stbi_image_free(data); return NULL; }
    /* 再内缩 1px：图标边缘常有 1px 白线/描边，稍微裁掉不影响观感 */
    if (maxx - minx >= 4) { minx += 1; maxx -= 1; }
    if (maxy - miny >= 4) { miny += 1; maxy -= 1; }
    int cw = maxx - minx + 1, ch = maxy - miny + 1;
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, cw, ch, 32, SDL_PIXELFORMAT_ABGR8888);
    if (su) {
        for (int y = 0; y < ch; y++) {
            memcpy((unsigned char *)su->pixels + (size_t)y * su->pitch,
                   data + ((size_t)(miny + y) * w + minx) * 4, (size_t)cw * 4);
        }
        /* 圆角遮罩：卡片圆角半径 20/177，按同一比例裁掉四角，避免直角露出 */
        int rad = (int)((float)(cw < ch ? cw : ch) * 20.0f / 177.0f + 0.5f);
        if (rad > 0) {
            unsigned char *px = (unsigned char *)su->pixels;
            for (int y = 0; y < ch; y++) {
                for (int x = 0; x < cw; x++) {
                    float dx = -1.0f, dy = -1.0f;
                    if (x < rad) dx = (float)(rad - x);
                    else if (x >= cw - rad) dx = (float)(x - (cw - rad - 1));
                    if (y < rad) dy = (float)(rad - y);
                    else if (y >= ch - rad) dy = (float)(y - (ch - rad - 1));
                    if (dx <= 0 || dy <= 0) continue;          /* 不在角落区域 */
                    float d = sqrtf(dx * dx + dy * dy);
                    unsigned char *a = px + (size_t)y * su->pitch + (size_t)x * 4 + 3;
                    if (d > (float)rad) *a = 0;
                    else if (d > (float)rad - 1.0f) *a = (unsigned char)((float)(*a) * ((float)rad - d));
                }
            }
        }
    }
    stbi_image_free(data);
    SDL_Texture *t = su ? SDL_CreateTextureFromSurface(ren, su) : NULL;
    if (su) SDL_FreeSurface(su);
    if (t) {
        snprintf(z4s_lib->icc[z4s_lib->nicc].path, sizeof(z4s_lib->icc[0].path), "%s", path);
        z4s_lib->icc[z4s_lib->nicc].t = t;
        z4s_lib->nicc++;
    }
    return t;
}

/* 等比绘制 PNG 到 box 内（图标用；复用封面纹理缓存） */



