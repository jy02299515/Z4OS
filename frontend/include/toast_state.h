/* toast_state.h —— 提示条状态（2026-12-17 从 app.c 全局收敛；toast.c 持有实例） */
#ifndef TOAST_STATE_H
#define TOAST_STATE_H

#include <stdint.h>

typedef struct {
    char text[128];     /* 提示文本（空串=无） */
    uint32_t until;     /* 截止 tick */
} ToastState;

ToastState *toast_state(void);

#endif
