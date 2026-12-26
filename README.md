# Z4OS

[![system-ci](https://github.com/jy02299515/Z4OS/actions/workflows/ci.yml/badge.svg)](https://github.com/jy02299515/Z4OS/actions/workflows/ci.yml)
[![frontend-build](https://github.com/jy02299515/Z4OS/actions/workflows/frontend.yml/badge.svg)](https://github.com/jy02299515/Z4OS/actions/workflows/frontend.yml)
[![license](https://img.shields.io/github/license/jy02299515/Z4OS.svg)](LICENSE)
[![release](https://img.shields.io/github/v/release/jy02299515/Z4OS.svg)](https://github.com/jy02299515/Z4OS/releases)

面向 **RK3562** 掌机的轻量开源 Linux 系统，基于**极简 Sway/Wayland 会话**：系统镜像 + 手柄优先前端 + libretro 宿主 + 设备脚本。
A lightweight open-source Linux handheld system for **RK3562** devices built around a **minimal Sway/Wayland session**: image, gamepad-first frontend, libretro host and device scripts.

> **最新发布 / Latest：[v0.3.9](https://github.com/jy02299515/Z4OS/releases/tag/v0.3.9)**（2026-12-26）
> [发布说明 / Release notes](docs/release-notes-v0.3.9-short.md) · [更新日志 / Changelog](docs/changelog.md) · [全部发布 / Releases](https://github.com/jy02299515/Z4OS/releases)

![Home](docs/images/home.png)
![Games](docs/images/games.png)
![Settings](docs/images/settings.png)
![About](docs/images/about.png)

> 截图使用演示 ROM（`Z4OS_ROM_ROOT`）与项目原创占位封面；仓库不包含商业游戏素材。

## 中文

### 支持状态

| 机型 | 屏幕 | v0.3.9 |
|---|---|---|
| **Pocket AIS** | 1024×768 | ✅ 已真机验证/部署 |
| **NGP45H** | 1024×768 | ✅ 已真机验证/部署 |
| **XF55H**（工程机） | 1280×720，旋转 90° | ⏸ 暂缓逐版验证；v0.3.9 未推送、未验证，**勿按本版指南刷 XF55H** |

### v0.3.9 亮点

- **轻量极简 Sway/Wayland 会话（核心亮点）**：不做厚重桌面、不依赖 Electron；只运行裁剪后的 Sway kiosk 会话，五页手柄优先前端（首页/游戏/软件/模拟器/其他）、z4run、独立模拟器与常驻 OSD 都是同一会话内客户端。KMSDRM 仍保留为可选回退。
- **同 Sway 会话流转**：进入游戏/应用不再重建合成器，消除约 0.85s 的 Sway 重建空窗，退出回 UI 仍在同一会话。
- **英文界面 / OSD / eMMC 工具**：语言可切换并在确认后自动重启前端；英文 OSD（Sway 常驻层 + KMS z4run PNG + 内嵌音量兜底）；eMMC 工具 310 条英文；英文核心项直接显示原文。
- **RGB 设置**：系统页总开关 + 设置子页（亮度 / 效果：彩虹流光·呼吸·常亮 / 颜色）；9 个预设色、彩虹流光时颜色锁定。AIS 按机型显示 `暗/中/亮` 三档；NGP45H 保留 0–100% 真彩亮度。实际灯光颜色已由用户验收。
- **FBNeo 竖屏模式真正生效**：z4run 实现 `SET_ROTATION`，修复 coreopts 传递与 env 缓存；公共 `launch.sh` 把 `/data/config/coreopts/<SYS>.conf` 传给 z4run。现在所有 libretro 核心选项才会真正应用（启动前生效）。
- **退出游戏/应用恢复进入前焦点**：同一次开机的快照按 `act+idx` 身份恢复页面、筛选、滚动与焦点；冷启动/关机重启仍回首页第一项；损坏/非法快照会被整份忽略并删除。
- **内置 eMMC 工具**：写入系统 / 备份原 eMMC / 还原；AIS 写入与冷启动已实测，操作前请备份。**Moonlight** 按机型配置派生；**ARMSX2（PS2）** 大屏/全屏/手柄三组设置自动固化（实际游戏启动效果仍待用户确认）。
- **日常体验**：电源菜单“重启前端”、语言确认自动重启、设置页统一模式1、Gamma 滑条 150 满格、电池方向/空隙修正、按键音效开关、其他页 16 槽预留。

### 下载与刷写

最新 **v0.3.9** Release 包含（每个二进制均有 `.sha256` 与 `.manifest.txt`）：

| 资产 | 大小 | 说明 |
|---|---:|---|
| `z4os-apps-v0.3.9.tar.zst` | 422,182,400 B | 设备 `/apps` 全量载荷（4,040 成员，GNU tar + zstd） |
| `z4os-20261226-v98.img.zst` | 304,278,235 B | 通用 clean v98 整卡镜像（zstd 压缩的 raw，写入前解压） |

- **完整 SHA-256、刷写步骤、已知限制**：见 [v0.3.9 发布说明](docs/release-notes-v0.3.9-short.md)。
- **⚠ 整卡镜像会清空整张卡**（`/data`、`/apps`）；先备份存档、设置、WiFi、Moonlight address、PS2 PCSX2.ini、coreopts。`boot` 只有 `wpa.conf.example`，WiFi 凭据需自行提供。
- 刷后 `/apps` 为空：在 PC/WSL 用 `zstd -dc z4os-apps-v0.3.9.tar.zst | tar -xpf - -C <设备根挂载点>` 解包。设备端 BusyBox tar 不支持 zstd。
- 机型用 `/boot/dtbselect`（或 Windows `dtbselect.exe`）选择；默认 `z4os-pocket-ais`。**XF55H 工程机本版暂缓验证，勿刷。**
- `main` 自 2026-12-23 起只跟踪源码/文档/许可；v0.3.5 起二进制载荷放在 Release。旧版本（v0.3.8 及更早）的 tag/归档/资产保持原样；见 [仓库迁移说明](docs/repository-migration.md)。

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

**Status (v0.3.9):** validated and deployed on **Pocket AIS** and **NGP45H** (1024×768). **XF55H** is an engineering unit and is **deferred** from per-release validation; v0.3.9 was not pushed to or validated on XF55H — do not flash it with this release's guide.

**Highlights:** lightweight minimal Sway/Wayland session (no heavy desktop or Electron; UI, z4run, emulators and OSD live in the same session; KMSDRM optional fallback); same-Sway game/app transition (removes the ~0.85s compositor-rebuild gap and returns to the same session); full English UI/OSD/eMMC tooling with language-confirm auto-restart; RGB sections (brightness / rainbow·breath·steady / 9 colors, color locked in rainbow), AIS three-level brightness vs NGP 0–100%; FBNeo `SET_ROTATION` and working libretro core-option pass-through/env cache; same-boot return to previous focus/filter/scroll with validated one-shot snapshots; eMMC tool, Moonlight per-model config, ARMSX2 settings; power-menu “Restart frontend”, unified setting mode1, gamma slider normalization, battery/SFX fixes and other-page 16-slot placeholders.

**Downloads (v0.3.9):** from the [GitHub Release](https://github.com/jy02299515/Z4OS/releases/tag/v0.3.9) — `z4os-apps-v0.3.9.tar.zst` (422,182,400B, complete `/apps`) and `z4os-20261226-v98.img.zst` (304,278,235B, generic clean v98 full-card image, zstd-compressed raw). Each has `.sha256` / `.manifest.txt`; full hashes, flashing steps and known limitations are in the [release notes](docs/release-notes-v0.3.9-short.md). A full-card image erases the card; back up first. The boot partition ships only `wpa.conf.example`; WiFi credentials are not included. Extract `/apps` on PC/WSL with `zstd -dc z4os-apps-v0.3.9.tar.zst | tar -xpf - -C <mounted-root>`.

**Develop:** run `./docker/dev/run.sh` (Docker only; host build, unit tests and ASan/UBSan). Cross-build, deploy and device tests are documented in [docs/build-and-deploy.md](docs/build-and-deploy.md); contributions: [CONTRIBUTING.md](CONTRIBUTING.md). **Docs:** [architecture](docs/architecture.md), [display stack](docs/display-stack.md), [UI spec](docs/ui-spec.md), [z4run](docs/z4run.md), [changelog](docs/changelog.md), [roadmap](docs/roadmap.md), [release tooling](tools/release/README.md).

**License:** project code and original assets GPL-3.0 ([LICENSE](LICENSE)); kernel/u-boot patches GPL-2.0/GPL-2.0+; third-party notices and source offers in [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md) and [legal/](legal/). The repository contains no ROMs, BIOS/firmware dumps, commercial covers, official logos or vendor blobs.
