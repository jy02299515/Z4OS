/* ui_wifi —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_wifi(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    if (z4s_wifi->wifi_scanning && SDL_GetTicks() - z4s_wifi->wifi_scan_t0 > 2500) wifi_scan_read();

    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b("Wi-Fi", p.x + px(28), p.y + px(22), 20, C_TXT);
    text_cy(z4s_wifi->wifi_msg, p.x + p.w - px(28) - text_w(z4s_wifi->wifi_msg, 13), p.y + px(34), 13, C_DIM);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    if (z4s_wifi->wifi_ssid[0]) {
        char cur[160];
        ui_fmt(cur, sizeof(cur), "当前：%s  %s  %s",
                 z4s_wifi->wifi_ssid, z4s_wifi->wifi_ip[0] ? z4s_wifi->wifi_ip : ui_tr("(无 IP)"), z4s_wifi->wifi_signal);
        text(cur, p.x + px(28), p.y + px(74), 13, 0x7fd18b);
    } else {
        text(ui_tr("当前：未连接"), p.x + px(28), p.y + px(74), 13, 0x9aa6b8);
    }

    int rows = 7, y0 = p.y + px(104), row_h = px(44);
    if (z4s_wifi->wifi_sel < z4s_wifi->wifi_top) z4s_wifi->wifi_top = z4s_wifi->wifi_sel;
    if (z4s_wifi->wifi_sel >= z4s_wifi->wifi_top + rows) z4s_wifi->wifi_top = z4s_wifi->wifi_sel - rows + 1;
    for (int i = 0; i < rows; i++) {
        int k = z4s_wifi->wifi_top + i;
        if (k >= z4s_wifi->wifi_n) break;
        R r = { p.x + px(24), y0 + i * row_h, p.w - px(48), row_h - px(6) };
        if (k == z4s_wifi->wifi_sel) { card(r, px(10), C_CARD2); card_border(r, px(10), C_ACC, 2); }
        else card(r, px(10), 0x1b2231);
        text_cy(z4s_wifi->wifi_aps[k].ssid, r.x + px(14), r.y + r.h / 2, 14, k == z4s_wifi->wifi_sel ? C_TXT : 0xc9d2e0);
        /* 加密标记（右对齐）+ 信号 4 格（在其左侧） */
        const char *enc = ui_tr(z4s_wifi->wifi_aps[k].enc ? "加密" : "开放");
        int ew = text_w(enc, 12);
        int ex = r.x + r.w - px(16) - ew;
        text_cy(enc, ex, r.y + r.h / 2, 12, z4s_wifi->wifi_aps[k].enc ? 0x9aa6b8 : 0x7fd18b);
        int bars = z4s_wifi->wifi_aps[k].sig > -55 ? 4 : z4s_wifi->wifi_aps[k].sig > -65 ? 3 : z4s_wifi->wifi_aps[k].sig > -75 ? 2 : 1;
        int bx0 = ex - px(46);
        for (int b = 0; b < 4; b++) {
            int bh2 = px(6) + b * px(5);
            rectv((R){ bx0 + b * px(8), r.y + r.h - px(8) - bh2, px(5), bh2 },
                  b < bars ? C_ACC : 0x3a4356);
        }
    }
    if (z4s_wifi->wifi_n == 0) {
        if (!z4s_wifi->wifi_switch_on) text(ui_tr("Wi-Fi 已关闭：请在「设置 → 网络」打开开关"), p.x + px(28), y0 + px(10), 14, 0xe0a94f);
        else text(ui_tr("（按 A 重新扫描）"), p.x + px(28), y0 + px(10), 14, C_DIM);
    }

    text(ui_tr("A 连接   B 关闭   ↑↓ 选择"), p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
}



