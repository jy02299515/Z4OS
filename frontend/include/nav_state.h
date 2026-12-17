/* nav_state.h —— 导航核心状态（2026-12-17 从 app.c 全局收敛第一批：tab + sel_*）
 *
 * 归属：nav_state.c 持有唯一实例（static），跨模块经 nav_state() 访问。
 * 迁移期兼容：z4os.h 末尾用宏把旧名 tab / sel_* 映射到 nav_state()->字段，
 * 所以旧调用点无需一次性改写；新代码请直接写 nav_state()->tab 或后续 accessor。
 * 下一批：focus[] / nfocus / focus_idx 也收进本结构（名字最多，单独一批）。
 */
#ifndef NAV_STATE_H
#define NAV_STATE_H

typedef struct {
    int tab;          /* 当前页 0..4 */
    int sel_game;     /* 游戏页/首页选中的游戏下标 */
    int sel_chip;     /* 机种筛选条下标 */
    int sel_emu;      /* 模拟器页/核心列表选中项 */
    int sel_tile;     /* 软件页选中项 */
    int sel_core;     /* 核心设置窗口选中项 */
} NavState;

/* 唯一实例（nav_state.c 内 static）；返回可读写指针。 */
NavState *nav_state(void);

#endif
