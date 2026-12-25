/* sfx —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 音效设备/缓存（原 app.c 全局 → sfx.c 私有） */
static SDL_AudioDeviceID sfx_dev;
static Uint8 *sfx_buf[SFX_N];
static Uint32 sfx_len[SFX_N];
static int sfx_ready;

void sfx_init(void)
{
    if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "z4os-shell: 音效初始化失败: %s\n", SDL_GetError());
        return;
    }
    static const char *paths[SFX_N] = {
        "/apps/assets/sfx/move.wav",  "/apps/assets/sfx/crisp.wav",
        "/apps/assets/sfx/ok.wav",    "/apps/assets/sfx/back.wav",
    };
    SDL_AudioSpec spec;
    Uint8 *buf = NULL;
    Uint32 len = 0;
    if (!SDL_LoadWAV(paths[SFX_WARM], &spec, &buf, &len)) {
        fprintf(stderr, "z4os-shell: 音效文件缺失 move.wav\n");
        return;
    }
    sfx_dev = SDL_OpenAudioDevice(NULL, 0, &spec, NULL, 0);
    if (!sfx_dev) {
        fprintf(stderr, "z4os-shell: 音效设备打开失败: %s\n", SDL_GetError());
        SDL_FreeWAV(buf);
        return;
    }
    sfx_buf[SFX_WARM] = buf;
    sfx_len[SFX_WARM] = len;
    for (int i = SFX_CRISP; i < SFX_N; i++) {
        if (!SDL_LoadWAV(paths[i], &spec, &sfx_buf[i], &sfx_len[i])) sfx_len[i] = 0;
    }
    SDL_PauseAudioDevice(sfx_dev, 0);
    sfx_ready = 1;
    fprintf(stderr, "z4os-shell: 音效就绪（圆润 %u / 清脆 %u / 确认 %u / 返回 %u 字节）\n",
            (unsigned)sfx_len[SFX_WARM], (unsigned)sfx_len[SFX_CRISP],
            (unsigned)sfx_len[SFX_OK], (unsigned)sfx_len[SFX_BACK]);
}


void sfx_play(int id, Uint32 dedupe_ms)
{
    SettingsState *z4s_set = settings_state();
    static Uint32 last_ms[SFX_N];
    if (!sfx_ready || z4s_set->set_volume <= 0 || !z4s_set->set_sfx_on) return;   /* 设置→声音→按键音效 关闭则全静音 */
    if (id < 0 || id >= SFX_N || !sfx_buf[id] || !sfx_len[id]) return;
    Uint32 now = SDL_GetTicks();
    if (now - last_ms[id] < dedupe_ms) return;
    last_ms[id] = now;
    if (SDL_GetQueuedAudioSize(sfx_dev) > sfx_len[id]) return;
    SDL_QueueAudio(sfx_dev, sfx_buf[id], sfx_len[id]);
}


void sfx_move_play(void)
{
    sfx_play(sfx_len[SFX_CRISP] ? SFX_CRISP : SFX_WARM, 45);   /* 导航音效固定用清脆 */
}


void sfx_ok_play(void)   { sfx_play(SFX_OK, 80); }

void sfx_back_play(void) { sfx_play(SFX_BACK, 80); }



/* kind: 0=字符 1=Shift 2=退格 3=完成(提交) 4=空格 */


/* 普通层 */

/* Shift 层（大写 + 符号；键宽与普通层一致，几何不变） */

/* 标准键盘错位（单位：1 个字母键宽） */


