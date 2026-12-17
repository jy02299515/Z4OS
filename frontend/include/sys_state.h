/* sys_state.h —— 电池/充电状态缓存（2026-12-17 从 app.c 全局收敛；sysfs.c 持有实例） */
#ifndef SYS_STATE_H
#define SYS_STATE_H

typedef struct {
    int battery;     /* 电量 0..100；-1=未知 */
    int charging;    /* 0/1 */
} SysState;

SysState *sys_state(void);

#endif
