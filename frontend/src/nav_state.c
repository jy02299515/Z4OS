/* nav_state.c —— 导航核心状态（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 实例初值与旧 app.c 定义一致：tab=0、所有 sel_*=0。 */
#include "nav_state.h"

static NavState NS = { 0, 0, 0, 0, 0, 0 };

NavState *nav_state(void) { return &NS; }
