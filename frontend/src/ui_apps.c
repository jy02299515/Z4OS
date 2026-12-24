/* ui_apps —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_apps(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    {
        int rom_now = (access("/media/roms/APPS", F_OK) == 0) ? 1 : 0;
        if (z4s_lib->softs_rom_was != rom_now) { z4s_lib->softs_rom_was = rom_now; scan_softs(); }
    }
    if (!z4s_lib->nsofts) scan_softs();

    int x0 = px(32), gap = px(16), rowgap = px(22);
    int cols = tile_cols();
    int tw = (P.w - px(72) - (cols - 1) * gap) / cols;
    int th = tw;
    int y0 = px(78);
    text(ui_tr("软件入口"), x0, y0, 15, C_DIM);
    y0 += px(34);
    {
        int avail = P.h - px(56) - px(8) - y0;
        int max_th = (avail - (TILE_ROWS - 1) * rowgap) / TILE_ROWS;
        if (max_th < 60) max_th = 60;
        if (th > max_th) { th = max_th; tw = th; }
        int gwid = cols * tw + (cols - 1) * gap;
        int area = P.w - px(64);
        if (area > gwid) x0 = px(32) + (area - gwid) / 2;
    }

    int rows = (z4s_lib->nsofts + cols - 1) / cols;
    if (rows < 1) rows = 1;
    int sel_row = z4s_nav->sel_tile / cols;
    if (z4s_ui->soft_top > rows - TILE_ROWS) z4s_ui->soft_top = rows - TILE_ROWS;
    if (z4s_ui->soft_top < 0) z4s_ui->soft_top = 0;
    if (sel_row < z4s_ui->soft_top) z4s_ui->soft_top = sel_row;
    if (sel_row > z4s_ui->soft_top + TILE_ROWS - 1) z4s_ui->soft_top = sel_row - TILE_ROWS + 1;
    if (z4s_ui->soft_top > rows - TILE_ROWS) z4s_ui->soft_top = rows - TILE_ROWS;
    if (z4s_ui->soft_top < 0) z4s_ui->soft_top = 0;

    for (int r = z4s_ui->soft_top; r < z4s_ui->soft_top + TILE_ROWS && r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int i = r * cols + c;
            if (i >= z4s_lib->nsofts) break;
            R g = { x0 + c * (tw + gap), y0 + (r - z4s_ui->soft_top) * (th + rowgap), tw, th };
            int sel = focus_is(9, i);

            shadow(g, px(20), px(8), 110);
            card(g, px(20), sel ? C_CARD2 : 0x1b2231);

            SDL_Texture *it = z4s_lib->softs[i].icon[0] ? icon_fill_tex(z4s_lib->softs[i].icon) : NULL;
            if (it) {
                SDL_Rect d = { g.x, g.y, g.w, g.h };
                SDL_RenderCopy(ren, it, NULL, &d);
                cover_title(g, z4s_lib->softs[i].label);
            } else {
                gradient_scrim(g, 120);
                int lw = text_w(z4s_lib->softs[i].label, 14);
                text(z4s_lib->softs[i].label, g.x + (g.w - lw) / 2, g.y + g.h - px(30), 14,
                     sel ? C_TXT : 0xcfe6ff);
            }
            card_border(g, px(20), sel ? C_ACC : 0x2a3242, sel ? 2 : 1);
            reg(g, 9, i);
        }
    }
    tile_scrollbar(y0, TILE_ROWS * th + (TILE_ROWS - 1) * rowgap, rows, z4s_ui->soft_top);
    int ws = nav_want_take(NAV_WANT_SOFT);
    if (ws >= 0) {
        nav_page_lock_set(1);
        int t = focus_find(9, ws);
        if (t >= 0) z4s_nav->focus_idx = t;
    }
}

/* 模拟器页 / 软件页的网格导航：5 列、按行滚动；返回 1 表示已处理 */
