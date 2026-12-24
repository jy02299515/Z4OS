/* ui_inputtest —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_input_test(void)
{
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b(ui_tr("按键测试"), p.x + px(28), p.y + px(22), 20, C_TXT);
    char cnt[48];
    snprintf(cnt, sizeof(cnt), "%s", ui_tr("SELECT+START 退出"));
    text_cy(cnt, p.x + p.w - px(28) - text_w(cnt, 13), p.y + px(34), 13, C_DIM);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    static const struct { const char *n; int code; } btns[] = {
        {"A", 305}, {"B", 304}, {"X", 307}, {"Y", 308},
        {"L1", 310}, {"R1", 311}, {"L2", 312}, {"R2", 313},
        {"↑", 544}, {"↓", 545}, {"←", 546}, {"→", 547},
        {"SELECT", 314}, {"START", 315}, {"HOME", 316}, {"L3", 317}, {"R3", 318},
    };
    int nbtn = (int)(sizeof(btns) / sizeof(btns[0]));
    int cols = 5, gap = px(10);                 /* 17 个键 → 5 列 4 行，给摇杆条留空间 */
    int bw = (p.w - px(56) - (cols - 1) * gap) / cols;
    int bh = px(42);
    int y0 = p.y + px(78);
    for (int i = 0; i < nbtn; i++) {
        int c = i % cols, r = i / cols;
        R t = { p.x + px(28) + c * (bw + gap), y0 + r * (bh + px(8)), bw, bh };
        int on = input_pad_raw(btns[i].code) != 0;
        card(t, px(10), on ? C_CARD2 : 0x1b2231);
        card_border(t, px(10), on ? C_ACC : 0x2a3242, on ? 2 : 1);
        int tw = text_w(btns[i].n, 13);
        text(btns[i].n, t.x + (t.w - tw) / 2, t.y + (t.h - 13) / 2 - px(2), 13,
             on ? C_ACC : 0x9aa6b8);
        char code[16];
        snprintf(code, sizeof(code), "%d", btns[i].code);
        int cw2 = text_w(code, 10);
        text(code, t.x + (t.w - cw2) / 2, t.y + t.h - px(14), 10, on ? C_TXT : 0x5f6a7d);
    }

    /* 摇杆轴 */
    static const char *axn[4] = { "左摇杆 X", "左摇杆 Y", "右摇杆 X", "右摇杆 Y" };
    int ay = y0 + ((nbtn + cols - 1) / cols) * (bh + px(8)) + px(24);
    for (int i = 0; i < 4; i++) {
        int y = ay + i * px(24);
        text_cy(ui_tr(axn[i]), p.x + px(28), y, 12, C_DIM);
        int bx = p.x + px(140), bwid = p.w - px(200);
        rectv((R){ bx, y - px(4), bwid, px(8) }, 0x1b2231);
        int mid = bx + bwid / 2;
        int v = input_pad_ax(i);
        if (v > 1800) v = 1800;
        if (v < -1800) v = -1800;
        int w2 = (int)((float)(v > 0 ? v : -v) / 1800.0f * (bwid / 2));
        if (v >= 0) rectv((R){ mid, y - px(4), w2, px(8) }, C_ACC);
        else rectv((R){ mid - w2, y - px(4), w2, px(8) }, C_ACC);
        char vb[24];
        snprintf(vb, sizeof(vb), "%d", input_pad_ax(i));
        text_cy(vb, p.x + p.w - px(28) - text_w(vb, 12), y, 12, C_TXT);
    }
    text(ui_tr("按任意键测试 · SELECT + START 退出"), p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
}


