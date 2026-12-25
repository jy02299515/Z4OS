/* ui_pages_state.h —— 页面/模态 UI 状态（2026-12-17 从 app.c 全局收敛）
 * 含：about / dirs 内容与滚动、sysinfo、按键测试、文件管理、查看器、模拟器/软件首行、网格行数、
 * 电源菜单、搜索词与首字索引表。
 * 2026-12-19：迁移期兼容宏已删除；调用点用 UiPagesState *z4s_ui = ui_pages_state(); z4s_ui->...。 */
#ifndef UI_PAGES_STATE_H
#define UI_PAGES_STATE_H

#include "z4types.h"

#ifndef ABOUT_MAX
#define ABOUT_MAX 240
#endif
#ifndef MAX_GAMES
#define MAX_GAMES 65536
#endif

typedef struct {
    int  about_open, about_top, about_n;      /* about_n 初值 -1 = 未加载 */
    char about_lines[ABOUT_MAX][128];
    int  dirs_open, dirs_top, dirs_n;         /* dirs_n 初值 -1 = 未加载 */
    char dirs_lines[200][128];
    int  sysinfo_open;
    int  input_test_open;
    int  files_open;
    int  viewer_open;
    int  emu_top, soft_top;                   /* 模拟器页 / 软件页首行 */
    int  rows_vis;                            /* 网格可见行数（原 g_rows_vis，初值 2） */
    int  power_open, power_arm, want_power_cancel;  /* 电源菜单状态 */
    int  cardinit_open, cardinit_sel;        /* 新 TF 卡确认框（2026-12-24）：sel 0=创建 1=不用 */
    int  rgb_open, rgb_focus_req;            /* RGB 设置子页；rgb_focus_req 打开时先落到第0行 */
    int  settings_focus_req;                 /* 从 RGB 子页返回时聚焦的设置行 act（-1=无） */
    char search_str[32];
    int  search_open;
    int  nidx;
    char idx_labels[24][8];                   /* 首字索引标签 */
} UiPagesState;

UiPagesState *ui_pages_state(void);

#endif
