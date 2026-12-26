#ifndef Z4OS_PROTO_GFX_H
#define Z4OS_PROTO_GFX_H
/* gfx 域函数原型（由 z4os.h 统一包含；依赖 z4os.h 中的类型） */
SDL_Texture *cover_get(const char *path);
SDL_Texture *grad_tex(int w, int h, int alpha, int radius);
SDL_Texture *icon_tex(int id, Uint32 color);
SDL_Texture *rr_tex_ex(int w, int h, int radius, Uint32 color, int thick, int top_only, int alpha);
SDL_Texture *shadow_tex(int w, int h, int radius, int spread, int alpha);
SDL_Texture *text_tex(const char *s, int dp, Uint32 color);
SDL_Texture *text_tex_b(const char *s, int dp, Uint32 color, int bold);
TTF_Font *font_for(int dp);
Uint32 gcol(Uint32 v);
const char *cover_pool_path(const char *key);
int inside_inner(float x, float y, int w, int h, int r, int t, int top_only);
int inside_rr_xy(float x, float y, int w, int h, int r, int top_only);
int pool_cmp(const void *a, const void *b);
int px(int dp);
int text_hh(const char *s, int dp);
int text_w(const char *s, int dp);
int text_w_b(const char *s, int dp);
int utf8_len(unsigned char c);
void aa_circle(int cx, int cy, int r, Uint32 color);
void bg_build(void);
void card(R r, int radius, Uint32 color);
void card_alpha(R r, int radius, Uint32 color, int alpha);
void card_border(R r, int radius, Uint32 color, int thickness);
void clock_str(char *out, int n);
void clut_build(void);
void col(SDL_Color *c, Uint32 v, int a);
void color_apply(void);
void cover_thumb_path(const char *src, char *out, size_t n);
void cover_title(R box, const char *name);
void cover_title_r(R box, const char *name, int radius);
void downscale_rgba(const unsigned char *src, int sw, int sh, unsigned char *dst, int dw, int dh);
void draw_battery(int x, int cy, int w, int h, int pct, int charging, Uint32 col);
void draw_cover(R r, int radius, const char *path);
void fillr(R r);
void gradient_scrim(R r, int alpha);
void hud_bottom(void);
void hud_top(void);
void icon_draw(int id, int cx, int cy, int size, Uint32 color);
void icon_draw_wh(int id, int x, int y, int w, int h, Uint32 color);
void load_fonts(void);
void pool_scan(void);
void prewarm_pages(void);
void prewarm_step(void);
void rectv(R r, Uint32 v);
void rectv_a(R r, Uint32 v, int a);
void render(void);
void setc(Uint32 v);
void shadow(R r, int radius, int spread, int alpha);
void shadow_side(R r, int radius, int spread, int alpha);
void text(const char *s, int x, int y, int dp, Uint32 color);
void text_b(const char *s, int x, int y, int dp, Uint32 color);
void text_ccy(const char *s, int cx, int cy, int dp, Uint32 color);
void text_ccy_b(const char *s, int cx, int cy, int dp, Uint32 color);
void text_cy(const char *s, int x, int cy, int dp, Uint32 color);
void text_cy_b(const char *s, int x, int cy, int dp, Uint32 color);
void warm_covers(void);

void maybe_shot(void);

int cover_find(const Game *g, char *out, size_t n);

#endif
