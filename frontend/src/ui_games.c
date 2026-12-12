/* ui_games —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_games(void)
{
    int top = px(78);
    int bottom = P.h - px(74);
    int gx0 = px(14) + px(104) + px(16);
    int gw = P.w - px(34) - gx0;
    const int cols = GRID_COLS, gap = px(20);   /* 间距加大 → 封面等比缩小 */
    int tw = (gw - (cols - 1) * gap) / cols;
    int th = tw * 4 / 3;
    int rows_vis = 2;
    int grid_h = rows_vis * th + (rows_vis - 1) * gap;
    int gy = top + px(28);
    int x0 = gx0;
    g_rows_vis = rows_vis;

    char cnt[48];
    refilter();
    snprintf(cnt, sizeof(cnt), "共 %d 个", nfilt);
    text_cy(cnt, P.w - px(34) - text_w(cnt, 14), top + px(6), 13, C_DIM);

    int side_h = grid_h;
    R side = { px(14), gy, px(104), side_h };
    shadow_side(side, px(18), px(8), 135);
    card(side, px(18), C_PANEL);
    int pitch = px(46);
    /* Z4OS_SIDE_SYM: 上下各留出箭头带，列表在中间对称区 */
    int ab = px(16);
    int slots = (side.h - ab * 2 - px(6)) / pitch;   /* 列表整体下移 6px 后仍不出框 */
    if (slots < 1) slots = 1;
    if (slots > NSYS) slots = NSYS;
    /* 非空分类列表（空分类不画） */
    int vis[NSYS], nvis = 0;
    for (int i = 0; i < NSYS; i++) if (chip_ok(i)) vis[nvis++] = i;
    int selpos = 0;
    for (int i = 0; i < nvis; i++) if (vis[i] == sel_chip) { selpos = i; break; }
    if (slots > nvis) slots = nvis;
    if (slots < 1) slots = 1;
    int first = selpos - slots / 2;
    if (first < 0) first = 0;
    if (first > nvis - slots) first = nvis - slots;
    if (first < 0) first = 0;
    int y0s = side.y + ab + px(6);   /* Z4OS: 机种文字整体下移 6px */
    for (int vi = first; vi < first + slots && vi < nvis; vi++) {
        int i = vis[vi];
        R it = { side.x + px(8), y0s + (vi - first) * pitch, side.w - px(16), pitch - px(4) };
        if (i == sel_chip) {
            card(it, px(14), C_CARD2);
            rectv((R){ it.x + px(3), it.y + px(10), px(3), it.h - px(20) }, C_ACC);
        }
        /* 色点左移一点、与文字拉开距离；左侧强调条占 it.x+3..+6，别撞上 */
        aa_circle(it.x + px(15), it.y + it.h / 2, px(4), SYSC[i]);
        text_cy(SYS[i], it.x + px(25), it.y + it.h / 2, 15, i == sel_chip ? C_TXT : C_DIM);
        reg(it, 2, i);
    }

    if (!ngames) {
        int cy = (top + bottom) / 2;
        text_cy("未检测到游戏库", gx0 + gw / 2 - text_w("未检测到游戏库", 20) / 2, cy - px(20), 20, C_TXT);
        text_cy("请插入 TF2 或检查 /media/roms", gx0 + gw / 2 - text_w("请插入 TF2 或检查 /media/roms", 14) / 2, cy + px(16), 14, C_DIM);
        return;
    }

    int rows = (nfilt + cols - 1) / cols;
    int fr = grid_fr();
    g_fr = fr;
    for (int r = 0; r < rows_vis; r++) {
        int row = fr + r;
        if (row >= rows) break;
        for (int c = 0; c < cols; c++) {
            int idx = row * cols + c;
            if (idx >= nfilt) break;
            Game *g = &games[filt[idx]];
            R box = { x0 + c * (tw + gap), gy + r * (th + gap), tw, th };
            shadow(box, px(16), px(8), 110);
            /* 封面：gamelist 图 → 按需查找自带图 → 占位池；都失败 → 纯色卡 */
            char cbuf[600];
            const char *cp = g->img[0] ? g->img : NULL;
            if (!cp && cover_find(g, cbuf, sizeof(cbuf))) cp = cbuf;
            SDL_Texture *ct = cp ? cover_get(cp) : NULL;
            if (!ct) {
                const char *fbk = cover_pool_path(g->rom);
                if (fbk) ct = cover_get(fbk);
            }
            if (ct) { SDL_Rect d = { box.x, box.y, box.w, box.h }; SDL_RenderCopy(ren, ct, NULL, &d); }
            else card(box, px(16), 0x232a38);
            cover_title(box, g->name);
            card_border(box, px(16), 0x2a3242, 1);
            reg(box, 7, idx);
        }
    }

    /* 右侧细滚动条 */
    if (rows > rows_vis) {
        int sbx = P.w - px(9);
        rectv_a((R){ sbx, gy, px(3), side_h }, 0xffffff, 16);
        int thumb = side_h * rows_vis / rows;
        if (thumb < px(24)) thumb = px(24);
        int tpos = gy + (side_h - thumb) * fr / (rows - rows_vis);
        rectv((R){ sbx, tpos, px(3), thumb }, 0x3f4a63);
    }

    if (first > 0) text_ccy("▲", side.x + side.w / 2, side.y + px(8), 10, C_DIM);
    if (first + slots < NSYS) text_ccy("▼", side.x + side.w / 2, side.y + side.h - px(8), 10, C_DIM);
    if (want_chip_focus >= 0) {
        focus_locked_by_page = 1;
        int tc = focus_find(2, want_chip_focus);
        if (tc >= 0) focus_idx = tc;
        want_chip_focus = -1;
    }
    if (want_game_focus >= 0) {
        focus_locked_by_page = 1;
        int t = focus_find(7, want_game_focus);
        if (t >= 0) focus_idx = t;
        want_game_focus = -1;
    }
}


