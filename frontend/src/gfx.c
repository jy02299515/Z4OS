/* gfx —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* ---- 卡片/阴影/圆/渐变纹理缓存、色调状态与指标（原 app.c 全局 → 收敛到 gfx.c 私有） ---- */
static Card cards[MAX_CARD];
static int ncards;
static ShadowTex shtex[64];
static int nshtex;
static Circ circs[16];
static int ncircs;
static Grad grads[8];
static int ngrads;
static int gam_r = 100, gam_g = 100, gam_b = 100, sw_bright = 100;
static unsigned g_card_miss;
static Uint32 g_card_ms, g_shadow_ms;
static unsigned char clut[3][256];   /* 颜色查找表（gcol/clut_build 用；原 app.c 全局 → gfx.c 私有） */

int px(int dp) { return (int)(dp * S + 0.5f); }


void clut_build(void)
{
    int g[3] = { gam_r, gam_g, gam_b };
    for (int c = 0; c < 3; c++) {
        double gamma = 100.0 / (double)g[c];
        if (gamma < 0.3) gamma = 0.3;
        if (gamma > 3.0) gamma = 3.0;
        double mul = (double)sw_bright / 100.0;
        for (int i = 0; i < 256; i++) {
            double x = (double)i / 255.0;
            double y = pow(x, gamma) * mul;
            int v = (int)(y * 255.0 + 0.5);
            if (v < 0) v = 0;
            if (v > 255) v = 255;
            clut[c][i] = (unsigned char)v;
        }
    }
}

Uint32 gcol(Uint32 v)
{
    Uint32 r = clut[0][(v >> 16) & 0xff];
    Uint32 g2 = clut[1][(v >> 8) & 0xff];
    Uint32 b = clut[2][v & 0xff];
    return (r << 16) | (g2 << 8) | b;
}


void setc(Uint32 v) { v = gcol(v); SDL_SetRenderDrawColor(ren, (v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff, 255); }

void fillr(R r) { SDL_Rect q = { r.x, r.y, r.w, r.h }; SDL_RenderFillRect(ren, &q); }

void rectv(R r, Uint32 v) { setc(v); fillr(r); }

void rectv_a(R r, Uint32 v, int a)
{
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    v = gcol(v);
    SDL_SetRenderDrawColor(ren, (v >> 16) & 0xff, (v >> 8) & 0xff, v & 0xff, a);
    SDL_Rect q = { r.x, r.y, r.w, r.h };
    SDL_RenderFillRect(ren, &q);
}



int inside_rr_xy(float x, float y, int w, int h, int r, int top_only)
{
    float dx = 0, dy = 0;
    if (r < 0) r = 0;
    if (x < r) dx = r - x; else if (x > w - r) dx = x - (w - r);
    if (top_only) {
        if (y < r) dy = r - y;
    } else {
        if (y < r) dy = r - y; else if (y > h - r) dy = y - (h - r);
    }
    if (dx <= 0 || dy <= 0) return 1;
    return (dx * dx + dy * dy) <= (float)(r * r);
}

int inside_inner(float x, float y, int w, int h, int r, int t, int top_only)
{
    if (x < t || x > w - t || y < t || y > h - t) return 0;
    return inside_rr_xy(x - t, y - t, w - 2 * t, h - 2 * t, r - t > 0 ? r - t : 0, top_only);
}

SDL_Texture *rr_tex_ex(int w, int h, int radius, Uint32 color, int thick, int top_only, int alpha)
{
    for (int i = 0; i < ncards; i++)
        if (cards[i].w == w && cards[i].h == h && cards[i].radius == radius &&
            cards[i].thick == thick && cards[i].top_only == top_only && cards[i].alpha == alpha && cards[i].color == color) {
            cards[i].used = tick;
            return cards[i].t;
        }
    if (w <= 0 || h <= 0) return NULL;

    g_card_miss++;
    Uint32 _c0 = SDL_GetTicks();
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!su) return NULL;
    Uint32 *pix = su->pixels;
    int pitch = su->pitch / 4;
    Uint32 rgb = color & 0xffffff;

    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            int hits = 0;
            int ss = (thick > 0) ? 3 : 2;
            for (int sy = 0; sy < ss; sy++) {
                for (int sx = 0; sx < ss; sx++) {
                    float fx = x + (sx + 0.5f) / (float)ss;
                    float fy = y + (sy + 0.5f) / (float)ss;
                    if (!inside_rr_xy(fx, fy, w, h, radius, top_only)) continue;
                    if (thick > 0 &&
                        inside_inner(fx, fy, w, h, radius, thick, top_only)) continue;
                    hits++;
                }
            }
            if (hits) {
                unsigned a = (unsigned)(hits * alpha / (ss * ss));
                pix[y * pitch + x] = rgb | (a << 24);
            }
        }
    }
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
    if (!t) return NULL;
    int slot = -1;
    for (int i = 0; i < ncards; i++) if (!cards[i].t) { slot = i; break; }
    if (slot < 0) {
        if (ncards < MAX_CARD) slot = ncards++;
        else {
            slot = 0;
            for (int i = 1; i < ncards; i++) if (cards[i].used < cards[slot].used) slot = i;
            SDL_DestroyTexture(cards[slot].t);
        }
    }
    cards[slot].w = w; cards[slot].h = h; cards[slot].radius = radius;
    cards[slot].thick = thick; cards[slot].top_only = top_only; cards[slot].alpha = alpha;
    cards[slot].color = color; cards[slot].t = t; cards[slot].used = tick;
    g_card_ms += SDL_GetTicks() - _c0;
    return t;
}

void card(R r, int radius, Uint32 color)
{
    SDL_Texture *t = rr_tex_ex(r.w, r.h, radius, color, 0, 0, 255);
    if (!t) { rectv(r, color); return; }
    SDL_Rect d = { r.x, r.y, r.w, r.h };
    SDL_RenderCopy(ren, t, NULL, &d);
}

void card_border(R r, int radius, Uint32 color, int thickness)
{
    SDL_Texture *t = rr_tex_ex(r.w, r.h, radius, gcol(color), thickness, 0, 255);
    if (!t) return;
    SDL_Rect d = { r.x, r.y, r.w, r.h };
    SDL_RenderCopy(ren, t, NULL, &d);
}

void card_alpha(R r, int radius, Uint32 color, int alpha)
{
    SDL_Texture *t = rr_tex_ex(r.w, r.h, radius, gcol(color), 0, 0, alpha);
    if (!t) return;
    SDL_Rect d = { r.x, r.y, r.w, r.h };
    SDL_RenderCopy(ren, t, NULL, &d);
}

/* 一张 SDF 阴影纹理代替多层叠加：每张卡只画一次 */

SDL_Texture *shadow_tex(int w, int h, int radius, int spread, int alpha)
{
    for (int i = 0; i < nshtex; i++)
        if (shtex[i].w == w && shtex[i].h == h && shtex[i].r == radius &&
            shtex[i].spread == spread && shtex[i].alpha == alpha) { shtex[i].used = tick; return shtex[i].t; }
    int W = w + 2 * spread, H = h + 2 * spread;
    if (W <= 0 || H <= 0) return NULL;
    Uint32 _s0 = SDL_GetTicks();
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, W, H, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!su) return NULL;
    Uint32 *pix = su->pixels;
    int pitch = su->pitch / 4;
    float cx = (float)spread + (float)w * 0.5f;
    float cy = (float)spread + (float)h * 0.5f;
    float hw = (float)w * 0.5f - (float)radius;
    float hh = (float)h * 0.5f - (float)radius;
    if (hw < 0) hw = 0;
    if (hh < 0) hh = 0;
    for (int y = 0; y < H; y++) {
        for (int x = 0; x < W; x++) {
            float dx = fabsf((float)x + 0.5f - cx) - hw;
            float dy = fabsf((float)y + 0.5f - cy) - hh;
            float ax = dx > 0 ? dx : 0;
            float ay = dy > 0 ? dy : 0;
            float m = dx > dy ? dx : dy;
            if (m > 0) m = 0;
            float d = sqrtf(ax * ax + ay * ay) + m - (float)radius;
            float tt = 1.0f - d / (float)spread;
            if (tt < 0) tt = 0;
            if (tt > 1) tt = 1;
            unsigned a = (unsigned)((float)alpha * tt);
            pix[y * pitch + x] = a << 24;
        }
    }
    SDL_Texture *tx = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
    g_shadow_ms += SDL_GetTicks() - _s0;
    if (!tx) return NULL;
    SDL_SetTextureBlendMode(tx, SDL_BLENDMODE_BLEND);
    int slot;
    if (nshtex < 64) {
        slot = nshtex++;
    } else {
        /* 满了：LRU 淘汰最久未用，避免无限新建纹理泄漏显存 */
        slot = 0;
        for (int i = 1; i < nshtex; i++) if (shtex[i].used < shtex[slot].used) slot = i;
        SDL_DestroyTexture(shtex[slot].t);
    }
    shtex[slot].w = w; shtex[slot].h = h; shtex[slot].r = radius;
    shtex[slot].spread = spread; shtex[slot].alpha = alpha; shtex[slot].t = tx; shtex[slot].used = tick;
    return tx;
}

void shadow(R r, int radius, int spread, int alpha)
{
    SDL_Texture *t = shadow_tex(r.w, r.h, radius, spread, alpha);
    if (!t) return;
    SDL_Rect d = { r.x - spread, r.y - spread, r.w + 2 * spread, r.h + 2 * spread };
    SDL_RenderCopy(ren, t, NULL, &d);
}

void shadow_side(R r, int radius, int spread, int alpha)
{
    int off = spread / 3;
    SDL_Texture *t = shadow_tex(r.w, r.h, radius, spread, alpha);
    if (!t) return;
    SDL_Rect d = { r.x - spread + off, r.y - spread + off, r.w + 2 * spread, r.h + 2 * spread };
    SDL_RenderCopy(ren, t, NULL, &d);
}



void aa_circle(int cx, int cy, int r, Uint32 color)
{
    color = gcol(color);   /* Z4OS: 软件亮度/伽马回退时圆点也要随全局变暗（与 setc/card_border 一致） */
    SDL_Texture *t = NULL;
    int ci = -1;
    for (int i = 0; i < ncircs; i++)
        if (circs[i].r == r && circs[i].color == color) { t = circs[i].t; ci = i; break; }
    if (t) circs[ci].used = tick;
    if (!t) {
        int sz = r * 2 + 2;
        SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, sz, sz, 32, SDL_PIXELFORMAT_ARGB8888);
        if (!su) return;
        Uint32 *pix = su->pixels;
        int pitch = su->pitch / 4;
        Uint32 rgb = color & 0xffffff;
        float cc = (float)(r + 1);
        for (int y = 0; y < sz; y++) {
            for (int x = 0; x < sz; x++) {
                int hits = 0;
                for (int sy = 0; sy < 4; sy++) {
                    for (int sx = 0; sx < 4; sx++) {
                        float dx = (float)x + (sx + 0.5f) / 4.0f - cc;
                        float dy = (float)y + (sy + 0.5f) / 4.0f - cc;
                        if (dx * dx + dy * dy <= (float)(r * r)) hits++;
                    }
                }
                if (hits) pix[y * pitch + x] = rgb | ((unsigned)(hits * 255 / 16) << 24);
            }
        }
        t = SDL_CreateTextureFromSurface(ren, su);
        SDL_FreeSurface(su);
        if (t) {
            int slot;
            if (ncircs < 16) {
                slot = ncircs++;
            } else {
                slot = 0;
                for (int i = 1; i < ncircs; i++) if (circs[i].used < circs[slot].used) slot = i;
                SDL_DestroyTexture(circs[slot].t);
            }
            circs[slot].r = r; circs[slot].color = color; circs[slot].t = t; circs[slot].used = tick;
        }
    }
    if (!t) return;
    SDL_Rect d = { cx - r - 1, cy - r - 1, r * 2 + 2, r * 2 + 2 };
    SDL_RenderCopy(ren, t, NULL, &d);
}


SDL_Texture *grad_tex(int w, int h, int alpha, int radius)
{
    for (int i = 0; i < ngrads; i++)
        if (grads[i].w == w && grads[i].h == h && grads[i].alpha == alpha && grads[i].radius == radius)
            { grads[i].used = tick; return grads[i].t; }
    if (w <= 0 || h <= 0) return NULL;
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!su) return NULL;
    Uint32 *pix = su->pixels;
    int pitch = su->pitch / 4;
    for (int y = 0; y < h; y++) {
        float tt = (float)y / (float)(h - 1);
        unsigned a = (unsigned)(alpha * tt * tt);
        for (int x = 0; x < w; x++) {
            float cov = 1.0f;
            if (radius > 0 && y >= h - radius) {
                float dx = 0, dy = 0;
                if (x < radius) dx = (float)(radius - x);
                else if (x >= w - radius) dx = (float)(x - (w - radius - 1));
                if (dx > 0) {
                    dy = (float)(radius - (h - 1 - y));
                    if (dy < 0) dy = 0;
                    float d = sqrtf(dx * dx + dy * dy);
                    cov = (float)radius - d;
                    if (cov < 0) cov = 0;
                    if (cov > 1) cov = 1;
                }
            }
            pix[y * pitch + x] = ((unsigned)(a * cov) << 24);
        }
    }
    SDL_Texture *tex = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
    if (!tex) return NULL;
    SDL_SetTextureBlendMode(tex, SDL_BLENDMODE_BLEND);
    int slot;
    if (ngrads < 8) {
        slot = ngrads++;
    } else {
        /* 满了：LRU 淘汰最久未用（之前会直接丢弃新纹理指针 → 每帧泄漏） */
        slot = 0;
        for (int i = 1; i < ngrads; i++) if (grads[i].used < grads[slot].used) slot = i;
        SDL_DestroyTexture(grads[slot].t);
    }
    grads[slot].w = w; grads[slot].h = h; grads[slot].alpha = alpha;
    grads[slot].radius = radius; grads[slot].t = tex; grads[slot].used = tick;
    return tex;
}


void gradient_scrim(R r, int alpha)
{
    SDL_Texture *t = grad_tex(r.w, r.h, alpha, px(20));
    if (!t) return;
    SDL_Rect d = { r.x, r.y, r.w, r.h };
    SDL_RenderCopy(ren, t, NULL, &d);
}


static void gfx_cache_reset(void)
{
    for (int i = 0; i < ncards; i++) if (cards[i].t) { SDL_DestroyTexture(cards[i].t); cards[i].t = NULL; }
    ncards = 0;
    for (int i = 0; i < ngrads; i++) if (grads[i].t) { SDL_DestroyTexture(grads[i].t); grads[i].t = NULL; }
    ngrads = 0;
    /* 圆点纹理按 gcol() 映射后的颜色缓存：调亮度/伽马后清掉旧映射颜色 */
    for (int i = 0; i < ncircs; i++) if (circs[i].t) { SDL_DestroyTexture(circs[i].t); circs[i].t = NULL; }
    ncircs = 0;
}

void color_apply(void)
{
    SettingsState *z4s_set = settings_state();
    sw_bright = P.brightness_ctl ? 100 : z4s_set->set_brightness;
    if (P.gamma_size > 0) { gam_r = gam_g = gam_b = 100; }
    else { gam_r = z4s_set->set_gamma_r; gam_g = z4s_set->set_gamma_g; gam_b = z4s_set->set_gamma_b; }
    clut_build();
    /* 颜色/亮度变了：让各模块清掉自己拥有的、依赖颜色的缓存 */
    text_cache_reset();
    gfx_cache_reset();
    cover_cache_reset();
    theme_icons_reset();
    render_bg_reset();
    page_dirty = 1;
}

/* ---- 缓存/指标归属 API ---- */
int gfx_card_count(void) { return ncards; }

void gfx_stats(GfxStats *st)
{
    if (!st) return;
    memset(st, 0, sizeof(*st));
    text_cache_stats(&st->ntex, &st->text_miss, &st->text_ms);
    st->card_miss = g_card_miss;
    st->card_ms = g_card_ms;
    st->shadow_ms = g_shadow_ms;
    st->ncards = ncards;
    st->ncov = cover_cache_count();
    render_metrics(st);
}

