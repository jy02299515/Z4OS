/* ui_settings —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void setting_slider(R area, const char *label, int value, int focused, int act, int idx)
{
    text_cy(label, area.x, area.y - px(6), 14, C_TXT);
    R track = { area.x, area.y + px(24), area.w, px(10) };
    card(track, px(5), C_CARD2);
    if (value > 0) card((R){ track.x, track.y, track.w * value / 100, track.h }, px(5), C_ACC);
    char vb[16];
    snprintf(vb, sizeof(vb), "%d%%", value);
    text_cy(vb, track.x + track.w - text_w(vb, 12), area.y - px(6), 12, C_DIM);
    R hit = { area.x - px(10), area.y - px(16), area.w + px(20), px(54) };
    reg(hit, act, idx);
    (void)focused;
}



void page_settings(void)
{
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(660), ph = px(420);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b("设置", p.x + px(28), p.y + px(18), 20, C_TXT);

    const char *cats[] = { "显示", "声音", "手柄", "网络", "系统" };
    for (int i = 0; i < 5; i++) {
        R c = { p.x + px(20), p.y + px(64) + i * px(56), px(190), px(44) };
        if (i == set_cat) card(c, px(20), C_CARD2);
        text_cy(cats[i], c.x + px(16), c.y + c.h / 2, 15, i == set_cat ? C_TXT : C_DIM);
        reg(c, 10, i);
    }
    rectv((R){ p.x + px(226), p.y + px(64), 1, p.h - px(100) }, C_LINE);

    int cx = p.x + px(250);
    int cwid = p.w - px(300);
    if (set_cat == 0) {
        setting_slider((R){ cx, p.y + px(66), cwid, px(46) }, "亮度", set_brightness, 0, 12, 0);
        setting_slider((R){ cx, p.y + px(120), cwid, px(46) }, "伽马 R", set_gamma_r, 0, 12, 2);
        setting_slider((R){ cx, p.y + px(174), cwid, px(46) }, "伽马 G", set_gamma_g, 0, 12, 3);
        setting_slider((R){ cx, p.y + px(228), cwid, px(46) }, "伽马 B", set_gamma_b, 0, 12, 4);
        text_cy("待机时间", cx, p.y + px(292), 14, C_TXT);
        char sv[32];
        if (STANDBY_MIN[set_standby] == 0) snprintf(sv, sizeof(sv), "永不");
        else snprintf(sv, sizeof(sv), "%d 分钟", STANDBY_MIN[set_standby]);
        text_cy(sv, cx + cwid - text_w(sv, 14), p.y + px(292), 14, C_ACC);
        reg((R){ cx - px(10), p.y + px(268), cwid + px(20), px(50) }, 13, 0);
    } else if (set_cat == 1) {
        setting_slider((R){ cx, p.y + px(76), cwid, px(46) }, "音量", set_volume, 0, 12, 1);
        text_cy("← → 调整 · 松开即生效", cx, p.y + px(134), 12, C_DIM);
    } else if (set_cat == 2) {
        text_cy("手柄", cx, p.y + px(80), 16, C_TXT);
        text_cy("设备 /dev/input/event3（直接读 evdev）", cx, p.y + px(112), 13, C_DIM);
        text_cy("A 确认 · B 返回 · X 收藏 · Y 搜索", cx, p.y + px(140), 13, C_DIM);
        text_cy("L1/R1 切页 · SELECT 设置", cx, p.y + px(168), 13, C_DIM);
    } else if (set_cat == 3) {
        if (SDL_GetTicks() - wifi_status_t > 3000) wifi_status_load();
        text("网络", cx, p.y + px(58), 16, C_TXT);
        char line[200];
        snprintf(line, sizeof(line), "当前网络：%s", wifi_ssid[0] ? wifi_ssid : "未连接");
        text(line, cx, p.y + px(90), 13, wifi_ssid[0] ? 0x7fd18b : C_DIM);
        snprintf(line, sizeof(line), "IP 地址：%s", wifi_ip[0] ? wifi_ip : "—");
        text(line, cx, p.y + px(116), 13, C_DIM);
        R btn = { cx, p.y + px(156), cwid, px(48) };
        card(btn, px(12), C_CARD);
        int fsel = focus_is(25, 0);
        card_border(btn, px(12), fsel ? C_ACC : 0x2a3242, fsel ? 2 : 1);
        text_cy("扫描并连接 Wi-Fi …", btn.x + px(16), btn.y + btn.h / 2, 14, C_TXT);
        reg(btn, 25, 0);

        if (SDL_GetTicks() - net_state_t > 2000) net_state_load();
        /* 两个开关行 */
        R rw = { cx, p.y + px(214), cwid, px(42) };
        R rs = { cx, p.y + px(262), cwid, px(42) };
        int fw = focus_is(26, 0), fs = focus_is(27, 0);
        card(rw, px(12), fw ? C_CARD2 : C_CARD);
        card_border(rw, px(12), fw ? C_ACC : 0x2a3242, fw ? 2 : 1);
        text_cy("Wi-Fi", rw.x + px(14), rw.y + rw.h / 2, 14, C_TXT);
        text_cy(net_wifi_on ? "开" : "关",
                rw.x + rw.w - px(16) - text_w(net_wifi_on ? "开" : "关", 14),
                rw.y + rw.h / 2, 14, net_wifi_on ? 0x7fd18b : 0x9aa6b8);
        reg(rw, 26, 0);

        card(rs, px(12), fs ? C_CARD2 : C_CARD);
        card_border(rs, px(12), fs ? C_ACC : 0x2a3242, fs ? 2 : 1);
        text_cy("SSH", rs.x + px(14), rs.y + rs.h / 2, 14, C_TXT);
        text_cy(net_ssh_on ? "开" : "关",
                rs.x + rs.w - px(16) - text_w(net_ssh_on ? "开" : "关", 14),
                rs.y + rs.h / 2, 14, net_ssh_on ? 0x7fd18b : 0x9aa6b8);
        reg(rs, 27, 0);
        text("A 切换", rs.x, rs.y + rs.h + px(10), 12, C_DIM);
    } else {
        text_cy("系统", cx, p.y + px(80), 16, C_TXT);
        text_cy("Z4OS 0.2.1 · 前端 z4os-shell", cx, p.y + px(112), 13, C_DIM);
        char gs[64];
        snprintf(gs, sizeof(gs), "游戏库 %d 个 · 收藏 %d 个", ngames, nfav);
        text_cy(gs, cx, p.y + px(140), 13, C_DIM);
        text_cy("CPU 模式", cx, p.y + px(196), 14, C_TXT);
        text_cy(CPU_MODE_NAME[set_cpu_mode], cx + cwid - text_w(CPU_MODE_NAME[set_cpu_mode], 14),
                p.y + px(196), 14, C_ACC);
        text_cy("← → 切换 · 全局生效（所有模拟器共用）", cx, p.y + px(220), 12, C_DIM);
        reg((R){ cx - px(10), p.y + px(172), cwid + px(20), px(50) }, 14, 0);
    }
}


