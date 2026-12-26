/* theme —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "icons.h"

/* 图标缓存（原 app.c 全局 → theme.c 私有）；满 16 时旧版会泄漏新纹理，这里改 LRU 淘汰 */
static IconTex iconcache[16];
static int nicons;

SDL_Texture *icon_tex(int id, Uint32 color)
{
    for (int i = 0; i < nicons; i++)
        if (iconcache[i].id == id && iconcache[i].color == color) { iconcache[i].used = tick; return iconcache[i].t; }
    const unsigned char *buf = icon_battery;
    int len = (int)sizeof(icon_battery);
    if (id == ICON_GEAR) { buf = icon_gear; len = (int)sizeof(icon_gear); }
    if (id == ICON_WIFI) { buf = icon_wifi; len = (int)sizeof(icon_wifi); }
    if (id == ICON_CHARGE) { buf = icon_charge; len = (int)sizeof(icon_charge); }
    int w = 0, h = 0, n = 0;
    unsigned char *data = stbi_load_from_memory(buf, len, &w, &h, &n, 4);
    if (!data) return NULL;
    Uint32 rgb = color & 0xffffff;
    for (int i = 0; i < w * h; i++) {
        data[i * 4 + 0] = (unsigned char)((rgb >> 16) & 0xff);
        data[i * 4 + 1] = (unsigned char)((rgb >> 8) & 0xff);
        data[i * 4 + 2] = (unsigned char)(rgb & 0xff);
    }
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormatFrom(data, w, h, 32, w * 4, SDL_PIXELFORMAT_ABGR8888);
    SDL_Texture *tx = su ? SDL_CreateTextureFromSurface(ren, su) : NULL;
    if (su) SDL_FreeSurface(su);
    stbi_image_free(data);
    if (tx) {
        SDL_SetTextureBlendMode(tx, SDL_BLENDMODE_BLEND);
        int slot;
        if (nicons < 16) {
            slot = nicons++;
        } else {
            slot = 0;
            for (int i = 1; i < nicons; i++) if (iconcache[i].used < iconcache[slot].used) slot = i;
            SDL_DestroyTexture(iconcache[slot].t);
        }
        iconcache[slot].id = id; iconcache[slot].color = color; iconcache[slot].t = tx; iconcache[slot].used = tick;
    }
    return tx;
}

void icon_draw(int id, int cx, int cy, int size, Uint32 color)
{
    SDL_Texture *tx = icon_tex(id, color);
    if (!tx) return;
    SDL_Rect d = { cx - size / 2, cy - size / 2, size, size };
    SDL_RenderCopy(ren, tx, NULL, &d);
}

/* 非正方形图标（如横向闪电）：指定左上角 + 宽高，保持图片比例 */
void icon_draw_wh(int id, int x, int y, int w, int h, Uint32 color)
{
    SDL_Texture *tx = icon_tex(id, color);
    if (!tx) return;
    SDL_Rect d = { x, y, w, h };
    SDL_RenderCopy(ren, tx, NULL, &d);
}





void col(SDL_Color *c, Uint32 v, int a)
{
    c->r = (v >> 16) & 0xff; c->g = (v >> 8) & 0xff; c->b = v & 0xff; c->a = a;
}


/* ---- 缓存归属 API ---- */
void theme_icons_reset(void)
{
    for (int i = 0; i < nicons; i++) if (iconcache[i].t) { SDL_DestroyTexture(iconcache[i].t); iconcache[i].t = NULL; }
    nicons = 0;
}
