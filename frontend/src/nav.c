/* nav —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void reg(R r, int act, int idx)
{
    if (nfocus >= MAX_FOCUS) return;
    focus[nfocus].r = r; focus[nfocus].act = act; focus[nfocus].idx = idx; nfocus++;
}

void focus_reset(void) { nfocus = 0; }

int cx_of(R r) { return r.x + r.w / 2; }

int cy_of(R r) { return r.y + r.h / 2; }

void jump_chips(void)
{
    for (int i = 0; i < nfocus; i++)
        if (focus[i].act == 2) { focus_idx = i; dirty = 1; last_input = SDL_GetTicks(); return; }
}

void cycle_system(int d)
{
    sel_chip = (sel_chip + d + NSYS) % NSYS;
    for (int guard = 0; guard < NSYS && !chip_ok(sel_chip); guard++)
        sel_chip = (sel_chip + (d >= 0 ? 1 : NSYS - 1)) % NSYS;
    g_fr = 0;
    sel_game = 0;
    refilter();
    dirty = 1;
    last_input = SDL_GetTicks();
    for (int i = 0; i < nfocus; i++)
        if (focus[i].act == 2 && focus[i].idx == sel_chip) { focus_idx = i; break; }
}

int focus_find(int act, int idx)
{
    for (int i = 0; i < nfocus; i++)
        if (focus[i].act == act && focus[i].idx == idx) return i;
    return -1;
}

/* 切页后同步焦点：游戏页要把焦点放回当前机种，否则高亮回到"全部"但过滤还是原机种 */

void tab_focus_sync(void)
{
    focus_idx = 0;
    if (tab == 1) want_chip_focus = sel_chip;
    if (tab == 2) want_soft_focus = sel_tile;
    if (tab == 3) want_emu_focus = sel_emu;
}


static void nav_impl(int dx, int dy);

static unsigned nav_fp(void)
{
    unsigned h = 2166136261u;
#define NAV_MIX(v) do { h = (h ^ (unsigned)(v)) * 16777619u; } while (0)
    NAV_MIX(focus_idx); NAV_MIX(tab); NAV_MIX(sel_game); NAV_MIX(sel_chip);
    NAV_MIX(sel_emu); NAV_MIX(sel_tile); NAV_MIX(sel_core);
    NAV_MIX(g_fr); NAV_MIX(osk_focus); NAV_MIX(osk_layer);
    NAV_MIX(wifi_sel); NAV_MIX(dirs_top); NAV_MIX(about_top);
    NAV_MIX(core_sel); NAV_MIX(core_top); NAV_MIX(core_lock); NAV_MIX(core_view);
    NAV_MIX(setting_lock); NAV_MIX(setting_lock_idx);
    NAV_MIX(home_fav_page); NAV_MIX(want_fav_focus);
    NAV_MIX(set_brightness); NAV_MIX(set_volume);
    NAV_MIX(set_gamma_r); NAV_MIX(set_gamma_g); NAV_MIX(set_gamma_b);
    NAV_MIX(set_standby); NAV_MIX(set_cpu_mode);
    h = (h ^ files_ui_fp()) * 16777619u;
    h = (h ^ viewer_ui_fp()) * 16777619u;
    for (int i = 0; i < ncopts; i++) {
        const unsigned char *p = (const unsigned char *)copts[i].cur;
        while (p && *p) { h = (h ^ *p++) * 16777619u; }
    }
#undef NAV_MIX
    return h;
}


static void nav_impl(int dx, int dy)
{
    if (osk_open) { osk_nav(dx, dy); return; }   /* 键盘优先，否则方向键会跑到下层 */
    if (viewer_open) { viewer_nav(dx, dy); return; }
    if (files_open) { files_nav(dx, dy); return; }
    if (wifi_open) {
        if (dy) {
            wifi_sel += dy;
            if (wifi_sel < 0) wifi_sel = 0;
            if (wifi_sel >= wifi_n) wifi_sel = wifi_n ? wifi_n - 1 : 0;
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (dirs_open) {
        if (dy) {
            dirs_top += dy;
            if (dirs_top > dirs_n - 1) dirs_top = dirs_n > 0 ? dirs_n - 1 : 0;
            if (dirs_top < 0) dirs_top = 0;
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (sysinfo_open || input_test_open) return;
    if (about_open) {
        if (dy) {
            about_top += dy;
            if (about_top > about_n - 1) about_top = about_n > 0 ? about_n - 1 : 0;
            if (about_top < 0) about_top = 0;
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (core_open) {
        if (dy) {
            if (core_lock) return;          /* 已选中：不移动，避免误操作 */
            core_sel += dy;
            if (core_sel < 0) core_sel = 0;
            if (core_sel > n_copt_vis - 1) core_sel = n_copt_vis ? n_copt_vis - 1 : 0;
            if (core_sel < core_top) core_top = core_sel;
            if (core_sel >= core_top + COPT_ROWS) core_top = core_sel - COPT_ROWS + 1;
            dirty = 1; page_dirty = 1;
        } else if (dx) {
            if (!core_lock) return;         /* 未选中：←→ 不改值 */
            coreopts_step(dx);
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (osk_open) { osk_nav(dx, dy); return; }
    if (overlay) {
        if (setting_lock) {
            if (dx) {
                int *v = NULL;
                if (setting_lock_idx == 5) {
                    set_standby = (set_standby + (dx > 0 ? 1 : NSTANDBY - 1)) % NSTANDBY;
                    idle_apply();
                    settings_save();
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                    return;
                }
                if (setting_lock_idx == 6) {
                    set_cpu_mode = (set_cpu_mode + (dx > 0 ? 1 : NCPU_MODE - 1)) % NCPU_MODE;
                    cpu_mode_apply();
                    settings_save();
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                    return;
                }
                if (setting_lock_idx == 7) {       /* RGB 亮度 */
                    set_rgb_bright += dx * 5;
                    if (set_rgb_bright < 0) set_rgb_bright = 0;
                    if (set_rgb_bright > 100) set_rgb_bright = 100;
                    rgb_bright_apply();
                    settings_save();
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                    return;
                }
                if (setting_lock_idx == 0) v = &set_brightness;
                else if (setting_lock_idx == 1) v = &set_volume;
                else if (setting_lock_idx == 2) v = &set_gamma_r;
                else if (setting_lock_idx == 3) v = &set_gamma_g;
                else if (setting_lock_idx == 4) v = &set_gamma_b;
                if (v) {
                    if (setting_lock_idx <= 1) {
                        *v += dx * 5;
                        if (*v < 0) *v = 0;
                        if (*v > 100) *v = 100;
                        if (setting_lock_idx == 0) { color_apply(); brightness_apply(); }
                        else volume_apply();
                    } else {
                        *v += dx * 2;
                        if (*v < 50) *v = 50;
                        if (*v > 150) *v = 150;
                        color_apply();
                        if (gamma_apply() != 0) { P.gamma_size = 0; color_apply(); }
                    }
                    settings_save();
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                }
            }
            return;
        }
    }
    if (grid_nav(dx, dy)) return;   /* 模拟器页/软件页网格导航（含滚动） */

    if (tab == 1) {
        Focus *cf = &focus[focus_idx];
        if (cf->act == 7) {
            int idx = cf->idx;
            const int cols = grid_cols();
            int cand = -1;
            if (dx) cand = idx + dx;
            else if (dy) cand = idx + dy * cols;
            if (dx && cand >= 0 && cand < nfilt && cand / cols != idx / cols) cand = -1;
            if (dx < 0 && cand < 0) {
                int t = focus_find(2, sel_chip);
                if (t >= 0) { focus_idx = t; dirty = 1; last_input = SDL_GetTicks(); }
                return;
            }
            if (cand >= 0 && cand < nfilt) {
                int t = focus_find(7, cand);
                sel_game = cand;
                if (t >= 0) focus_idx = t;
                else want_game_focus = cand;
                dirty = 1;
                last_input = SDL_GetTicks();
            }
            return;
        }
        if (cf->act == 2) {
            if (dy) {
                int ni = cf->idx;
                for (int guard = 0; guard < NSYS; guard++) {
                    ni = (ni + dy + NSYS) % NSYS;
                    if (chip_ok(ni)) break;
                }
                sel_chip = ni; sel_game = 0; g_fr = 0; refilter();
                want_chip_focus = ni;
                dirty = 1; last_input = SDL_GetTicks();
                return;
            }
            if (dx > 0) {
                int t = focus_find(7, sel_game < nfilt ? sel_game : 0);
                if (t >= 0) { focus_idx = t; dirty = 1; last_input = SDL_GetTicks(); }
                return;
            }
        }
    }

    /* 首页两行（最近 act7 / 收藏 act17）：左右只在同一行内移动；收藏到页边自动翻页 */
    if (tab == 0 && nfocus > 0 && focus_idx < nfocus && dx != 0) {
        int act = focus[focus_idx].act;
        if (act == 7 || act == 17) {
            int ids[16], cnt = 0, pos = -1;
            for (int i = 0; i < nfocus && cnt < 16; i++) {
                if (focus[i].act != act) continue;
                if (i == focus_idx) pos = cnt;
                ids[cnt++] = i;
            }
            if (dx > 0) {
                if (pos >= 0 && pos + 1 < cnt) { focus_idx = ids[pos + 1]; dirty = 1; last_input = SDL_GetTicks(); }
                else if (act == 17 && pos >= 0) {
                    int cols = home_cols(), nvis = fav_visible_count();
                    if ((home_fav_page + 1) * cols < nvis) {
                        home_fav_page++;
                        want_fav_focus = 0;
                        dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    }
                }
            } else {
                if (pos > 0) { focus_idx = ids[pos - 1]; dirty = 1; last_input = SDL_GetTicks(); }
                else if (act == 17 && pos == 0 && home_fav_page > 0) {
                    home_fav_page--;
                    want_fav_focus = 1;
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                }
            }
            return;
        }
    }

    if (nfocus == 0) return;
    R cur = focus[focus_idx].r;
    int best = -1; float bestScore = 1e9f;
    for (int i = 0; i < nfocus; i++) {
        if (i == focus_idx) continue;
        int ddx = cx_of(focus[i].r) - cx_of(cur);
        int ddy = cy_of(focus[i].r) - cy_of(cur);
        int primary, secondary;
        if (dx < 0) { if (ddx > -4) continue; primary = -ddx; secondary = abs(ddy); }
        else if (dx > 0) { if (ddx < 4) continue; primary = ddx; secondary = abs(ddy); }
        else if (dy < 0) { if (ddy > -4) continue; primary = -ddy; secondary = abs(ddx); }
        else { if (ddy < 4) continue; primary = ddy; secondary = abs(ddx); }
        float sc = primary + secondary * 2.2f;
        if (sc < bestScore) { bestScore = sc; best = i; }
    }
    if (best >= 0) {
        focus_idx = best;
        if (focus[best].act == 7 && focus[best].idx >= 0) sel_game = focus[best].idx;
        dirty = 1; last_input = SDL_GetTicks();
    }
}




void nav(int dx, int dy)
{
    /* 设置页左右切换：仅在未锁定滑条时拦截（锁定中 ←→ 是调值，不能被当成切焦点） */
    if (overlay && !setting_lock && dx != 0 && nfocus > 0 && focus_idx < nfocus) {
        int a = focus[focus_idx].act;
        if (dx < 0 && (a == 12 || a == 13 || a == 14 || a == 25 || a == 26 || a == 27 ||
                       a == 28 || a == 29 || a == 30)) {
            /* 右侧选项按左 → 回到当前分类标签（set_cat） */
            int t = focus_find(10, set_cat);
            if (t >= 0) {
                focus_idx = t;
                page_dirty = 1; dirty = 1;
                last_input = SDL_GetTicks();
                nav_moved = 1;
                return;
            }
        }
        if (dx > 0 && a == 10) {
            /* 分类按右 → 固定跳到该分类的第一个选项（不走几何最近，避免落到第二项） */
            if (set_first_focus >= 0 && set_first_focus < nfocus) {
                focus_idx = set_first_focus;
                page_dirty = 1; dirty = 1;
                last_input = SDL_GetTicks();
                nav_moved = 1;
                return;
            }
        }
    }
    unsigned a = nav_fp();
    nav_impl(dx, dy);
    /* 设置页：焦点移到分类即直接切换右侧内容（无需按 A） */
    if (overlay && nfocus > 0 && focus_idx < nfocus && focus[focus_idx].act == 10) {
        int c = focus[focus_idx].idx;
        if (c >= 0 && c < 4 && c != set_cat) { set_cat = c; page_dirty = 1; }
    }
    nav_moved = (nav_fp() != a);
}
