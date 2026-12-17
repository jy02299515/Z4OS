/* test_nav_state.c —— 导航核心状态（nav_state.c）单测：唯一实例、初值、字段独立 */
#include "nav_state.h"
#include <stdio.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    NavState *s = nav_state();
    CHECK(s != NULL);
    CHECK(nav_state() == s);                 /* 唯一实例 */

    /* 初值：与旧 app.c 定义一致（tab=0、所有 sel_*=0） */
    CHECK(s->tab == 0);
    CHECK(s->sel_game == 0);
    CHECK(s->sel_chip == 0);
    CHECK(s->sel_emu == 0);
    CHECK(s->sel_tile == 0);
    CHECK(s->sel_core == 0);

    /* 写入经 nav_state() 持久、字段互不串扰 */
    s->tab = 3;
    s->sel_game = 17;
    s->sel_chip = 5;
    s->sel_emu = 4;
    s->sel_tile = 2;
    s->sel_core = 11;
    CHECK(nav_state()->tab == 3);
    CHECK(nav_state()->sel_game == 17);
    CHECK(nav_state()->sel_chip == 5);
    CHECK(nav_state()->sel_emu == 4);
    CHECK(nav_state()->sel_tile == 2);
    CHECK(nav_state()->sel_core == 11);

    s->tab = 1;
    CHECK(nav_state()->tab == 1);
    CHECK(nav_state()->sel_game == 17);      /* 改 tab 不动 sel_* */
    s->sel_chip = 0;
    CHECK(nav_state()->sel_chip == 0);
    CHECK(nav_state()->sel_game == 17);

    /* 焦点表默认：nfocus=0、focus_idx=0；Focus 数组容量 MAX_FOCUS */
    CHECK(s->nfocus == 0);
    CHECK(s->focus_idx == 0);
    CHECK(MAX_FOCUS == 64);
    for (int i = 0; i < MAX_FOCUS; i++) {
        s->focus[i].r.x = i * 10;
        s->focus[i].r.y = i * 20;
        s->focus[i].r.w = 100 + i;
        s->focus[i].r.h = 50 + i;
        s->focus[i].act = 7;
        s->focus[i].idx = i;
    }
    s->nfocus = MAX_FOCUS;
    s->focus_idx = MAX_FOCUS - 1;
    CHECK(nav_state()->nfocus == MAX_FOCUS);
    CHECK(nav_state()->focus_idx == MAX_FOCUS - 1);
    CHECK(nav_state()->focus[0].r.x == 0 && nav_state()->focus[0].idx == 0);
    CHECK(nav_state()->focus[63].r.x == 630 && nav_state()->focus[63].r.y == 1260);
    CHECK(nav_state()->focus[63].r.w == 163 && nav_state()->focus[63].r.h == 113);
    CHECK(nav_state()->focus[63].act == 7);
    /* 焦点表与 tab/sel_* 不串扰 */
    s->focus_idx = 3;
    CHECK(nav_state()->tab == 1);
    CHECK(nav_state()->sel_game == 17);
    CHECK(nav_state()->focus_idx == 3);
    s->nfocus = 5;
    CHECK(nav_state()->focus_idx == 3);

    if (fails) { printf("test_nav_state: %d FAILED\n", fails); return 1; }
    printf("test_nav_state: OK\n");
    return 0;
}
