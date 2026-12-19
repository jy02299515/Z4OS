/* z4run_ring.c —— 音频环形缓冲纯逻辑（无 SDL / 无全局依赖，可主机单测） */
#include "z4run_ring.h"

size_t z4ring_push(int16_t *buf, int cap, atomic_int *r, atomic_int *w,
                   atomic_ulong *drop, const int16_t *data, size_t frames)
{
    if (!buf || cap < 4 || !r || !w || !drop || !data) return frames;
    int wv = atomic_load_explicit(w, memory_order_relaxed);   /* 只有生产者写 w */
    for (size_t i = 0; i < frames; i++) {
        int rv = atomic_load_explicit(r, memory_order_acquire); /* 读样本前看到消费者释放的槽位 */
        int next = (wv + 1) % cap;
        if (next == rv) { atomic_fetch_add_explicit(drop, frames - i, memory_order_relaxed); break; } /* 满了：未入队的帧（含本帧）全部计入 drop */
        next = (wv + 2) % cap;
        if (next == rv) { atomic_fetch_add_explicit(drop, frames - i, memory_order_relaxed); break; } /* 只够半个帧：整帧丢，未入队帧全部计入 drop */
        buf[wv] = data[i * 2]; wv = (wv + 1) % cap;
        buf[wv] = data[i * 2 + 1]; wv = (wv + 1) % cap;
        atomic_store_explicit(w, wv, memory_order_release);     /* 发布：先写样本再更新 w */
    }
    return frames;
}

void z4ring_pull(int16_t *buf, int cap, atomic_int *r, atomic_int *w, int16_t *out, int n,
                 int vol_pct, int16_t *hold, atomic_ulong *underrun)
{
    if (!buf || cap < 4 || !r || !w || !out) return;
    for (int i = 0; i < n; i++) {
        int wv = atomic_load_explicit(w, memory_order_acquire);   /* 先看生产者发布到哪 */
        int rv = atomic_load_explicit(r, memory_order_relaxed);   /* 只有消费者写 r */
        if (rv == wv) {
            out[i] = hold ? *hold : 0;
            if (underrun) atomic_fetch_add_explicit(underrun, 1, memory_order_relaxed);
            continue;
        }
        int16_t raw = buf[rv];
        int16_t scaled = (int16_t)((int32_t)raw * vol_pct / 100);
        out[i] = scaled;
        if (hold) *hold = scaled;            /* 欠载时保持缩放后的输出，避免音量跳回 100% */
        atomic_store_explicit(r, (rv + 1) % cap, memory_order_release);
    }
}
