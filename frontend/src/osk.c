/* osk —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

const OskKey *const *osk_rows(void) {
    OskState *z4s_osk = osk_state(); return OSK_TAB[z4s_osk->layer ? 1 : 0]; }


void osk_layout(R panel)
{
    OskState *z4s_osk = osk_state();
    const float margin = 12.0f;
    float gap = 4.0f * S;
    const float U = (panel.w - 2 * margin) / 14.2f;   /* 1u：4 行右边缘统一到 14.2u */
    float rowH = (panel.h - 2 * margin - (OSK_NROWS - 1) * gap) / (float)OSK_NROWS;
    const OskKey *const *rows = osk_rows();
    for (int r = 0; r < OSK_NROWS; r++) {
        float x = panel.x + margin + OSK_INDENT[r] * U;
        float y = panel.y + margin + r * (rowH + gap);
        int n = 0;
        for (int i = 0; rows[r][i].label; i++) {
            float kw = rows[r][i].w * U - gap;
            z4s_osk->rect[r][n] = (R){ (int)x, (int)y, (int)kw, (int)rowH };
            z4s_osk->nkey[r] = ++n;
            x += rows[r][i].w * U;
        }
    }
}


void osk_draw(void)
{
    OskState *z4s_osk = osk_state();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 150);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = P.w - px(60), ph = px(272);
    R panel = { (P.w - pw) / 2, P.h - ph - px(14), pw, ph };
    card(panel, px(18), 0x161A24);
    card_border(panel, px(18), C_LINE, 2);

    R field = { panel.x + px(16), panel.y - px(54), panel.w - px(32), px(44) };
    card(field, px(14), C_CARD);
    char shown[180];
    snprintf(shown, sizeof(shown), "%s", z4s_osk->text);
    text_cy(shown, field.x + px(16), field.y + field.h / 2, 18, C_TXT);
    if ((SDL_GetTicks() / 500) % 2 == 0) {
        int cx = field.x + px(16) + (z4s_osk->len ? text_w(shown, 18) : 0);
        card((R){ cx, field.y + px(12), px(2), field.h - px(24) }, px(1), C_ACC);
    }

    osk_layout(panel);
    const OskKey *const *rows = osk_rows();
    for (int r = 0; r < OSK_NROWS; r++) {
        for (int i = 0; i < z4s_osk->nkey[r]; i++) {
            const OskKey *k = &rows[r][i];
            R kr = z4s_osk->rect[r][i];
            int special = (k->kind != 0);
            int active = (k->kind == 1 && z4s_osk->layer);
            card(kr, px(8), active ? C_ACC : (special ? C_CARD : 0x232A3A));
            if (special) card_border(kr, px(8), 0x2a3242, 1);
            const char *kl = ui_tr(k->label);   /* 退格/完成/空格 → Del/Done/Space；字符键不变 */
            int tw = text_w(kl, 15);
            text_cy(kl, kr.x + (kr.w - tw) / 2, kr.y + kr.h / 2, 15,
                    active ? 0x10141c : (special ? 0xb9c2d4 : 0xe6ecf7));
        }
    }
    if (z4s_osk->focus_key / 100 < OSK_NROWS && z4s_osk->focus_key % 100 < z4s_osk->nkey[z4s_osk->focus_key / 100]) {
        R kr = z4s_osk->rect[z4s_osk->focus_key / 100][z4s_osk->focus_key % 100];
        card_border(kr, px(8), C_ACC, 2);
    }
}


void osk_nav(int dx, int dy)
{
    OskState *z4s_osk = osk_state();
    int fr = z4s_osk->focus_key / 100, fk = z4s_osk->focus_key % 100;
    if (fr >= OSK_NROWS) { fr = 0; fk = 0; }
    if (dx) {
        fk += dx;
        if (fk < 0) fk = 0;
        if (fk >= z4s_osk->nkey[fr]) fk = z4s_osk->nkey[fr] - 1;
    } else if (dy) {
        int tr = fr + dy;
        if (tr >= 0 && tr < OSK_NROWS) {
            R cur = z4s_osk->rect[fr][fk];
            int cx = cur.x + cur.w / 2;
            int best = 0, bestd = 1 << 30;
            for (int i = 0; i < z4s_osk->nkey[tr]; i++) {
                int kx = z4s_osk->rect[tr][i].x + z4s_osk->rect[tr][i].w / 2;
                int d = kx > cx ? kx - cx : cx - kx;
                if (d < bestd) { bestd = d; best = i; }
            }
            fr = tr; fk = best;
        }
    }
    z4s_osk->focus_key = fr * 100 + fk;
    dirty = 1;
}


void osk_activate(void)
{
    OskState *z4s_osk = osk_state();
    WifiState *z4s_wifi = wifi_ctx();
    int fr = z4s_osk->focus_key / 100, fk = z4s_osk->focus_key % 100;
    if (fr >= OSK_NROWS || fk >= z4s_osk->nkey[fr]) return;
    const OskKey *k = &osk_rows()[fr][fk];
    switch (k->kind) {
    case 1: z4s_osk->layer = !z4s_osk->layer; break;                       /* Shift */
    case 2: if (z4s_osk->len > 0) z4s_osk->text[--z4s_osk->len] = 0; break;     /* 退格 */
    case 3:                                                      /* 完成 = 回车提交 */
        if (z4s_osk->purpose == 1) {
            wifi_connect(z4s_wifi->wifi_pending, z4s_osk->text);
            z4s_osk->open = 0; z4s_osk->purpose = 0;   /* 列表保留，显示连接进度 */
        } else if (z4s_osk->purpose == 12 || z4s_osk->purpose == 13) {
            z4s_osk->open = 0;
            files_osk_done();
        } else if (z4s_osk->purpose == 14) {
            z4s_osk->open = 0;
            search_apply(z4s_osk->text);
        } else {
            z4s_osk->open = 0;
        }
        break;
    case 4:
        if (z4s_osk->len < (int)sizeof(z4s_osk->text) - 2) { z4s_osk->text[z4s_osk->len++] = ' '; z4s_osk->text[z4s_osk->len] = 0; }
        break;
    default:
        if (k->out && k->out[0] && z4s_osk->len < (int)sizeof(z4s_osk->text) - 2) {
            z4s_osk->text[z4s_osk->len++] = k->out[0];
            z4s_osk->text[z4s_osk->len] = 0;
        }
        break;
    }
    dirty = 1;
}




