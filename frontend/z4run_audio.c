/* z4run_audio.c —— 音频环形缓冲 + SDL 回调 + 欠载/丢弃统计
 * 环形缓冲纯逻辑 + C11 原子同步在 z4run_ring.c（主机单测覆盖）；本文件只做 SDL 回调适配。 */
#include "z4run.h"
#include "z4run_ring.h"

void audio_cb(void *ud, Uint8 *stream, int len)
{
    (void)ud;
    int16_t *out = (int16_t *)stream;
    int n = len / 2;
    static int16_t hold = 0;
    z4ring_pull(g_abuf, ABUF_FRAMES, &g_ar, &g_aw, out, n, atomic_load(&g_vol_pct), &hold, &g_au_underrun);
}
size_t audio_batch(const int16_t *data, size_t frames)
{
    return z4ring_push(g_abuf, ABUF_FRAMES, &g_ar, &g_aw, &g_au_drop, data, frames);
}
void audio_sample(int16_t l, int16_t r)
{
    int16_t pair[2] = { l, r };
    audio_batch(pair, 1);
}
