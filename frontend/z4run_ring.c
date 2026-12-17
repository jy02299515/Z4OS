/* z4run_ring.c —— 音频环形缓冲纯逻辑（无 SDL / 无全局依赖，可主机单测） */
#include "z4run_ring.h"

size_t z4ring_push(int16_t *buf, int cap, volatile int *r, volatile int *w,
                   unsigned long *drop, const int16_t *data, size_t frames)
{
    if (!buf || cap < 4 || !r || !w || !drop || !data) return frames;
    for (size_t i = 0; i < frames; i++) {
        int next = (*w + 1) % cap;
        if (next == *r) { (*drop)++; break; }                 /* 满了：整帧丢 */
        next = (*w + 2) % cap;
        if (next == *r) { (*drop)++; break; }                 /* 只够放半个帧：也整帧丢，不写半帧 */
        buf[*w] = data[i * 2];
        *w = (*w + 1) % cap;
        buf[*w] = data[i * 2 + 1];
        *w = (*w + 1) % cap;
    }
    return frames;
}

void z4ring_pull(int16_t *buf, int cap, volatile int *r, int w, int16_t *out, int n,
                 int vol_pct, int16_t *hold, unsigned long *underrun)
{
    for (int i = 0; i < n; i++) {
        if (*r == w) {
            out[i] = hold ? *hold : 0;
            if (underrun) (*underrun)++;
            continue;
        }
        int16_t raw = buf[*r];
        int16_t scaled = (int16_t)((int32_t)raw * vol_pct / 100);
        out[i] = scaled;
        if (hold) *hold = scaled;            /* 欠载时保持缩放后的输出，避免音量跳回 100% */
        *r = (*r + 1) % cap;
    }
}
