# Z4OS v0.3.0（短版 Release Notes）

> 2026-12-17 · 评审修复 + 状态架构重构 + 完整版发行仓库（含模拟器）

## 中文

v0.3.0 是 v0.2.4 之后的一次大整理（改动不小，建议完整升级）：

### 修复与安全
- **粗体终于生效**：`text_tex_b()` 按 `bold` 设 `TTF_STYLE_BOLD`，并用 `text_w_b()` 度量（之前所有"粗体标题"实际是普通字）
- **纹理缓存泄漏**：shadow(64) / grad(8) / circle(16) / 图标缓存(16) 满后改 LRU 淘汰并销毁 —— 长跑不再缓慢涨显存
- **启动脚本/JSON 转义**：ROM 路径统一 `zu_sh_quote()`（单引号 + `'\''`）与 `zu_json_escape()`，路径带 `$()`、反引号、双引号不再破坏 `launch.sh`/`launch.json`；缓冲加大 + 截断上界检查
- **文件复制线程 data race**：worker 不再裸写 UI 状态；进度改互斥快照、完成/取消/结果改 C11 原子；`fops_cancel` 原子化
- **音频环边界**：先确认两个槽位再写整帧（不再出现半帧/声道错位）；`g_ar/g_aw/g_vol_pct` 及统计原子化（acquire/release）；欠载保持缩放后样本
- **电源/音量键**：从 `platform.json` 的 `input.power/volume` 读取（不再硬编码 event0/event2）；缓冲放大到 128 以支持 by-path 稳定软链
- 收藏分页（4 页点）、上限 20（4:3）/24（16:9）、"收藏已满"提示（v0.2.4 后合入）

### 架构与工程
- **状态归属**：`z4os.h` extern 168 → 25、`app.c` 711 → 510 行；业务状态全部归模块（NavState / NavHandoff / OskState / Input / Settings / UiPages / Core / Library / I18n / Toast / Cpu / Sys / WifiState / 各缓存模块），`nav()` 改返回 int，`color_apply()` 只调各模块 `*_reset()`
- **Makefile 头依赖**：加 `-MMD -MP`，改头文件自动重编受影响 `.o`
- **CI**：警告数 >0 直接失败；新增 9 组主机单测（`make -C frontend test` / `SAN=1`：util/nav/nav_handoff/nav_state/json/ring/osk_state/state_defaults/wifi_state）+ ASan/UBSan 步骤

### 完整版发行仓库（含模拟器）
- 新增 **[Z4OS-Full](https://github.com/jy02299515/Z4OS-Full)**：包含 `/apps` 应用区（前端 v0.3.0、**PPSSPP、ARMSX2 3.0.3、Dolphin、DSperate、Ruffle、Ren'Py、KrKr2、ONScripter、PortMaster**，以及 **Azahar / Flycast / Ymir 的 AppImage**、libretro 核心、libs/assets/fonts/tools）
- `Z4OS-Full/legal/`：完整第三方清单（`COMPONENT-MANIFEST.tsv`）、`THIRD-PARTY-NOTICES.md`、许可证全文（`licenses/`）、对应源码/补丁说明与 `SOURCE-OFFER.md`
- **PS2 整合**：只保留一个 `/apps/emulators/ps2/`（ARMSX2 3.0.3 + malisx2 0.7.0 + Vulkan loader 1.3.274）；删除旧 `ps2-303/`、`malisx2/0.6.1`、旧 `run.sh` 备份
- 三个 AppImage 从 ROM 卡 `/media/roms/apps` 移入 `/apps/emulators/apps/`，`run.sh` 改路径 —— 换空卡也能用 3DS / DC / SS
- **仍不含**：ROM / BIOS / 游戏封面 / 用户存档；Mali 用户态驱动与厂商固件为专有，不在仓库；**FBNeo / Genesis Plus GX / Snes9x 等 non-commercial 核心仅限非商业使用**
- "其他 → 关于" 页协议与声明已更新（v0.3.0 文案读 `/apps/assets/legal/about.txt`，含完整版仓库 / GPL / 非商业 / 商标 / 素材声明）

升级方式：源码仓 `git pull` 到 `v0.3.0`；完整版请用 `Z4OS-Full`（或重新刷测试镜像，镜像内 `/apps` 同步到本次状态）。

## English

v0.3.0 (2026-12-17) — review fixes, state-ownership refactor, and a full distribution repo:

- **Bold text fixed** (`TTF_STYLE_BOLD` + bold metrics); **texture caches** (shadow/grad/circle/icons) now evict LRU instead of leaking past their caps
- **Launch shell/JSON escaping** for ROM paths (single-quote + JSON escape, bounded buffers); **file-copy thread** data races fixed with C11 atomics + mutex snapshot; **audio ring** writes whole frames only, acquire/release atomics, proper drop/underrun handling; **power/volume keys** now read `platform.json input.power/volume`
- **Architecture**: business state moved from `app.c` globals into per-module state objects (`z4os.h` externs 168 → 25, `app.c` 711 → 510 lines); Makefile header dependency tracking; CI warning gate + 9 host unit-test groups with ASan/UBSan
- **Full repo [Z4OS-Full](https://github.com/jy02299515/Z4OS-Full)**: includes `/apps` (PPSSPP, ARMSX2 3.0.3, Dolphin, DSperate, Ruffle, Ren'Py, KrKr2, ONScripter, PortMaster, Azahar/Flycast/Ymir AppImages, libretro cores, libs/assets/fonts/tools), with `legal/` (component manifest, notices, license texts, source notes / written offer)
- **PS2 cleanup**: single `/apps/emulators/ps2/` (ARMSX2 3.0.3 + malisx2 0.7.0 + Vulkan loader); removed `ps2-303/`, `malisx2/0.6.1`, old launcher backups. 3DS/DC/SS AppImages moved from the ROM card into `/apps/emulators/apps/` (launchers updated) so they work on an empty card
- Still **no ROMs/BIOS/covers/saves**; Mali user-space driver & vendor firmware are proprietary and not in the repos; **non-commercial cores (FBNeo / Genesis Plus GX / Snes9x) are for non-commercial use only**
- "Others → About" license/notice text updated
