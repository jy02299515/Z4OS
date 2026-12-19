# 前端模块状态归属（2026-12-17）

> 背景：47+ 个 `.c` 按文件拆分，但状态曾集中在 `app.c` + `z4os.h`（约 184 个全局、168 个 `extern`），
> 模块边界更像"按文件分区的全局状态机"。本文件记录**渐进收敛**的规则、已迁走的状态、以及剩余清单。

## 规则

1. **状态归所属模块所有**：能 `static` 就 `static`，跨模块只通过 `include/proto_ui.h`（或模块头）里的 API 访问。
2. **纯逻辑放在无 SDL/无全局依赖的小模块**（`z4util.c`、`nav_logic.c`、`z4run_ring.c`），主机单测直接编译。
3. **跨线程状态**：只用 C11 原子（`atomic_int` 等）或互斥保护的快照；`volatile` 不算同步。
4. **渲染缓存**：各自模块持有 + LRU 淘汰；`color_apply()` 通过各模块的 `*_reset()` 统一清理，不再直接碰别人的数组。
5. `app.c` 只保留**跨模块共享的 UI/导航/输入/Wi-Fi 状态机**；新功能不要再往 `app.c` 加新全局，先放所属模块。

## 2026-12-17 已迁出 app.c 的状态（`z4os.h` extern 168 → 25，app.c 711 → 510 行）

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
| `tab, sel_game, sel_chip, sel_emu, sel_tile, sel_core` | `nav_state.c`（static `NavState`；`nav_state()` 返回指针） | 调用点用函数内局部指针 `NavState *z4s_nav = nav_state(); z4s_nav->tab`；**兼容宏已于 2026-12-19 全部删除** |
| `focus[], nfocus, focus_idx` | `NavState`（`nav_state.c`；`Focus` 数组进结构体） | 同用 `z4s_nav->focus` 等（兼容宏已删）；`R`/`Focus` 拆到 `include/z4types.h`（nav_state.h 引用）；`test_nav_state` 覆盖 focus 表默认/写入/与 tab·sel 不串扰 |
| `osk_open, osk_layer, osk_focus(text/focus_key), osk_text, osk_len, osk_purpose, osk_rect, osk_nkey` | `osk_state.c`（`OskState`；`OskState.focus_key` 避让 `focus` 宏） | `osk_state()`；`test_osk_state` 覆盖默认/写读/布局表 |
| `overlay, setting_lock, setting_lock_idx, setting_lock_rect, set_cat, set_brightness, set_volume, set_standby, set_cpu_mode, set_gamma_*, set_audio_out, set_rgb_mode, set_rgb_bright, set_sfx_style` | `settings_state.c`（`SettingsState`） | `settings_state()`；初值同旧 app.c |
| `about_*, dirs_*, sysinfo_open, input_test_open, files_open, viewer_open, emu_top, soft_top, g_rows_vis, power_open, power_arm, want_power_cancel, search_*, nidx, idx_labels` | `ui_pages_state.c`（`UiPagesState`） | `ui_pages_state()`（about_n/dirs_n=-1、rows_vis=2、power_arm=-1） |
| `toast, toast_until` | `toast.c`（`ToastState`） | `toast_state()`；调用点 `ToastState *z4s_toast = toast_state(); z4s_toast->text/until` |
| `cpu_nominal_khz, cpu_temp_c, cpu_sys_tier, cpu_refresh_at` | `cpu.c`（`CpuState`） | `cpu_state()`（cpu_sys_tier=-1） |
| `battery, charging` | `sysfs.c`（`SysState`） | `sys_state()`（battery=-1） |
| `copts, ncopts, core_sys, core_open/sel/top/lock/view, copts_index, copt_tot, copt_com, n_copt_sys, copt_vis, n_copt_vis, common_keys, n_common` | `core_state.c`（`CoreState`） | `core_state()`（n_copt_sys=-1、n_common=-1） |
| `games, ngames, filt, nfilt, softs, nsofts, softs_rom_was, glent, ngl, icc, nicc` | `library_state.c`（`LibraryState`） | `library_state()`（softs_rom_was=-1） |
| `zh_kkey/kval/vkey/vval, n_zh_k, n_zh_v, zh_loaded` | `i18n.c`（`I18nState`） | `i18n_state()` |
| `clut[3][256]` | `gfx.c`（static） | `gcl`/`clut_build` 内部；无外部引用 |
| `prewarm_done` | `render.c`（static `prewarm_n`） | `render_prewarm_done_ptr()`；调用点直接 `(*render_prewarm_done_ptr())`（兼容宏已删） |
| `wifi_aps/n/sel/top/open/scanning/scan_t0, wifi_ssid/ip/msg/state/signal/pending/status_t, wifi, net_wifi_on/net_ssh_on/net_pending/net_pending_until/net_hold_until/wifi_switch_on/net_state_t, wifi_connecting/conn_t0/poll_t0/conn_ssid/conn_pid` | `wifi_state.c`（`WifiState`；`wifi_ctx()`；原为避免撞 `wifi_state` 兼容宏而命名，宏已删） | 状态机 `wifi_conn_tick()` / `net_pending_tick()` 在 `wifi.c`（从 app.c 主循环逐行搬来）；app.c 只调这两句；`test_wifi_state` 覆盖默认/连接字段/列表独立 |

`color_apply()` 现在只做：算色 → `clut_build()` → 调 `text_cache_reset()/gfx_cache_reset()/cover_cache_reset()/theme_icons_reset()/render_bg_reset()`，不再直接遍历别人的缓存数组。

## 仍留在 `app.c` 的状态

**只剩应用运行时 / 常量表（有意保留，不是业务状态）**：

- 运行时：`win, ren, fonts, font_px, S, P, tick, g_focus_req*, g_lockrect_pending*, running, dirty, page_dirty, last_input, got_term*, ev_count/fr_count/it_count*, autolaunch_*（static）`
- 常量表：`TABS, SYS, ROMSYS, EMUS, RGB_FX_NAME, RGB_FX_KEY, STANDBY_MIN, CPU_MODE_NAME, GPU_DEV, DDR_DEV, POWERS, OSK_TAB, OSK_INDENT, OskKey 表`（`*` = app.c 内部 static）

> **WiFi/网络状态机（WifiConn）已收进 `wifi_state.c` + `wifi.c`（wifi_conn_tick / net_pending_tick）。**
> **兼容宏已全部删除（2026-12-19）**：`z4os.h` 不再有 `#ifndef Z4OS_NO_COMPAT_MACROS` 段；39 个文件 1503 处调用点改为函数内局部状态指针（`NavState *z4s_nav = nav_state(); z4s_nav->字段`），共 193 个指针声明；`Z4OS_NO_COMPAT_MACROS` 开关也移除。

## 构建卫生

- `Makefile` host 构建加 `-MMD -MP` + `-include build/*.d` 头文件依赖跟踪：改 `z4os.h`/结构体后自动重编受影响的 `.o`。
- **大状态 struct 必须零初始化**（放 `.bss`）：`LibraryState` 11MB、`CoreState` 447KB、`UiPagesState` 220KB 若带初始值会整块进 `.data` → 二进制从 470KB 涨到 12.2MB。非零默认值放在 `*_state()` 首次调用的 `inited` 分支里。
- STB 实现拆到 `src/stb_impl.c`（不包含 `z4os.h`，保持独立 TU；原先为避开兼容宏 `filt` 等撞名，宏已于 2026-12-19 删除）。

## 测试

```bash
make -C frontend test          # 主机单测：util/nav/json/ring
make -C frontend test SAN=1    # + ASan/UBSan（CI 跑这个）
```

CI `frontend.yml`：构建 → 警告门禁（>0 失败）→ ASan/UBSan 单测。


---

## 变更记录（2026-12-17）

本次「评审修复 + 状态归属重构」相关提交（`f55b4a3..6589924`）：

| 提交 | 内容 |
|---|---|
| `93beca7` | 粗体失效（`text_tex_b` 按 bold 设 style + `text_w_b` 度量）；shadow/grad/circle 缓存满后 LRU 淘汰销毁；清理 app.c 重复 tentative 全局；CI 警告门禁（>0 失败） |
| `794198f` | 纯逻辑主机单测 + ASan/UBSan CI；新增 `z4util.c`（shell 单引号转义/JSON 转义/路径）、`nav_logic.c`（几何寻焦/首页翻页/分页）、`z4run_ring.c`（音频环：整帧写入、原子化）；`launch.c`/`apps_scan.c`/`ui_files.c` 接入 |
| `60097c3` | README 补 `make test` / `make test SAN=1` 与 CI 门禁说明 |
| `70eaa5f` | `ui_files.c` 复制线程 data race（C11 原子 + mutex 进度快照、`fops_cancel` 原子化）；`z4run` 音频 `g_ar/g_aw/g_vol_pct` 原子化、统计原子化；`Platform.power/volume` 接 `platform.json`（by-path 缓冲 128） |
| `46149f8` | 状态归属第一批：text/cover/gfx/theme(iconcache LRU)/render/gamma/sfx/recent/favorites 收归各自模块；`color_apply` 只调 `*_reset()` |
| `17b3a30` | InputState → `input.c`（`input_pad_*`/`input_pollfds`/`input_vol_osd_*`） |
| `f7d91d4` | NavHandoff → `nav_handoff.c`（want_*/收藏翻页/焦点锁/网格首行/设置交接）；`nav()` 改返回 int（去 `nav_moved`） |
| `91474a7` | NavState 第一批：`tab/sel_*` → `nav_state.c` + 兼容宏；Makefile 加 `-MMD -MP` 头依赖 |
| `7a26401` | NavState 第二批：`focus[]/nfocus/focus_idx` → `NavState`；`R/Focus` 拆 `z4types.h` |
| `b96443c` | 状态归属收尾（除 WiFi）：Osk/Settings/UiPages/Toast/Cpu/Sys/Core/Library/I18n；`clut`→gfx、`prewarm_done`→render；`stb_impl.c` 独立 TU；大 struct 零初始化 `.bss`（修 12MB 体积）；`Z4OS_NO_COMPAT_MACROS` 开关；9 组单测 |
| `ba31dfa` | WifiConn：`wifi_state.c`（`WifiState`，访问器 `wifi_ctx()`）+ `wifi.c` 的 `wifi_conn_tick()` / `net_pending_tick()`（逐行等价）；app.c 只留调用 |
| `6589924` | `test_wifi_state` 用 RFC5737 文档 IP（避免 preflight 内网 IP 误报） |

**规模**：`z4os.h` extern 168 → **25**；`app.c` 711 → **510 行**；业务状态全部迁出 app.c（只剩运行时 + 常量表）。单测 9 组（util/nav/nav_handoff/nav_state/json/ring/osk_state/state_defaults/wifi_state），CI 跑 `make test SAN=1`。

**两条构建经验**：
- 大状态 struct 必须零初始化放 `.bss`（带初始值会整块进 `.data`：`LibraryState` 11MB 曾让 470KB 二进制变 12.2MB）；非零默认值放在 `*_state()` 首次访问时。
- 状态实现文件（`core_state.c`/`library_state.c`/`wifi_state.c`）直接访问字段；兼容宏与 `Z4OS_NO_COMPAT_MACROS` 开关已于 2026-12-19 移除；STB 实现在独立 `src/stb_impl.c`（不 include `z4os.h`）。


| `2026-12-19` | **兼容宏清零**：删除 `z4os.h` 末尾 124 个访问器宏 + `prewarm_done` 特殊宏；39 文件 1503 处改为函数内局部状态指针（193 个 `z4s_*` 声明）；移除 5 处 `Z4OS_NO_COMPAT_MACROS`；`z4run_ring` drop 统计改 `frames - i` + 多帧丢弃单测 |
