/* ui_cardinit —— 空 TF 卡确认框（启动检测到空白卡时的一句确认） */
#include "z4os.h"

void page_cardinit(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(680), ph = px(240);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b(ui_tr("新 TF 卡"), p.x + px(28), p.y + px(22), 20, C_TXT);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    const char *msg = ui_tr("检测到新TF卡，是否创建Z4OS标准目录？");
    text_cy(msg, p.x + (p.w - text_w(msg, 18)) / 2, p.y + px(108), 18, C_TXT);

    int bw = px(220), bh = px(52), gap = px(28);
    int bx = p.x + (p.w - (bw * 2 + gap)) / 2, by = p.y + px(156);
    const char *labels[2] = { ui_tr("创建"), ui_tr("不用") };
    for (int i = 0; i < 2; i++) {
        R r = { bx + i * (bw + gap), by, bw, bh };
        int sel = (z4s_ui->cardinit_sel == i);
        card(r, px(14), sel ? 0x2a3d57 : 0x1f2533);
        if (sel) card_border(r, px(14), C_ACC, 2);
        text_cy(labels[i], r.x + (r.w - text_w(labels[i], 17)) / 2, r.y + r.h / 2, 17,
                sel ? C_TXT : C_DIM);
    }
}
