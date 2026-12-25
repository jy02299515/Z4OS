/* ui_games —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 打开搜索键盘（Y / 键盘 Y）：预填当前关键词 */
void search_open_osk(void)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    if (z4s_osk->open || z4s_ui->files_open || z4s_core->core_open || z4s_ui->about_open || z4s_ui->sysinfo_open || z4s_ui->input_test_open || z4s_ui->dirs_open) return;
    z4s_nav->tab = 1;
    z4s_osk->text[0] = 0;             /* 每次重新搜索都从空开始 */
    z4s_osk->len = 0;
    z4s_osk->open = 1;
    z4s_osk->layer = 0;
    z4s_osk->focus_key = 100;
    z4s_osk->purpose = 14;
    page_dirty = 1;
    dirty = 1;
}


/* 应用搜索词：空串 = 清除；跨全部机种，焦点落到第一个结果 */
void search_apply(const char *text)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    snprintf(z4s_ui->search_str, sizeof(z4s_ui->search_str), "%s", text ? text : "");
    z4s_ui->search_open = 0;
    if (z4s_ui->search_str[0]) {
        z4s_nav->sel_chip = 0;                 /* 全部机种 */
        z4s_nav->tab = 1;
    }
    refilter();
    z4s_nav->sel_game = 0;
    nav_grid_first_set(0);
    nav_want_set(NAV_WANT_CHIP, -1);
    nav_want_set(NAV_WANT_GAME, z4s_lib->nfilt > 0 ? 0 : -1);
    page_dirty = 1;
    dirty = 1;
    if (z4s_ui->search_str[0]) {
        char msg[96];
        ui_fmt(msg, sizeof(msg), "搜索「%s」：%d 个", z4s_ui->search_str, z4s_lib->nfilt);
        toast_set(msg);
    } else {
        toast_set(ui_tr("已清除搜索"));
    }
}

void page_games(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    int top = px(78);
    int bottom = P.h - px(74);
    int gx0 = px(14) + px(104) + px(16);
    int gw = P.w - px(34) - gx0;
    const int cols = grid_cols(), gap = px(20);   /* 间距加大 → 封面等比缩小 */
    int tw = (gw - (cols - 1) * gap) / cols;
    int th = tw * 4 / 3;
    int rows_vis = 2;
    int grid_h = rows_vis * th + (rows_vis - 1) * gap;
    int gy = top + px(28);
    int x0 = gx0;
    {
        /* 16:9（1280x720）等宽屏：宽度推出来的封面会太高 → 按可用高度封顶并水平居中 */
        int avail = bottom - gy;
        int max_th = (avail - (rows_vis - 1) * gap) / rows_vis;
        if (max_th < 60) max_th = 60;
        if (th > max_th) { th = max_th; tw = th * 3 / 4; grid_h = rows_vis * th + (rows_vis - 1) * gap; }
        int gwid = cols * tw + (cols - 1) * gap;
        if (gw > gwid) x0 = gx0 + (gw - gwid) / 2;
    }
    z4s_ui->rows_vis = rows_vis;

    char cnt[96];
    refilter();
    if (z4s_ui->search_str[0]) {
        char kw[40];
        snprintf(kw, sizeof(kw), "%s", z4s_ui->search_str);
        ui_fmt(cnt, sizeof(cnt), "搜索：%s · 共 %d 个", kw, z4s_lib->nfilt);
    } else {
        ui_fmt(cnt, sizeof(cnt), "共 %d 个", z4s_lib->nfilt);
    }
    text_cy(cnt, P.w - px(34) - text_w(cnt, 13), top + px(6), 13, C_DIM);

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
    for (int i = 0; i < nvis; i++) if (vis[i] == z4s_nav->sel_chip) { selpos = i; break; }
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
        if (i == z4s_nav->sel_chip) {
            card(it, px(14), C_CARD2);
            rectv((R){ it.x + px(3), it.y + px(10), px(3), it.h - px(20) }, C_ACC);
        }
        /* 色点左移一点、与文字拉开距离；左侧强调条占 it.x+3..+6，别撞上 */
        aa_circle(it.x + px(15), it.y + it.h / 2, px(4), SYSC[i]);
        text_cy(ui_tr(SYS[i]), it.x + px(25), it.y + it.h / 2, 15, i == z4s_nav->sel_chip ? C_TXT : C_DIM);
        reg(it, 2, i);
    }

    if (!z4s_lib->ngames) {
        int cy = (top + bottom) / 2;
        const char *empty = ui_tr("未检测到游戏库");
        text_cy(empty, gx0 + gw / 2 - text_w(empty, 20) / 2, cy - px(20), 20, C_TXT);
        const char *sub = P.rom_mounted
            ? ui_tr("把 ROM 放进 ROM/<机种>/，或看「其他 → 目录帮助」")
            : ui_tr("请插入 TF2 或检查 /media/roms");
        text_cy(sub, gx0 + gw / 2 - text_w(sub, 14) / 2, cy + px(16), 14, C_DIM);
        return;
    }

    int rows = (z4s_lib->nfilt + cols - 1) / cols;
    int fr = grid_fr();
    nav_grid_first_set(fr);
    for (int r = 0; r < rows_vis; r++) {
        int row = fr + r;
        if (row >= rows) break;
        for (int c = 0; c < cols; c++) {
            int idx = row * cols + c;
            if (idx >= z4s_lib->nfilt) break;
            Game *g = &z4s_lib->games[z4s_lib->filt[idx]];
            R box = { x0 + c * (tw + gap), gy + r * (th + gap), tw, th };
            int cr = (int)(tw * 26.0f / 240.0f + 0.5f);   /* 封面缩略图烘的圆角 26/240 → 显示后的等效半径 */
            shadow(box, cr, px(8), 110);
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
            else card(box, cr, 0x232a38);
            cover_title_r(box, g->name, cr);
            card_border(box, cr, 0x2a3242, 1);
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
    int wc = nav_want_take(NAV_WANT_CHIP);
    if (wc >= 0) {
        /* 请求把焦点放回机种列时，游戏位置/首行也归零：再右移从第一行开始 */
        z4s_nav->sel_game = 0;
        nav_grid_first_set(0);
        nav_page_lock_set(1);
        int tc = focus_find(2, wc);
        if (tc >= 0) z4s_nav->focus_idx = tc;
    }
    int wg = nav_want_take(NAV_WANT_GAME);
    if (wg >= 0) {
        nav_page_lock_set(1);
        int t = focus_find(7, wg);
        if (t >= 0) z4s_nav->focus_idx = t;
    }
}


