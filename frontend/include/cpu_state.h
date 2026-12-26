/* cpu_state.h —— CPU 状态缓存（2026-12-17 从 app.c 全局收敛；cpu.c 持有实例） */
#ifndef CPU_STATE_H
#define CPU_STATE_H

#include <stdint.h>

typedef struct {
    int cpu_nominal_khz;    /* 系统侧标称频率（V22+），0=未知 */
    int cpu_temp_c;         /* 系统侧温度 */
    int cpu_sys_tier;       /* 系统实际档位 0=saver 1=stock 2=oc；-1=未知 */
    uint32_t cpu_refresh_at;/* 切档后延迟刷新时间点 */
    int cpu_oc_available;   /* platform.json cpu.oc_available：1=OC 第三档可用（AIS pwm-fan）；0/旧rootfs=仅两档 */
    int cpu_refresh_tries;  /* v104: 切档后等 platform.json 追上目标档的重读计数（OC 需 5-8s） */
} CpuState;

CpuState *cpu_state(void);

#endif
