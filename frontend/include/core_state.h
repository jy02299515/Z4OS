/* core_state.h —— 核心设置（copts）与核心选项 UI 状态（2026-12-17 从 app.c 全局收敛） */
#ifndef CORE_STATE_H
#define CORE_STATE_H

#ifndef MAX_COPT
#define MAX_COPT 512
#endif
#ifndef MAX_EMUS
#define MAX_EMUS 6
#endif

typedef struct {
    Copt copts[MAX_COPT];       /* 当前机种核心选项 */
    int  ncopts;
    char copts_index[32][1024]; /* 模拟器页每项：核心选项摘要 */
    int  copt_tot[32];
    int  copt_com[32];
    int  n_copt_sys;            /* 初值 -1（未扫描） */
    int  copt_vis[MAX_COPT];    /* 当前可见选项下标 */
    int  n_copt_vis;
    char common_keys[MAX_COPT][72];  /* 收敛项 key 列表 */
    int  n_common;              /* 初值 -1（未加载） */
    char core_sys[16];          /* 当前核心设置所属机种 */
    int  core_open, core_sel, core_top;
    int  core_lock;             /* A 选中后才允许改值，防误触 */
    int  core_view;             /* 0=通用设置 1=核心设置（全部选项） */
} CoreState;

CoreState *core_state(void);

#endif
