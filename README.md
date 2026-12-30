# Z4OS

[![system-ci](https://github.com/jy02299515/Z4OS/actions/workflows/ci.yml/badge.svg)](https://github.com/jy02299515/Z4OS/actions/workflows/ci.yml)
[![frontend-build](https://github.com/jy02299515/Z4OS/actions/workflows/frontend.yml/badge.svg)](https://github.com/jy02299515/Z4OS/actions/workflows/frontend.yml)
[![license](https://img.shields.io/github/license/jy02299515/Z4OS.svg)](LICENSE)
[![release](https://img.shields.io/github/v/release/jy02299515/Z4OS.svg)](https://github.com/jy02299515/Z4OS/releases)

面向 **RK3562** 掌机的轻量开源 Linux 系统，基于**极简 Sway/Wayland 会话**：系统镜像 + 手柄优先前端 + libretro 宿主 + 设备脚本。
A lightweight open-source Linux handheld system for **RK3562** devices built around a **minimal Sway/Wayland session**: image, gamepad-first frontend, libretro host and device scripts.

> **最新发布 / Latest：[v0.4.5](https://github.com/jy02299515/Z4OS/releases/tag/v0.4.5)**（2026-12-31）
> [发布说明 / Release notes](docs/release-notes-v0.4.5-short.md) · [更新日志 / Changelog](docs/changelog.md) · [全部发布 / Releases](https://github.com/jy02299515/Z4OS/releases)

![Home](docs/images/home.png)
![Games](docs/images/games.png)
![Settings](docs/images/settings.png)
![Core settings (FBNeo)](docs/images/coreopts.png)
![About](docs/images/about.png)

> 截图使用演示 ROM（`Z4OS_ROM_ROOT`）与项目原创占位封面；仓库不包含商业游戏素材。

## 中文


### 支持状态

| 机型 | 屏幕 | v0.4.5 |
|---|---|---|
| **Pocket AIS** | 1024×768 | ✅ 已真机验证/部署 |
| **NGP45H** | 1024×768 | ✅ v0.4.5 已部署/验证（About/Home）；完整镜像 TF 卡首启通过；**用户实机 Wii《星之卡比 Wii》/ NGC《塞尔达传说 黄昏公主》可玩**（2026-12-31） |
| **XF55H**（工程机） | 1280×720，旋转 90° | ✅ v0.4.5 已部署/验证（About/Home；无 Wii/NGC 游戏）；整卡镜像未做发布级验证，**勿按本版指南刷 XF55H** |

### v0.4.5 亮点
- **机种栏重排 + NGC 独立机种/目录**：机种顺序 **全部→PSP→PS1→PS2→FC→SFC→GB→GBC→GBA→NDS→3DS→N64→NGC→WII→MD→SS→DC→街机→Flash→RPGMK→ONS→KRKR→RENPY→WOLF→Ports**；NGC 独立机种（`ngc/`，兼容 `gamecube/`、`gc/`），WII 保持 `wii/`；两者共用 Dolphin，新增 `ngc.conf`；J2ME 先不做。
- **Wii/GC Dolphin 配置自动 seed + 直读自制手柄**：Dolphin evdev 直读 `retrogame_joypad`（彻底移除 gptokeyb；正确设备名 retro+game，控件名需反引号）；统一 `Sideways Wiimote=True`；`GFX.ini` 4:3（`AspectRatio=2`/`Crop=False`）+ `VISkip=True`（用户确认不闪更流畅保留）；`run.sh` 每次启动从 `apps/emulators/wii/config/` seed `WiimoteNew/GCPadNew/GFX`，按屏自适应 4:3/宽屏；NGC 路径→`SIDevice0=6`（GCPad1）、Wii→0；GCPadNew 标准 GC 映射。
- **真实 GC 验证通过**：用户提供真实《塞尔达传说 黄昏公主》ISO（1,053,171,712B）放 `ngc/`，从 UI 启动 `SIDevice0=6`、GCPadNew 生效，用户按 A 进 “Choose a Quest Log” 并确认按键没问题；慢但可玩（用户接受，不做性能 hack）。《水晶防线R2》统一横握可玩；Wii《卡比》全键通过、4:3 铺满、标题不闪、SELECT+START 正常回 Home（“重进”为 autolaunch 测试残留 env，非产品 bug）。
- **多碟游戏启动 4s 大字提示**：进入多碟游戏约 0.5s 后由全局 OSD 弹一次 **720×128 圆角提示卡**（标题 26px、快捷键行 22px，中英随系统语言），显示“多碟游戏 / SELECT + R1 打开换盘列表”，**4 秒自动消失**；仅 `num_images≥2` 弹一次，单碟/无 Disk Control/OSD 不可用（kmsdrm）不弹；`Z4RUN_NO_DISC_HINT=1` 可关。
- **SELECT+R1/L1 弹换盘列表选盘**：暂停游戏 + 居中列表显示核心真实盘名（ext Disk Control env 57/58 `get_image_label`，如 生化危机 2 A/B、Final Fantasy VIII Disc 1..4）；当前盘标“· 当前”，默认高亮下一张；`↑↓/L1/R1` 选、`A` 确认、`B` 取消；确认后按原顺序 `Eject(true)→set_image_index→Eject(false)` 恢复音频/模拟，取消不切盘；**OSD 不可用（kmsdrm）回退旧的直接下一张/上一张**；不做自动检测。AIS `.203` RE2 实测：4s 大提示（`v043-verify/AIS/hint4s-h1.png`）→ SELECT+R1 列表（`discmenu-hotkey.png`）→ A 确认切 Disc B（`swap 0→1`，`SLPS_01511`，18.4fps 继续）、B 取消不切、单碟《恶魔城》不弹。
- **游戏页排序修正**：机种顺序优先（沿用左侧机种栏 `SYS[]`：DC→FC→GB→…→Ports，机种栏本身未重排）；每个机种内按名称首字母排序——**数字 0-9 在前、英文 A-Z 忽略大小写、中文按拼音首字母**（沿用既有 `PY_INIT`），同首字母按整名首字母序列细分（如 超级魂斗罗 `cjhdl` 在 超级马里奥兄弟 `cjmlaxd` 之前），标点/★/《》跳过，表外汉字/假名排字母后；Ports 也并入排序（排最后机种）。旧版是 UTF-8 码位序（三国志→三目童子→…→兔宝宝）。新增 `game_sort.c` 与单测。**系统镜像不变（v105），只更新前端/ apps。**
- **全局 OSD 在独立模拟器不显示（设备配置，无代码回归）**：全局 OSD 仅在 **sway** 栈启用；AIS/NGP 的 `frontend.mode` 曾被留在 kmsdrm（NGP 为 supervisor 自动回退遗留）。已切回 **sway/wayland**，三台 PPSSPP 中音量 OSD 实测显示（AIS 41%、NGP 42%、XF 42%）；**kmsdrm 下独立模拟器无全局 OSD，若再被回退会复发**。此项是设备配置修复、不在仓库代码 diff 中。
- **摇杆回零不稳定/游戏轻微飘（系统 inputnorm）**：系统侧把虚拟 uinput 的 **fuzz/flat 54→0**（`z4os-inputnorm.c`；用户态 216 径向死区保留、正负对称），新 `/usr/bin/z4os-inputnorm` MD5 `0e934366…`（旧 `344da836…`）。AIS 运行新二进制后用户实拨左右摇杆松手，两次采样四轴均为 0；**本版新 rootfs/镜像已含该修复**，NGP/XF 的 inputnorm 更新状态以发布说明为准。
- **核心设置多词值 + FBNeo 标准化**：完整值表以 `\x1f` 保存含逗号的完整值，`Copt.cur` 32→64，非法值回退默认并只重存修复项；`[fbneo]` 核心设置 30→**19 项**（17 通用 + 2 NeoGeo；移除 1941 专属动态 DIP，旧覆盖自动清理），**保留 UNIBIOS**，NeoGeo 模式可切 DIPSWITCH/UNIBIOS。
- **开机/返回焦点错位修复**：预热恢复 focus、切页焦点重置、坏快照回滚干净首页第一项、Home 最近行全库下标启动修复；AIS 坏快照→启动 mslug2→退出/返回/再启动多次验证。
- **新冒险者封面占位池 + README 新截图**：用户自制 20 张（`adventurer2-01..20.png`，hash `0950e749…`）替换旧池，真实封面优先、旧备份不入包；`apps-payload.txt` 同步（4040 成员）；README 5 张演示 ROM（`Z4OS_ROM_ROOT`）新截图，新增 FBNeo 核心设置图，无商业封面。

- **CPU 档位持久 / 首局性能 / AIS 超频 2.2GHz（v0.4.1 补丁）**：v101–v103 修复关机/重启把档位复位、切档 governor race、首次进游戏 CPLL fallback 降频（stock 默认 performance，saver schedutil）；AIS 有 pwm-fan 才显示**“超频 2.2GHz”第三档**（vdd1300mV/等效约2.10–2.15GHz、持久化、flock串行化），NGP/XF 仍两档；**单核/游戏负载约62.8°C无限频，4核满载75°C限频为已知上界**（低电不自动降档）。
- **轻量极简 Sway/Wayland 会话（核心亮点）**：不做厚重桌面、不依赖 Electron；只运行裁剪后的 Sway kiosk 会话，五页手柄优先前端（首页/游戏/软件/模拟器/其他）、z4run、独立模拟器与常驻 OSD 都是同一会话内客户端；KMSDRM 仍可选回退。v0.3.9 起的语言自动重启、设置模式1、RGB 三颜色/AIS三档亮度、返回焦点等全部保留。
- **多碟 `.m3u` + 手动换盘**：扫描归并 m3u 并隐藏被引用分盘；z4run 接 libretro Disk Control，**SELECT+R1 下一张 / SELECT+L1 上一张**；AIS RE2 A↔B 实测。当前不自动换盘；多轨 cue 独立 TrackNN.bin、嵌套 m3u 目录未处理。
- **FBNeo CPU 速度 / GB·GBC 长选项列表**：修复 FBNeo CPU 速度在88%后截断回绕；选项容量扩至约104项/560值长调色板，FBNeo 150%、GB 宝可梦红长调色板实测；修改核心选项后需重启游戏生效。
- **gamelist 自动补全 + 封面换新自动失效**：每个核心扫描后只追加缺失条目（已有中文名/图片/注释保留，删除 ROM 不自动删旧条，改名不覆盖）；同名换封面因 mtime+size 参与缓存键自动重建，无需手清缓存，需重开/重启 UI 生效。
- **充电/摇杆硬件体验**：充电顶栏电池内蓝色横向闪电（非充电仍四格）；前端与系统三脚本按 **`current_now` 符号**判充电（stale status/ac 不再带偏）；AIS 摇杆统一 **216/1800≈12% scaled radial 死区**，对齐 NGP driver。
- **风扇独立设置（AIS only）**：设置左侧新增“风扇”分类（NGP/XF `present:false` 隐藏，NGP 真机已验）；模式自动/关闭/手动、仅手动显示转速条，**50–100%**（50空条/100满条，轨道不变）→ PWM 100–200；系统 v100 启用 pwm-fan 驱动、开机不冲满转、AIS DTS 最高档255→200、`z4os-fan` 接口/服务/持久化。
- **设备支持**：**AIS `.203`** 已部署 v0.4.5 UI（`e4f82980…`/528,048B）并实测机种重排/NGC 独立入口、Wii 全键与真实 NGC《黄昏公主》通过、4:3+VISkip+seed；**NGP `.156`** 已补部署 v0.4.5 并实测完整镜像 TF 卡首启（UI e4f82980/About 0.4.5/Home/配置 seed、4:3；用户 2026-12-31 实机 Wii《星之卡比 Wii》与 NGC《黄昏公主》可玩）；**XF55H `.171`** 已补部署 v0.4.5（UI e4f82980/About 0.4.5/Home/配置 seed、XF Auto；仍无 Wii/NGC 游戏，未做游戏实机）；三台系统均为 v105（inputnorm `0e934366`）；**XF55H 整卡镜像未做发布级验证，勿按本版指南刷 XF55H**。


### 开发

只需 Docker Engine，即可在主机编译前端并运行普通单测与 ASan/UBSan 单测（不需要真机/sysroot）：

```bash
./docker/dev/run.sh
```

交叉编译（`Z4OS_BUILDROOT`）、镜像打包、设备部署（`frontend/tools/deploy-ui.sh`）、smoke/截图/像素门禁的完整说明见 **[docs/build-and-deploy.md](docs/build-and-deploy.md)**；容器自定义命令见 [docker/dev/README.md](docker/dev/README.md)。改动要求 `-Wall -Wextra` **0 警告**，并跑通 `make -C frontend test` 与 `SAN=1`；贡献约定见 [CONTRIBUTING.md](CONTRIBUTING.md)。

### 文档与目录

| 文档 | 内容 |
|---|---|
| [docs/architecture.md](docs/architecture.md) / [module-boundaries.md](docs/module-boundaries.md) | 架构与模块边界 |
| [docs/display-stack.md](docs/display-stack.md) | Sway/KMS 显示栈与同会话流转 |
| [docs/ui-spec.md](docs/ui-spec.md) | 手柄优先 UI 规格 |
| [docs/z4run.md](docs/z4run.md) | libretro 宿主与核心选项/旋转 |
| [docs/build-and-deploy.md](docs/build-and-deploy.md) | 构建、部署、测试 |
| [docs/roadmap.md](docs/roadmap.md) / [changelog.md](docs/changelog.md) | 路线图与逐版变更 |
| [tools/release/README.md](tools/release/README.md) | apps/镜像打包与校验 |
| [legal/](legal/) | 第三方声明、组件清单、许可全文、源码提供方式 |

主要目录：`frontend/`（z4os-ui、z4run、assets、tests）、`system/`（buildroot-external、board、patches、overlay、device、scripts）、`tools/`（emmc-install、launchers、emulators、release）、`docker/`、`docs/`、`legal/`。

### 许可

- 本项目代码与原创素材：**GPL-3.0**（[LICENSE](LICENSE)）；内核/u-boot 补丁：GPL-2.0/GPL-2.0+（见 `LICENSES/`）。
- 第三方组件、字体、non-commercial 核心与专有二进制说明：[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)、[legal/THIRD-PARTY-NOTICES.md](legal/THIRD-PARTY-NOTICES.md)、[legal/SOURCE-OFFER.md](legal/SOURCE-OFFER.md)、[legal/COMPONENT-MANIFEST.tsv](legal/COMPONENT-MANIFEST.tsv)。
- 仓库**不包含** ROM、BIOS/固件、商业游戏封面、官方 logo 或厂商专有 blob；发行制品不含 ROM/BIOS/商业封面/用户存档。Mali 用户态驱动、ATF/OP-TEE 等厂商二进制属于系统镜像，不在项目开源许可范围内。
- PlayStation、Nintendo、SEGA 等为各自所有者的商标；本项目与其无隶属关系，机种名称仅用于兼容性说明。

## English

Z4OS is a lightweight open-source Linux handheld system for **RK3562** devices built around a **minimal Sway/Wayland session**: a gamepad-first five-tab frontend, a minimal libretro host (`z4run`), device scripts and reproducible source/build tooling. KMSDRM remains available as an optional fallback.

**Status (v0.4.5):** v0.4.5 deployed on **Pocket AIS**, **NGP45H** and **XF55H** (UI e4f82980…, About Z4OS 0.4.5, Home). Full functional verification (system bar reorder + NGC system/dir; Wii all buttons via direct `retrogame_joypad` + unified sideways + 4:3 + VISkip; real NGC Twilight Princess with GCPadNew/SIDevice0=6) was on **Pocket AIS**; **NGP45H** was additionally validated on the complete 4-partition image from a TF card (Home/About 0.4.5/config, 4:3) and user-tested on real Wii (星之卡比 Wii / Kirby's Return to Dream Land) and NGC (Twilight Princess) games — both playable (2026-12-31); **XF55H** had no Wii/NGC games and was verified for deployment/config/About/Home only (XF Auto). All three run system v105. **XF55H** is an engineering unit: full-card image was **not** release-validated on XF55H — do not flash it with this release's guide.

**Highlights:** **v0.4.5:** console bar reordered (All→PSP→PS1→PS2→FC→SFC→GB→GBC→GBA→NDS→3DS→N64→NGC→WII→MD→SS→DC→Arcade→Flash→RPGMK→ONS→KRKR→RENPY→WOLF→Ports) and NGC is its own system/dir (`ngc/`, aliases `gamecube/`/`gc/`) sharing Dolphin with WII (`wii/`), new `ngc.conf`; Dolphin evdev reads our virtual `retrogame_joypad` directly (gptokeyb removed; correct spelling `retrogame_joypad`, backtick control names), unified `Sideways Wiimote=True`, 4:3 `AspectRatio=2`/`Crop=False` + `VISkip=True`, and per-launch auto-seed of Wii/GC configs from `apps/emulators/wii/config/` with NGC paths → `SIDevice0=6`/GCPadNew and Wii → 0; real NGC Twilight Princess ISO verified on AIS (buttons OK; slow but playable, user accepts), Final Fantasy Crystal Chronicles R2 playable under unified sideways, Wii Kirby all keys/4:3/VISkip/exit verified; system image stays v105. **v0.4.4:** multi-disc launch now shows a 4s large global OSD hint (720×128, 26px title/22px shortcut; only when Disk Control num_images≥2; `Z4RUN_NO_DISC_HINT=1` disables) and SELECT+R1/L1 opens a paused disc-selection list with real core labels (ext Disk Control env 57/58 get_image_label), current marker, next-disc default highlight, ↑↓/L1/R1 select, A confirm, B cancel; confirm keeps the Eject→set_image_index→Eject order, cancel does not swap; OSD unavailable (kmsdrm) falls back to old direct next/previous; no auto detection. AIS RE2 verified. System image stays v105; all v0.4.3 features retained. **v0.4.3:** game page sorting fixed — console priority (left bar order unchanged), within each console digits 0-9 → English A-Z case-insensitive → Chinese pinyin initials (`PY_INIT`), same-initial names refined by full initial sequence (e.g. 超级魂斗罗 `cjhdl` before 超级马里奥兄弟 `cjmlaxd`), punctuation skipped, unknown hanzi/kana after letters, Ports included and sorted last; new pure-C `frontend/src/game_sort.c` + unit test; system image stays v105 (no system changes), all v0.4.2 features retained. **v0.4.2:** global OSD is sway-only (AIS/NGP `frontend.mode` restored from kmsdrm; three-device PPSSPP OSD verified; kmsdrm has no global OSD and it recurs if fallen back); **inputnorm fuzz/flat 54→0** (new binary `0e934366…`, AIS real-stick return-to-zero verified four axes 0; the new image contains it; NGP/XF inputnorm update status per release notes); **core options multi-word values + FBNeo standardized to 19** (17 common + 2 NeoGeo, 1941 dynamic DIPs removed and stale overrides cleaned, UNIBIOS kept, NeoGeo mode switchable); **boot/return focus fixes** (prewarm/page-switch/bad snapshot/Home global-index); **new 20-image adventurer cover pool** (`0950e749…`, real covers priority) and 5 refreshed README DEMO screenshots incl Core settings. **v0.4.1 patch:** persistent CPU profiles and first-game performance fixes (v101–v103: no ExecStop overwrite, governor-race reorder, stock always performance + remove repeated frontend boot sync), plus **AIS fan-model OC 2.2GHz third tier** (vdd1300mV, ~2.10–2.15GHz, dynamic 3-mode UI, reboot-persistent, flock-serialized; NGP/XF two modes only; single-core/game load ~62.8°C no throttle, 4-core full load throttles at75°C known limit; no low-battery auto downgrade per user). v0.4.0 features: minimal Sway/Wayland same-session architecture (UI, z4run, emulators, OSD in one session; KMSDRM optional), carrying v0.3.9's focus/language/settings-mode1, RGB sections + AIS three-level brightness and eMMC tooling; **multi-disc `.m3u` merge + libretro Disk Control** (SELECT+R1 next / SELECT+L1 previous; RE2 A↔B verified; manual one-key swap only; multi-track standalone TrackNN.bin and nested m3u dirs unsupported); **FBNeo CPU speed / long GB·GBC option lists** fixed/enlarged (CPU up to150/200% tested, TWB64 palettes); **automatic gamelist completion** (append missing only, preserve names/images/order, delete-ROM entries retained, `Z4OS_GAMELIST_AUTO=0` disables); **cover cache key includes mtime+size** (same-name replacement no manual cleanup; reopen UI for decoded textures); **blue charging lightning** + frontend/system `current_now` sign charging criterion; **AIS 216/1800≈12% joystick deadzone** aligned with NGP; **AIS-only Fan settings category + system v100 pwm-fan driver/interface** (auto/off/manual, manual slider50–100%→PWM100–200, persistent, boot without full-speed blip, DTS max255→200). Final UI `4bd08991…`/523,688B.

**Downloads (v0.4.5):** from the [GitHub Release](https://github.com/jy02299515/Z4OS/releases/tag/v0.4.5) — **recommended complete image: `z4os-20261231-v105-v0.4.5-full.img.zst`** (728,987,413B, 4-partition boot/system/apps/data image with apps v0.4.5 preinstalled, SHA-256 `2b826d6db9a01850ab0d37104d4a6b50192b586c5bd2d5c106f301ec360b7734`) — flash one image and boot; no separate `/apps` extraction. Default DTB is Pocket AIS (NGP45H/XF55H: pick the model with boot `dtbselect` after flashing). Split assets are still available: `z4os-apps-v0.4.5.tar.zst` (422,103,483B, complete `/apps`) and `z4os-20261229-v105.img.zst` (304,381,647B, generic clean v105 full-card image, zstd-compressed raw; system unchanged). Each has `.sha256` / `.manifest.txt`; full hashes, flashing steps and known limitations are in the [release notes](docs/release-notes-v0.4.5-short.md) and `full-v0.4.5-flashing-guide.txt` on the Release. A full-card image erases the card; back up first. The boot partition ships only `wpa.conf.example`; WiFi credentials are not included. Split workflow only: extract `/apps` on PC/WSL with `zstd -dc z4os-apps-v0.4.5.tar.zst | tar -xpf - -C <mounted-root>`. **From the release after v0.4.5, releases ship the complete 4-partition image as the primary asset (apps preinstalled); split image+apps archives are no longer required.**

**Develop:** run `./docker/dev/run.sh` (Docker only; host build, unit tests and ASan/UBSan). Cross-build, deploy and device tests are documented in [docs/build-and-deploy.md](docs/build-and-deploy.md); contributions: [CONTRIBUTING.md](CONTRIBUTING.md). **Docs:** [architecture](docs/architecture.md), [display stack](docs/display-stack.md), [UI spec](docs/ui-spec.md), [z4run](docs/z4run.md), [changelog](docs/changelog.md), [roadmap](docs/roadmap.md), [release tooling](tools/release/README.md).

**License:** project code and original assets GPL-3.0 ([LICENSE](LICENSE)); kernel/u-boot patches GPL-2.0/GPL-2.0+; third-party notices and source offers in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and [legal/](legal/). The repository contains no ROMs, BIOS/firmware dumps, commercial covers, official logos or vendor blobs.
