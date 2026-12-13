/* osk —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

const OskKey *const *osk_rows(void) { return OSK_TAB[osk_layer ? 1 : 0]; }


void osk_layout(R panel)
{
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
            osk_rect[r][n] = (R){ (int)x, (int)y, (int)kw, (int)rowH };
            osk_nkey[r] = ++n;
            x += rows[r][i].w * U;
        }
    }
}


void osk_draw(void)
{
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
    snprintf(shown, sizeof(shown), "%s", osk_text);
    text_cy(shown, field.x + px(16), field.y + field.h / 2, 18, C_TXT);
    if ((SDL_GetTicks() / 500) % 2 == 0) {
        int cx = field.x + px(16) + (osk_len ? text_w(shown, 18) : 0);
        card((R){ cx, field.y + px(12), px(2), field.h - px(24) }, px(1), C_ACC);
    }

    osk_layout(panel);
    const OskKey *const *rows = osk_rows();
    for (int r = 0; r < OSK_NROWS; r++) {
        for (int i = 0; i < osk_nkey[r]; i++) {
            const OskKey *k = &rows[r][i];
            R kr = osk_rect[r][i];
            int special = (k->kind != 0);
            int active = (k->kind == 1 && osk_layer);
            card(kr, px(8), active ? C_ACC : (special ? C_CARD : 0x232A3A));
            if (special) card_border(kr, px(8), 0x2a3242, 1);
            int tw = text_w(k->label, 15);
            text_cy(k->label, kr.x + (kr.w - tw) / 2, kr.y + kr.h / 2, 15,
                    active ? 0x10141c : (special ? 0xb9c2d4 : 0xe6ecf7));
        }
    }
    if (osk_focus / 100 < OSK_NROWS && osk_focus % 100 < osk_nkey[osk_focus / 100]) {
        R kr = osk_rect[osk_focus / 100][osk_focus % 100];
        card_border(kr, px(8), C_ACC, 2);
    }
}


void osk_nav(int dx, int dy)
{
    int fr = osk_focus / 100, fk = osk_focus % 100;
    if (fr >= OSK_NROWS) { fr = 0; fk = 0; }
    if (dx) {
        fk += dx;
        if (fk < 0) fk = 0;
        if (fk >= osk_nkey[fr]) fk = osk_nkey[fr] - 1;
    } else if (dy) {
        int tr = fr + dy;
        if (tr >= 0 && tr < OSK_NROWS) {
            R cur = osk_rect[fr][fk];
            int cx = cur.x + cur.w / 2;
            int best = 0, bestd = 1 << 30;
            for (int i = 0; i < osk_nkey[tr]; i++) {
                int kx = osk_rect[tr][i].x + osk_rect[tr][i].w / 2;
                int d = kx > cx ? kx - cx : cx - kx;
                if (d < bestd) { bestd = d; best = i; }
            }
            fr = tr; fk = best;
        }
    }
    osk_focus = fr * 100 + fk;
    dirty = 1;
}


void osk_activate(void)
{
    int fr = osk_focus / 100, fk = osk_focus % 100;
    if (fr >= OSK_NROWS || fk >= osk_nkey[fr]) return;
    const OskKey *k = &osk_rows()[fr][fk];
    switch (k->kind) {
    case 1: osk_layer = !osk_layer; break;                       /* Shift */
    case 2: if (osk_len > 0) osk_text[--osk_len] = 0; break;     /* 退格 */
    case 3:                                                      /* 完成 = 回车提交 */
        if (osk_purpose == 1) {
            wifi_connect(wifi_pending, osk_text);
            osk_open = 0; osk_purpose = 0;   /* 列表保留，显示连接进度 */
        } else if (osk_purpose == 12 || osk_purpose == 13) {
            osk_open = 0;
            files_osk_done();
        } else if (osk_purpose == 14) {
            osk_open = 0;
            search_apply(osk_text);
        } else {
            osk_open = 0;
        }
        break;
    case 4:
        if (osk_len < (int)sizeof(osk_text) - 2) { osk_text[osk_len++] = ' '; osk_text[osk_len] = 0; }
        break;
    default:
        if (k->out && k->out[0] && osk_len < (int)sizeof(osk_text) - 2) {
            osk_text[osk_len++] = k->out[0];
            osk_text[osk_len] = 0;
        }
        break;
    }
    dirty = 1;
}




