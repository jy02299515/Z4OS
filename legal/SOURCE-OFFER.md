# 对应源码获取说明（Written Offer）

> 生效：2026-12-22（v0.3.4 完整版仓库发布日）｜更新：2026-12-31（v0.4.5：机种栏重排（全部→PSP→PS1→PS2→FC→…→NGC→WII→…→Ports）+ NGC 独立机种/目录；Wii/GC Dolphin 配置自动 seed（直读 retrogame_joypad、统一横握、4:3/宽屏自适应、VISkip=True、GC SIDevice0=6/GCPadNew、gptokeyb 移除）；系统镜像沿用 v105；含 v0.4.4 全部修复）｜有效期：3 年

本仓库的历史完整版（`v0.3.0`–`v0.3.4` 的标签/归档）以及 Z4OS v0.3.5 起的 Release 发行制品在 `apps/` 下分发若干 **GPL / LGPL / MPL** 组件的二进制（模拟器、核心、库）。自 2026-12-23 起 `main` 只跟踪源码与许可文档，编译后的设备载荷以独立 Release 制品（当前 `z4os-apps-v0.4.5.tar.zst`；自 v0.3.5 起采用该布局）交付。无论二进制来自历史 tag 还是发行制品，我们均按各自许可证提供对应源码、修改与构建脚本；交付形式变化不影响已作出的源码提供承诺。

## 1. 项目自身代码（GPL-3.0）

- 项目自身完整源码在当前 `main` 与历史 v0.3.4 标签中：`frontend/`、`system/`、`tools/emmc-install/`、`tools/launchers/`、`tools/emulators/`、`docs/`（历史标签另含 `apps/` 完整载荷）。当前源码仓库：<https://github.com/jy02299515/Z4OS>。
- 自编工具/脚本：`frontend/build-ppsspp-gles.sh`、`frontend/apply-3ds-integration.sh`、`frontend/build-z4os-ui.sh`、`tools/emmc-install/`（内置 eMMC 工具：`src/` + `build.sh`/`run.sh`/`README.md`/`config.json`/`icon.jpg`）、`tools/launchers/`（7 个 KMS 组自有 launcher、共享 `lib/z4os-stack.sh`、Moonlight 配置派生 helper/模板、测试与 `sync-to-apps.sh`；运行时副本在 `apps/emulators/`）、`tools/emulators/launch.sh`（通用模拟器公共启动器，运行时 `/apps/emulators/launch.sh`）、`system/device/launchers/`、`docs/` 里的构建/集成记录。

## 2. 第三方模拟器 / 核心（GPL / LGPL / MPL 等）

- 各组件**上游名称、版本/来源、路径、许可**见 `COMPONENT-MANIFEST.tsv`。
- **未修改的上游二进制**（如 Azahar / Flycast / Ymir AppImage、部分 libretro 核心、Ruffle、Ren'Py 等）：对应源码即上游仓库在所列版本的源码（可从清单里的上游地址获取）。
- **本地构建 / 有补丁的组件**（包括但不限于）：
  - PPSSPP（SDL2 / GLES 自编版）：上游 ppsspp + 本地构建脚本 `frontend/build-ppsspp-gles.sh`、相关补丁/配置；
  - ARMSX2 3.0.3（含 malisx2 0.7.0 Vulkan 驱动与 Vulkan loader 1.3.274）：上游 ARMSX2/ARMSX2（PCSX2 衍生，GPL-3.0）与 malisx2 上游；本地集成脚本/记录在 `docs/`；
  - libretro 核心（mkxp-z、mupen64plus_next、pcsx_rearmed、fbneo 等）与 KrKr2 依赖库（dav1d 1.5.5 / speex 1.2.1-3）：对应上游版本 + 本地构建/补丁说明见 `docs/`。
- 若需要**完整对应源码树 / 具体补丁 / 构建脚本**：请在本仓库或 <https://github.com/jy02299515/Z4OS> 提 Issue（注明组件名 + 版本/制品名），我们会在合理时间内提供（可提供归档下载或补丁）。

## 3. 说明与边界

- 本仓库与发行载荷**不含** ROM、BIOS、游戏封面、存档/金手指、用户数据，也不含 Mali 用户态驱动等厂商专有二进制（在系统镜像中，不在源码仓库）。
- 第三方组件版权归各自作者所有；本仓库仅按各自许可证再分发。
- 如你是权利人并认为某项使用/分发不当，请通过 Issue 联系，我们会核实并及时处理。
- Moonlight：`apps/emulators/moonlight/README.md`、`BUILD.md`、`patches/`（在历史完整版与发行载荷中；上游源码 + 补丁 + 构建步骤，如需完整对应源码可 Issue 索取）。
