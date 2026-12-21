# Z4OS v0.3.4 完整版 · 第三方组件与许可声明

> 本文件属于 **Z4OS v0.3.4 完整版仓库**（本仓库：源码 + `apps/` + `legal/`）；v0.3.0 起第三方模拟器/核心二进制随本仓库分发（上游版权归各自作者，按各自许可使用）。
> 逐组件版本/路径/许可/来源见 **`COMPONENT-MANIFEST.tsv`**；许可证全文见 **`licenses/`**；源码获取见 **`SOURCE-OFFER.md`**；非商业限制见 **`NON-COMMERCIAL.md`**。

## 1. 项目自身

- Z4OS 前端（z4os-ui / z4run / z4watch 等）、系统构建脚本、文档、原创图标/占位封面/音效：**GPL-3.0**（`LICENSE` / `LICENSES/GPL-3.0.txt`），版权归本项目作者。
- 第三方商标（PlayStation、Nintendo、SEGA 等）仅作兼容性说明，不使用其官方 logo/字体/开机画面。

## 2. `apps/` 随附组件（本完整版仓库内）

| 类别 | 组件 | 许可 | 备注 |
|---|---|---|---|
| 独立模拟器 | PPSSPP、ARMSX2 3.0.3（含 malisx2 0.7.0 + Vulkan loader 1.3.274）、Dolphin、DSperate、Ruffle、Ren'Py、KrKr2、ONScripter、PortMaster | GPL-2.0+/GPL-3.0/MPL/MIT 等 | 详见 manifest；**对应源码/补丁见 SOURCE-OFFER.md** |
| AppImage（v0.3.0 从 ROM 卡移入 `/apps/emulators/apps/`） | Azahar（GPL-3.0）、Flycast（GPL-2.0）、Ymir（GPL-3.0） | GPL | 之前仅存在卡上；现在随完整仓库提供，空卡也能用 3DS/DC/SS |
| libretro 核心（`apps/cores/`） | easyrpg（GPL-2.0+）、fceumm（GPL-2.0）、gambatte（GPL-2.0）、mgba（MPL-2.0）、mkxp-z（GPL-2.0+）、mupen64plus_next（GPL-2.0+）、pcsx_rearmed（GPL-2.0）、**fbneo / genesis_plus_gx / snes9x（non-commercial）**、flycast/mednafen_saturn（`.disabled`，GPL-2.0） | GPL / MPL / **non-commercial** | **non-commercial 仅限非商业使用**（见 NON-COMMERCIAL.md） |
| 库（`apps/libs/`） | SDL2（zlib）、OpenSSL（Apache-2.0）、xkbcommon（MIT）、wiliwili（GPL-3.0）、sdl2extra | 各自许可 | 见 manifest/licenses |
| 字体/素材 | 文泉驿正黑（GPLv2 + 字体嵌入例外）、DejaVu（Bitstream Vera）；原创图标/占位封面/音效（AI 辅助后人工调整） | 各自许可 / 项目原创 | 不含官方 logo/商业封面 |

## 3. 不在本仓库（重要）

- **游戏 ROM / 镜像 / 存档 / 金手指 / 商业封面 / BIOS / 主机固件**：一律不在仓库；由用户自备于存储卡。
- **厂商专有二进制**：Mali 用户态驱动（libmali）、ATF/OP-TEE、DDR init 等固件/驱动在**系统镜像**中，不在本仓库，也不在项目开源许可范围内。
- **Ports 应用本体**（如 wiliwili 程序本体、PortMaster 游戏）在用户 ROM 卡 `/media/roms/...`；仓库只含 `/apps` 应用区。
- RPG Maker MV 运行时不在 `/apps`（在 ROM 卡的游戏目录里）；`/opt/nwjs` 属系统镜像，不在本仓库。

## 4. 许可合规提示

- GPL/LGPL 组件：随附声明 + 许可证全文 + 源码获取方式（`SOURCE-OFFER.md`，有效期 3 年）；自编/修改的版本请按 `SOURCE-OFFER` 索取对应源码/补丁。
- **non-commercial 核心**（FBNeo / Genesis Plus GX / Snes9x 等）：仅限**非商业**使用；不得出售或用于商业产品/活动。
- 发现遗漏/错误或权利人异议：请提 Issue，我们会核实并更正/移除。


## Moonlight 串流（moonlight-embedded 2.7.1）

- `apps/emulators/moonlight/`：**moonlight-embedded v2.7.1**（GPL-3.0，`licenses/moonlight-embedded.GPL-3.0.txt`），基于官方源码 + ROCKNIX 的 4 个补丁（GPL-2.0-or-later；0002/0003/0004 为 RK 硬解/NV12 渲染）+ Z4OS 修改（去 avahi、SDL 音频初始化、调试开关；见 `patches/`）。
- 静态链入：OpenSSL 3.6.5（Apache-2.0）、Opus 1.6.1（BSD-3-Clause）、curl 8.11.1（curl license）、zstd 1.6.0（BSD）；许可/版权文件在 `apps/emulators/moonlight/licenses/`。对应源码获取方式见 `SOURCE-OFFER.md`（上游链接 + 本仓库 `patches/`、`BUILD.md`）。
- 软件页入口：`z4os-app/`（配置 + 图标 + 启动脚本）需复制到用户卡 `/media/roms/APPS/Moonlight/`；图标由用户提供。
