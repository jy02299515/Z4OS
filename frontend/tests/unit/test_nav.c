/* test_nav.c —— 导航纯逻辑单测：几何寻焦 / 首页两行与收藏翻页 / 分页钳制 */
#include "nav_logic.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static NavBox mk(int x, int y, int w, int h) { NavBox b = { x, y, w, h }; return b; }

static void test_geom(void)
{
    /* 2 行 × 3 列卡片网格（home/games 常见布局） */
    NavBox b[6] = {
        mk(0, 100, 200, 160), mk(220, 100, 200, 160), mk(440, 100, 200, 160),
        mk(0, 300, 200, 160), mk(220, 300, 200, 160), mk(440, 300, 200, 160),
    };
    CHECK(nav_geom_pick(b, 6, 1, 1, 0) == 2);   /* 同排右移 */
    CHECK(nav_geom_pick(b, 6, 1, -1, 0) == 0);  /* 同排左移 */
    CHECK(nav_geom_pick(b, 6, 1, 0, 1) == 4);   /* 下移：同列优先（idx4 同列） */
    CHECK(nav_geom_pick(b, 6, 4, 0, -1) == 1);  /* 上移：同列优先 */
    CHECK(nav_geom_pick(b, 6, 2, 1, 0) == -1);  /* 最右无可右移目标 → 不绕回/不跳行 */
    CHECK(nav_geom_pick(b, 6, 0, -1, 0) == -1);
    CHECK(nav_geom_pick(b, 6, 3, 0, 1) == -1);  /* 最下一行下移无目标 */
    CHECK(nav_geom_pick(b, 6, 0, 0, 0) == -1);  /* 无方向 */
    CHECK(nav_geom_pick(b, 6, 6, 1, 0) == -1);  /* 越界 cur */
    CHECK(nav_geom_pick(NULL, 6, 0, 1, 0) == -1);
    CHECK(nav_geom_pick(b, 1, 0, 1, 0) == -1);  /* 只有自己 */

    /* 错列：下移落到最近列（跨列惩罚 2.2 倍） */
    NavBox c[4] = {
        mk(0, 0, 100, 80), mk(200, 0, 100, 80),
        mk(0, 200, 100, 80), mk(200, 200, 100, 80),
    };
    CHECK(nav_geom_pick(c, 4, 0, 0, 1) == 2);
    CHECK(nav_geom_pick(c, 4, 1, 0, 1) == 3);
    /* 目标被水平错开：选水平最近的那个 */
    NavBox d[3] = { mk(0, 0, 100, 80), mk(60, 20, 100, 80), mk(400, 20, 100, 80) };
    int r = nav_geom_pick(d, 3, 0, 1, 0);
    CHECK(r == 1);
}

static void test_home(void)
{
    NavHomeRes r;
    /* 最近游玩行：只在行内走，不翻页 */
    r = nav_home_h(7, 5, 0, 1, 0, 5, 5);
    CHECK(r.moved == 1 && r.pos == 1 && r.page == 0 && r.flip == 0);
    r = nav_home_h(7, 5, 4, 1, 0, 5, 5);
    CHECK(r.moved == 0 && r.pos == 4 && r.page == 0 && r.flip == 0);
    r = nav_home_h(7, 5, 0, -1, 0, 5, 5);
    CHECK(r.moved == 0 && r.pos == 0 && r.flip == 0);

    /* 收藏行：页内移动 */
    r = nav_home_h(17, 5, 3, 1, 0, 12, 5);
    CHECK(r.moved == 1 && r.pos == 4 && r.page == 0 && r.flip == 0);

    /* 收藏页边右移 → 下一页首项 */
    r = nav_home_h(17, 5, 4, 1, 0, 12, 5);
    CHECK(r.moved == 1 && r.flip == 1 && r.page == 1 && r.pos == 0);

    /* 收藏只有一页/不满：最右不跳行、不翻页、留在原地 */
    r = nav_home_h(17, 5, 4, 1, 0, 5, 5);
    CHECK(r.moved == 0 && r.flip == 0 && r.page == 0 && r.pos == 4);
    r = nav_home_h(17, 2, 1, 1, 0, 2, 5);
    CHECK(r.moved == 0 && r.flip == 0 && r.page == 0 && r.pos == 1);

    /* 第二页末 → 第三页（12 个：页2 有 2 个） */
    r = nav_home_h(17, 5, 4, 1, 1, 12, 5);
    CHECK(r.moved == 1 && r.flip == 1 && r.page == 2 && r.pos == 0);
    /* 最后一页末 → 停住 */
    r = nav_home_h(17, 2, 1, 1, 2, 12, 5);
    CHECK(r.moved == 0 && r.flip == 0 && r.page == 2 && r.pos == 1);

    /* 收藏页边左移 → 上一页末项 */
    r = nav_home_h(17, 5, 0, -1, 1, 12, 5);
    CHECK(r.moved == 1 && r.flip == 1 && r.page == 0 && r.pos == 4);
    r = nav_home_h(17, 5, 0, -1, 2, 12, 5);
    CHECK(r.moved == 1 && r.flip == 1 && r.page == 1 && r.pos == 4);
    /* 第一页最左 → 停住 */
    r = nav_home_h(17, 5, 0, -1, 0, 12, 5);
    CHECK(r.moved == 0 && r.flip == 0 && r.page == 0 && r.pos == 0);

    /* 16:9 六列：24 个收藏 = 4 页；第 4 页末停住 */
    r = nav_home_h(17, 6, 5, 1, 3, 24, 6);
    CHECK(r.moved == 0 && r.flip == 0 && r.page == 3);
    r = nav_home_h(17, 6, 5, 1, 2, 24, 6);
    CHECK(r.moved == 1 && r.flip == 1 && r.page == 3 && r.pos == 0);
}

static void test_game_grid(void)
{
    /* 4 列，6 个：最后一行只有 2 个（idx4,5） */
    CHECK(nav_game_move(0, 4, 6, 1, 0) == 1);     /* 行内右移 */
    CHECK(nav_game_move(0, 4, 6, -1, 0) == -1);   /* 左缘 → 调用方回机种 */
    CHECK(nav_game_move(3, 4, 6, 1, 0) == -1);    /* 行末右移不跨行 */
    CHECK(nav_game_move(0, 4, 6, 0, 1) == 4);     /* 下移同列 */
    CHECK(nav_game_move(1, 4, 6, 0, 1) == 5);
    CHECK(nav_game_move(2, 4, 6, 0, 1) == 5);     /* 末行第 3 列不存在 → clamp 到末项 */
    CHECK(nav_game_move(3, 4, 6, 0, 1) == 5);     /* 末行第 4 列不存在 → clamp 到末项 */
    CHECK(nav_game_move(4, 4, 6, 0, 1) == -1);    /* 已在最后一行 → 不动 */
    CHECK(nav_game_move(5, 4, 6, 0, 1) == -1);
    CHECK(nav_game_move(5, 4, 6, 0, -1) == 1);    /* 末行第 2 列 → 上一行同列 */
    CHECK(nav_game_move(4, 4, 6, 0, -1) == 0);
    CHECK(nav_game_move(1, 4, 6, 0, -1) == -1);   /* 第一行上移 → 不动 */

    /* 4 列，7 个：末行 3 个（4,5,6） */
    CHECK(nav_game_move(3, 4, 7, 0, 1) == 6);     /* 末行第 4 列不存在 → 末项 */
    CHECK(nav_game_move(2, 4, 7, 0, 1) == 6);
    CHECK(nav_game_move(1, 4, 7, 0, 1) == 5);
    CHECK(nav_game_move(0, 4, 7, 0, 1) == 4);

    /* 4 列，5 个：末行仅 1 个（4） */
    CHECK(nav_game_move(1, 4, 5, 0, 1) == 4);
    CHECK(nav_game_move(3, 4, 5, 0, 1) == 4);
    CHECK(nav_game_move(4, 4, 5, 0, 1) == -1);

    /* 边界/非法 */
    CHECK(nav_game_move(0, 4, 6, 0, 0) == -1);
    CHECK(nav_game_move(0, 0, 6, 0, 1) == -1);
    CHECK(nav_game_move(0, 4, 0, 0, 1) == -1);
    CHECK(nav_game_move(6, 4, 6, 0, 1) == -1);
    CHECK(nav_game_move(-1, 4, 6, 0, 1) == -1);
    CHECK(nav_game_move(0, 5, 6, 0, 1) == 5);     /* 5 列宽屏：末行 1 个，clamp */
}

static void test_pages(void)
{
    CHECK(fav_pages(0, 5, 4) == 1);
    CHECK(fav_pages(1, 5, 4) == 1);
    CHECK(fav_pages(5, 5, 4) == 1);
    CHECK(fav_pages(6, 5, 4) == 2);
    CHECK(fav_pages(12, 5, 4) == 3);
    CHECK(fav_pages(20, 5, 4) == 4);
    CHECK(fav_pages(30, 5, 4) == 4);      /* 上限 = 4 页 */
    CHECK(fav_pages(24, 6, 4) == 4);
    CHECK(fav_pages(25, 6, 4) == 4);
    CHECK(fav_pages(7, 0, 4) == 4);       /* cols=0 容错 → 按 1 列 */
    CHECK(fav_pages(0, 5, 0) == 1);

    CHECK(fav_page_clamp(-1, 3) == 0);
    CHECK(fav_page_clamp(0, 3) == 0);
    CHECK(fav_page_clamp(2, 3) == 2);
    CHECK(fav_page_clamp(5, 3) == 2);
    CHECK(fav_page_clamp(3, 3) == 2);
    CHECK(fav_page_clamp(1, 1) == 0);
    CHECK(fav_page_clamp(4, 1) == 0);
    CHECK(fav_page_clamp(2, 0) == 0);
}

int main(void)
{
    test_geom();
    test_home();
    test_game_grid();
    test_pages();
    if (fails) { printf("test_nav: %d FAILED\n", fails); return 1; }
    printf("test_nav: OK\n");
    return 0;
}
