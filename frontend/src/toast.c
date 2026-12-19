/* toast —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "toast_state.h"

void toast_set(const char *s)
{
    toast_set_ms(s, 1200);
}


void toast_set_ms(const char *s, Uint32 ms)
{
    ToastState *z4s_toast = toast_state();
    snprintf(z4s_toast->text, sizeof(z4s_toast->text), "%s", s);
    z4s_toast->until = SDL_GetTicks() + ms;
    dirty = 1;
}

/* 上次游戏的目标显示栈没起来（supervisor 写了 stack-error.json，不静默回落） */


/* ---- 提示状态归属（原 app.c 的 toast / toast_until → toast.c 私有） ---- */
static ToastState TS = { "", 0 };
ToastState *toast_state(void) { return &TS; }
