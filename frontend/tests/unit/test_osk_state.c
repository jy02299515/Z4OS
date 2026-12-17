/* test_osk_state.c —— OSK 状态（osk_state.c）单测：唯一实例、初值、字段独立、布局表可写 */
#include "osk_state.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(void)
{
    OskState *s = osk_state();
    CHECK(s != NULL);
    CHECK(osk_state() == s);                         /* 唯一实例 */

    /* 初值：与旧 app.c 定义一致（全 0 / 空串） */
    CHECK(s->open == 0);
    CHECK(s->layer == 0);
    CHECK(s->focus_key == 0);
    CHECK(s->len == 0);
    CHECK(s->purpose == 0);
    CHECK(s->text[0] == 0);
    for (int r = 0; r < OSK_NROWS; r++) {
        CHECK(s->nkey[r] == 0);
        for (int k = 0; k < 16; k++)
            CHECK(s->rect[r][k].x == 0 && s->rect[r][k].w == 0);
    }

    /* 写入/读回：字段互不串扰 */
    s->open = 1;
    s->layer = 1;
    s->focus_key = 102;
    s->purpose = 1;
    strcpy(s->text, "abc中文");
    s->len = (int)strlen(s->text);
    CHECK(osk_state()->open == 1);
    CHECK(osk_state()->layer == 1);
    CHECK(osk_state()->focus_key == 102);
    CHECK(osk_state()->purpose == 1);
    CHECK(!strcmp(osk_state()->text, "abc中文"));
    CHECK(osk_state()->len == 9);                    /* a b c + 中文 3×2 字节 */

    /* 布局表：osk.c 每帧计算后写入，绘制/命中读取 */
    s->nkey[0] = 14;
    s->nkey[3] = 2;
    s->rect[0][0].x = 12; s->rect[0][0].y = 40;
    s->rect[0][0].w = 80; s->rect[0][0].h = 44;
    s->rect[3][1].x = 500; s->rect[3][1].y = 700;
    CHECK(osk_state()->nkey[0] == 14 && osk_state()->nkey[3] == 2);
    CHECK(osk_state()->rect[0][0].x == 12 && osk_state()->rect[0][0].w == 80);
    CHECK(osk_state()->rect[3][1].x == 500 && osk_state()->rect[3][1].y == 700);

    s->open = 0;
    CHECK(osk_state()->open == 0);
    CHECK(osk_state()->purpose == 1);                /* 改 open 不动 purpose */
    CHECK(osk_state()->text[0] == 'a');

    if (fails) { printf("test_osk_state: %d FAILED\n", fails); return 1; }
    printf("test_osk_state: OK\n");
    return 0;
}
