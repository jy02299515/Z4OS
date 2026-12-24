/* ui_viewer —— 文本阅读器（txt/md/log）与图片查看器（png/jpg/bmp） */
#include "z4os.h"

#define VW_FONT   15
#define VW_LINE  24
#define VW_MAXB  (1024 * 1024)   /* 文本最多读 1MB */

static int vw_mode;              /* 0 无 / 1 文本 / 2 图片 */
static char vw_path[512];
static char vw_name[256];

static char *vw_text;
static int  *vw_off, *vw_len;
static int   vw_nlines, vw_top, vw_rows;

static SDL_Texture *vw_img;
static int vw_iw, vw_ih;
static int vw_warn;              /* 1 = 超长截断 */


static int vw_has_ext(const char *path, const char *const *exts)
{
    const char *dot = strrchr(path, '.');
    if (!dot) return 0;
    for (int i = 0; exts[i]; i++)
        if (!strcasecmp(dot, exts[i])) return 1;
    return 0;
}


static void vw_add_line(int off, int len)
{
    if (vw_nlines >= 200000) return;
    vw_off = realloc(vw_off, (size_t)(vw_nlines + 1) * sizeof(int));
    vw_len = realloc(vw_len, (size_t)(vw_nlines + 1) * sizeof(int));
    if (!vw_off || !vw_len) return;
    vw_off[vw_nlines] = off;
    vw_len[vw_nlines] = len;
    vw_nlines++;
}


static int vw_cp_len(const unsigned char *p)
{
    if (*p < 0x80) return 1;
    if ((*p & 0xE0) == 0xC0) return 2;
    if ((*p & 0xF0) == 0xE0) return 3;
    if ((*p & 0xF8) == 0xF0) return 4;
    return 1;
}


static void vw_wrap(void)
{
    vw_nlines = 0;
    vw_top = 0;
    if (!vw_text) return;
    /* 面板宽 px(820)，左右留 28；按实际字号估算：CJK 约 1.0 字宽、ASCII 约 0.55 */
    const float max_units = 44.0f;
    const unsigned char *t = (const unsigned char *)vw_text;
    int n = (int)strlen(vw_text);
    int i = 0, start = 0;
    float units = 0;

    while (i < n) {
        int cp = t[i];
        int len = vw_cp_len(t + i);
        if (len == 1 && cp == '\n') {
            vw_add_line(start, i - start);
            i++; start = i; units = 0;
            continue;
        }
        if (len > 1) {
            if (len == 2) cp = ((t[i] & 0x1F) << 6) | (t[i+1] & 0x3F);
            else if (len == 3) cp = ((t[i] & 0x0F) << 12) | ((t[i+1] & 0x3F) << 6) | (t[i+2] & 0x3F);
            else cp = 0;
        }
        float w = cp >= 0x2E80 ? 1.0f : 0.55f;
        if (units + w > max_units && i > start) {
            vw_add_line(start, i - start);
            start = i; units = 0;
        }
        units += w;
        i += len;
    }
    if (i > start) vw_add_line(start, i - start);
    if (vw_nlines == 0) vw_add_line(0, 0);
}


static int vw_load_text(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz < 0) { fclose(f); return -1; }
    int cap = (int)(sz > VW_MAXB ? VW_MAXB : sz);
    vw_warn = (sz > VW_MAXB);
    char *raw = (char *)malloc((size_t)cap + 1);
    if (!raw) { fclose(f); return -1; }
    size_t got = fread(raw, 1, (size_t)cap, f);
    fclose(f);
    raw[got] = 0;

    if (utf8_valid(raw)) {
        vw_text = raw;
    } else {
        size_t outn = (size_t)cap * 3 + 8;
        char *conv = (char *)malloc(outn);
        if (!conv) { free(raw); return -1; }
        utf8_display(raw, conv, outn);
        free(raw);
        vw_text = conv;
    }
    vw_wrap();
    return 0;
}


static int vw_load_image(const char *path)
{
    int w = 0, h = 0, n = 0;
    unsigned char *data = stbi_load(path, &w, &h, &n, 4);
    if (!data) return -1;
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, w, h, 32, SDL_PIXELFORMAT_ABGR8888);
    if (!su) { stbi_image_free(data); return -1; }
    for (int y = 0; y < h; y++)
        memcpy((unsigned char *)su->pixels + (size_t)y * su->pitch, data + (size_t)y * w * 4, (size_t)w * 4);
    stbi_image_free(data);
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
    if (!t) return -1;
    vw_img = t; vw_iw = w; vw_ih = h;
    return 0;
}


unsigned viewer_ui_fp(void)
{
    unsigned h = 2166136261u;
    h = (h ^ (unsigned)vw_mode) * 16777619u;
    h = (h ^ (unsigned)vw_top) * 16777619u;
    return h;
}


void viewer_close(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (vw_img) { SDL_DestroyTexture(vw_img); vw_img = NULL; }
    free(vw_text); vw_text = NULL;
    free(vw_off); vw_off = NULL;
    free(vw_len); vw_len = NULL;
    vw_mode = 0;
    z4s_ui->viewer_open = 0;
    page_dirty = 1;
    dirty = 1;
}


int viewer_open_path(const char *path)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (!path || !path[0]) return 0;
    static const char *const text_ext[] = { ".txt", ".md", ".log", ".nfo", NULL };
    static const char *const img_ext[] = { ".png", ".jpg", ".jpeg", ".bmp", NULL };

    int is_text = vw_has_ext(path, text_ext);
    int is_img = vw_has_ext(path, img_ext);
    if (!is_text && !is_img) return 0;

    viewer_close();
    snprintf(vw_path, sizeof(vw_path), "%s", path);
    const char *base = strrchr(path, '/');
    base = base ? base + 1 : path;
    utf8_display(base, vw_name, sizeof(vw_name));

    /* 图片也可能是 GBK 文件名，但 stbi_load 用原始路径，没问题 */
    if (is_text) {
        if (vw_load_text(path) != 0) { toast_set(ui_tr("无法读取文件")); vw_mode = 0; return 1; }
        vw_mode = 1;
    } else {
        if (vw_load_image(path) != 0) { toast_set(ui_tr("无法解码图片")); vw_mode = 0; return 1; }
        vw_mode = 2;
    }
    z4s_ui->viewer_open = 1;
    vw_top = 0;
    page_dirty = 1;
    dirty = 1;
    return 1;
}


void viewer_nav(int dx, int dy)
{
    (void)dx;
    if (vw_mode != 1 || !dy) return;
    int rows = vw_rows > 0 ? vw_rows : 18;
    vw_top += dy * 2;
    int max_top = vw_nlines > rows ? vw_nlines - rows : 0;
    if (vw_top > max_top) vw_top = max_top;
    if (vw_top < 0) vw_top = 0;
    page_dirty = 1;
    dirty = 1;
}


void viewer_page(int dir)
{
    if (vw_mode != 1) return;
    int rows = vw_rows > 0 ? vw_rows : 18;
    vw_top += dir * rows;
    int max_top = vw_nlines > rows ? vw_nlines - rows : 0;
    if (vw_top > max_top) vw_top = max_top;
    if (vw_top < 0) vw_top = 0;
    page_dirty = 1;
    dirty = 1;
}


int viewer_is_text(void)
{
    return vw_mode == 1;
}


void page_viewer(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (!z4s_ui->viewer_open || !vw_mode) return;

    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 190);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(820), ph = px(560);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(20), px(12), 150);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);

    char title[300];
    ui_fmt(title, sizeof(title), vw_mode == 1 ? "阅读：%s" : "图片：%s", vw_name);
    char fit[300];
    int tw = p.w - px(56);
    snprintf(fit, sizeof(fit), "%.200s", title);
    if (text_w(fit, 18) > tw) {
        /* 粗略截断（按字节，不破坏 UTF-8 的粗略做法：反复去尾） */
        size_t l = strlen(fit);
        while (l > 3 && text_w(fit, 18) > tw) {
            l--;
            while (l > 0 && ((unsigned char)fit[l] & 0xC0) == 0x80) l--;
            fit[l] = 0;
        }
    }
    text_b(fit, p.x + px(28), p.y + px(18), 18, C_TXT);

    int body_top = p.y + px(62);
    int body_bot = p.y + p.h - px(44);
    int bx = p.x + px(28), bw = p.w - px(56);

    if (vw_mode == 1) {
        int rows = (body_bot - body_top) / px(VW_LINE);
        if (rows < 1) rows = 1;
        vw_rows = rows;
        char pg[128], warn[96] = "";
        int pct = vw_nlines > 0 ? (vw_top * 100 / vw_nlines) : 100;
        if (vw_warn) snprintf(warn, sizeof(warn), "  %s", ui_tr("（超长，仅显示前 1MB）"));
        ui_fmt(pg, sizeof(pg), "第 %d 行 / 共 %d 行  %d%%%s", vw_top + 1, vw_nlines, pct, warn);
        text(pg, bx, p.y + px(44), 11, C_DIM);

        for (int r = 0; r < rows; r++) {
            int i = vw_top + r;
            if (i >= vw_nlines) break;
            int len = vw_len[i];
            char buf[512];
            if (len > (int)sizeof(buf) - 1) len = (int)sizeof(buf) - 1;
            memcpy(buf, vw_text + vw_off[i], (size_t)len);
            buf[len] = 0;
            text(buf, bx, body_top + r * px(VW_LINE), VW_FONT, C_TXT);
        }
        text(ui_tr("↑↓ 滚动   L1 / R1 翻页   A 下一页   B 返回"), bx, p.y + p.h - px(30), 12, C_DIM);
    } else if (vw_mode == 2) {
        int iw = vw_iw > 0 ? vw_iw : 1, ih = vw_ih > 0 ? vw_ih : 1;
        int bh = body_bot - body_top;
        float sc = (float)bw / iw;
        if ((float)bh / ih < sc) sc = (float)bh / ih;
        int dw = (int)(iw * sc), dh = (int)(ih * sc);
        if (dw < 1) dw = 1;
        if (dh < 1) dh = 1;
        SDL_Rect dst = { p.x + (p.w - dw) / 2, body_top + (bh - dh) / 2, dw, dh };
        SDL_RenderCopy(ren, vw_img, NULL, &dst);
        char pg[64];
        ui_fmt(pg, sizeof(pg), "%d × %d 像素", vw_iw, vw_ih);
        text(pg, bx, p.y + px(44), 11, C_DIM);
        text(ui_tr("B 返回"), bx, p.y + p.h - px(30), 12, C_DIM);
    }
}
