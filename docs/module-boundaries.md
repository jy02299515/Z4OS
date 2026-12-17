# 前端模块状态归属（2026-12-17）

> 背景：47+ 个 `.c` 按文件拆分，但状态曾集中在 `app.c` + `z4os.h`（约 184 个全局、168 个 `extern`），
> 模块边界更像"按文件分区的全局状态机"。本文件记录**渐进收敛**的规则、已迁走的状态、以及剩余清单。

## 规则

1. **状态归所属模块所有**：能 `static` 就 `static`，跨模块只通过 `include/proto_ui.h`（或模块头）里的 API 访问。
2. **纯逻辑放在无 SDL/无全局依赖的小模块**（`z4util.c`、`nav_logic.c`、`z4run_ring.c`），主机单测直接编译。
3. **跨线程状态**：只用 C11 原子（`atomic_int` 等）或互斥保护的快照；`volatile` 不算同步。
4. **渲染缓存**：各自模块持有 + LRU 淘汰；`color_apply()` 通过各模块的 `*_reset()` 统一清理，不再直接碰别人的数组。
5. `app.c` 只保留**跨模块共享的 UI/导航/输入/Wi-Fi 状态机**；新功能不要再往 `app.c` 加新全局，先放所属模块。

## 2026-12-17 已迁出 app.c 的状态（`z4os.h` extern 168 → 117，app.c 711 → 647 行）

| 状态（原 app.c 全局） | 新归属 | 对外 API |
|---|---|---|
| `texc, ntex, g_text_ms, g_text_miss` | `text.c`（static） | `text_cache_reset()`, `text_cache_count()`, `text_cache_stats()` |
| `covc, ncov, g_pool, g_npool` | `cover.c`（static） | `cover_cache_reset()`, `cover_cache_count()` |
| `cards, ncards, shtex, nshtex, circs, ncircs, grads, ngrads, gam_r/g/b, sw_bright, g_card_ms, g_card_miss, g_shadow_ms` | `gfx.c`（static） | `gfx_cache_reset()`(内部), `gfx_card_count()`, `gfx_stats()` |
| `iconcache, nicons` | `theme.c`（static） | `theme_icons_reset()`；**顺带修复图标缓存满 16 后的纹理泄漏（LRU）** |
| `bgtex, page_tex, g_prewarm, g_present_ms, g_hud_ms, g_pagecopy_ms` | `render.c`（static） | `render_bg_reset()`, `render_metrics()`；指标汇总走 `gfx_stats(&GfxStats)` |
| `gfd, g_crtc, g_lut_prop, g_lut_size` | `gamma.c`（static） | 无（仅 gamma.c 内部使用） |
| `sfx_dev, sfx_buf, sfx_len, sfx_ready` | `sfx.c`（static） | 无（仅 sfx.c 内部使用） |
| `recent_rom, nrecent` | `recent.c`（static） | `recent_count()`, `recent_at(i)` |
| `favs, nfav` | `favorites.c`（static） | `fav_count()`（写入仍走 `fav_find`/`fav_toggle_focused` 等原有 API） |
| `pad_fd, pwr_fd, vol_fd, pad_raw, pad_ax, pwr_down_at, vol_osd_until` | `input.c`（static） | `input_pad_ready()`, `input_pad_raw(code)`, `input_pad_ax(i)`, `input_pad_reset()`, `input_pollfds(pfds,npfd,max)`, `input_vol_osd_show(ms)`, `input_vol_osd_expired()` |
| `want_{game,chip,emu,soft}_focus, cat_focus_req, set_first_focus, home_fav_page, want_fav_focus, focus_locked_by_page, g_fr, nav_moved` | `nav_handoff.c`（static；原 app.c → 独立交接状态模块） | `nav_want_set/get/take(NAV_WANT_*)`, `nav_fav_page_set/get`, `nav_fav_focus_set/get/take`, `nav_page_lock_set/get`, `nav_grid_first_set/get`, `nav_cat_req_set/get/take`, `nav_set_first_focus_set/get`；**`nav()` 改为返回 int（1=移动了）**，`nav_moved` 全局移除 |
| `tab, sel_game, sel_chip, sel_emu, sel_tile, sel_core` | `nav_state.c`（static `NavState`；`nav_state()` 返回指针） | 旧调用点经 `z4os.h` 末尾兼容宏 `#define tab (nav_state()->tab)` 等零改动继续用；新代码写 `nav_state()->tab`。`ui_files.c` 的局部 `R tab` 改名 `tab_r` 避让 |
| `focus[], nfocus, focus_idx` | `NavState`（`nav_state.c`；`Focus` 数组进结构体） | `z4os.h` 末尾宏 `#define focus (nav_state()->focus)` 等；`R`/`Focus` 拆到 `include/z4types.h`（nav_state.h 引用）；`test_nav_state` 覆盖 focus 表默认/写入/与 tab·sel 不串扰 |

`color_apply()` 现在只做：算色 → `clut_build()` → 调 `text_cache_reset()/gfx_cache_reset()/cover_cache_reset()/theme_icons_reset()/render_bg_reset()`，不再直接遍历别人的缓存数组。

## 仍留在 `app.c` 的状态（跨模块共享，下一批目标）

> 导航核心（`tab/sel_*/focus[]/nfocus/focus_idx`）与交接旗标已全部迁出；以下按优先级继续。

| 领域 | 代表变量 | 跨模块用户 | 下一步建议 |
|---|---|---|---|
| Wi-Fi 连接状态机 | `wifi_connecting, wifi_conn_*, wifi_poll_t0, wifi_state, wifi_signal` | wifi.c + app.c 主循环 + ui_wifi | 抽 `WifiConn` 给 `wifi.c`，app.c 调 `wifi_tick()` |
| 输入法 | `osk_*` | osk/input/nav/render/ui_* | `OskState` 收进 `osk.c` |
| 关于/目录/文件/查看器/设置浮层 | `about_*, dirs_*, files_*, viewer_*, core_*, set_*` | 各 ui_*.c + nav | 每个页面一个 state struct，nav 只通过页面 API 询问边界 |
| 游戏库/软件/模拟器/核心列表 | `games[], nfilt, softs[], copts[], glent[], EMUS[]` | scan/ui/nav/action | 扫描结果结构体化，保持只读视图给 UI |

> 这些是**共享 UI 状态**，迁移需要同时改多个 UI 文件；按"一次一个领域 + 冒烟截图 + SAN 单测"的节奏做，
> 不再一次性大改。纯逻辑（寻焦/翻页/分页/转义/环形缓冲）已经先抽出去并有测试兜底。

## 构建卫生

- `Makefile` host 构建加 `-MMD -MP` + `-include build/*.d` 头文件依赖跟踪：改 `z4os.h`/结构体后自动重编受影响的 `.o`（此前改头文件会出现旧 `.o` 链接失败/行为陈旧，本轮已踩到）。

## 测试

```bash
make -C frontend test          # 主机单测：util/nav/json/ring
make -C frontend test SAN=1    # + ASan/UBSan（CI 跑这个）
```

CI `frontend.yml`：构建 → 警告门禁（>0 失败）→ ASan/UBSan 单测。
