/* hud —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void clock_str(char *out, int n)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(out, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

void draw_battery(int x, int cy, int w, int h, int pct, Uint32 col)
{
    int capw = px(3);
    R body = { x + capw, cy - h / 2, w - capw, h };
    card_border(body, px(3), col, px(2));
    card((R){ x, cy - h / 4, capw, h / 2 }, px(1), col);
    int pad = px(2), gap = px(2);
    int inner = body.w - 2 * pad;
    int cell = (inner - 3 * gap) / 4;
    if (cell < 1) cell = 1;
    int filled = (pct + 24) / 25;
    if (filled < 0) filled = 0;
    if (filled > 4) filled = 4;
    for (int i = 0; i < 4; i++) {
        R q = { body.x + pad + i * (cell + gap), body.y + pad, cell, body.h - 2 * pad };
        if (i < filled) rectv(q, col);
        else rectv_a(q, col, 70);
    }
}

void hud_top(void)
{
    int y = px(10), h = px(56);
    const int pl = px(14), pr = px(14);
    int l1w = px(42), r1w = px(42);
    int tw[NTABS];
    for (int i = 0; i < NTABS; i++) tw[i] = text_w_b(TABS[i], 18) + px(24);
    int total = pl + l1w + px(12);
    for (int i = 0; i < NTABS; i++) total += tw[i] + px(6);
    total += px(6) + r1w + pr;

    R left = { px(14), y, total, h };
    shadow_side(left, px(18), px(8), 135);
    card(left, px(18), C_PANEL);
    int ymid = left.y + left.h / 2;

    int x = left.x + pl;
    R l1 = { x, ymid - px(13), l1w, px(26) };
    card(l1, px(8), 0x2c3550);
    text_ccy_b("L1", l1.x + l1.w / 2, ymid - px(3), 12, 0xe6ecf8);
    x += l1w + px(12);

    for (int i = 0; i < NTABS; i++) {
        int act = (i == tab);
        text_ccy_b(TABS[i], x + tw[i] / 2, ymid - px(3), 18, act ? 0xffffff : 0x8e99ae);
        if (act) rectv((R){ x + px(8), left.y + left.h - px(9), tw[i] - px(16), px(3) }, C_ACC);
        x += tw[i] + px(6);
    }
    x += px(6);
    R r1 = { x, ymid - px(13), r1w, px(26) };
    card(r1, px(8), 0x2c3550);
    text_ccy_b("R1", r1.x + r1.w / 2, ymid - px(3), 12, 0xe6ecf8);

    /* 右侧面板：时间 / WiFi / 电池 / 百分比 */
    char ck[16], bs[16];
    clock_str(ck, sizeof(ck));
    if (battery >= 0) snprintf(bs, sizeof(bs), "%d%%", battery); else snprintf(bs, sizeof(bs), "--");
    int cw = text_w_b(ck, 16), bw2 = text_w_b(bs, 13);
    int rw = px(16) + cw + px(18) + px(22) + px(10) + px(30) + px(8) + bw2 + px(16);
    R right = { P.w - px(14) - rw, y, rw, h };
    shadow_side(right, px(18), px(8), 135);
    card(right, px(18), C_PANEL);
    int rx = right.x + px(16);
    text_cy_b(ck, rx, ymid, 16, 0xdfe5f0);
    rx += cw + px(18);
    icon_draw(ICON_WIFI, rx + px(11), ymid, px(22), wifi == 1 ? 0xdfe5f0 : 0x5a6478);
    rx += px(22) + px(10);
    draw_battery(rx, ymid, px(30), px(15), battery > 0 ? battery : 0, 0xdfe5f0);
    rx += px(30) + px(8);
    text_cy_b(bs, rx, ymid, 13, 0x9aa4b8);
}

void hud_bottom(void)
{
    int m = px(14), h = px(46);
    R bar = { m, P.h - px(10) - h, P.w - 2 * m, h };
    shadow_side(bar, px(18), px(8), 135);
    card(bar, px(18), C_PANEL);
    int cy = bar.y + bar.h / 2;

    int x = bar.x + px(18), r = px(12);
    aa_circle(x + r, cy, r, 0x54c07a);
    text_ccy_b("A", x + r, cy, 14, 0x0b1a10);
    x += r * 2 + px(8);
    text_cy_b("确认", x, cy, 14, 0xb9c2d4);
    x += text_w("确认", 14) + px(18);
    aa_circle(x + r, cy, r, 0xe0605f);
    text_ccy_b("B", x + r, cy, 14, 0x1a0b0b);
    x += r * 2 + px(8);
    text_cy_b("返回", x, cy, 14, 0xb9c2d4);
    x += text_w("返回", 14) + px(18);
    aa_circle(x + r, cy, r, 0xe0a94f);
    text_ccy_b("Y", x + r, cy, 14, 0x1a1405);
    x += r * 2 + px(8);
    text_cy_b("搜索", x, cy, 14, 0xb9c2d4);
    x += text_w("搜索", 14) + px(18);
    aa_circle(x + r, cy, r, 0x5aa8e0);
    text_ccy_b("X", x + r, cy, 14, 0x06131c);
    x += r * 2 + px(8);
    text_cy_b("收藏", x, cy, 14, 0xb9c2d4);

    /* 右侧：齿轮 + SELECT */
    const char *st = "SELECT";
    int sx = bar.x + bar.w - px(18) - text_w(st, 14);
    text_cy_b(st, sx, cy, 14, 0x9aa4b8);
    icon_draw(ICON_GEAR, sx - px(15), cy, px(18), 0x9aa4b8);

    if (toast[0] && SDL_GetTicks() < toast_until) {
        int tw2 = text_w(toast, 17) + px(32);
        R t2 = { (P.w - tw2) / 2, bar.y - px(52), tw2, px(42) };
        card(t2, px(10), C_CARD2);
        text_ccy_b(toast, P.w / 2, t2.y + t2.h / 2, 17, C_TXT);
    }
}




