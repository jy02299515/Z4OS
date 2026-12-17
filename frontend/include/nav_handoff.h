/* nav_handoff.h —— 导航"请求/交接"状态（2026-12-17 从 app.c 全局收敛）
 *
 * 语义：页面渲染 / 输入处理写入"下一帧希望焦点落到哪里"，nav 或目标页面消费并清零。
 * 这些不是导航核心（focus[]/focus_idx/tab/sel_* 仍暂留 app.c），只是跨模块的交接旗标：
 *   want_{game,chip,emu,soft}_focus  —— 切页/过滤/滚动后请求焦点
 *   fav_page / fav_focus             —— 首页收藏翻页与翻页后焦点（首/末项）
 *   page_lock                        —— 本帧焦点已被页面按页锁定，render 不要按 act/idx 还原
 *   grid_first                       —— 游戏网格首行（g_fr）
 *   cat_req / set_first_focus        —— 设置浮层：打开时焦点落到分类 / 每分类第一项
 * 纯整数状态、无 SDL 依赖（可主机单测）。
 */
#ifndef NAV_HANDOFF_H
#define NAV_HANDOFF_H

enum { NAV_WANT_GAME = 0, NAV_WANT_CHIP, NAV_WANT_EMU, NAV_WANT_SOFT, NAV_WANT_COUNT };

void nav_want_set(int kind, int idx);       /* idx >= 0 请求焦点；-1 取消 */
int  nav_want_get(int kind);
int  nav_want_take(int kind);               /* 读取并清为 -1 */

void nav_fav_page_set(int page);
int  nav_fav_page_get(void);
void nav_fav_focus_set(int v);              /* >=0 请求；0=首项 1=末项；-1 无 */
int  nav_fav_focus_get(void);
int  nav_fav_focus_take(void);

void nav_page_lock_set(int v);
int  nav_page_lock_get(void);

void nav_grid_first_set(int row);
int  nav_grid_first_get(void);

void nav_cat_req_set(int v);
int  nav_cat_req_get(void);
int  nav_cat_req_take(void);

void nav_set_first_focus_set(int v);
int  nav_set_first_focus_get(void);

#endif
