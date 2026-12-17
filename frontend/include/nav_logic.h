/* nav_logic.h —— 导航纯逻辑（无 SDL / 无全局依赖，可主机单测） */
#ifndef NAV_LOGIC_H
#define NAV_LOGIC_H

typedef struct { int x, y, w, h; } NavBox;

/* 几何最近焦点（等价于 nav.c 原 generic 循环）：
 * 以中心点算 dx/dy，方向过滤（±4 像素容差），score = primary + secondary*2.2，
 * 返回最佳下标；没有候选返回 -1。 */
int nav_geom_pick(const NavBox *b, int n, int cur, int dx, int dy);

/* 首页两行（act 7 最近 / act 17 收藏）横向移动：
 * 只在同一行内移动；act17 到页边自动翻页（右→下一页首项=pos 0；左→上一页末项）。 */
typedef struct { int pos, page, flip, moved; } NavHomeRes;
NavHomeRes nav_home_h(int act, int cnt, int pos, int dx, int page, int nvis, int cols);

/* 收藏分页：pages = clamp(ceil(count/cols), 1, maxpages)；page 钳到 [0, pages-1] */
int fav_pages(int count, int cols, int maxpages);
int fav_page_clamp(int page, int pages);

#endif
