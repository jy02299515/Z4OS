/* z4run_audio.c —— 音频环形缓冲 + SDL 回调 + 欠载/丢弃统计 */
#include "z4run.h"

void audio_cb(void *ud, Uint8 *stream, int len)
{
    (void)ud;
    int16_t *out = (int16_t *)stream;
    int n = len / 2;
    static int16_t hold = 0;
    for (int i = 0; i < n; i++) {
        /* 欠载计数按“采样帧”统计（一次回调里缺几个样本就 +几），
         * 所以数值约为“发生次数 × 每帧样本预算”，不要直接当帧数看 */
        if (g_ar == g_aw) { out[i] = hold; g_au_underrun++; continue; }
        hold = g_abuf[g_ar];
        out[i] = (int16_t)((int32_t)hold * g_vol_pct / 100);
        g_ar = (g_ar + 1) % ABUF_FRAMES;
    }
}
size_t audio_batch(const int16_t *data, size_t frames)
{
    for (size_t i = 0; i < frames; i++) {
        int next = (g_aw + 1) % ABUF_FRAMES;
        if (next == g_ar) { g_au_drop++; break; }   /* 满了丢帧 */
        g_abuf[g_aw] = data[i * 2];
        g_aw = (g_aw + 1) % ABUF_FRAMES;
        next = (g_aw + 1) % ABUF_FRAMES;
        if (next == g_ar) break;
        g_abuf[g_aw] = data[i * 2 + 1];
        g_aw = (g_aw + 1) % ABUF_FRAMES;
    }
    return frames;
}
void audio_sample(int16_t l, int16_t r)
{
    int16_t pair[2] = { l, r };
    audio_batch(pair, 1);
}
