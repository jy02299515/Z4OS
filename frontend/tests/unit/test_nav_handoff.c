/* test_nav_handoff.c —— 导航请求/交接状态单测（nav_handoff.c；纯整数，无 SDL） */
#include "nav_handoff.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    /* 初始值：四个 want 都是 -1（无请求），收藏页 0，翻页焦点 -1，页面锁 0，网格首行 0 */
    CHECK(nav_want_get(NAV_WANT_GAME) == -1);
    CHECK(nav_want_get(NAV_WANT_CHIP) == -1);
    CHECK(nav_want_get(NAV_WANT_EMU) == -1);
    CHECK(nav_want_get(NAV_WANT_SOFT) == -1);
    CHECK(nav_want_get(-1) == -1 && nav_want_get(NAV_WANT_COUNT) == -1);
    CHECK(nav_fav_page_get() == 0);
    CHECK(nav_fav_focus_get() == -1);
    CHECK(nav_page_lock_get() == 0);
    CHECK(nav_grid_first_get() == 0);
    CHECK(nav_cat_req_get() == -1);
    CHECK(nav_set_first_focus_get() == -1);

    /* want 四类互不串扰 */
    nav_want_set(NAV_WANT_GAME, 12);
    nav_want_set(NAV_WANT_CHIP, 3);
    nav_want_set(NAV_WANT_EMU, 2);
    nav_want_set(NAV_WANT_SOFT, 7);
    CHECK(nav_want_get(NAV_WANT_GAME) == 12);
    CHECK(nav_want_get(NAV_WANT_CHIP) == 3);
    CHECK(nav_want_get(NAV_WANT_EMU) == 2);
    CHECK(nav_want_get(NAV_WANT_SOFT) == 7);

    /* take：读后清零；再次 take 得 -1 */
    CHECK(nav_want_take(NAV_WANT_GAME) == 12);
    CHECK(nav_want_get(NAV_WANT_GAME) == -1);
    CHECK(nav_want_take(NAV_WANT_GAME) == -1);
    CHECK(nav_want_get(NAV_WANT_CHIP) == 3);         /* 其他 want 不受影响 */
    nav_want_set(NAV_WANT_CHIP, -1);
    CHECK(nav_want_get(NAV_WANT_CHIP) == -1);
    nav_want_set(999, 5);                             /* 非法 kind 忽略 */
    CHECK(nav_want_get(NAV_WANT_EMU) == 2);

    /* 收藏页/翻页焦点 */
    nav_fav_page_set(3);
    CHECK(nav_fav_page_get() == 3);
    nav_fav_focus_set(1);
    CHECK(nav_fav_focus_get() == 1);
    CHECK(nav_fav_focus_take() == 1);
    CHECK(nav_fav_focus_get() == -1 && nav_fav_focus_take() == -1);
    nav_fav_focus_set(0);
    CHECK(nav_fav_focus_get() == 0);
    nav_fav_page_set(0);
    CHECK(nav_fav_page_get() == 0);

    /* 页面锁 / 网格首行 */
    nav_page_lock_set(1);
    CHECK(nav_page_lock_get() == 1);
    CHECK(nav_want_get(NAV_WANT_GAME) == -1);        /* 设置 want 不会误动 page_lock */
    nav_page_lock_set(0);
    CHECK(nav_page_lock_get() == 0);
    nav_grid_first_set(8);
    CHECK(nav_grid_first_get() == 8);
    CHECK(nav_page_lock_get() == 0);
    nav_grid_first_set(0);
    CHECK(nav_grid_first_get() == 0);

    /* 设置浮层交接 */
    nav_cat_req_set(2);
    CHECK(nav_cat_req_get() == 2);
    CHECK(nav_cat_req_take() == 2);
    CHECK(nav_cat_req_get() == -1 && nav_cat_req_take() == -1);
    nav_set_first_focus_set(11);
    CHECK(nav_set_first_focus_get() == 11);
    nav_set_first_focus_set(-1);
    CHECK(nav_set_first_focus_get() == -1);

    if (fails) { printf("test_nav_handoff: %d FAILED\n", fails); return 1; }
    printf("test_nav_handoff: OK\n");
    return 0;
}
