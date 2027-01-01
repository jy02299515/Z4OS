/* text —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 文字纹理缓存与指标（原 app.c 全局 → 收敛到 text.c 私有；color_apply 通过 text_cache_reset 清理） */
static Tex texc[MAX_TEXC];
static int ntex;
static unsigned g_text_miss;
static Uint32 g_text_ms;
static int g_noto_ui;   /* 主字体为 Noto Sans SC 时启用垂直光学补偿 */

void load_fonts(void)
{
    TTF_Init();
    /* 主 UI 字体：随 apps 载荷的 Noto Sans SC Medium 500（中文/英文/数字/标点统一）。
     * 优先级：/data/fonts/ui.*（开发期覆盖）→ apps 内置 Noto → platform.json font_ui
     * （旧系统回退 wqy-zenhei）→ DejaVu。Noto 缺失时自动退回原字体，不会出现方块。 */
    const char *cand[5] = { "/data/fonts/ui.ttf", "/data/fonts/ui.ttc", NULL, NULL, NULL };
    cand[2] = "/apps/assets/fonts/NotoSansSC-Medium.ttf";
    cand[3] = P.font_ui;
    cand[4] = "/usr/share/fonts/dejavu/DejaVuSans.ttf";
    for (int i = 0; i < 6; i++) {
        int size = px(font_px[i]) + 2;
        for (int k = 0; k < 5 && !fonts[i]; k++) {
            if (!cand[k]) continue;
            fonts[i] = TTF_OpenFontIndex(cand[k], size, 0);
            if (fonts[i] && i == 0)
                fprintf(stderr, "z4os-shell: ui font: %s (%d px)\n", cand[k], size);
        }
    }
    if (fonts[0]) {
        const char *fam = TTF_FontFaceFamilyName(fonts[0]);
        if (fam && strstr(fam, "Noto Sans SC")) g_noto_ui = 1;
    }
}

TTF_Font *font_for(int dp)
{
    int best = 0, bd = 9999;
    for (int i = 0; i < 6; i++) {
        int d = abs(font_px[i] - dp);
        if (d < bd) { bd = d; best = i; }
    }
    return fonts[best];
}

/* Noto Sans SC 的行框比文泉驿高（如 20px：ascent 24/H 29，旧字体 20/26），
 * 用旧字体的中心锚点（cy - text_hh/2）会让字形整体下沉约 2–3px。
 * 这里按实际字体的 ascent/H 估算墨迹中心偏移（≈ ascent - 0.75*H）并补偿，
 * 使 text_cy/text_ccy 系列把墨迹中心对到 cy；仅 Noto 生效，旧字体零改动。 */
static int vcenter_corr(int dp)
{
    if (!g_noto_ui) return 0;
    TTF_Font *f = font_for(dp);
    if (!f) return 0;
    int c = (int)(TTF_FontAscent(f) - 0.75 * TTF_FontHeight(f) + 0.5);
    return c > 0 ? c : 0;
}

SDL_Texture *text_tex_b(const char *s, int dp, Uint32 color, int bold)
{
    /* 简易 LRU：满时淘汰最久未用 */
    for (int i = 0; i < ntex; i++) {
        if (texc[i].s[0] && texc[i].dp == dp && texc[i].bold == bold && texc[i].color == (color & 0xffffff) && strcmp(texc[i].s, s) == 0) {
            texc[i].used = tick;
            return texc[i].t;
        }
    }
    g_text_miss++;
    Uint32 _g0 = SDL_GetTicks();
    TTF_Font *f = font_for(dp);
    if (f) TTF_SetFontStyle(f, bold ? TTF_STYLE_BOLD : TTF_STYLE_NORMAL);
    if (!f) return NULL;
    SDL_Color c; col(&c, gcol(color), 255);
    SDL_Surface *su = TTF_RenderUTF8_Blended(f, s, c);
    if (!su) return NULL;
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, su);
    int w = su->w, h = su->h;
    SDL_FreeSurface(su);
    g_text_ms += SDL_GetTicks() - _g0;
    if (!t) return NULL;


    int slot = -1;
    for (int i = 0; i < ntex; i++) if (!texc[i].s[0]) { slot = i; break; }
    if (slot < 0) {
        if (ntex < MAX_TEXC) slot = ntex++;
        else {
            slot = 0;
            for (int i = 1; i < ntex; i++) if (texc[i].used < texc[slot].used) slot = i;
            SDL_DestroyTexture(texc[slot].t);
            texc[slot].t = NULL; texc[slot].s[0] = 0; texc[slot].w = 0;
        }
    }
    texc[slot].t = t; texc[slot].w = w; texc[slot].h = h; texc[slot].used = tick;
    texc[slot].dp = dp; texc[slot].color = color & 0xffffff; texc[slot].bold = bold;
    snprintf(texc[slot].s, sizeof(texc[slot].s), "%s", s);
    return t;
}

SDL_Texture *text_tex(const char *s, int dp, Uint32 color)
{
    return text_tex_b(s, dp, color, 0);
}

void text_b(const char *s, int x, int y, int dp, Uint32 color)
{
    SDL_Texture *t = text_tex_b(s, dp, color, 1);
    if (!t) return;
    int tw = text_w_b(s, dp), th = text_hh(s, dp);
    SDL_Rect d = { x, y, tw, th };
    SDL_RenderCopy(ren, t, NULL, &d);
}

void text(const char *s, int x, int y, int dp, Uint32 color)
{
    SDL_Texture *t = text_tex(s, dp, color);
    if (!t) return;
    int tw = text_w(s, dp);
    int th = text_hh(s, dp);
    SDL_Rect d = { x, y, tw, th };
    SDL_RenderCopy(ren, t, NULL, &d);
}

int text_w(const char *s, int dp)
{
    /* 只量尺寸，不生成纹理：否则逐字折行会把纹理缓存冲爆 */
    TTF_Font *f = font_for(dp);
    if (f) TTF_SetFontStyle(f, TTF_STYLE_NORMAL);
    if (!f || !s || !s[0]) return 0;
    int w = 0, h = 0;
    if (TTF_SizeUTF8(f, s, &w, &h) != 0) return 0;
    return w;
}

int text_w_b(const char *s, int dp)
{
    TTF_Font *f = font_for(dp);
    if (!f || !s || !s[0]) return 0;
    TTF_SetFontStyle(f, TTF_STYLE_BOLD);
    int w = 0, h = 0;
    if (TTF_SizeUTF8(f, s, &w, &h) != 0) w = 0;
    TTF_SetFontStyle(f, TTF_STYLE_NORMAL);
    return w;
}

int text_hh(const char *s, int dp)
{
    TTF_Font *f = font_for(dp);
    if (f) TTF_SetFontStyle(f, TTF_STYLE_NORMAL);
    if (!f || !s || !s[0]) return 0;
    int w = 0, h = 0;
    if (TTF_SizeUTF8(f, s, &w, &h) != 0) return 0;
    return h;
}

void text_cy(const char *s, int x, int cy, int dp, Uint32 color)
{
    text(s, x, cy - text_hh(s, dp) / 2 - vcenter_corr(dp), dp, color);
}

void text_cy_b(const char *s, int x, int cy, int dp, Uint32 color)
{
    text_b(s, x, cy - text_hh(s, dp) / 2 - vcenter_corr(dp), dp, color);
}

void text_ccy_b(const char *s, int cx, int cy, int dp, Uint32 color)
{
    text_b(s, cx - text_w_b(s, dp) / 2, cy - text_hh(s, dp) / 2 - vcenter_corr(dp), dp, color);
}

void text_ccy(const char *s, int cx, int cy, int dp, Uint32 color)
{
    text_cy(s, cx - text_w(s, dp) / 2, cy, dp, color);
}




int utf8_len(unsigned char c)
{
    if (c < 0x80) return 1;
    if ((c >> 5) == 6) return 2;
    if ((c >> 4) == 14) return 3;
    return 4;
}


/* ---- 缓存归属 API ---- */
void text_cache_reset(void)
{
    for (int i = 0; i < ntex; i++) if (texc[i].t) { SDL_DestroyTexture(texc[i].t); texc[i].t = NULL; texc[i].s[0] = 0; }
    ntex = 0;
}

int text_cache_count(void) { return ntex; }

void text_cache_stats(int *count, unsigned *miss, Uint32 *ms)
{
    if (count) *count = ntex;
    if (miss) *miss = g_text_miss;
    if (ms) *ms = g_text_ms;
}
