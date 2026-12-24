/* ui_power —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_power(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(420), ph = px(380);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b(ui_tr("电源"), p.x + px(28), p.y + px(18), 20, C_TXT);
    /* 顺序（用户定）：关机 20 / 重启 21 / 待机 22 / 重启前端 24 / 取消 23 */
    static const int acts[5] = { 20, 21, 22, 24, 23 };
    for (int i = 0; i < 5; i++) {
        R r = { p.x + px(20), p.y + px(64) + i * px(56), p.w - px(40), px(46) };
        if (i == 4) card(r, px(14), C_CARD);
        text_cy(ui_tr(POWERS[i]), r.x + px(16), r.y + r.h / 2, 16, i == 4 ? C_DIM : C_TXT);
        if (z4s_ui->power_arm == acts[i]) {
            const char *cf = ui_tr("再按 A 确认");
            text_cy(cf, r.x + r.w - px(16) - text_w(cf, 12), r.y + r.h / 2, 12, C_AMBER);
        }
        reg(r, acts[i], i);
    }
    if (z4s_ui->want_power_cancel) {
        int t = focus_find(23, 4);
        if (t >= 0) z4s_nav->focus_idx = t;
        z4s_ui->want_power_cancel = 0;
    }
}

