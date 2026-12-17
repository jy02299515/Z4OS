/* z4run_ring.h —— 音频环形缓冲纯逻辑（无 SDL / 无全局依赖，可主机单测）
 * 约定：buf 容量 cap 个 int16 样本（立体声交错），保留 1 个空位区分满/空；
 * 可存样本数上限 cap-1，push 只写完整立体声帧（不写半帧）。 */
#ifndef Z4RUN_RING_H
#define Z4RUN_RING_H

#include <stdint.h>
#include <stddef.h>

/* 推入 frames 个交错的 L/R 帧；返回本次“请求”的 frames（与原 audio_batch 返回值一致）。
 * 空间不够时停止并 *drop++（按帧计，含只放得下一帧中一半空间的情况）。 */
size_t z4ring_push(int16_t *buf, int cap, volatile int *r, volatile int *w,
                   unsigned long *drop, const int16_t *data, size_t frames);

/* 拉出 n 个样本到 out（n 为样本数，不是帧数）：空时用 *hold 填充并 *underrun++；
 * 有数据时按 vol_pct 缩放后写入 out，并把缩放后的输出存进 *hold（欠载时保持同一音量）。 */
void z4ring_pull(int16_t *buf, int cap, volatile int *r, int w, int16_t *out, int n,
                 int vol_pct, int16_t *hold, unsigned long *underrun);

#endif
