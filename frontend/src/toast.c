/* toast —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void toast_set(const char *s)
{
    toast_set_ms(s, 1200);
}


void toast_set_ms(const char *s, Uint32 ms)
{
    snprintf(toast, sizeof(toast), "%s", s);
    toast_until = SDL_GetTicks() + ms;
    dirty = 1;
}

/* 上次游戏的目标显示栈没起来（supervisor 写了 stack-error.json，不静默回落） */

