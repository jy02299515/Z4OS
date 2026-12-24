/* action —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void activate(void)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    LibraryState *z4s_lib = library_state();
    WifiState *z4s_wifi = wifi_ctx();
    if (z4s_osk->open) { osk_activate(); return; }   /* 键盘优先，否则 A 会去连 Wi-Fi */
    if (z4s_ui->cardinit_open) { cardinit_activate(); return; }   /* 新 TF 卡确认框优先 */
    if (z4s_ui->viewer_open) { if (viewer_is_text()) viewer_page(1); else viewer_close(); return; }
    if (z4s_ui->files_open) { files_activate(); return; }
    if (z4s_wifi->wifi_open) {
        if (z4s_wifi->wifi_n == 0) { wifi_scan_start(); return; }
        int k = z4s_wifi->wifi_sel;
        if (k < 0 || k >= z4s_wifi->wifi_n) return;
        if (!z4s_wifi->wifi_switch_on) {
            snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("Wi-Fi 已关闭：请先在设置里打开开关"));
            dirty = 1; page_dirty = 1;
            return;
        }
        if (z4s_wifi->wifi_aps[k].enc) {
            snprintf(z4s_wifi->wifi_pending, sizeof(z4s_wifi->wifi_pending), "%s", z4s_wifi->wifi_aps[k].ssid);
            z4s_osk->text[0] = 0; z4s_osk->len = 0; z4s_osk->focus_key = 0; z4s_osk->layer = 0;
            z4s_osk->purpose = 1; z4s_osk->open = 1;
            ui_fmt(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "输入「%s」的密码", z4s_wifi->wifi_aps[k].ssid);
        } else {
            wifi_connect(z4s_wifi->wifi_aps[k].ssid, "");
            z4s_wifi->wifi_open = 0;
        }
        dirty = 1; page_dirty = 1;
        return;
    }
    if (z4s_ui->about_open || z4s_ui->sysinfo_open || z4s_ui->input_test_open || z4s_ui->dirs_open) return;
    if (z4s_core->core_open) { z4s_core->core_lock = !z4s_core->core_lock; dirty = 1; page_dirty = 1; return; }
    if (z4s_osk->open) { osk_activate(); return; }
    if (z4s_set->overlay && z4s_nav->nfocus > 0 && z4s_nav->focus_idx < z4s_nav->nfocus) {
        Focus sf = z4s_nav->focus[z4s_nav->focus_idx];
        if (sf.act == 12) {
            if (z4s_set->setting_lock && z4s_set->setting_lock_idx == sf.idx) { z4s_set->setting_lock = 0; z4s_set->setting_lock_idx = -1; }
            else { z4s_set->setting_lock = 1; z4s_set->setting_lock_idx = sf.idx; z4s_set->setting_lock_rect = z4s_nav->focus[z4s_nav->focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 13) {
            if (z4s_set->setting_lock && z4s_set->setting_lock_idx == 5) { z4s_set->setting_lock = 0; z4s_set->setting_lock_idx = -1; }
            else { z4s_set->setting_lock = 1; z4s_set->setting_lock_idx = 5; z4s_set->setting_lock_rect = z4s_nav->focus[z4s_nav->focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 14) {
            if (z4s_set->setting_lock && z4s_set->setting_lock_idx == 6) { z4s_set->setting_lock = 0; z4s_set->setting_lock_idx = -1; }
            else { z4s_set->setting_lock = 1; z4s_set->setting_lock_idx = 6; z4s_set->setting_lock_rect = z4s_nav->focus[z4s_nav->focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 29) {              /* 音频输出：立体声/单声道 */
            z4s_set->set_audio_out = !z4s_set->set_audio_out;
            audio_out_apply();
            settings_save();
            page_dirty = 1; dirty = 1;
            return;
        }
        if (sf.act == 28) {              /* RGB 灯效：关→彩虹→呼吸→静态→关 */
            z4s_set->set_rgb_mode = (z4s_set->set_rgb_mode + 1) % 4;
            rgb_apply();
            settings_save();
            toast_set(ui_tr(RGB_FX_NAME[z4s_set->set_rgb_mode]));
            page_dirty = 1; dirty = 1;
            return;
        }
        if (sf.act == 30) {              /* RGB 亮度：A 锁定，←→ 调 */
            if (z4s_set->setting_lock && z4s_set->setting_lock_idx == 7) { z4s_set->setting_lock = 0; z4s_set->setting_lock_idx = -1; }
            else { z4s_set->setting_lock = 1; z4s_set->setting_lock_idx = 7; z4s_set->setting_lock_rect = z4s_nav->focus[z4s_nav->focus_idx].r; }
            page_dirty = 1; dirty = 1; return;
        }
        if (sf.act == 31) {              /* 语言：zh-CN ↔ en-US；保存后下次启动生效 */
            const char *cur = z4s_set->set_lang;
            snprintf(z4s_set->set_lang, sizeof(z4s_set->set_lang), "%s", strcmp(cur, "en-US") ? "en-US" : "zh-CN");
            settings_save();
            toast_set(ui_tr("语言已切换，重启后生效"));
            page_dirty = 1; dirty = 1;
            return;
        }
        if (sf.act == 10) { z4s_set->set_cat = sf.idx; page_dirty = 1; dirty = 1; return; }
    }
    if (z4s_nav->nfocus == 0) return;
    Focus f = z4s_nav->focus[z4s_nav->focus_idx];
    if (getenv("Z4OS_TRACE_ACT"))
        fprintf(stderr, "z4os-shell: activate act=%d idx=%d tab=%d nfocus=%d focus_idx=%d\n",
                f.act, f.idx, z4s_nav->tab, z4s_nav->nfocus, z4s_nav->focus_idx);
    switch (f.act) {
    case 1: z4s_nav->tab = f.idx; tab_focus_sync(); dirty = 1; break;
    case 20: case 21: case 22: case 24:
        if (z4s_ui->power_arm == f.act) {
            if (f.act == 20) (void)!system("z4os-power poweroff >/dev/null 2>&1 &");
            else if (f.act == 21) (void)!system("z4os-power reboot >/dev/null 2>&1 &");
            else if (f.act == 22) (void)!system("z4os-power suspend >/dev/null 2>&1 &");
            else {
                /* 重启前端（只重启 UI+sway 会话，不重启机器）：exit 0 → supervisor 立即重启前端。
                 * 先把当前 Sway 背景切过渡图，重启期间不露黑底/命令行；语言设置在下次启动生效。 */
                z4s_ui->power_arm = -1;
                dirty = 1; page_dirty = 1;
                sway_splash_bg();
                SDL_Quit();
                _exit(0);
            }
            z4s_ui->power_arm = -1;
        } else {
            z4s_ui->power_arm = f.act;
            dirty = 1;
            page_dirty = 1;
        }
        break;
    case 23: z4s_ui->power_open = 0; z4s_ui->power_arm = -1; page_dirty = 1; dirty = 1; break;
    case 2: z4s_nav->sel_chip = f.idx; dirty = 1; break;
    case 6: launch_game(z4s_lib->nfilt > 0 ? z4s_lib->filt[0] : 0); break;   /* 过滤后首项 → games[] 下标 */
    case 7:
        z4s_nav->sel_game = f.idx;
        /* f.idx 是过滤后下标，必须经 filt[] 映射回 games[]，否则选了机种会启动错误的游戏 */
        launch_game((f.idx >= 0 && f.idx < z4s_lib->nfilt) ? z4s_lib->filt[f.idx] : f.idx);
        break;
    case 17:
        launch_game(f.idx);       /* 收藏行的 idx 已是 games[] 原始下标 */
        break;
    case 8: z4s_nav->sel_emu = f.idx; toast_set(ui_tr("模拟器设置（未实现）")); break;
    case 26:                      /* Wi-Fi 开关 */
        z4s_wifi->net_wifi_on = !z4s_wifi->net_wifi_on;                 /* 乐观更新，立即反映到界面 */
        if (!z4s_wifi->net_wifi_on) {
            if (system("z4wifi off >/dev/null 2>&1 &") != 0) { }
            toast_set(ui_tr("Wi-Fi 已关闭（重启后仍关闭）"));
        } else {
            if (system("z4wifi on >/dev/null 2>&1 &") != 0) { }
            toast_set(ui_tr("Wi-Fi 已开启（重启后仍开启）"));
        }
        z4s_wifi->net_hold_until = SDL_GetTicks() + 8000;     /* 关闭态 status 很慢，先别查 */
        z4s_wifi->net_state_t = 0;
        z4s_wifi->net_pending = 1;
        z4s_wifi->net_pending_until = SDL_GetTicks() + 6000;
        page_dirty = 1; dirty = 1;
        break;
    case 27:                      /* SSH 开关（持久：enable/disable，重启后保持） */
        /* /etc/systemd/system 只读 → 不能用 enable/disable；用 /data/config/ssh-off 标记持久化 */
        z4s_wifi->net_ssh_on = !z4s_wifi->net_ssh_on;                   /* 乐观更新 */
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
        page_dirty = 1; dirty = 1;
        break;
    case 25:
        wifi_status_load();
        z4s_wifi->wifi_open = 1;
        if (!z4s_wifi->wifi_switch_on) {
            snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("Wi-Fi 已关闭，请先在设置里打开开关"));
            z4s_wifi->wifi_n = 0;
        } else {
            wifi_scan_start();
        }
        page_dirty = 1; dirty = 1;
        break;
    case 19:
        /* 其他页：0 系统信息 / 1 目录帮助 / 2 按键测试 / 3 关于 / 4 文件管理 / 5 eMMC 工具（2026-12-24 系统内入口） */
        if (f.idx == 0) { z4s_ui->sysinfo_open = 1; page_dirty = 1; dirty = 1; }
        else if (f.idx == 1) { z4s_ui->dirs_open = 1; z4s_ui->dirs_top = 0; page_dirty = 1; dirty = 1; }
        else if (f.idx == 2) { input_pad_reset(); z4s_ui->input_test_open = 1; page_dirty = 1; dirty = 1; }
        else if (f.idx == 3) { z4s_ui->about_open = 1; z4s_ui->about_top = 0; page_dirty = 1; dirty = 1; }
        else if (f.idx == 4) { files_open_root(); }
        else if (f.idx == 5) {
            int ok = (access("/apps/emmc-install/run.sh", X_OK) == 0);
            fprintf(stderr, "z4os-shell: 其他→eMMC 工具：run.sh %s\n", ok ? "found，launch_script(kms)" : "缺失");
            if (ok)
                /* id/system=emmc：supervisor 的 read_needs() 在 sway 下仅对此特例放行 kms（eMMC 工具 kms-only） */
                launch_script_as("/apps/emmc-install/run.sh", "kms", "emmc", "emmc");
            else { toast_set(ui_tr("eMMC 工具未安装")); dirty = 1; page_dirty = 1; }
        }
        break;
    case 18:
        if (f.idx >= 0 && f.idx < NEMUS) {
            launch_script(EMUS[f.idx].script, EMUS[f.idx].needs);
        } else if (f.idx >= NEMUS && f.idx - NEMUS < z4s_core->n_copt_sys) {
            int ci = f.idx - NEMUS;
            z4s_core->core_view = 0;                     /* 每次打开都从「通用设置」开始 */
            coreopts_load(z4s_core->copts_index[ci]);
            z4s_nav->sel_core = ci;
            z4s_core->core_open = 1; z4s_core->core_sel = 0; z4s_core->core_top = 0; z4s_core->core_lock = 0;
            dirty = 1; page_dirty = 1;
        }
        break;
    case 9:
        z4s_nav->sel_tile = f.idx;
        if (f.idx >= 0 && f.idx < z4s_lib->nsofts && z4s_lib->softs[f.idx].script[0])
            launch_script(z4s_lib->softs[f.idx].script, z4s_lib->softs[f.idx].needs);
        break;
    default: break;
    }
}


void go_back(void)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    WifiState *z4s_wifi = wifi_ctx();
    /* 键盘优先：B = 退格，不能把下层的列表/页面关掉 */
    if (z4s_osk->open) {         /* B = 关闭键盘（退格用键盘上的虚拟键） */
        z4s_osk->open = 0;
        z4s_osk->purpose = 0;
        dirty = 1; page_dirty = 1;
        return;
    }
    if (z4s_ui->cardinit_open) { cardinit_back(); return; }   /* B = 不用 */
    if (z4s_wifi->wifi_open) { z4s_wifi->wifi_open = 0; dirty = 1; page_dirty = 1; return; }
    if (z4s_ui->input_test_open) { z4s_ui->input_test_open = 0; dirty = 1; page_dirty = 1; return; }
    if (z4s_ui->viewer_open) { viewer_close(); return; }
    if (z4s_ui->files_open) { files_back(); return; }
    if (z4s_ui->dirs_open) { z4s_ui->dirs_open = 0; dirty = 1; page_dirty = 1; return; }
    if (z4s_ui->sysinfo_open) { z4s_ui->sysinfo_open = 0; dirty = 1; page_dirty = 1; return; }
    if (z4s_ui->about_open) { z4s_ui->about_open = 0; dirty = 1; page_dirty = 1; return; }
    if (z4s_core->core_open) {
        if (z4s_core->core_lock) { z4s_core->core_lock = 0; dirty = 1; page_dirty = 1; return; }
        z4s_core->core_open = 0; dirty = 1; page_dirty = 1; return;
    }
    if (z4s_ui->power_open) { z4s_ui->power_open = 0; z4s_nav->focus_idx = 0; if (z4s_nav->tab == 1) nav_want_set(NAV_WANT_GAME, z4s_nav->sel_game); page_dirty = 1; dirty = 1; return; }
    if (z4s_set->setting_lock) { z4s_set->setting_lock = 0; z4s_set->setting_lock_idx = -1; page_dirty = 1; dirty = 1; return; }
    if (z4s_set->overlay) {
        if (z4s_nav->nfocus > 0 && z4s_nav->focus_idx < z4s_nav->nfocus) {
            int act = z4s_nav->focus[z4s_nav->focus_idx].act;
            if (act == 12 || act == 13 || act == 30) {
                int t = focus_find(10, z4s_set->set_cat);
                if (t >= 0) { z4s_nav->focus_idx = t; dirty = 1; return; }
            }
        }
        z4s_set->overlay = 0;
        dirty = 1;
        return;
    }
    if (z4s_nav->tab == 1 && z4s_ui->search_str[0]) {
        search_apply("");
        return;
    }
    if (z4s_nav->tab != 0) { z4s_nav->tab = 0; z4s_nav->focus_idx = 0; dirty = 1; return; }
    toast_set(ui_tr("已是最外层"));
}



