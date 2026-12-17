/* core_state.c —— 核心设置/选项 UI 状态（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 大数组零初始化放 .bss；非零默认值（n_copt_sys=-1、n_common=-1）首次访问时设置。 */
#define Z4OS_NO_COMPAT_MACROS   /* 直接访问结构体字段，不启用旧名兼容宏 */
#include "z4os.h"

static CoreState CS;

CoreState *core_state(void)
{
    static int inited;
    if (!inited) { inited = 1; CS.n_copt_sys = -1; CS.n_common = -1; }
    return &CS;
}
