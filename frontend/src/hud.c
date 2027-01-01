/* hud —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void clock_str(char *out, int n)
{
    time_t t = time(NULL);
    struct tm tm;
    localtime_r(&t, &tm);
    snprintf(out, n, "%02d:%02d", tm.tm_hour, tm.tm_min);
}

/* 非充电：四格按电量比例；充电：四格替换为横向闪电（电量仍由右侧百分比文字给出）。
 * 闪电图标 64x32 嵌入（ICON_CHARGE），按内腔宽度 70% 居中绘制，tint C_ACC。 */
void draw_battery(int x, int cy, int w, int h, int pct, int charging, Uint32 col)
{
    UiPagesState *z4s_ui = ui_pages_state();
    int capw = px(3);
    R body = { x + capw, cy - h / 2, w - capw, h };
    card_border(body, px(3), col, px(2));
    card((R){ x, cy - h / 4, capw, h / 2 }, px(1), col);
    int pad = px(2), gap = px(2);
    int inner = body.w - 2 * pad;
    if (charging) {
        int bw = inner - px(6);
        if (bw < px(10)) bw = inner;
        int bh = bw / 2;
        if (bh > body.h - 2 * pad) bh = body.h - 2 * pad;
        int bx = body.x + (body.w - bw) / 2;
        int by = body.y + (body.h - bh) / 2;
        icon_draw_wh(ICON_CHARGE, bx, by, bw, bh, C_ACC);
        return;
    }
    int filled = (pct + 24) / 25;
    if (filled < 0) filled = 0;
    if (filled > 4) filled = 4;
    int nkeys = z4s_ui->viewer_open ? 2 : 4;
    if (filled > nkeys) filled = nkeys;
    /* 电池凸起(cap)在左；正常应从凸起侧先减：填充从平面侧(右)向凸起侧铺，
     * 空电先空最靠近凸起的那一格（旧逻辑从左往右填，先空平面侧→方向反了）。
     * 宽度余数分给前几格（如 25px→5/5/5/4），最右格贴到内沿，不再留 3px 空隙。 */
    int total = inner - (nkeys - 1) * gap;
    if (total < nkeys) total = nkeys;
    int base = total / nkeys, rem = total % nkeys;
    int first = nkeys - filled;
    int qx = body.x + pad;
    for (int i = 0; i < nkeys; i++) {
        int cw = base + (i < rem ? 1 : 0);
        R q = { qx, body.y + pad, cw, body.h - 2 * pad };
        if (i >= first) rectv(q, col);
        else rectv_a(q, col, 70);
        qx += cw + gap;
    }
}

void hud_top(void)
{
    NavState *z4s_nav = nav_state();
    SysState *z4s_sys = sys_state();
    WifiState *z4s_wifi = wifi_ctx();
    int y = px(10), h = px(56);
    const int pl = px(14), pr = px(14);
    int l1w = px(42), r1w = px(42);
    int tw[NTABS];
    for (int i = 0; i < NTABS; i++) tw[i] = text_w_b(ui_tr(TABS[i]), 18) + px(24);
    int total = pl + l1w + px(12);
    for (int i = 0; i < NTABS; i++) total += tw[i] + px(6);
    total += px(6) + r1w + pr;

    R left = { px(14), y, total, h };
    shadow_side(left, px(18), px(8), 135);
    card(left, px(18), C_PANEL);
    int ymid = left.y + left.h / 2;

    int x = left.x + pl;
    /* Noto 下 text_ccy 已按字体度量做光学补偿；这里保留 1px 上移，
     * 抵消激活下划线的视觉重心（2027-01-01 用户确认 Noto 下左上角已对齐）。 */
    R l1 = { x, ymid - px(13), l1w, px(26) };
    card(l1, px(8), 0x2c3550);
    text_ccy_b("L1", l1.x + l1.w / 2, ymid - px(1), 12, 0xe6ecf8);
    x += l1w + px(12);

    for (int i = 0; i < NTABS; i++) {
        int act = (i == z4s_nav->tab);
        text_ccy_b(ui_tr(TABS[i]), x + tw[i] / 2, ymid - px(1), 18, act ? 0xffffff : 0x8e99ae);
        if (act) rectv((R){ x + px(8), left.y + left.h - px(9), tw[i] - px(16), px(3) }, C_ACC);
        x += tw[i] + px(6);
    }
    x += px(6);
    R r1 = { x, ymid - px(13), r1w, px(26) };
    card(r1, px(8), 0x2c3550);
    text_ccy_b("R1", r1.x + r1.w / 2, ymid - px(1), 12, 0xe6ecf8);

    /* 右侧面板：时间 / WiFi / 电池 / 百分比 */
    char ck[16], bs[16];
    clock_str(ck, sizeof(ck));
    if (z4s_sys->battery >= 0) snprintf(bs, sizeof(bs), "%d%%", z4s_sys->battery); else snprintf(bs, sizeof(bs), "--");
    int cw = text_w_b(ck, 16), bw2 = text_w_b(bs, 13);
    int rw = px(16) + cw + px(18) + px(22) + px(10) + px(30) + px(8) + bw2 + px(16);
    R right = { P.w - px(14) - rw, y, rw, h };
    shadow_side(right, px(18), px(8), 135);
    card(right, px(18), C_PANEL);
    int rx = right.x + px(16);
    text_cy_b(ck, rx, ymid, 16, 0xdfe5f0);
    rx += cw + px(18);
    icon_draw(ICON_WIFI, rx + px(11), ymid, px(22), z4s_wifi->wifi == 1 ? 0xdfe5f0 : 0x5a6478);
    rx += px(22) + px(10);
    draw_battery(rx, ymid, px(30), px(15), z4s_sys->battery > 0 ? z4s_sys->battery : 0,
                 z4s_sys->charging == 1, 0xdfe5f0);
    rx += px(30) + px(8);
    text_cy_b(bs, rx, ymid, 13, 0x9aa4b8);
}

void hud_bottom(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    ToastState *z4s_toast = toast_state();
    int m = px(14), h = px(46);
    R bar = { m, P.h - px(10) - h, P.w - 2 * m, h };
    shadow_side(bar, px(18), px(8), 135);
    card(bar, px(18), C_PANEL);
    int cy = bar.y + bar.h / 2;

    int x = bar.x + px(18), r = px(12);
    const char *la = z4s_ui->viewer_open ? (viewer_is_text() ? ui_tr("下一页") : ui_tr("返回")) : (z4s_ui->files_open ? ui_tr("进入") : ui_tr("确认"));
    const char *lb = ui_tr("返回");
    const char *ly = z4s_ui->files_open ? ui_tr("新建") : ui_tr("搜索");
    const char *lx = z4s_ui->files_open ? ui_tr("操作") : ui_tr_ctx("hud.action.favorite", "收藏");
    struct { Uint32 col, fg; const char *key; const char *lbl; } keys[4] = {
        { 0x54c07a, 0x0b1a10, "A", la },
        { 0xe0605f, 0x1a0b0b, "B", lb },
        { 0xe0a94f, 0x1a1405, "Y", ly },
        { 0x5aa8e0, 0x06131c, "X", lx },
    };
    int nkeys = z4s_ui->viewer_open ? 2 : 4;
    for (int i = 0; i < nkeys; i++) {
        aa_circle(x + r, cy, r, keys[i].col);
        text_ccy_b(keys[i].key, x + r, cy, 14, keys[i].fg);
        x += r * 2 + px(8);
        text_cy_b(keys[i].lbl, x, cy, 14, 0xb9c2d4);
        x += text_w(keys[i].lbl, 14) + px(18);
    }

    /* 右侧：齿轮 + SELECT（文件管理器里 SELECT 不可用，隐藏） */
    if (!z4s_ui->files_open && !z4s_ui->viewer_open) {
        const char *st = "SELECT";
        int sx = bar.x + bar.w - px(18) - text_w(st, 14);
        text_cy_b(st, sx, cy, 14, 0x9aa4b8);
        icon_draw(ICON_GEAR, sx - px(15), cy, px(18), 0x9aa4b8);
    }

    if (z4s_toast->text[0] && SDL_GetTicks() < z4s_toast->until) {
        int tw2 = text_w(z4s_toast->text, 17) + px(32);
        R t2 = { (P.w - tw2) / 2, bar.y - px(52), tw2, px(42) };
        card(t2, px(10), C_CARD2);
        text_ccy_b(z4s_toast->text, P.w / 2, t2.y + t2.h / 2, 17, C_TXT);
    }
}




