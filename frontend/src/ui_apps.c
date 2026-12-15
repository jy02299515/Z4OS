/* ui_apps —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_apps(void)
{
    {
        int rom_now = (access("/media/roms/APPS", F_OK) == 0) ? 1 : 0;
        if (softs_rom_was != rom_now) { softs_rom_was = rom_now; scan_softs(); }
    }
    if (!nsofts) scan_softs();

    int x0 = px(32), gap = px(16), rowgap = px(22);
    int tw = (P.w - px(72) - (TILE_COLS - 1) * gap) / TILE_COLS;
    int th = tw;
    int y0 = px(78);
    text("软件入口", x0, y0, 15, C_DIM);
    y0 += px(34);
    {
        int avail = P.h - px(56) - px(8) - y0;
        int max_th = (avail - (TILE_ROWS - 1) * rowgap) / TILE_ROWS;
        if (max_th < 60) max_th = 60;
        if (th > max_th) { th = max_th; tw = th; }
        int gwid = TILE_COLS * tw + (TILE_COLS - 1) * gap;
        int area = P.w - px(64);
        if (area > gwid) x0 = px(32) + (area - gwid) / 2;
    }

    int rows = (nsofts + TILE_COLS - 1) / TILE_COLS;
    if (rows < 1) rows = 1;
    int sel_row = sel_tile / TILE_COLS;
    if (soft_top > rows - TILE_ROWS) soft_top = rows - TILE_ROWS;
    if (soft_top < 0) soft_top = 0;
    if (sel_row < soft_top) soft_top = sel_row;
    if (sel_row > soft_top + TILE_ROWS - 1) soft_top = sel_row - TILE_ROWS + 1;
    if (soft_top > rows - TILE_ROWS) soft_top = rows - TILE_ROWS;
    if (soft_top < 0) soft_top = 0;

    for (int r = soft_top; r < soft_top + TILE_ROWS && r < rows; r++) {
        for (int c = 0; c < TILE_COLS; c++) {
            int i = r * TILE_COLS + c;
            if (i >= nsofts) break;
            R g = { x0 + c * (tw + gap), y0 + (r - soft_top) * (th + rowgap), tw, th };
            int sel = focus_is(9, i);

            shadow(g, px(20), px(8), 110);
            card(g, px(20), sel ? C_CARD2 : 0x1b2231);

            SDL_Texture *it = softs[i].icon[0] ? icon_fill_tex(softs[i].icon) : NULL;
            if (it) {
                SDL_Rect d = { g.x, g.y, g.w, g.h };
                SDL_RenderCopy(ren, it, NULL, &d);
                cover_title(g, softs[i].label);
            } else {
                gradient_scrim(g, 120);
                int lw = text_w(softs[i].label, 14);
                text(softs[i].label, g.x + (g.w - lw) / 2, g.y + g.h - px(30), 14,
                     sel ? C_TXT : 0xcfe6ff);
            }
            card_border(g, px(20), sel ? C_ACC : 0x2a3242, sel ? 2 : 1);
            reg(g, 9, i);
        }
    }
    tile_scrollbar(y0, TILE_ROWS * th + (TILE_ROWS - 1) * rowgap, rows, soft_top);
    if (want_soft_focus >= 0) {
        focus_locked_by_page = 1;
        int t = focus_find(9, want_soft_focus);
        if (t >= 0) focus_idx = t;
        want_soft_focus = -1;
    }
}

/* 模拟器页 / 软件页的网格导航：5 列、按行滚动；返回 1 表示已处理 */
