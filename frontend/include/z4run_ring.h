/* z4run_ring.h —— 音频环形缓冲纯逻辑（无 SDL / 无全局依赖，可主机单测）
 * 约定：buf 容量 cap 个 int16 样本（立体声交错），保留 1 个空位区分满/空；
 * 可存样本数上限 cap-1，push 只写完整立体声帧（不写半帧）。
 * 并发：单生产者（核心线程 audio_batch → push）/ 单消费者（SDL 音频回调 → pull）。
 *   g_aw 用 release-store / acquire-load，g_ar 同理；样本先写后发布 w、读 w 后再读样本，
 *   g_au_underrun/drop 用原子计数（主线程可随时读统计）。 */
#ifndef Z4RUN_RING_H
#define Z4RUN_RING_H

#include <stdint.h>
#include <stddef.h>
#include <stdatomic.h>

/* 推入 frames 个交错的 L/R 帧；返回本次“请求”的 frames（与原 audio_batch 返回值一致）。
 * 只有两个槽位都够才写一整帧；空间不够时停止并 *drop++（按帧计）。 */
size_t z4ring_push(int16_t *buf, int cap, atomic_int *r, atomic_int *w,
                   atomic_ulong *drop, const int16_t *data, size_t frames);

/* 拉出 n 个样本到 out（n 为样本数，不是帧数）：空时用 *hold 填充并 *underrun++；
 * 有数据时按 vol_pct 缩放后写入 out，并把缩放后的输出存进 *hold（欠载时保持同一音量）。 */
void z4ring_pull(int16_t *buf, int cap, atomic_int *r, atomic_int *w, int16_t *out, int n,
                 int vol_pct, int16_t *hold, atomic_ulong *underrun);

#endif
