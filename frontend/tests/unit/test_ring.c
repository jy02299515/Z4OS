/* test_ring.c —— 音频环形缓冲纯逻辑单测（z4run_ring.c） */
#include "z4run_ring.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static int16_t buf[32];

int main(void)
{
    volatile int r = 0, w = 0;
    unsigned long drop = 0, under = 0;
    int16_t out[32], hold = 0;
    int16_t f3[6] = { 1, 2, 3, 4, 5, 6 };

    /* 基本 push/pull 顺序 */
    memset(buf, 0, sizeof buf);
    size_t ret = z4ring_push(buf, 16, &r, &w, &drop, f3, 3);
    CHECK(ret == 3);
    CHECK(r == 0 && w == 6 && drop == 0);
    memset(out, 0, sizeof out);
    z4ring_pull(buf, 16, &r, w, out, 6, 100, &hold, &under);
    CHECK(!memcmp(out, f3, sizeof f3));
    CHECK(r == 6 && under == 0 && hold == 6);

    /* 空环：保持上一个输出样本并累计 underrun */
    memset(out, 0, sizeof out);
    z4ring_pull(buf, 16, &r, w, out, 2, 100, &hold, &under);
    CHECK(out[0] == 6 && out[1] == 6);
    CHECK(under == 2 && r == 6 && hold == 6);
    /* 继续空拉一次（hold 应继续） */
    z4ring_pull(buf, 16, &r, w, out, 1, 100, &hold, &under);
    CHECK(out[0] == 6 && under == 3);

    /* 环形回绕：cap=8（可用 7 样本） */
    memset(buf, 0, sizeof buf);
    r = 0; w = 0; drop = 0; under = 0; hold = 0;
    int16_t a[4] = { 10, 20, 30, 40 };
    z4ring_push(buf, 8, &r, &w, &drop, a, 2);
    CHECK(w == 4 && drop == 0);
    z4ring_pull(buf, 8, &r, w, out, 4, 100, &hold, &under);
    CHECK(out[0] == 10 && out[3] == 40 && r == 4 && w == 4);
    int16_t b[6] = { 1, 2, 3, 4, 5, 6 };
    z4ring_push(buf, 8, &r, &w, &drop, b, 3);
    CHECK(w == 2 && drop == 0);                 /* 4,5,6,7,0,1 → 写完回绕 w=2 */
    memset(out, 0, sizeof out);
    z4ring_pull(buf, 8, &r, w, out, 6, 100, &hold, &under);
    CHECK(!memcmp(out, b, sizeof b));
    CHECK(r == 2 && under == 0);
    /* 此时 r==w==2 → 空 */
    z4ring_pull(buf, 8, &r, w, out, 1, 100, &hold, &under);
    CHECK(under == 1 && out[0] == 6);

    /* 满：cap=8 可用 7 样本；推 4 帧（8 样本）→ 只收 3 帧，整帧丢弃，不写半帧 */
    memset(buf, 0, sizeof buf);
    r = 0; w = 0; drop = 0; under = 0; hold = 0;
    int16_t four[8] = { 1, 2, 3, 4, 5, 6, 7, 8 };
    ret = z4ring_push(buf, 8, &r, &w, &drop, four, 4);
    CHECK(ret == 4);                            /* 返回值保持原 audio_batch 语义 */
    CHECK(w == 6 && drop == 1);
    CHECK(buf[6] == 0 && buf[7] == 0);          /* 没写第 4 帧 */
    z4ring_pull(buf, 8, &r, w, out, 6, 100, &hold, &under);
    CHECK(out[0] == 1 && out[5] == 6);
    z4ring_pull(buf, 8, &r, w, out, 1, 100, &hold, &under);
    CHECK(out[0] == 6 && under == 1);           /* 第 4 帧整帧丢弃，不在环里 */

    /* 再次满推：drop 累计 */
    r = 0; w = 0; drop = 0;
    z4ring_push(buf, 8, &r, &w, &drop, four, 3);   /* 6 样本 */
    z4ring_push(buf, 8, &r, &w, &drop, four, 1);   /* 只够 1 样本（左）→ 整帧丢 */
    CHECK(drop == 1 && w == 6);

    /* 软件音量：输出缩放，hold 存缩放后的值 */
    memset(buf, 0, sizeof buf);
    r = 0; w = 0; drop = 0; under = 0; hold = 0;
    int16_t lvl1[2] = { 1000, -20000 };
    z4ring_push(buf, 8, &r, &w, &drop, lvl1, 1);
    z4ring_pull(buf, 8, &r, w, out, 2, 50, &hold, &under);
    CHECK(out[0] == 500 && out[1] == -10000);
    CHECK(hold == -10000);                     /* 欠载时保持缩放后的输出，不跳回 100% */
    z4ring_pull(buf, 8, &r, w, out, 1, 50, &hold, &under);
    CHECK(out[0] == -10000 && under == 1);

    /* 音量 33 的整数截断 */
    r = 0; w = 0; drop = 0; under = 0; hold = 0;
    z4ring_push(buf, 8, &r, &w, &drop, lvl1, 1);
    z4ring_pull(buf, 8, &r, w, out, 2, 33, &hold, &under);
    CHECK(out[0] == 330 && out[1] == -6600);

    /* 非法参数保护 */
    r = 0; w = 0; drop = 0;
    CHECK(z4ring_push(NULL, 8, &r, &w, &drop, lvl1, 1) == 1);
    CHECK(z4ring_push(buf, 2, &r, &w, &drop, lvl1, 1) == 1);
    CHECK(w == 0 && drop == 0);

    if (fails) { printf("test_ring: %d FAILED\n", fails); return 1; }
    printf("test_ring: OK\n");
    return 0;
}
