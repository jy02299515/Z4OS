# Z4OS

[![system-ci](https://github.com/jy02299515/Z4OS/actions/workflows/ci.yml/badge.svg)](https://github.com/jy02299515/Z4OS/actions/workflows/ci.yml)
[![frontend-build](https://github.com/jy02299515/Z4OS/actions/workflows/frontend.yml/badge.svg)](https://github.com/jy02299515/Z4OS/actions/workflows/frontend.yml)
[![license](https://img.shields.io/github/license/jy02299515/Z4OS.svg)](LICENSE)
[![release](https://img.shields.io/github/v/release/jy02299515/Z4OS.svg)](https://github.com/jy02299515/Z4OS/releases)

Open-source handheld system for **RK3562** devices (dev unit: Xifan NGP45H, 1024×768, Mali-G52, 2 GB):
**image + frontend + libretro host + device scripts**.

> Status: **early public release**. Interfaces and layout may still change.
> **Display stack / 显示栈: multi-stack, with Sway/Wayland as the current daily stack.** **KMSDRM direct rendering, Wayland and XWayland are all supported.** Since v0.3.6 the three models (XF55H / Pocket AIS / NGP45H) currently run the UI, z4run, independent apps and the global OSD as Wayland clients under Sway 1.10/wlroots 0.18.2 (XWayland enabled); output rotation follows the selected DTB. See [docs/display-stack.md](docs/display-stack.md).
>
> **快速开始 / Quick start**
> - **快速拿到源码 / Quick checkout**：历史瘦身完成前请用浅克隆：`git clone --depth 1 https://github.com/jy02299515/Z4OS.git && cd Z4OS`。2026-12-23 实测全新浅克隆工作树加 `.git` 约 27 MiB（对象包 9.17 MiB、569 个跟踪文件）；完整 clone 仍会下载历史旧对象。随后运行 `./docker/dev/run.sh` 即可构建并跑单测。
> - **改前端 / Frontend development**：只需要 Docker Engine，不需要真机或 buildroot sysroot。在仓库根目录运行 `./docker/dev/run.sh`，即构建 host 前端并跑普通单测和 ASan/UBSan 单测；详见 [`docker/dev/README.md`](docker/dev/README.md)。
> - **构建设备镜像 / Build a device image**：需要带 SDL2/SDL2_ttf/libdrm 的 buildroot sysroot，以及从自有设备或厂商固件提取的 blobs；见 [`docs/build-and-deploy.md`](docs/build-and-deploy.md) 与 [`system/docs/building.md`](system/docs/building.md)。
> - **仅主机编译 / Host-only**：需要本机 SDL2、SDL2_ttf、libdrm 开发包，运行 `make -C frontend && make -C frontend test SAN=1`。
>
> **最新发布：[v0.3.9](https://github.com/jy02299515/Z4OS/releases/tag/v0.3.9)** — 焦点/导航与设置体验修复、RGB 三段颜色与 AIS 三档亮度、FBNeo 旋转/coreopts 真正生效、退出游戏/应用恢复进入前焦点；详见 [发布说明](docs/release-notes-v0.3.9-short.md)。自 **2026-12-23** 起，`main` 只跟踪源码与文档；编译后的设备 `apps/` 载荷改由带 SHA-256 的发行制品交付。v0.3.4 及更早标签保留历史完整树；迁移说明见 [`docs/repository-migration.md`](docs/repository-migration.md)，打包工具见 [`tools/release/README.md`](tools/release/README.md)。
>
> **目录提示**：`frontend/`、`system/` 等是源码；设备 `/apps` 是发行制品，不再由 `main` 跟踪。维护者本地构建可保留 `apps/` 目录用于打包，但不要提交回 Git；第三方许可/源码说明见 `legal/`。
>
> **Layout tip**: `frontend/`, `system/`, etc. are source. The built device `/apps` payload is a release artifact and is no longer tracked on `main`. Local builders may keep `apps/` for packaging, but must not commit it back; third-party notices and source information remain in `legal/`.

![Home](docs/images/home.png)
![Games](docs/images/games.png)
![Settings](docs/images/settings.png)
![About](docs/images/about.png)

> Screenshots use demo ROMs (`Z4OS_ROM_ROOT`) and project-original placeholder covers. No commercial game assets are included.

---

## English

### What's inside

- `frontend/z4os-ui` — C + SDL2 kiosk frontend running under **Sway (Wayland)** with OpenGL ES 2; the display stack also supports direct KMSDRM and XWayland (no Electron)
- `frontend/z4run` — minimal **libretro host** (GLES/software rendering, SRAM, savestates, audio, debug switches)
- `system/` — buildroot external tree, kernel/u-boot patches, board overlay, `z4os-romcard`, systemd units
- `docs/` — architecture, UI spec, build/deploy, ROM card compatibility, PS2/Vulkan, roadmap

### Features

- **Multi-stack display support; Sway/Wayland is the current daily stack.** KMSDRM direct rendering, Wayland and XWayland are all supported. As of v0.3.6 and later the three models (XF55H, Pocket AIS, NGP45H) currently run Sway 1.10 + wlroots 0.18.2; UI, z4run, independent emulators and the layer-shell OSD are Wayland clients (XWayland enabled). Rotation follows the selected DTB (XF55H 1280×720 / transform 90; AIS & NGP45H 1024×768). See `docs/display-stack.md`.
- Five-tab kiosk UI: Home / Games / Apps / Emulators / Other; gamepad-first
- Built-in **eMMC tool** (Other → eMMC tool): write/backup/restore the system; tracked source and build scripts live in `tools/emmc-install/`
- **Moonlight per-model configuration**: no hard-coded resolution in the packaged template; the launcher derives width/height from `platform.json` (`screen.w/h`) and keeps user settings in `/data/moonlight/moonlight.conf`. A built-in Moonlight entry replaces the legacy ROM-card APPS copy; 7 launchers share `tools/launchers/lib/z4os-stack.sh` (runtime copy under `/apps/emulators/lib/`).
- Handles large libraries: dynamic game storage up to `MAX_GAMES=65536`; a 19,413-game XF55H card was measured at 3.78 s cold / 1.44 s warm scan
- Covers from `media/`, `images/` or ROM directory; hash-based original placeholder pool when missing
- 24 systems with ROCKNIX / EmuELEC / Batocera directory aliases (`snes→sfc`, `megadrive→md`, …)
- Auto-mounted ROM cards: Z4OS / ROCKNIX (`STORAGE`) / EmuELEC (`EEROMS`), projected to `/media/roms`
- Persistent settings in `/data/config/settings.json`; separate session/recent/favorites
- PS2/Vulkan reference launcher (`system/device/launchers/run_ps2.sh`): ARMSX2 + malisx2 (DQ5 ≈59 fps tested)
- Verification: screenshot matrix + tiered pixel gate (A exact / A2 OSK / B 0.05% / C report-only)

### Layout

```
frontend/   z4os-ui C sources (src/, include/) + z4run + assets + tools + tests
docker/     host developer container (no device required)
tools/emmc-install/  source for the built-in eMMC installer (write/backup/restore; SDL2 KMSDRM)
tools/launchers/  canonical sources for 7 KMS-group launchers, shared stack helper and per-model Moonlight config derivation
tools/emulators/  canonical common emulator launch.sh (tracked; synchronized to /apps/emulators/launch.sh)
tools/release/  device payload and compact image packaging helpers
system/     buildroot-external / board / patches / overlay / device / scripts
docs/       architecture, UI spec, build & deploy, ROM card, z4run, PS2 Vulkan, roadmap
LICENSES/   GPL-3.0, GPL-2.0 (kernel patches), OFL-1.1 (fonts)
```

### Build

#### Host frontend and unit tests (no device)

With Docker Engine installed, from the repository root:

```bash
./docker/dev/run.sh
```

This builds `z4os-ui`, `z4os-volkeyd`, `z4watch` and `z4os-osd` inside an Ubuntu 24.04 container and runs both host test variants. It does not build a kernel, rootfs, or flashable image. See [`docker/dev/README.md`](docker/dev/README.md) for custom commands.

#### Cross-compile for a device

Requires a buildroot sysroot with SDL2, SDL2_ttf, libdrm and GLESv2:

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output   # -> frontend/build-dev/z4os-ui
make z4run    Z4OS_BUILDROOT=/path/to/buildroot/output   # -> frontend/build-dev/z4run
make image    Z4OS_BUILDROOT=/path/to/buildroot/output   # -> calls system/build.sh
```

Host-only build without Docker needs host SDL2, SDL2_ttf, libdrm and (for `z4os-osd`) libwayland-dev, libcairo2-dev, libpango1.0-dev: `make -C frontend && make -C frontend osd && make -C frontend test SAN=1`.

### Deploy

```bash
export Z4OS_HOST=root@<device-ip>
export Z4OS_KEY=~/.ssh/id_ed25519
frontend/tools/deploy-ui.sh frontend/build-dev/z4os-ui
```

The script stops the frontend, uploads, verifies MD5, swaps the binary and starts the service.
**Never overwrite the binary while the frontend is running** (causes `Text file busy` restart loops).

Device paths: `/apps/frontend/z4os-ui`, `/apps/frontend/z4run`, `/data/config/`, `/media/roms/ROM/<sys>/`, `/media/roms/BIOS/`, `/run/z4os/platform.json`.

### Test

```bash
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tests/smoke-test.sh
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tools/shots.sh baseline
sh frontend/tools/gate.sh baseline out
```

### Source and release artifacts

Starting with **v0.3.5**, `main` tracks source code, build scripts, docs, and notices only. The latest **v0.3.9** release attaches checksummed assets `z4os-apps-v0.3.9.tar.zst` (device `/apps`) and `z4os-20261226-v98.img.zst` (generic clean v98 image, zstd-compressed raw). Tags through `v0.3.4` remain historical full-snapshot trees and their existing assets are unchanged; v0.3.5, v0.3.6, v0.3.7 and v0.3.8 remain available. No hybrid/XF55H-specific image is published for v0.3.9. System images include vendor blobs; review `legal/` and `system/docs/blobs.md`. See [`docs/release-notes-v0.3.9-short.md`](docs/release-notes-v0.3.9-short.md), [`docs/repository-migration.md`](docs/repository-migration.md) and [`tools/release/README.md`](tools/release/README.md).

### License

- Project code and original assets: **GPL-3.0** ([LICENSE](LICENSE))
- Kernel/u-boot patches: GPL-2.0 / GPL-2.0+ (see `LICENSES/`)
- Third-party components, fonts and proprietary blobs: [THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)
- The repository contains **no** ROMs, BIOS/firmware dumps, commercial covers, official logos or vendor blobs.

> PlayStation, Nintendo, SEGA and other names are trademarks of their respective owners. This project is not affiliated with them; system names are used only to describe compatibility.

### Contributing

- Before submitting a frontend change: run `./docker/dev/run.sh` (host build, unit tests and ASan/UBSan); device changes also need `frontend/tests/smoke-test.sh` and `frontend/tools/gate.sh`. Code must build with `-Wall -Wextra` and **zero warnings**
- `system/` is maintained by the system team; board/driver changes should include dmesg and test results
- Large changes: attach a screenshot (`Z4OS_SHOT=/tmp/x.png Z4OS_SHOT_EXIT=1`)

---

## 中文

### 仓库内容

- `frontend/z4os-ui` —— C + SDL2 的 kiosk 前端，跑在 **Sway（Wayland）** 合成器的 OpenGL ES 2 上；显示栈同时支持 KMSDRM 直连、Wayland、XWayland（不使用 Electron）
- `frontend/z4run` —— 极简 **libretro 宿主**（GLES/软件渲染、SRAM、即时存档、音频、调试开关）
- `system/` —— buildroot 外部树、内核/u-boot 补丁、板级 overlay、`z4os-romcard`、systemd 单元
- `docs/` —— 架构、UI 规格、构建部署、ROM 卡兼容、PS2/Vulkan、路线图

### 特性

- **显示栈多支持；当前日常使用 Sway/Wayland**：KMSDRM 直连、Wayland、XWayland 均可用。自 v0.3.6 起三机型（XF55H / Pocket AIS / NGP45H）都运行 Sway 1.10 + wlroots 0.18.2，UI、z4run、独立模拟器与 layer-shell OSD 均为 Wayland 客户端（XWayland 已启用）。旋转随所选 DTB（XF55H 1280×720 / transform 90；AIS、NGP45H 1024×768）。详见 `docs/display-stack.md`。
- 五页 kiosk 界面：首页 / 游戏 / 软件 / 模拟器 / 其他，纯手柄操作
- 内置 **eMMC 工具**（其他 → eMMC 工具）：写入系统/备份/还原；规范源码与构建脚本在 `tools/emmc-install/`
- **Moonlight 按机型配置**：打包模板不写死分辨率；启动器按 `platform.json` 的 `screen.w/h` 派生 width/height，用户设置保存在 `/data/moonlight/moonlight.conf`。内置 Moonlight 入口取代旧 ROM 卡 APPS 副本；7 个 launcher 共用 `tools/launchers/lib/z4os-stack.sh`（运行时位于 `/apps/emulators/lib/`）。
- 大库支持：动态存储上限 `MAX_GAMES=65536`；XF55H 真 55 卡 19,413 个游戏实测冷扫 3.78s / 热扫 1.44s
- 封面：`media/`、`images/`、同目录查找；缺失时按 ROM 路径哈希分配原创占位池
- 24 机种，兼容 ROCKNIX / EmuELEC / Batocera 目录别名（`snes→sfc`、`megadrive→md`…）
- ROM 卡自动挂载：Z4OS / ROCKNIX（`STORAGE`）/ EmuELEC（`EEROMS`），统一投影到 `/media/roms`
- 设置持久化：`/data/config/settings.json`；会话/最近/收藏分离
- PS2/Vulkan 参考启动器（`system/device/launchers/run_ps2.sh`）：ARMSX2 + malisx2（DQ5 实测约 59 fps）
- 可验证：截图矩阵 + 分级像素门禁（A 0 容差 / A2 OSK / B 0.05% / C 只报告）

### 目录

```
frontend/   z4os-ui C 源码（src/、include/）+ z4run + 素材/工具/测试
docker/     主机开发容器（不需要真机）
tools/emmc-install/  内置 eMMC 工具源码（写入/备份/还原；SDL2 KMSDRM）
tools/launchers/  7 个 KMS 组自有 launcher 的规范源码、共享显示栈 helper 与 Moonlight 按机型配置派生
tools/emulators/  通用模拟器公共 launch.sh 的规范源（同步到 /apps/emulators/launch.sh）
tools/release/  设备载荷与紧凑镜像打包工具
system/     buildroot-external / board / patches / overlay / device / scripts
docs/       架构、UI 规格、构建部署、ROM 卡、z4run、PS2 Vulkan、路线图
LICENSES/   GPL-3.0、GPL-2.0（内核补丁）、OFL-1.1（字体）
```

### 设备载荷与发行版（源码 / 制品分离）

自 **2026-12-23** 起，`main` 只跟踪源码、构建脚本、文档与许可声明；编译后的设备 `/apps` 载荷（PPSSPP、ARMSX2 3.0.3、Dolphin、DSperate、Ruffle、Ren'Py、KrKr2、ONScripter、PortMaster、Azahar/Flycast/Ymir AppImages、libretro 核心、libs/assets/fonts/tools 等）以独立发行制品交付，不再写入源码历史。**v0.3.4 及更早的 tag 仍是历史完整快照**，旧 Release 归档保持不动；新制品的打包说明见 [`tools/release/README.md`](tools/release/README.md)。 **v0.3.5** 是首个采用该布局的发布；最新 **v0.3.9** Release 附件为 `z4os-apps-v0.3.9.tar.zst`（独立 `/apps` 载荷，含新UI0.3.9、z4run旋转/coreopts、launch coreopts、RGB三段、AIS三档等）与 `z4os-20261226-v98.img.zst`（clean v98 通用镜像的 zstd 紧凑形式，含v93电源/电量、v94/v95/v97/v98 RGB自写 UART、v92同Sway、v91震动/DTB等）。本轮只发通用 v98，无 hybrid/XF55H 专属镜像；v0.3.5/v0.3.6/v0.3.7/v0.3.8 附件保持可用。刷机/升级步骤与校验值见[发布说明](docs/release-notes-v0.3.9-short.md)。

**请先读 `legal/`**：`THIRD-PARTY-NOTICES.md`（逐组件许可）、`COMPONENT-MANIFEST.tsv`（版本/来源/许可/源码说明）、`licenses/`（许可证全文）、`SOURCE-OFFER.md`（对应源码获取方式）。

- 发行制品不含 ROM / BIOS / 商业游戏封面 / 用户存档；Mali 用户态驱动、ATF/OP-TEE 等厂商专有二进制属于系统镜像，不在源码仓库，也不在项目开源许可范围内。
- 发行制品含 GPL 系组件（PPSSPP、Dolphin、ARMSX2、Azahar、Flycast、Ymir、DSperate 等）→ 按各自许可随附声明与源码获取方式。
- **FBNeo / Genesis Plus GX / Snes9x 等核心为 non-commercial 许可，仅限非商业使用**。

### 构建

#### 主机开发环境（Docker，无需真机或 sysroot）

只需 Docker Engine。在仓库根目录运行：

```bash
./docker/dev/run.sh
```

它会在 Ubuntu 24.04 容器里构建 `z4os-ui`、`z4os-volkeyd`、`z4watch`、`z4os-osd`，并运行普通单测与 ASan/UBSan 单测；不会构建内核、rootfs 或可刷写镜像。自定义命令见 [`docker/dev/README.md`](docker/dev/README.md)。

#### 交叉编译设备目标

需要带 SDL2 / SDL2_ttf / libdrm / GLESv2 的 buildroot sysroot：

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output   # 产物 frontend/build-dev/z4os-ui
make z4run    Z4OS_BUILDROOT=/path/to/buildroot/output   # 产物 frontend/build-dev/z4run
make image    Z4OS_BUILDROOT=/path/to/buildroot/output   # 调用 system/build.sh
```

不用 Docker 的主机构建需要本机 SDL2、SDL2_ttf、libdrm，以及构建 `z4os-osd` 用的 libwayland-dev、libcairo2-dev、libpango1.0-dev：`make -C frontend && make -C frontend osd && make -C frontend test SAN=1`。

### 部署

```bash
export Z4OS_HOST=root@<设备IP>
export Z4OS_KEY=~/.ssh/id_ed25519
frontend/tools/deploy-ui.sh frontend/build-dev/z4os-ui
```

脚本会停前端 → 上传 → 校验 MD5 → 替换 → 启动。
**不要在前端运行时直接覆盖二进制**，否则会 `Text file busy` 并触发 supervisor 重启循环。

设备目录：`/apps/frontend/z4os-ui`、`/apps/frontend/z4run`、`/data/config/`、`/media/roms/ROM/<sys>/`、`/media/roms/BIOS/`、`/run/z4os/platform.json`。

### 测试

```bash
# 纯逻辑主机单测（util/nav/json/音频环形缓冲；无需设备）
make -C frontend test            # -O2，-Wall -Wextra -Werror
make -C frontend test SAN=1      # 另加 ASan + UBSan（CI 即跑这个）

# 设备测试（需要在线设备）
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tests/smoke-test.sh
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tools/shots.sh baseline
sh frontend/tools/gate.sh baseline out
```

CI（`.github/workflows/frontend.yml`）会构建 host 前端、**警告数 >0 直接失败**、并跑 ASan/UBSan 主机单测。

### 许可

- 项目代码与原创素材：**GPL-3.0**（[LICENSE](LICENSE)）
- 内核/u-boot 补丁：GPL-2.0 / GPL-2.0+（见 `LICENSES/`）
- 第三方组件、字体与专有二进制说明：[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)
- 仓库**不包含** ROM、BIOS/固件、商业游戏封面、官方 logo 或厂商专有 blob

> PlayStation、Nintendo、SEGA 等为其各自所有者的商标；本项目与其无隶属关系，机种名称仅用于兼容性描述。

> 完整版仓库（含模拟器/核心）的第三方组件、non-commercial 限制与源码说明见 `legal/`。

### 参与

- 提交前：前端运行 `./docker/dev/run.sh`（host 构建、普通单测、ASan/UBSan）；涉及设备改动时再跑 `frontend/tests/smoke-test.sh` 与 `frontend/tools/gate.sh`；代码要求 `-Wall -Wextra` **0 警告**（CI 门禁）
- `system/` 由系统侧维护；板级/驱动改动请附 dmesg 与测试记录
- 大改动请附截图（`Z4OS_SHOT=/tmp/x.png Z4OS_SHOT_EXIT=1`）
