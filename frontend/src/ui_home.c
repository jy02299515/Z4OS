/* ui_home —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

int grid_fr(void)
{
    int cols = grid_cols();   /* 用于游戏页翻页：必须与 page_games 的网格列数一致（不是首页列数） */
    if (nfilt <= 0) return 0;
    int rows = (nfilt + cols - 1) / cols;
    int rv = g_rows_vis > 0 ? g_rows_vis : 1;
    int sel_row = sel_game / cols;
    int fr = g_fr;
    if (fr > rows - rv) fr = rows - rv;
    if (fr < 0) fr = 0;
    if (sel_row < fr) fr = sel_row;
    if (sel_row >= fr + rv) fr = sel_row - rv + 1;
    if (fr < 0) fr = 0;
    return fr;
}


int home_row(const char *label, int y, int fav_mode, int act)
{
    int x0 = px(28), gap = px(16), cols = home_cols();
    int tw = (P.w - px(56) - (cols - 1) * gap) / cols;
    int th = (int)(tw * 4 / 3.0f);
    {
        /* 两行（最近+收藏）：按可用高度限制封面高度；宽屏时水平居中 */
        int avail = P.h - px(70) - px(82);
        int max_th = avail / 2 - px(58);
        if (max_th < 60) max_th = 60;
        if (th > max_th) th = max_th;
        tw = (int)(th * 0.75f);
        int gwid = cols * tw + (cols - 1) * gap;
        int area = P.w - px(56);
        if (area > gwid) x0 = px(28) + (area - gwid) / 2;
    }
    text_b(label, x0, y, 20, 0xd8e2f4);
    if (fav_mode) {
        /* 收藏 4 页提示点：当前页 accent 高亮 */
        int tx = x0 + text_w("收藏", 20) + px(16);
        for (int pg = 0; pg < FAV_PAGES; pg++) {
            int actv = (pg == home_fav_page);
            aa_circle(tx + pg * px(14), y + px(10), actv ? px(4) : px(3), actv ? C_ACC : 0x3d475c);
        }
    }
    int idxs[8], n = 0;
    /* 先算出「最近游玩」那一行显示哪些游戏（用于给收藏行去重，避免同一游戏出现两次导致焦点歧义） */
    int ridx[8], nr = 0;
    for (int r = 0; r < nrecent && nr < cols; r++) {
        for (int i = 0; i < ngames; i++) {
            if (strcmp(games[i].rom, recent_rom[r]) == 0) { ridx[nr++] = i; break; }
        }
    }
    if (fav_mode) {
        /* 收藏分页：按 games 顺序收集全部收藏，取当前页 cols 个；上限 fav_cap()=cols*4 */
        int all[128], na = 0;
        for (int i = 0; i < ngames && na < 128; i++)
            if (fav_find(games[i].rom) >= 0) all[na++] = i;
        int cap = fav_cap();
        if (na > cap) na = cap;
        int pages = (na + cols - 1) / cols;
        if (pages < 1) pages = 1;
        if (pages > FAV_PAGES) pages = FAV_PAGES;
        if (home_fav_page >= pages) home_fav_page = pages - 1;
        if (home_fav_page < 0) home_fav_page = 0;
        int start = home_fav_page * cols;
        for (int k = 0; k < cols && start + k < na; k++) idxs[n++] = all[start + k];
    } else {
        for (int k = 0; k < nr && n < cols; k++) idxs[n++] = ridx[k];
    }
    if (!fav_mode && nrecent >= 0) {
        static int logged;
        if (!logged) { logged = 1; fprintf(stderr, "z4os-shell: 最近游玩 %d 个（recent.txt %d 条）\n", n, nrecent); }
    }
    if (!n) {
        text(fav_mode ? "还没有收藏 · 在游戏上按 X" : "还没有最近游玩的游戏", x0, y + px(60), 14, C_DIM);
        return y + px(96);
    }
    for (int i = 0; i < n; i++) {
        Game *g = &games[idxs[i]];
        R box = { x0 + i * (tw + gap), y + px(40), tw, th };
        int cr = (int)(tw * 26.0f / 240.0f + 0.5f);   /* 与封面烘的圆角一致 */
        shadow(box, cr, px(10), 120);
        const char *fbk = g->img[0] ? NULL : cover_pool_path(g->rom);   /* 无封面 → 占位图池 */
        if (g->img[0]) draw_cover(box, px(20), g->img);
        else if (fbk) draw_cover(box, px(20), fbk);
        else card(box, cr, 0x232a38);
        cover_title_r(box, g->name, cr);
        card_border(box, cr, 0x2a3242, 1);
        reg(box, act, idxs[i]);
    }
    return y + px(40) + th + px(18);
}


void page_home(void)
{
    int y = px(82);
    y = home_row("最近游玩", y, 0, 7);
    home_row("收藏", y + px(6), 1, 17);
    if (want_fav_focus >= 0) {
        int first = -1, last = -1;
        for (int i = 0; i < nfocus; i++)
            if (focus[i].act == 17) { if (first < 0) first = i; last = i; }
        if (first >= 0) { focus_idx = want_fav_focus ? last : first; focus_locked_by_page = 1; }
        want_fav_focus = -1;
    }
}


void page_search(void)
{
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 185);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);
    int pw = px(720), ph = px(430);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(20), px(10), 140);
    card(p, px(20), 0x161b28);
    text("搜索 · 按首字筛选", p.x + px(28), p.y + px(20), 20, C_TXT);
    text_cy("B 关闭 · A 选择", p.x + pw - px(28) - text_w("B 关闭 · A 选择", 13), p.y + px(32), 13, C_DIM);
    build_index();
    int cols = 6, gap = px(10);
    int cw = (p.w - px(56) - (cols - 1) * gap) / cols;
    int chh = px(50);
    R all = { p.x + px(28), p.y + px(76), cw, chh };
    card(all, px(10), C_CARD2);
    text_ccy("全部", all.x + all.w / 2, all.y + all.h / 2, 17, C_TXT);
    reg(all, 11, 0);
    for (int i = 0; i < nidx; i++) {
        int r = i / cols, c = i % cols;
        R t2 = { p.x + px(28) + c * (cw + gap), p.y + px(76) + (r + 1) * (chh + gap), cw, chh };
        if (t2.y + t2.h > p.y + p.h - px(20)) break;
        card(t2, px(10), C_CARD2);
        text_ccy(idx_labels[i], t2.x + t2.w / 2, t2.y + t2.h / 2, 18, C_TXT);
        reg(t2, 11, i + 1);
    }
    if (!nidx)
        text_cy("没有可索引的游戏", P.w / 2 - text_w("没有可索引的游戏", 14) / 2, p.y + px(120), 14, C_DIM);
}

