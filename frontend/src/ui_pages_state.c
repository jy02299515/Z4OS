/* ui_pages_state.c —— 页面/模态 UI 状态（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 大数组零初始化放 .bss；非零默认值首次访问时设置（about_n=-1、dirs_n=-1、rows_vis=2、power_arm=-1）。 */
#include "ui_pages_state.h"

static UiPagesState PS;

UiPagesState *ui_pages_state(void)
{
    static int inited;
    if (!inited) {
        inited = 1;
        PS.about_n = -1;
        PS.dirs_n = -1;
        PS.rows_vis = 2;
        PS.power_arm = -1;
        PS.rgb_focus_req = -1;
        PS.settings_focus_req = -1;
    }
    return &PS;
}
