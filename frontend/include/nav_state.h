/* nav_state.h —— 导航核心状态（2026-12-17 从 app.c 全局收敛）
 *
 * 归属：nav_state.c 持有唯一实例（static），跨模块经 nav_state() 访问。
 *   - tab / sel_*：当前页与各页选中项（第一批）
 *   - focus[] / nfocus / focus_idx：每帧渲染注册的焦点表与当前焦点（第二批，2026-12-17）
 * 迁移期兼容：z4os.h 末尾用宏把旧名 tab / sel_* / focus / nfocus / focus_idx 映射到
 * nav_state()->字段，旧调用点无需一次性改写；新代码请直接写 nav_state()->...。
 */
#ifndef NAV_STATE_H
#define NAV_STATE_H

#include "z4types.h"

#ifndef MAX_FOCUS
#define MAX_FOCUS 64
#endif

typedef struct {
    int tab;          /* 当前页 0..4 */
    int sel_game;     /* 游戏页/首页选中的游戏下标 */
    int sel_chip;     /* 机种筛选条下标 */
    int sel_emu;      /* 模拟器页/核心列表选中项 */
    int sel_tile;     /* 软件页选中项 */
    int sel_core;     /* 核心设置窗口选中项 */
    Focus focus[MAX_FOCUS];   /* 本帧渲染注册的焦点项（每帧 focus_reset 后重新 reg） */
    int nfocus;       /* 当前已注册焦点数 0..MAX_FOCUS */
    int focus_idx;    /* 当前焦点在 focus[] 中的下标 */
} NavState;

/* 唯一实例（nav_state.c 内 static）；返回可读写指针。 */
NavState *nav_state(void);

#endif
