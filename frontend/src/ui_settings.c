/* ui_settings —— 设置浮层：显示 / 声音 / 网络 / 系统（4 类）
 * 2026-12-24：UI i18n（调用点 ui_tr/ui_fmt；不碰 coreopts i18n.c）；系统类末尾新增「语言」行（act=31）。
 * 2026-12-26：语言切换后由 action.c 保存并自动重启前端应用立即生效（不再需要手动重启）。
 * 2026-12-26：右侧选项统一“模式1”（A 进入/确认 → ←→ 修改 → A 确定）：音频输出、RGB 灯效、Wi-Fi、SSH、语言
 *             不再按 A 直接切换；扫描 Wi-Fi 是动作按钮（A 直接打开）除外。 */
#include "z4os.h"

/* 风扇模式（AIS only；present=false 时整项隐藏）。0=自动 1=关闭 2=手动 */
static const char *const FAN_MODE_NAME[3] = { "自动", "关闭", "手动" };

static const char *lang_display(const char *l)
{
    return (l && !strcmp(l, "en-US")) ? "English" : "简体中文";
}

/* 轨道长度不变，填充按 [min,max] 归一化：fill=(value-min)/(max-min)。
 * 既有滑条 min=0 → 保持原行为（gamma 0..150：100 在 2/3、150 满格）；
 * 风扇转速 min=50,max=100 → 50% 空条、75% 半条、100% 满条（轨道长度不变）。 */
void setting_slider(R area, const char *label, int value, int min, int max, int focused, int act, int idx)
{
    text_cy(label, area.x, area.y - px(8), 14, C_TXT);
    R track = { area.x, area.y + px(14), area.w, px(10) };   /* 2026-12-15: 文字与滑块条拉近（24→14），焦点框收紧 */
    card(track, px(5), C_CARD2);
    if (min < 0) min = 0;
    if (max <= 0) max = 100;
    if (max <= min) max = min + 1;
    int span = max - min;
    int fill = value - min;
    if (fill < 0) fill = 0;
    if (fill > span) fill = span;
    if (fill > 0) card((R){ track.x, track.y, track.w * fill / span, track.h }, px(5), C_ACC);
    char vb[16];
    snprintf(vb, sizeof(vb), "%d%%", value);   /* 显示实际值（0..100）；fill 用 [min,max] 归一 */
    text_cy(vb, track.x + track.w - text_w(vb, 12), area.y - px(8), 12, C_DIM);
    R hit = { area.x - px(10), area.y - px(24), area.w + px(20), px(54) };   /* 下沿到 y+30，离滑条底 6px，不重叠 */
    reg(hit, act, idx);
    (void)focused;
}


/* 设置行：左标签 · 右值（焦点框由 render 统一画） */
static void setting_row(R row, const char *label, const char *value, int focused, int act, int idx)
{
    card(row, px(12), focused ? C_CARD2 : C_CARD);
    text_cy(label, row.x + px(14), row.y + row.h / 2, 14, C_TXT);
    text_cy(value, row.x + row.w - px(16) - text_w(value, 14), row.y + row.h / 2, 14, C_ACC);
    reg(row, act, idx);
}


/* SSH 开启后明文显示系统统一登录凭据（root / z4os） */
static void ssh_key_draw(int x, int y, int w)
{
    text(ui_tr("SSH 登录"), x, y, 12, C_DIM);
    text(ui_tr("账号 root · 密码 z4os"), x, y + px(24), 15, C_TXT);
    (void)w;
}


void page_settings(void)
{
    NavState *z4s_nav = nav_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    WifiState *z4s_wifi = wifi_ctx();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int fan_on = (z4s_set->set_fan_present == 1);
    if (z4s_set->set_cat < 0 || z4s_set->set_cat > (fan_on ? 4 : 3)) z4s_set->set_cat = 0;
    int pw = px(660), ph = px(420);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b(ui_tr("设置"), p.x + px(28), p.y + px(18), 20, C_TXT);

    /* 2026-12-26：风扇独立成一类（仅 AIS 有 pwmfan 时显示第 5 项；NGP/XF 仍是 4 类） */
    const char *cats[5] = { ui_tr("显示"), ui_tr("声音"), ui_tr("网络"), ui_tr("系统"), ui_tr("风扇") };
    int ncat = fan_on ? 5 : 4;
    for (int i = 0; i < ncat; i++) {
        R c = { p.x + px(20), p.y + px(64) + i * px(56), px(190), px(44) };
        if (i == z4s_set->set_cat) card(c, px(20), C_CARD2);
        text_cy(cats[i], c.x + px(16), c.y + c.h / 2, 15, i == z4s_set->set_cat ? C_TXT : C_DIM);
        reg(c, 10, i);
    }
    int cr = nav_cat_req_take();
    if (cr >= 0) {
        int t = focus_find(10, cr);
        if (t >= 0) z4s_nav->focus_idx = t;
    }
    int content_base = z4s_nav->nfocus;          /* 分类注册完后，第一个注册的右侧选项 */
    rectv((R){ p.x + px(226), p.y + px(64), 1, p.h - px(100) }, C_LINE);

    int cx = p.x + px(250);
    int cwid = p.w - px(300);
    if (z4s_set->set_cat == 0) {
        setting_slider((R){ cx, p.y + px(66), cwid, px(46) }, ui_tr("亮度"), z4s_set->set_brightness, 0, 100, 0, 12, 0);
        setting_slider((R){ cx, p.y + px(124), cwid, px(46) }, ui_tr("伽马 R"), z4s_set->set_gamma_r, 0, 150, 0, 12, 2);
        setting_slider((R){ cx, p.y + px(182), cwid, px(46) }, ui_tr("伽马 G"), z4s_set->set_gamma_g, 0, 150, 0, 12, 3);
        setting_slider((R){ cx, p.y + px(240), cwid, px(46) }, ui_tr("伽马 B"), z4s_set->set_gamma_b, 0, 150, 0, 12, 4);
        text_cy(ui_tr("待机时间"), cx, p.y + px(308), 14, C_TXT);
        char sv[32];
        if (STANDBY_MIN[z4s_set->set_standby] == 0) snprintf(sv, sizeof(sv), "%s", ui_tr("永不"));
        else ui_fmt(sv, sizeof(sv), "%d 分钟", STANDBY_MIN[z4s_set->set_standby]);
        text_cy(sv, cx + cwid - text_w(sv, 14), p.y + px(308), 14, C_ACC);
        reg((R){ cx - px(10), p.y + px(282), cwid + px(20), px(52) }, 13, 0);   /* 中心=308 与文字对齐 */
    } else if (z4s_set->set_cat == 1) {
        setting_slider((R){ cx, p.y + px(66), cwid, px(46) }, ui_tr("音量"), z4s_set->set_volume, 0, 100, 0, 12, 1);
        setting_row((R){ cx, p.y + px(136), cwid, px(42) }, ui_tr("音频输出"),
                    ui_tr(z4s_set->set_audio_out ? "单声道" : "立体声"), focus_is(29, 0), 29, 0);
        /* 按键音效开关（模式1：A 进入/确认，←→ 开/关；关闭后 move/ok/back 全部静音） */
        setting_row((R){ cx, p.y + px(190), cwid, px(42) }, ui_tr("按键音效"),
                    ui_tr(z4s_set->set_sfx_on ? "开" : "关"), focus_is(32, 0), 32, 0);
    } else if (z4s_set->set_cat == 2) {
        if (SDL_GetTicks() - z4s_wifi->wifi_status_t > 3000) wifi_status_load();
        text(ui_tr("网络"), cx, p.y + px(58), 16, C_TXT);
        char line[200];
        ui_fmt(line, sizeof(line), "当前网络：%s", z4s_wifi->wifi_ssid[0] ? z4s_wifi->wifi_ssid : ui_tr("未连接"));
        text(line, cx, p.y + px(88), 13, z4s_wifi->wifi_ssid[0] ? 0x7fd18b : C_DIM);
        ui_fmt(line, sizeof(line), "IP 地址：%s", z4s_wifi->wifi_ip[0] ? z4s_wifi->wifi_ip : "—");
        text(line, cx, p.y + px(112), 13, C_DIM);

        R btn = { cx, p.y + px(146), cwid, px(44) };
        int fsel = focus_is(25, 0);
        card(btn, px(12), fsel ? C_CARD2 : C_CARD);
        text_cy(ui_tr("扫描并连接 Wi-Fi …"), btn.x + px(16), btn.y + btn.h / 2, 14, C_TXT);
        reg(btn, 25, 0);

        if (SDL_GetTicks() - z4s_wifi->net_state_t > 2000) net_state_load();
        if (getenv("Z4OS_SSH_FORCE")) { z4s_wifi->net_ssh_on = 1; z4s_wifi->net_wifi_on = 1; }   /* 调试：截图强制 SSH 开 */
        setting_row((R){ cx, p.y + px(204), cwid, px(42) }, "Wi-Fi",
                    ui_tr(z4s_wifi->net_wifi_on ? "开" : "关"), focus_is(26, 0), 26, 0);
        setting_row((R){ cx, p.y + px(258), cwid, px(42) }, "SSH",
                    ui_tr(z4s_wifi->net_ssh_on ? "开" : "关"), focus_is(27, 0), 27, 0);

        if (z4s_wifi->net_ssh_on) ssh_key_draw(cx, p.y + px(322), cwid);
    } else if (z4s_set->set_cat == 3) {
        text(ui_tr("系统"), cx, p.y + px(58), 16, C_TXT);
        text(ui_tr("Z4OS 0.4.1 · 前端 z4os-shell"), cx, p.y + px(90), 13, C_DIM);
        char gs[64];
        ui_fmt(gs, sizeof(gs), "游戏库 %d 个 · 收藏 %d 个", z4s_lib->ngames, fav_count());
        text(gs, cx, p.y + px(112), 13, C_DIM);
        setting_row((R){ cx, p.y + px(150), cwid, px(42) }, ui_tr("CPU 模式"),
                    ui_tr(CPU_MODE_NAME[cpu_mode_clamp(z4s_set->set_cpu_mode)]), focus_is(14, 0), 14, 0);
        /* RGB：系统页只留一个总开关；灯效/亮度收进「RGB 设置」子页（方便以后扩展效果） */
        setting_row((R){ cx, p.y + px(204), cwid, px(42) }, ui_tr("RGB 灯效"),
                    ui_tr(z4s_set->set_rgb_mode ? "开" : "关"), focus_is(28, 0), 28, 0);
        setting_row((R){ cx, p.y + px(258), cwid, px(42) }, ui_tr("RGB 设置"),
                    ui_tr(RGB_FX_NAME[z4s_set->set_rgb_mode >= 0 && z4s_set->set_rgb_mode < RGB_FX_N ? z4s_set->set_rgb_mode : 0]),
                    focus_is(34, 0), 34, 0);
        /* 语言：模式1（act=31，action.c）：A 进入锁定 → ←→ 选语言 → A 确定保存并自动重启；B 取消不重启 */
        setting_row((R){ cx, p.y + px(312), cwid, px(42) }, ui_tr("语言"),
                    lang_display(z4s_set->set_lang), focus_is(31, 0), 31, 0);
    } else {
        /* 风扇（独立分类，仅 AIS；fan_on=true 才会进到这里） */
        text(ui_tr("风扇"), cx, p.y + px(58), 16, C_TXT);
        int fm = z4s_set->set_fan_mode;
        if (fm < 0 || fm > 2) fm = 0;
        char fstat[96];
        ui_fmt(fstat, sizeof(fstat), "当前 PWM %d · 温度 %d°C", z4s_set->set_fan_pwm, z4s_set->set_fan_temp);
        text(fstat, cx, p.y + px(90), 13, C_DIM);
        setting_row((R){ cx, p.y + px(150), cwid, px(42) }, ui_tr("风扇模式"),
                    ui_tr(FAN_MODE_NAME[fm]), focus_is(37, 0), 37, 0);
        if (fm == 2) {
            /* 2026-12-26：滑条下移到 y=230；setting_slider 热区是 y-24..y+30，
             * 放 204 会与模式行(150..192)重叠 12px，按↓到不了滑条（正常按键路径实测踩到）。 */
            /* 2026-12-26：手动范围收窄为 50..100%（PWM 100..200）；轨道长度/位置不变，
             * 填充按 50..100 映射（50% 空条、75% 半条、100% 满条）。 */
            setting_slider((R){ cx, p.y + px(230), cwid, px(46) }, ui_tr("风扇转速"),
                           z4s_set->set_fan_pct, 50, 100, 0, 12, SET_LOCK_FAN_SPEED);
        } else {
            text(ui_tr("自动按温度调节 · 手动固定转速 · 关闭停转"), cx, p.y + px(214), 12, C_DIM);
        }
    }
    nav_set_first_focus_set((content_base < z4s_nav->nfocus) ? content_base : -1);
    if (z4s_ui->settings_focus_req >= 0) {
        /* 从 RGB 设置子页 B 返回：落到系统页的「RGB 设置」行（act34） */
        int req = z4s_ui->settings_focus_req;
        z4s_ui->settings_focus_req = -1;
        int t = focus_find(req, 0);
        if (t >= 0) { z4s_nav->focus_idx = t; nav_page_lock_set(1); }
    }
}


/* RGB 设置子页（设置→系统→RGB 设置）：三部分 ① 亮度 ② 效果（彩虹流光/呼吸/常亮）③ 颜色。
 * 颜色：呼吸/常亮可调（A 锁定→←→ 预设色→A 确定）；彩虹流光时锁定不可调（显示“不可调”，A/左右无效）。
 * 总开关在系统页；效果/颜色列表可扩展（RGB_FX_N / RGB_COLOR_PRESET）。 */
void page_rgb_settings(void)
{
    NavState *z4s_nav = nav_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(660), ph = px(420);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b(ui_tr("RGB 设置"), p.x + px(28), p.y + px(18), 20, C_TXT);

    int cx = p.x + px(250);
    int cwid = p.w - px(300);
    int cur = z4s_set->set_rgb_mode ? z4s_set->set_rgb_mode : z4s_set->set_rgb_last;
    if (cur < 1 || cur >= RGB_FX_N) cur = 1;

    /* ① 亮度：NGP45H（ws2812 真彩）0-100% 滑条；AIS UART MCU 只有 3 档 → 显示 暗/中/亮 三档（不隐藏） */
    int y = p.y + px(86);
    if (P.ws2812) {
        setting_slider((R){ cx, y, cwid, px(46) }, ui_tr("亮度"),
                       z4s_set->set_rgb_bright, 0, 100, 0, 30, 0);
        y += px(66);
    } else {
        setting_row((R){ cx, y, cwid, px(42) }, ui_tr("亮度"),
                    ui_tr(rgb_bright_level_name(z4s_set->set_rgb_bright)), focus_is(30, 0), 30, 0);
        y += px(54);
    }
    /* ② 效果：彩虹流光 → 呼吸 → 常亮 */
    setting_row((R){ cx, y, cwid, px(42) }, ui_tr("效果"),
                ui_tr(RGB_FX_NAME[cur]), focus_is(35, 0), 35, 0);
    y += px(54);
    /* ③ 颜色：彩虹流光(cur==1)锁定不可调；其余显示色值+色点，可 A 锁定→左右换预设色→A 确定 */
    int cl = (cur == 1);
    R crow = { cx, y, cwid, px(42) };
    card(crow, px(12), focus_is(36, 0) ? C_CARD2 : C_CARD);
    text_cy(ui_tr("颜色"), crow.x + px(14), crow.y + crow.h / 2, 14, cl ? C_DIM : C_TXT);
    char ch[20];
    if (cl) snprintf(ch, sizeof(ch), "%s", ui_tr("不可调"));
    else snprintf(ch, sizeof(ch), "#%06X", (unsigned)(z4s_set->set_rgb_color & 0xffffff));
    int ctw = text_w(ch, 14);
    text_cy(ch, crow.x + crow.w - px(16) - ctw, crow.y + crow.h / 2, 14, cl ? C_DIM : C_ACC);
    if (!cl) aa_circle(crow.x + crow.w - px(16) - ctw - px(18), crow.y + crow.h / 2, px(6), (Uint32)(z4s_set->set_rgb_color & 0xffffff));
    reg(crow, 36, 0);

    const char *hint = ui_tr("B 返回");
    text_cy(hint, p.x + pw - px(28) - text_w(hint, 13), p.y + p.h - px(24), 13, C_DIM);

    int rf = z4s_ui->rgb_focus_req;
    if (rf >= 0) {
        z4s_ui->rgb_focus_req = -1;
        if (rf < z4s_nav->nfocus) { z4s_nav->focus_idx = rf; nav_page_lock_set(1); }
    }
    nav_set_first_focus_set(0);
}
