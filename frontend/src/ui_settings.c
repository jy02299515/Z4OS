/* ui_settings —— 设置浮层：显示 / 声音 / 网络 / 系统（4 类） */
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


/* 设置行：左标签 · 右值（焦点框由 render 统一画） */
static void setting_row(R row, const char *label, const char *value, int focused, int act, int idx)
{
    card(row, px(12), focused ? C_CARD2 : C_CARD);
    text_cy(label, row.x + px(14), row.y + row.h / 2, 14, C_TXT);
    text_cy(value, row.x + row.w - px(16) - text_w(value, 14), row.y + row.h / 2, 14, C_ACC);
    reg(row, act, idx);
}


static void ssh_key_draw(int x, int y, int w)
{
    static char key[256];
    key[0] = 0;
    FILE *f = fopen("/root/.ssh/authorized_keys", "rb");
    if (f) {
        if (fgets(key, sizeof(key), f)) {
            size_t l = strlen(key);
            while (l > 0 && (key[l - 1] == '\n' || key[l - 1] == '\r')) key[--l] = 0;
        }
        fclose(f);
    }
    text("系统统一密钥（SSH 公钥）", x, y, 12, C_DIM);
    if (!key[0]) {
        text("未找到 /root/.ssh/authorized_keys", x, y + px(20), 11, C_DIM);
        return;
    }
    int per = 52;                         /* 约 52 个 ASCII 字符/行 */
    int ny = y + px(20);
    for (int off = 0; key[off] && ny < y + px(80); off += per) {
        char seg[64];
        int n = (int)strlen(key + off);
        if (n > per) n = per;
        memcpy(seg, key + off, (size_t)n);
        seg[n] = 0;
        text(seg, x, ny, 11, C_TXT);
        ny += px(16);
    }
    (void)w;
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

    const char *cats[] = { "显示", "声音", "网络", "系统" };
    for (int i = 0; i < 4; i++) {
        R c = { p.x + px(20), p.y + px(64) + i * px(56), px(190), px(44) };
        if (i == set_cat) card(c, px(20), C_CARD2);
        text_cy(cats[i], c.x + px(16), c.y + c.h / 2, 15, i == set_cat ? C_TXT : C_DIM);
        reg(c, 10, i);
    }
    if (cat_focus_req >= 0) {
        int t = focus_find(10, cat_focus_req);
        if (t >= 0) focus_idx = t;
        cat_focus_req = -1;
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
        setting_slider((R){ cx, p.y + px(66), cwid, px(46) }, "音量", set_volume, 0, 12, 1);
        setting_row((R){ cx, p.y + px(132), cwid, px(42) }, "音频输出",
                    set_audio_out ? "单声道" : "立体声", focus_is(29, 0), 29, 0);
    } else if (set_cat == 2) {
        if (SDL_GetTicks() - wifi_status_t > 3000) wifi_status_load();
        text("网络", cx, p.y + px(58), 16, C_TXT);
        char line[200];
        snprintf(line, sizeof(line), "当前网络：%s", wifi_ssid[0] ? wifi_ssid : "未连接");
        text(line, cx, p.y + px(88), 13, wifi_ssid[0] ? 0x7fd18b : C_DIM);
        snprintf(line, sizeof(line), "IP 地址：%s", wifi_ip[0] ? wifi_ip : "—");
        text(line, cx, p.y + px(112), 13, C_DIM);

        R btn = { cx, p.y + px(146), cwid, px(44) };
        int fsel = focus_is(25, 0);
        card(btn, px(12), fsel ? C_CARD2 : C_CARD);
        text_cy("扫描并连接 Wi-Fi …", btn.x + px(16), btn.y + btn.h / 2, 14, C_TXT);
        reg(btn, 25, 0);

        if (SDL_GetTicks() - net_state_t > 2000) net_state_load();
        if (getenv("Z4OS_SSH_FORCE")) { net_ssh_on = 1; net_wifi_on = 1; }   /* 调试：截图强制 SSH 开 */
        setting_row((R){ cx, p.y + px(202), cwid, px(42) }, "Wi-Fi",
                    net_wifi_on ? "开" : "关", focus_is(26, 0), 26, 0);
        setting_row((R){ cx, p.y + px(252), cwid, px(42) }, "SSH",
                    net_ssh_on ? "开" : "关", focus_is(27, 0), 27, 0);

        if (net_ssh_on) ssh_key_draw(cx, p.y + px(314), cwid);
    } else {
        text("系统", cx, p.y + px(58), 16, C_TXT);
        text("Z4OS 0.2.2 · 前端 z4os-shell", cx, p.y + px(90), 13, C_DIM);
        char gs[64];
        snprintf(gs, sizeof(gs), "游戏库 %d 个 · 收藏 %d 个", ngames, nfav);
        text(gs, cx, p.y + px(112), 13, C_DIM);
        setting_row((R){ cx, p.y + px(150), cwid, px(42) }, "CPU 模式",
                    CPU_MODE_NAME[set_cpu_mode], focus_is(14, 0), 14, 0);
        setting_row((R){ cx, p.y + px(202), cwid, px(42) }, "RGB 灯效",
                    RGB_FX_NAME[set_rgb_mode >= 0 && set_rgb_mode < 4 ? set_rgb_mode : 0],
                    focus_is(28, 0), 28, 0);
        setting_slider((R){ cx, p.y + px(286), cwid, px(46) }, "RGB 亮度", set_rgb_bright, 0, 30, 0);
    }
}
