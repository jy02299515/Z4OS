/* nav_handoff.c —— 导航请求/交接状态（原 app.c 全局 → 本模块私有；纯整数、无 SDL 依赖） */
#include "nav_handoff.h"

static struct {
    int want[NAV_WANT_COUNT];
    int fav_page;
    int fav_focus;
    int page_lock;
    int grid_first;
    int cat_req;
    int set_first;
} H = {
    { -1, -1, -1, -1 },   /* want_game / want_chip / want_emu / want_soft */
    0,                    /* fav_page（首页收藏当前页 0..3） */
    -1,                   /* fav_focus（翻页后焦点：0=首项 1=末项） */
    0,                    /* page_lock（本帧焦点由页面锁定） */
    0,                    /* grid_first（游戏网格首行） */
    -1,                   /* cat_req（打开设置浮层时把焦点放到当前分类） */
    -1,                   /* set_first（设置页当前分类第一个右侧项的焦点下标） */
};

static int kind_ok(int kind) { return kind >= 0 && kind < NAV_WANT_COUNT; }

void nav_want_set(int kind, int idx)
{
    if (kind_ok(kind)) H.want[kind] = idx;
}

int nav_want_get(int kind)
{
    return kind_ok(kind) ? H.want[kind] : -1;
}

int nav_want_take(int kind)
{
    if (!kind_ok(kind)) return -1;
    int v = H.want[kind];
    H.want[kind] = -1;
    return v;
}

void nav_fav_page_set(int page) { H.fav_page = page; }
int  nav_fav_page_get(void) { return H.fav_page; }

void nav_fav_focus_set(int v) { H.fav_focus = v; }
int  nav_fav_focus_get(void) { return H.fav_focus; }
int  nav_fav_focus_take(void) { int v = H.fav_focus; H.fav_focus = -1; return v; }

void nav_page_lock_set(int v) { H.page_lock = v; }
int  nav_page_lock_get(void) { return H.page_lock; }

void nav_grid_first_set(int row) { H.grid_first = row; }
int  nav_grid_first_get(void) { return H.grid_first; }

void nav_cat_req_set(int v) { H.cat_req = v; }
int  nav_cat_req_get(void) { return H.cat_req; }
int  nav_cat_req_take(void) { int v = H.cat_req; H.cat_req = -1; return v; }

void nav_set_first_focus_set(int v) { H.set_first = v; }
int  nav_set_first_focus_get(void) { return H.set_first; }
