/* nav_logic.c —— 导航纯逻辑实现（无 SDL / 无全局依赖，可主机单测） */
#include "nav_logic.h"

int nav_geom_pick(const NavBox *b, int n, int cur, int dx, int dy)
{
    if (!b || cur < 0 || cur >= n) return -1;
    int ccx = b[cur].x + b[cur].w / 2;
    int ccy = b[cur].y + b[cur].h / 2;
    int best = -1;
    float bestScore = 1e9f;
    for (int i = 0; i < n; i++) {
        if (i == cur) continue;
        int ddx = (b[i].x + b[i].w / 2) - ccx;
        int ddy = (b[i].y + b[i].h / 2) - ccy;
        int primary, secondary;
        if (dx < 0) { if (ddx > -4) continue; primary = -ddx; secondary = ddy < 0 ? -ddy : ddy; }
        else if (dx > 0) { if (ddx < 4) continue; primary = ddx; secondary = ddy < 0 ? -ddy : ddy; }
        else if (dy < 0) { if (ddy > -4) continue; primary = -ddy; secondary = ddx < 0 ? -ddx : ddx; }
        else if (dy > 0) { if (ddy < 4) continue; primary = ddy; secondary = ddx < 0 ? -ddx : ddx; }
        else return -1;                       /* dx=dy=0：无方向 */
        float sc = (float)primary + (float)secondary * 2.2f;
        if (sc < bestScore) { bestScore = sc; best = i; }
    }
    return best;
}

NavHomeRes nav_home_h(int act, int cnt, int pos, int dx, int page, int nvis, int cols)
{
    NavHomeRes r = { pos, page, 0, 0 };
    if (cols <= 0) return r;
    if (dx > 0) {
        if (pos >= 0 && pos + 1 < cnt) { r.pos = pos + 1; r.moved = 1; }
        else if (act == 17 && pos >= 0 && (page + 1) * cols < nvis) {
            r.page = page + 1; r.pos = 0; r.flip = 1; r.moved = 1;
        }
    } else if (dx < 0) {
        if (pos > 0) { r.pos = pos - 1; r.moved = 1; }
        else if (act == 17 && pos == 0 && page > 0) {
            r.page = page - 1;
            int left = nvis - r.page * cols;   /* 上一页实际条数 */
            if (left > cols) left = cols;
            r.pos = left > 0 ? left - 1 : 0;
            r.flip = 1; r.moved = 1;
        }
    }
    return r;
}

int nav_game_move(int cur, int cols, int count, int dx, int dy)
{
    if (cols <= 0 || count <= 0 || cur < 0 || cur >= count) return -1;
    if (dx) {
        int c = cur + dx;
        if (c < 0 || c >= count || c / cols != cur / cols) return -1;
        return c;
    }
    if (!dy) return -1;
    int rows = (count + cols - 1) / cols;
    int trow = cur / cols + dy;
    if (trow < 0 || trow >= rows) return -1;
    int cand = cur + dy * cols;
    if (cand < 0) return -1;
    if (cand >= count) cand = count - 1;   /* 最后一行不满：落到最后一行已有项（最后一项） */
    if (cand / cols != trow) cand = trow * cols + (count - 1) % cols;   /* 兜底：确保在目标行 */
    return cand == cur ? -1 : cand;
}

int fav_pages(int count, int cols, int maxpages)
{
    if (cols <= 0) cols = 1;
    if (maxpages <= 0) maxpages = 1;
    int pages = (count <= 0) ? 1 : (count + cols - 1) / cols;
    if (pages < 1) pages = 1;
    if (pages > maxpages) pages = maxpages;
    return pages;
}

int fav_page_clamp(int page, int pages)
{
    if (pages < 1) pages = 1;
    if (page < 0) return 0;
    if (page >= pages) return pages - 1;
    return page;
}
