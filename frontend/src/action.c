/* action —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void activate(void)
{
    if (osk_open) { osk_activate(); return; }   /* 键盘优先，否则 A 会去连 Wi-Fi */
    if (viewer_open) { if (viewer_is_text()) viewer_page(1); else viewer_close(); return; }
    if (files_open) { files_activate(); return; }
    if (wifi_open) {
        if (wifi_n == 0) { wifi_scan_start(); return; }
        int k = wifi_sel;
        if (k < 0 || k >= wifi_n) return;
        if (!wifi_switch_on) {
            snprintf(wifi_msg, sizeof(wifi_msg), "Wi-Fi 已关闭：请先在设置里打开开关");
            dirty = 1; page_dirty = 1;
            return;
        }
        if (wifi_aps[k].enc) {
            snprintf(wifi_pending, sizeof(wifi_pending), "%s", wifi_aps[k].ssid);
            osk_text[0] = 0; osk_len = 0; osk_focus = 0; osk_layer = 0;
            osk_purpose = 1; osk_open = 1;
            snprintf(wifi_msg, sizeof(wifi_msg), "输入「%s」的密码", wifi_aps[k].ssid);
        } else {
            wifi_connect(wifi_aps[k].ssid, "");
            wifi_open = 0;
        }
        dirty = 1; page_dirty = 1;
        return;
    }
    if (about_open || sysinfo_open || input_test_open || dirs_open) return;
    if (core_open) { core_lock = !core_lock; dirty = 1; page_dirty = 1; return; }
    if (osk_open) { osk_activate(); return; }
    if (overlay && nfocus > 0 && focus_idx < nfocus) {
        Focus sf = focus[focus_idx];
        if (sf.act == 12) {
            if (setting_lock && setting_lock_idx == sf.idx) { setting_lock = 0; setting_lock_idx = -1; }
            else { setting_lock = 1; setting_lock_idx = sf.idx; setting_lock_rect = focus[focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 13) {
            if (setting_lock && setting_lock_idx == 5) { setting_lock = 0; setting_lock_idx = -1; }
            else { setting_lock = 1; setting_lock_idx = 5; setting_lock_rect = focus[focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 14) {
            if (setting_lock && setting_lock_idx == 6) { setting_lock = 0; setting_lock_idx = -1; }
            else { setting_lock = 1; setting_lock_idx = 6; setting_lock_rect = focus[focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 29) {              /* 音频输出：立体声/单声道 */
            set_audio_out = !set_audio_out;
            audio_out_apply();
            settings_save();
            page_dirty = 1; dirty = 1;
            return;
        }
        if (sf.act == 28) {              /* RGB 灯效：关→彩虹→呼吸→静态→关 */
            set_rgb_mode = (set_rgb_mode + 1) % 4;
            rgb_apply();
            settings_save();
            toast_set(RGB_FX_NAME[set_rgb_mode]);
            page_dirty = 1; dirty = 1;
            return;
        }
        if (sf.act == 30) {              /* RGB 亮度：A 锁定，←→ 调 */
            if (setting_lock && setting_lock_idx == 7) { setting_lock = 0; setting_lock_idx = -1; }
            else { setting_lock = 1; setting_lock_idx = 7; setting_lock_rect = focus[focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 10) { set_cat = sf.idx; page_dirty = 1; dirty = 1; return; }
    }
    if (nfocus == 0) return;
    Focus f = focus[focus_idx];
    if (getenv("Z4OS_TRACE_ACT"))
        fprintf(stderr, "z4os-shell: activate act=%d idx=%d tab=%d nfocus=%d focus_idx=%d\n",
                f.act, f.idx, tab, nfocus, focus_idx);
    switch (f.act) {
    case 1: tab = f.idx; tab_focus_sync(); dirty = 1; break;
    case 20: case 21: case 22:
        if (power_arm == f.act) {
            if (f.act == 20) (void)!system("z4os-power poweroff >/dev/null 2>&1 &");
            else if (f.act == 21) (void)!system("z4os-power reboot >/dev/null 2>&1 &");
            else (void)!system("z4os-power suspend >/dev/null 2>&1 &");
            power_arm = -1;
        } else {
            power_arm = f.act;
            dirty = 1;
            page_dirty = 1;
        }
        break;
    case 23: power_open = 0; power_arm = -1; page_dirty = 1; dirty = 1; break;
    case 2: sel_chip = f.idx; dirty = 1; break;
    case 6: launch_game(nfilt > 0 ? filt[0] : 0); break;   /* 过滤后首项 → games[] 下标 */
    case 7:
        sel_game = f.idx;
        /* f.idx 是过滤后下标，必须经 filt[] 映射回 games[]，否则选了机种会启动错误的游戏 */
        launch_game((f.idx >= 0 && f.idx < nfilt) ? filt[f.idx] : f.idx);
        break;
    case 17:
        launch_game(f.idx);       /* 收藏行的 idx 已是 games[] 原始下标 */
        break;
    case 8: sel_emu = f.idx; toast_set("模拟器设置（未实现）"); break;
    case 26:                      /* Wi-Fi 开关 */
        net_wifi_on = !net_wifi_on;                 /* 乐观更新，立即反映到界面 */
        if (!net_wifi_on) {
            if (system("z4wifi off >/dev/null 2>&1 &") != 0) { }
            toast_set("Wi-Fi 已关闭（重启后仍关闭）");
        } else {
            if (system("z4wifi on >/dev/null 2>&1 &") != 0) { }
            toast_set("Wi-Fi 已开启（重启后仍开启）");
        }
        net_hold_until = SDL_GetTicks() + 8000;     /* 关闭态 status 很慢，先别查 */
        net_state_t = 0;
        net_pending = 1;
        net_pending_until = SDL_GetTicks() + 6000;
        page_dirty = 1; dirty = 1;
        break;
    case 27:                      /* SSH 开关（持久：enable/disable，重启后保持） */
        /* /etc/systemd/system 只读 → 不能用 enable/disable；用 /data/config/ssh-off 标记持久化 */
        net_ssh_on = !net_ssh_on;                   /* 乐观更新 */
        if (!net_ssh_on) {
            if (system("systemctl stop dropbear >/dev/null 2>&1") != 0) { }
            if (system("touch /data/config/ssh-off") != 0) { }
            toast_set("SSH 已关闭（重启后仍关闭）");
        } else {
            if (system("rm -f /data/config/ssh-off") != 0) { }
            if (system("systemctl start dropbear >/dev/null 2>&1") != 0) { }
            toast_set("SSH 已开启（重启后仍开启）");
        }
        net_hold_until = SDL_GetTicks() + 1500;
        net_state_t = 0;
        net_pending = 1;
        net_pending_until = SDL_GetTicks() + 6000;
        page_dirty = 1; dirty = 1;
        break;
    case 25:
        wifi_status_load();
        wifi_open = 1;
        if (!wifi_switch_on) {
            snprintf(wifi_msg, sizeof(wifi_msg), "Wi-Fi 已关闭，请先在设置里打开开关");
            wifi_n = 0;
        } else {
            wifi_scan_start();
        }
        page_dirty = 1; dirty = 1;
        break;
    case 19:
        /* 其他页：0 系统信息 / 1 目录帮助 / 2 按键测试 / 3 关于 */
        if (f.idx == 0) { sysinfo_open = 1; page_dirty = 1; dirty = 1; }
        else if (f.idx == 1) { dirs_open = 1; dirs_top = 0; page_dirty = 1; dirty = 1; }
        else if (f.idx == 2) { memset(pad_raw, 0, sizeof(pad_raw)); memset(pad_ax, 0, sizeof(pad_ax)); input_test_open = 1; page_dirty = 1; dirty = 1; }
        else if (f.idx == 3) { about_open = 1; about_top = 0; page_dirty = 1; dirty = 1; }
        else if (f.idx == 4) { files_open_root(); }
        break;
    case 18:
        if (f.idx >= 0 && f.idx < NEMUS) {
            launch_script(EMUS[f.idx].script, EMUS[f.idx].needs);
        } else if (f.idx >= NEMUS && f.idx - NEMUS < n_copt_sys) {
            int ci = f.idx - NEMUS;
            core_view = 0;                     /* 每次打开都从「通用设置」开始 */
            coreopts_load(copts_index[ci]);
            sel_core = ci;
            core_open = 1; core_sel = 0; core_top = 0; core_lock = 0;
            dirty = 1; page_dirty = 1;
        }
        break;
    case 9:
        sel_tile = f.idx;
        if (f.idx >= 0 && f.idx < nsofts && softs[f.idx].script[0])
            launch_script(softs[f.idx].script, softs[f.idx].needs);
        break;
    default: break;
    }
}


void go_back(void)
{
    /* 键盘优先：B = 退格，不能把下层的列表/页面关掉 */
    if (osk_open) {         /* B = 关闭键盘（退格用键盘上的虚拟键） */
        osk_open = 0;
        osk_purpose = 0;
        dirty = 1; page_dirty = 1;
        return;
    }
    if (wifi_open) { wifi_open = 0; dirty = 1; page_dirty = 1; return; }
    if (input_test_open) { input_test_open = 0; dirty = 1; page_dirty = 1; return; }
    if (viewer_open) { viewer_close(); return; }
    if (files_open) { files_back(); return; }
    if (dirs_open) { dirs_open = 0; dirty = 1; page_dirty = 1; return; }
    if (sysinfo_open) { sysinfo_open = 0; dirty = 1; page_dirty = 1; return; }
    if (about_open) { about_open = 0; dirty = 1; page_dirty = 1; return; }
    if (core_open) {
        if (core_lock) { core_lock = 0; dirty = 1; page_dirty = 1; return; }
        core_open = 0; dirty = 1; page_dirty = 1; return;
    }
    if (power_open) { power_open = 0; focus_idx = 0; if (tab == 1) want_game_focus = sel_game; page_dirty = 1; dirty = 1; return; }
    if (setting_lock) { setting_lock = 0; setting_lock_idx = -1; page_dirty = 1; dirty = 1; return; }
    if (overlay) {
        if (nfocus > 0 && focus_idx < nfocus) {
            int act = focus[focus_idx].act;
            if (act == 12 || act == 13 || act == 30) {
                int t = focus_find(10, set_cat);
                if (t >= 0) { focus_idx = t; dirty = 1; return; }
            }
        }
        overlay = 0;
        dirty = 1;
        return;
    }
    if (tab == 1 && search_str[0]) {
        search_apply("");
        return;
    }
    if (tab != 0) { tab = 0; focus_idx = 0; dirty = 1; return; }
    toast_set("已是最外层");
}



