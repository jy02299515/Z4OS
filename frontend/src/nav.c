/* nav —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void reg(R r, int act, int idx)
{
    NavState *z4s_nav = nav_state();
    if (z4s_nav->nfocus >= MAX_FOCUS) return;
    z4s_nav->focus[z4s_nav->nfocus].r = r; z4s_nav->focus[z4s_nav->nfocus].act = act; z4s_nav->focus[z4s_nav->nfocus].idx = idx; z4s_nav->nfocus++;
}

void focus_reset(void) {
    NavState *z4s_nav = nav_state(); z4s_nav->nfocus = 0; }

int cx_of(R r) { return r.x + r.w / 2; }

int cy_of(R r) { return r.y + r.h / 2; }

void jump_chips(void)
{
    NavState *z4s_nav = nav_state();
    /* 回到机种列时清掉上次游戏位置：再从机种右移到游戏页时从第一行开始，
     * 不把第二行/滚动位置带回来。 */
    z4s_nav->sel_game = 0;
    nav_grid_first_set(0);
    for (int i = 0; i < z4s_nav->nfocus; i++)
        if (z4s_nav->focus[i].act == 2) { z4s_nav->focus_idx = i; dirty = 1; page_dirty = 1; last_input = SDL_GetTicks(); return; }
}

void cycle_system(int d)
{
    NavState *z4s_nav = nav_state();
    z4s_nav->sel_chip = (z4s_nav->sel_chip + d + NSYS) % NSYS;
    for (int guard = 0; guard < NSYS && !chip_ok(z4s_nav->sel_chip); guard++)
        z4s_nav->sel_chip = (z4s_nav->sel_chip + (d >= 0 ? 1 : NSYS - 1)) % NSYS;
    nav_grid_first_set(0);
    z4s_nav->sel_game = 0;
    refilter();
    dirty = 1;
    last_input = SDL_GetTicks();
    for (int i = 0; i < z4s_nav->nfocus; i++)
        if (z4s_nav->focus[i].act == 2 && z4s_nav->focus[i].idx == z4s_nav->sel_chip) { z4s_nav->focus_idx = i; break; }
}

int focus_find(int act, int idx)
{
    NavState *z4s_nav = nav_state();
    for (int i = 0; i < z4s_nav->nfocus; i++)
        if (z4s_nav->focus[i].act == act && z4s_nav->focus[i].idx == idx) return i;
    return -1;
}

/* 切页后同步焦点：游戏页要把焦点放回当前机种，否则高亮回到"全部"但过滤还是原机种 */

void tab_focus_sync(void)
{
    NavState *z4s_nav = nav_state();
    z4s_nav->focus_idx = 0;
    /* 2026-12-27: 切页先清旧 focus[] 并强制重建页面；否则渲染前 A 会用旧页条目
     * （实测 软件页返回首页窗口按 A → tab=0 却用 act=9，存出坏快照）。 */
    focus_reset();
    page_dirty = 1;
    dirty = 1;
    if (z4s_nav->tab == 1) {
        /* 进入游戏页先落在机种列；下次右移从第一行开始（不继承上次第二行位置） */
        z4s_nav->sel_game = 0;
        nav_grid_first_set(0);
        nav_want_set(NAV_WANT_CHIP, z4s_nav->sel_chip);
    }
    if (z4s_nav->tab == 2) nav_want_set(NAV_WANT_SOFT, z4s_nav->sel_tile);
    if (z4s_nav->tab == 3) nav_want_set(NAV_WANT_EMU, z4s_nav->sel_emu);
}


static void nav_impl(int dx, int dy);

static unsigned nav_fp(void)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    WifiState *z4s_wifi = wifi_ctx();
    unsigned h = 2166136261u;
#define NAV_MIX(v) do { h = (h ^ (unsigned)(v)) * 16777619u; } while (0)
    NAV_MIX(z4s_nav->focus_idx); NAV_MIX(z4s_nav->tab); NAV_MIX(z4s_nav->sel_game); NAV_MIX(z4s_nav->sel_chip);
    NAV_MIX(z4s_nav->sel_emu); NAV_MIX(z4s_nav->sel_tile); NAV_MIX(z4s_nav->sel_core);
    NAV_MIX(nav_grid_first_get()); NAV_MIX(z4s_osk->focus_key); NAV_MIX(z4s_osk->layer);
    NAV_MIX(z4s_wifi->wifi_sel); NAV_MIX(z4s_ui->dirs_top); NAV_MIX(z4s_ui->about_top);
    NAV_MIX(z4s_core->core_sel); NAV_MIX(z4s_core->core_top); NAV_MIX(z4s_core->core_lock); NAV_MIX(z4s_core->core_view);
    NAV_MIX(z4s_set->setting_lock); NAV_MIX(z4s_set->setting_lock_idx);
    NAV_MIX(nav_fav_page_get()); NAV_MIX(nav_fav_focus_get());
    NAV_MIX(z4s_set->set_brightness); NAV_MIX(z4s_set->set_volume);
    NAV_MIX(z4s_set->set_gamma_r); NAV_MIX(z4s_set->set_gamma_g); NAV_MIX(z4s_set->set_gamma_b);
    NAV_MIX(z4s_set->set_standby); NAV_MIX(z4s_set->set_cpu_mode);
    h = (h ^ files_ui_fp()) * 16777619u;
    h = (h ^ viewer_ui_fp()) * 16777619u;
    for (int i = 0; i < z4s_core->ncopts; i++) {
        const unsigned char *p = (const unsigned char *)z4s_core->copts[i].cur;
        while (p && *p) { h = (h ^ *p++) * 16777619u; }
    }
#undef NAV_MIX
    return h;
}


static void nav_impl(int dx, int dy)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    LibraryState *z4s_lib = library_state();
    WifiState *z4s_wifi = wifi_ctx();
    if (z4s_osk->open) { osk_nav(dx, dy); return; }   /* 键盘优先，否则方向键会跑到下层 */
    if (z4s_ui->cardinit_open) { if (dx || dy) { z4s_ui->cardinit_sel = !z4s_ui->cardinit_sel; dirty = 1; page_dirty = 1; } return; }
    if (z4s_ui->viewer_open) { viewer_nav(dx, dy); return; }
    if (z4s_ui->files_open) { files_nav(dx, dy); return; }
    if (z4s_wifi->wifi_open) {
        if (dy) {
            z4s_wifi->wifi_sel += dy;
            if (z4s_wifi->wifi_sel < 0) z4s_wifi->wifi_sel = 0;
            if (z4s_wifi->wifi_sel >= z4s_wifi->wifi_n) z4s_wifi->wifi_sel = z4s_wifi->wifi_n ? z4s_wifi->wifi_n - 1 : 0;
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (z4s_ui->dirs_open) {
        if (dy) {
            z4s_ui->dirs_top += dy;
            if (z4s_ui->dirs_top > z4s_ui->dirs_n - 1) z4s_ui->dirs_top = z4s_ui->dirs_n > 0 ? z4s_ui->dirs_n - 1 : 0;
            if (z4s_ui->dirs_top < 0) z4s_ui->dirs_top = 0;
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (z4s_ui->sysinfo_open || z4s_ui->input_test_open) return;
    if (z4s_ui->about_open) {
        if (dy) {
            z4s_ui->about_top += dy;
            if (z4s_ui->about_top > z4s_ui->about_n - 1) z4s_ui->about_top = z4s_ui->about_n > 0 ? z4s_ui->about_n - 1 : 0;
            if (z4s_ui->about_top < 0) z4s_ui->about_top = 0;
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (z4s_core->core_open) {
        if (dy) {
            if (z4s_core->core_lock) return;          /* 已选中：不移动，避免误操作 */
            z4s_core->core_sel += dy;
            if (z4s_core->core_sel < 0) z4s_core->core_sel = 0;
            if (z4s_core->core_sel > z4s_core->n_copt_vis - 1) z4s_core->core_sel = z4s_core->n_copt_vis ? z4s_core->n_copt_vis - 1 : 0;
            if (z4s_core->core_sel < z4s_core->core_top) z4s_core->core_top = z4s_core->core_sel;
            if (z4s_core->core_sel >= z4s_core->core_top + COPT_ROWS) z4s_core->core_top = z4s_core->core_sel - COPT_ROWS + 1;
            dirty = 1; page_dirty = 1;
        } else if (dx) {
            if (!z4s_core->core_lock) return;         /* 未选中：←→ 不改值 */
            coreopts_step(dx);
            dirty = 1; page_dirty = 1;
        }
        return;
    }
    if (z4s_osk->open) { osk_nav(dx, dy); return; }
    if (z4s_set->overlay) {
        if (z4s_set->setting_lock) {
            if (dx) {
                int *v = NULL;
                if (getenv("Z4OS_TRACE_ACT")) fprintf(stderr, "z4os-shell: [fanui] nav dx=%d locked idx=%d (adjust)\n", dx, z4s_set->setting_lock_idx);
                if (z4s_set->setting_lock_idx == SET_LOCK_AUDIO_OUT) {   /* 音频输出：立体声/单声道 */
                    z4s_set->set_audio_out = !z4s_set->set_audio_out;
                    audio_out_apply();
                    settings_save();
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_SFX_ON) {      /* 按键音效：开/关（左/右都翻转） */
                    z4s_set->set_sfx_on = !z4s_set->set_sfx_on;
                    settings_save();
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_RGB_POWER) {   /* RGB 总开关：关→记忆；开→恢复上次效果 */
                    if (z4s_set->set_rgb_mode) {
                        z4s_set->set_rgb_last = z4s_set->set_rgb_mode;
                        z4s_set->set_rgb_mode = 0;
                    } else {
                        z4s_set->set_rgb_mode = (z4s_set->set_rgb_last >= 1 && z4s_set->set_rgb_last < RGB_FX_N) ? z4s_set->set_rgb_last : 1;
                        z4s_set->set_rgb_last = z4s_set->set_rgb_mode;
                    }
                    rgb_apply();
                    settings_save();
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_RGB_FX) {      /* RGB 灯效（子页）：只循环非关效果；选效果即开启 */
                    int cur = z4s_set->set_rgb_mode ? z4s_set->set_rgb_mode : z4s_set->set_rgb_last;
                    if (cur < 1 || cur >= RGB_FX_N) cur = 1;
                    int next = cur + (dx > 0 ? 1 : -1);
                    if (next < 1) next = RGB_FX_N - 1;
                    if (next >= RGB_FX_N) next = 1;
                    z4s_set->set_rgb_mode = next;
                    z4s_set->set_rgb_last = next;
                    rgb_apply();
                    settings_save();
                    toast_set(ui_tr(RGB_FX_NAME[next]));
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_RGB_COLOR) {   /* RGB 颜色（呼吸/常亮可调）：预设色板循环 */
                    int curm = z4s_set->set_rgb_mode ? z4s_set->set_rgb_mode : z4s_set->set_rgb_last;
                    if (curm == 1) return;                               /* 彩虹流光：锁定不可调 */
                    int ci = -1;
                    unsigned int cc = (unsigned)z4s_set->set_rgb_color & 0xffffffu;
                    for (int i = 0; i < RGB_COLOR_N; i++) if (RGB_COLOR_PRESET[i] == cc) { ci = i; break; }
                    if (ci < 0) ci = (dx > 0) ? -1 : 0;
                    ci = (ci + dx + RGB_COLOR_N) % RGB_COLOR_N;
                    z4s_set->set_rgb_color = (int)RGB_COLOR_PRESET[ci];
                    rgb_apply();
                    settings_save();
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_WIFI) {        /* Wi-Fi 开/关（沿用原直切逻辑，左/右都翻转） */
                    WifiState *z4s_wifi = wifi_ctx();
                    z4s_wifi->net_wifi_on = !z4s_wifi->net_wifi_on;
                    if (!z4s_wifi->net_wifi_on) {
                        if (system("z4wifi off >/dev/null 2>&1 &") != 0) { }
                        toast_set(ui_tr("Wi-Fi 已关闭（重启后仍关闭）"));
                    } else {
                        if (system("z4wifi on >/dev/null 2>&1 &") != 0) { }
                        toast_set(ui_tr("Wi-Fi 已开启（重启后仍开启）"));
                    }
                    z4s_wifi->net_hold_until = SDL_GetTicks() + 8000;
                    z4s_wifi->net_state_t = 0;
                    z4s_wifi->net_pending = 1;
                    z4s_wifi->net_pending_until = SDL_GetTicks() + 6000;
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_SSH) {         /* SSH 开/关（持久 ssh-off 标记，左/右都翻转） */
                    WifiState *z4s_wifi = wifi_ctx();
                    z4s_wifi->net_ssh_on = !z4s_wifi->net_ssh_on;
                    if (!z4s_wifi->net_ssh_on) {
                        if (system("systemctl stop dropbear >/dev/null 2>&1") != 0) { }
                        if (system("touch /data/config/ssh-off") != 0) { }
                        toast_set(ui_tr("SSH 已关闭（重启后仍关闭）"));
                    } else {
                        if (system("rm -f /data/config/ssh-off") != 0) { }
                        if (system("systemctl start dropbear >/dev/null 2>&1") != 0) { }
                        toast_set(ui_tr("SSH 已开启（重启后仍开启）"));
                    }
                    z4s_wifi->net_hold_until = SDL_GetTicks() + 1500;
                    z4s_wifi->net_state_t = 0;
                    z4s_wifi->net_pending = 1;
                    z4s_wifi->net_pending_until = SDL_GetTicks() + 6000;
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_LANG) {        /* 语言：仅改待确认值，A 确定才保存+重启；B 取消 */
                    const char *cur = z4s_set->set_lang;
                    snprintf(z4s_set->set_lang, sizeof(z4s_set->set_lang), "%s", strcmp(cur, "en-US") ? "en-US" : "zh-CN");
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_FAN_MODE) {   /* 风扇模式：自动→关闭→手动 循环 */
                    int nm = z4s_set->set_fan_mode;
                    if (dx > 0) nm = (nm + 1) % 3; else nm = (nm + 2) % 3;
                    if (nm != z4s_set->set_fan_mode) {
                        z4s_set->set_fan_mode = nm;
                        fan_mode_apply();
                    }
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == SET_LOCK_FAN_SPEED) {   /* 风扇转速：50..100%，步进 5%，PWM=pct*2（100..200） */
                    int np = z4s_set->set_fan_pct + dx * 5;
                    if (np < 50) np = 50;      /* 低于 50% 无意义：下限锁 50% */
                    if (np > 100) np = 100;
                    if (np != z4s_set->set_fan_pct) {
                        z4s_set->set_fan_pct = np;
                        z4s_set->set_fan_mode = 2;
                        fan_mode_apply();
                    }
                    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == 5) {
                    z4s_set->set_standby = (z4s_set->set_standby + (dx > 0 ? 1 : NSTANDBY - 1)) % NSTANDBY;
                    idle_apply();
                    settings_save();
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == 6) {
                    z4s_set->set_cpu_mode = cpu_mode_step(z4s_set->set_cpu_mode, dx);   /* v104：只在可用档位循环（AIS 0/1/2；NGP 0/1） */
                    cpu_mode_apply();
                    settings_save();
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == 7) {       /* RGB 亮度 */
                    if (!P.ws2812) {
                        /* AIS MCU：只有暗/中/亮 3 档（系统 v97 映射）；切档写代表值 5/50/100 */
                        static const int bv[3] = { 5, 50, 100 };
                        int lv = rgb_bright_level(z4s_set->set_rgb_bright);
                        int nl = lv + (dx > 0 ? 1 : -1);
                        if (nl < 0) nl = 0;
                        if (nl > 2) nl = 2;
                        if (nl != lv) {
                            z4s_set->set_rgb_bright = bv[nl];
                            rgb_bright_apply();
                            settings_save();
                        }
                    } else {
                        z4s_set->set_rgb_bright += dx * 5;
                        if (z4s_set->set_rgb_bright < 0) z4s_set->set_rgb_bright = 0;
                        if (z4s_set->set_rgb_bright > 100) z4s_set->set_rgb_bright = 100;
                        rgb_bright_apply();
                        settings_save();
                    }
                    dirty = 1;
                    page_dirty = 1;
                    last_input = SDL_GetTicks();
                    return;
                }
                if (z4s_set->setting_lock_idx == 0) v = &z4s_set->set_brightness;
                else if (z4s_set->setting_lock_idx == 1) v = &z4s_set->set_volume;
                else if (z4s_set->setting_lock_idx == 2) v = &z4s_set->set_gamma_r;
                else if (z4s_set->setting_lock_idx == 3) v = &z4s_set->set_gamma_g;
                else if (z4s_set->setting_lock_idx == 4) v = &z4s_set->set_gamma_b;
                if (v) {
                    if (z4s_set->setting_lock_idx <= 1) {
                        *v += dx * 5;
                        if (*v < 0) *v = 0;
                        if (*v > 100) *v = 100;
                        if (z4s_set->setting_lock_idx == 0) { color_apply(); brightness_apply(); }
                        else volume_apply();
                    } else {
                        *v += dx * 2;
                        if (*v < 50) *v = 50;
                        if (*v > 150) *v = 150;
                        settings_save();   /* 先落盘：sway 下 z4os-gamma.sh apply 读 settings.json */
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

    if (z4s_nav->tab == 1) {
        Focus *cf = &z4s_nav->focus[z4s_nav->focus_idx];
        if (cf->act == 7) {
            int idx = cf->idx;
            const int cols = grid_cols();
            int cand = nav_game_move(idx, cols, z4s_lib->nfilt, dx, dy);   /* 纯逻辑：末行不满下移 clamp 到最后一项 */
            if (dx < 0 && cand < 0) {
                /* 左缘回机种列：清掉上次游戏位置（含滚动首行），再右移回第一行 */
                z4s_nav->sel_game = 0;
                nav_grid_first_set(0);
                int t = focus_find(2, z4s_nav->sel_chip);
                if (t >= 0) { z4s_nav->focus_idx = t; dirty = 1; page_dirty = 1; last_input = SDL_GetTicks(); }
                return;
            }
            if (cand >= 0) {
                int t = focus_find(7, cand);
                z4s_nav->sel_game = cand;
                if (t >= 0) z4s_nav->focus_idx = t;
                else { nav_want_set(NAV_WANT_GAME, cand); page_dirty = 1; }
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
                z4s_nav->sel_chip = ni; z4s_nav->sel_game = 0; nav_grid_first_set(0); refilter();
                nav_want_set(NAV_WANT_CHIP, ni);
                dirty = 1; last_input = SDL_GetTicks();
                return;
            }
            if (dx > 0) {
                int t = focus_find(7, z4s_nav->sel_game < z4s_lib->nfilt ? z4s_nav->sel_game : 0);
                if (t >= 0) { z4s_nav->focus_idx = t; dirty = 1; last_input = SDL_GetTicks(); }
                return;
            }
        }
    }

    /* 首页两行（最近 act7 / 收藏 act17）：左右只在同一行内移动；收藏到页边自动翻页。
     * 纯逻辑在 nav_logic.c: nav_home_h()（主机单测覆盖）。 */
    if (z4s_nav->tab == 0 && z4s_nav->nfocus > 0 && z4s_nav->focus_idx < z4s_nav->nfocus && dx != 0) {
        int act = z4s_nav->focus[z4s_nav->focus_idx].act;
        if (act == 7 || act == 17) {
            int ids[16], cnt = 0, pos = -1;
            for (int i = 0; i < z4s_nav->nfocus && cnt < 16; i++) {
                if (z4s_nav->focus[i].act != act) continue;
                if (i == z4s_nav->focus_idx) pos = cnt;
                ids[cnt++] = i;
            }
            NavHomeRes hr = nav_home_h(act, cnt, pos, dx, nav_fav_page_get(), fav_visible_count(), home_cols());
            if (hr.flip) {
                nav_fav_page_set(hr.page);
                nav_fav_focus_set((dx > 0) ? 0 : 1);
                dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
            } else if (hr.moved) {
                z4s_nav->focus_idx = ids[hr.pos];
                dirty = 1; last_input = SDL_GetTicks();
            }
            return;
        }
    }

    if (z4s_nav->nfocus == 0) return;
    NavBox boxes[MAX_FOCUS];
    for (int i = 0; i < z4s_nav->nfocus; i++) {
        boxes[i].x = z4s_nav->focus[i].r.x; boxes[i].y = z4s_nav->focus[i].r.y;
        boxes[i].w = z4s_nav->focus[i].r.w; boxes[i].h = z4s_nav->focus[i].r.h;
    }
    int best = nav_geom_pick(boxes, z4s_nav->nfocus, z4s_nav->focus_idx, dx, dy);   /* 纯逻辑：nav_logic.c */
    if (best >= 0) {
        z4s_nav->focus_idx = best;
        if (z4s_nav->tab == 1 && z4s_nav->focus[best].act == 7 && z4s_nav->focus[best].idx >= 0) z4s_nav->sel_game = z4s_nav->focus[best].idx;
        dirty = 1; last_input = SDL_GetTicks();
    }
}




int nav(int dx, int dy)
{
    NavState *z4s_nav = nav_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    /* 设置页左右切换：仅在未锁定滑条时拦截（锁定中 ←→ 是调值，不能被当成切焦点） */
    if (z4s_set->overlay && !z4s_set->setting_lock && dx != 0 && z4s_nav->nfocus > 0 && z4s_nav->focus_idx < z4s_nav->nfocus) {
        int a = z4s_nav->focus[z4s_nav->focus_idx].act;
        if (dx < 0 && !z4s_ui->rgb_open && (a == 12 || a == 13 || a == 14 || a == 25 || a == 26 || a == 27 ||
                       a == 28 || a == 29 || a == 30 || a == 31 || a == 32 || a == 34 ||
                       a == 37)) {   /* 2026-12-26：风扇模式行按左也回分类（act12 风扇转速已覆盖） */
            /* 右侧选项按左 → 回到当前分类标签（set_cat）；RGB 设置子页内不返回分类 */
            int t = focus_find(10, z4s_set->set_cat);
            if (t >= 0) {
                if (getenv("Z4OS_TRACE_ACT")) fprintf(stderr, "z4os-shell: [fanui] left act=%d → category (locked=0)\n", a);
                z4s_nav->focus_idx = t;
                page_dirty = 1; dirty = 1;
                last_input = SDL_GetTicks();
                return 1;
            }
        }
        if (dx > 0 && a == 10) {
            /* 分类按右 → 固定跳到该分类的第一个选项（不走几何最近，避免落到第二项） */
            int sf = nav_set_first_focus_get();
            if (sf >= 0 && sf < z4s_nav->nfocus) {
                z4s_nav->focus_idx = sf;
                page_dirty = 1; dirty = 1;
                last_input = SDL_GetTicks();
                return 1;
            }
        }
    }
    unsigned a = nav_fp();
    nav_impl(dx, dy);
    /* 设置页：焦点移到分类即直接切换右侧内容（无需按 A）。
     * 2026-12-26：分类数按风扇 present 动态为 5（AIS）或 4（NGP/XF）；切入“风扇”(idx4)时刷新 PWM/温度。 */
    if (z4s_set->overlay && z4s_nav->nfocus > 0 && z4s_nav->focus_idx < z4s_nav->nfocus && z4s_nav->focus[z4s_nav->focus_idx].act == 10) {
        int c = z4s_nav->focus[z4s_nav->focus_idx].idx;
        int nmax = (z4s_set->set_fan_present == 1) ? 5 : 4;
        if (c >= 0 && c < nmax && c != z4s_set->set_cat) {
            if (getenv("Z4OS_TRACE_ACT")) fprintf(stderr, "z4os-shell: [fanui] focus category c=%d nmax=%d old=%d → switch\n", c, nmax, z4s_set->set_cat);
            z4s_set->set_cat = c;
            if (c == 4) fan_load();   /* 与 action.c A 路径一致：进入风扇页刷新状态行 */
            page_dirty = 1;
        }
    }
    return nav_fp() != a;
}
