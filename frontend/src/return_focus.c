/* return_focus —— 退出游戏/应用后回到进入前的焦点
 *
 * 规则：
 *   - 启动外部游戏/应用前保存快照（tab、焦点 act/idx、筛选/搜索词、滚动、各页选中项）。
 *   - 下次前端启动时：若快照 boot_id 与当前一致（同一次开机），恢复该页面与焦点项（按 act+idx 身份，
 *     不按旧 focus_idx —— 最近游玩顺序会变）；快照一次性，恢复后删除。
 *   - 冷启动/重启（boot_id 不同）或正常重启前端（无快照）→ 仍走 session_load 的首页第一项。
 */
#include "z4os.h"

#define RF_FILE "/data/config/return_focus.txt"

static int rf_pending_tab = -1, rf_pending_act = -1, rf_pending_idx = -1;

static int rf_boot_id(char *out, size_t n)
{
    out[0] = 0;
    FILE *f = fopen("/proc/sys/kernel/random/boot_id", "rb");
    if (f) {
        if (fgets(out, (int)n, f)) {
            size_t l = strlen(out);
            while (l && (out[l-1] == '\n' || out[l-1] == '\r' || out[l-1] == ' ')) out[--l] = 0;
        }
        fclose(f);
        if (out[0]) return 1;
    }
    f = fopen("/proc/stat", "rb");       /* 兜底：btime（秒） */
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            if (!strncmp(line, "btime ", 6)) {
                snprintf(out, n, "btime-%ld", atol(line + 6));
                fclose(f);
                return 1;
            }
        }
        fclose(f);
    }
    return 0;
}

void return_focus_save(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    char boot[96];
    if (!rf_boot_id(boot, sizeof(boot))) { unlink(RF_FILE); return; }

    int act = -1, idx = -1;
    if (z4s_nav->nfocus > 0 && z4s_nav->focus_idx >= 0 && z4s_nav->focus_idx < z4s_nav->nfocus) {
        act = z4s_nav->focus[z4s_nav->focus_idx].act;
        idx = z4s_nav->focus[z4s_nav->focus_idx].idx;
    }
    if (act < 0 || idx < 0) { unlink(RF_FILE); return; }   /* 没有有效焦点：不生成快照 */

    char search[40];
    snprintf(search, sizeof(search), "%s", z4s_ui->search_str);
    for (char *q = search; *q; q++) if (*q == '\n' || *q == '\r') *q = ' ';

    char tmp[96];
    snprintf(tmp, sizeof(tmp), "/data/config/return_focus.txt.tmp.%d", (int)getpid());
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    fprintf(f, "boot=%s\n", boot);
    fprintf(f, "tab=%d\n", z4s_nav->tab);
    fprintf(f, "act=%d\n", act);
    fprintf(f, "idx=%d\n", idx);
    fprintf(f, "sel_game=%d\n", z4s_nav->sel_game);
    fprintf(f, "sel_chip=%d\n", z4s_nav->sel_chip);
    fprintf(f, "sel_emu=%d\n", z4s_nav->sel_emu);
    fprintf(f, "sel_tile=%d\n", z4s_nav->sel_tile);
    fprintf(f, "sel_core=%d\n", z4s_nav->sel_core);
    fprintf(f, "grid_first=%d\n", nav_grid_first_get());
    fprintf(f, "fav_page=%d\n", nav_fav_page_get());
    fprintf(f, "soft_top=%d\n", z4s_ui->soft_top);
    fprintf(f, "emu_top=%d\n", z4s_ui->emu_top);
    fprintf(f, "search=%s\n", search);
    if (fclose(f) != 0) { unlink(tmp); return; }
    if (rename(tmp, RF_FILE) != 0) { unlink(tmp); return; }
    fprintf(stderr, "z4os-shell: 返回焦点快照 tab=%d act=%d idx=%d\n", z4s_nav->tab, act, idx);
}

/* 启动时调用（scan_library/scan_softs 之后）。只读快照 + 设置待恢复焦点；真正的 focus_idx
 * 在首次 render 建好 focus[] 后由 return_focus_apply() 按 act/idx 落位。 */
void return_focus_restore(void)
{
    rf_pending_tab = rf_pending_act = rf_pending_idx = -1;
    FILE *f = fopen(RF_FILE, "rb");
    if (!f) return;

    char boot[96] = "", cur[96] = "", search[40] = "", line[256];
    int tab = 0, act = -1, idx = -1, sg = 0, sc = 0, se = 0, st = 0, score = 0;
    int gf = 0, fav = 0, soft = 0, emu = 0;
    while (fgets(line, sizeof(line), f)) {
        size_t l = strlen(line);
        while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *k = line, *v = eq + 1;
        if (!strcmp(k, "boot")) snprintf(boot, sizeof(boot), "%s", v);
        else if (!strcmp(k, "search")) snprintf(search, sizeof(search), "%s", v);
        else if (!strcmp(k, "tab")) tab = atoi(v);
        else if (!strcmp(k, "act")) act = atoi(v);
        else if (!strcmp(k, "idx")) idx = atoi(v);
        else if (!strcmp(k, "sel_game")) sg = atoi(v);
        else if (!strcmp(k, "sel_chip")) sc = atoi(v);
        else if (!strcmp(k, "sel_emu")) se = atoi(v);
        else if (!strcmp(k, "sel_tile")) st = atoi(v);
        else if (!strcmp(k, "sel_core")) score = atoi(v);
        else if (!strcmp(k, "grid_first")) gf = atoi(v);
        else if (!strcmp(k, "fav_page")) fav = atoi(v);
        else if (!strcmp(k, "soft_top")) soft = atoi(v);
        else if (!strcmp(k, "emu_top")) emu = atoi(v);
    }
    fclose(f);
    unlink(RF_FILE);   /* 一次性：无论是否采用都不保留，冷启动不会误用 */

    if (!rf_boot_id(cur, sizeof(cur)) || !boot[0] || strcmp(boot, cur) != 0) {
        fprintf(stderr, "z4os-shell: 返回焦点快照跨启动/无效，忽略（回首页第一项）\n");
        return;
    }
    if (tab < 0 || tab >= NTABS || act < 0 || idx < 0) {
        fprintf(stderr, "z4os-shell: 返回焦点快照字段非法（tab=%d act=%d idx=%d）→ 忽略（回首页第一项）\n", tab, act, idx);
        return;
    }

    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    CoreState *z4s_core = core_state();

    /* 损坏/非法快照加固：任何字段越界都在 assign 前整份拒绝（快照已删）→ 保持 session_load 的首页第一项。
     * 特别地 sel_chip 必须在 [0,NSYS)：旧代码只由 chip_ok 检查，负值会让 sys_count(i<=0) 返回 ngames、
     * refilter 里 ROMSYS[-5] 越界。这里先校验，favorites.c 的 chip_ok/refilter/build_index 也做防御 bounds。 */
    int core_n = (z4s_core->n_copt_sys > 0) ? z4s_core->n_copt_sys : 32;
    if (core_n > 32) core_n = 32;
    int emu_total = NEMUS + core_n;                 /* 模拟器/核心磁贴总数上限 = 6 + 32 */
    int grid_cols_n = grid_cols();
    if (grid_cols_n < 1) grid_cols_n = 1;
    int soft_cols_n = tile_cols();
    if (soft_cols_n < 1) soft_cols_n = 1;
    int max_grid_rows = (z4s_lib->ngames + grid_cols_n - 1) / grid_cols_n;
    if (max_grid_rows < 1) max_grid_rows = 1;
    int soft_rows = (z4s_lib->nsofts + soft_cols_n - 1) / soft_cols_n;
    if (soft_rows < 1) soft_rows = 1;
    int emu_rows = (emu_total + soft_cols_n - 1) / soft_cols_n;
    if (emu_rows < 1) emu_rows = 1;
    const char *bad = NULL;
    int badv = 0;
    if (sc < 0 || sc >= NSYS)                          { bad = "sel_chip"; badv = sc; }
    else if (se < 0 || se >= emu_total)                { bad = "sel_emu"; badv = se; }
    else if (st < 0 || st >= (z4s_lib->nsofts > 0 ? z4s_lib->nsofts : 1)) { bad = "sel_tile"; badv = st; }
    else if (score < 0 || score >= 32)                 { bad = "sel_core"; badv = score; }
    else if (gf < 0 || gf >= max_grid_rows)            { bad = "grid_first"; badv = gf; }
    else if (fav < 0 || fav >= FAV_PAGES)              { bad = "fav_page"; badv = fav; }
    else if (soft < 0 || soft >= soft_rows)            { bad = "soft_top"; badv = soft; }
    else if (emu < 0 || emu >= emu_rows)               { bad = "emu_top"; badv = emu; }
    if (bad) {
        fprintf(stderr, "z4os-shell: 返回焦点快照字段非法（%s=%d）→ 忽略（回首页第一项）\n", bad, badv);
        return;
    }

    z4s_nav->tab = tab;
    snprintf(z4s_ui->search_str, sizeof(z4s_ui->search_str), "%s", search);
    z4s_nav->sel_chip = sc;
    z4s_nav->sel_emu = se;
    z4s_nav->sel_tile = st;
    z4s_nav->sel_core = score;
    nav_grid_first_set(gf);
    nav_fav_page_set(fav);
    z4s_ui->soft_top = soft;
    z4s_ui->emu_top = emu;
    refilter();   /* 依 sel_chip + search_str 重建 filt[]（并 clamp sel_game） */
    z4s_nav->sel_game = sg;
    if (z4s_nav->sel_game < 0) z4s_nav->sel_game = 0;
    if (z4s_lib->nfilt > 0 && z4s_nav->sel_game >= z4s_lib->nfilt) z4s_nav->sel_game = z4s_lib->nfilt - 1;
    if (z4s_lib->nfilt <= 0) z4s_nav->sel_game = 0;

    rf_pending_tab = tab;
    rf_pending_act = act;
    rf_pending_idx = idx;
    page_dirty = 1;
    dirty = 1;
    fprintf(stderr, "z4os-shell: 返回焦点恢复初始 tab=%d act=%d idx=%d（同 boot）\n", tab, act, idx);
}

/* 2026-12-27：快照 (act,idx) 在当前页找不到（旧版 prewarm/切页产生的脏快照如 tab0+act9，或卡片被移除）时，
 * 回到干净首页第一项；绝不能保留半恢复的 sel_chip/search/sel_game（否则首页最近项 A 会用 filt[全库idx] 错位）。 */
static void rf_home_first_clean(void)
{
    NavState *n = nav_state();
    UiPagesState *u = ui_pages_state();
    n->tab = 0;
    n->focus_idx = 0;
    n->nfocus = 0;
    n->sel_game = 0;
    n->sel_chip = 0;
    n->sel_emu = 0;
    n->sel_tile = 0;
    n->sel_core = 0;
    nav_grid_first_set(0);
    nav_fav_page_set(0);
    nav_fav_focus_set(-1);
    nav_page_lock_set(0);
    nav_cat_req_set(-1);
    nav_set_first_focus_set(-1);
    u->search_str[0] = 0;
    u->search_open = 0;
    u->soft_top = 0;
    u->emu_top = 0;
    refilter();
    page_dirty = 1;
    dirty = 1;
}

/* 页面渲染完成后调用：按 act+idx 找当前页的对应焦点项。 */
int return_focus_apply(void)
{
    if (rf_pending_tab < 0) return 0;
    NavState *z4s_nav = nav_state();
    if (z4s_nav->tab != rf_pending_tab) return 0;
    int t = focus_find(rf_pending_act, rf_pending_idx);
    int want_tab = rf_pending_tab, want_act = rf_pending_act, want_idx = rf_pending_idx;
    rf_pending_tab = rf_pending_act = rf_pending_idx = -1;
    if (t >= 0) {
        z4s_nav->focus_idx = t;
        nav_page_lock_set(1);
        fprintf(stderr, "z4os-shell: 返回焦点落位 tab=%d act=%d idx=%d → focus_idx=%d\n", want_tab, want_act, want_idx, t);
        return 1;
    }
    fprintf(stderr, "z4os-shell: 返回焦点未找到 tab=%d act=%d idx=%d（回滚干净首页第一项）\n", want_tab, want_act, want_idx);
    rf_home_first_clean();
    return 0;
}
