/* library_state.c —— 游戏库/软件/图标扫描结果（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 注意：大数组必须零初始化（放 .bss）；若带初始值会整块进 .data，二进制会膨胀 11MB。
 * 非零默认值（softs_rom_was=-1）在首次访问时设置。 */
#include "z4os.h"

static LibraryState LS;

LibraryState *library_state(void)
{
    static int inited;
    if (!inited) { inited = 1; LS.softs_rom_was = -1; }
    return &LS;
}
