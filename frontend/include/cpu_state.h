/* cpu_state.h —— CPU 状态缓存（2026-12-17 从 app.c 全局收敛；cpu.c 持有实例） */
#ifndef CPU_STATE_H
#define CPU_STATE_H

#include <stdint.h>

typedef struct {
    int cpu_nominal_khz;    /* 系统侧标称频率（V22+），0=未知 */
    int cpu_temp_c;         /* 系统侧温度 */
    int cpu_sys_tier;       /* 系统实际档位 0/1/2；-1=未知 */
    uint32_t cpu_refresh_at;/* 切档后延迟刷新时间点 */
} CpuState;

CpuState *cpu_state(void);

#endif
