# 第三方组件与许可证

本项目以 **GPL-3.0** 发布。以下组件随代码分发或作为运行时依赖；各自的许可证与出处如下。

## 随仓库分发

| 组件 | 用途 | 许可证 | 位置 |
|---|---|---|---|
| **Noto Sans SC Medium 500**（思源黑体） | **主 UI / OSD / eMMC 工具字体**（中文、英文、数字、标点统一） | SIL Open Font License 1.1（见 `frontend/assets/fonts/LICENSE-NotoSansSC.txt`） | `frontend/assets/fonts/NotoSansSC-Medium.ttf`；运行时 `apps/assets/fonts/NotoSansSC-Medium.ttf`（随 apps 载荷） |
| **Source Han Sans Lite**（思源黑体） | 英文 OSD PNG 烘焙源 / 兼容保留（非主 UI 字体） | SIL Open Font License 1.1（见 `frontend/assets/fonts/LICENSE-SourceHanSans.txt`） | `frontend/assets/fonts/SourceHanSansLite.ttf` |
| **stb_image / stb_image_write** | PNG/JPEG 解码、截图 | Public Domain / MIT（双许可，见文件头） | `vendor/stb_image.h`、`vendor/stb_image_write.h` |
| 项目原创图标与占位封面 | UI 素材 | GPL-3.0（随项目） | `frontend/assets/icons/`、`frontend/assets/covers/pool/` |

> stb 头文件随仓库提供（Public Domain / MIT）；`vendor/icons.h` 为项目原创图标数组，随项目以 GPL-3.0 发布。

**AI 生成素材声明**：图标与占位图为项目作者使用 AI 绘图工具生成并二次调整，不含任何现有作品的角色、标志或可识别元素；随项目以 GPL-3.0 发布。

## 运行时依赖（不在本仓库分发，随系统镜像提供）

| 组件 | 用途 | 许可证 |
|---|---|---|
| **SDL2** | 窗口 / 输入 / 渲染 | zlib |
| **SDL2_ttf** | 文字渲染 | zlib；依赖 **FreeType**（FTL 或 GPLv2，通常 FTL） |
| **libdrm** | KMS 直出 | MIT |
| **文泉驿正黑** `wqy-zenhei.ttc` | 回退字体（Noto 缺失时；系统字体） | GPLv2 + 字体嵌入例外 |
| **DejaVu Sans** | 备用字体 | Bitstream Vera License（宽松） |
| **Noto Sans SC** | ARMSX2 OSD（仅 PS2 相关） | SIL OFL 1.1 |
| **Mali 用户态驱动（libmali blob）** | GLES/Vulkan | **厂商专有**，不随本项目分发 |

## 外部程序（仅调用，不分发）

`frontend/z4run` 可加载任意 libretro 核心；`run_ps2.sh` 等启动器会调用外部模拟器。这些程序各自独立授权，例如：

- ARMSX2（PCSX2 衍生）：GPL-3.0
- Dolphin：GPL-2.0+
- PPSSPP：GPL-2.0+
- flycast / mGBA / Snes9x / Genesis Plus GX / FCEUmm / FBNeo / Mednafen Saturn / Mupen64Plus-Next / PCSX-ReARMed / EasyRPG / mkxp-z：GPL 家族
- PortMaster：见其仓库

> 若分发系统镜像，需按各自许可证提供对应源码/构建脚本；Mali blob 需以"厂商专有二进制"单独说明。

## 商标

PlayStation、Nintendo、SEGA、Dreamcast、Saturn、Game Boy、Nintendo 64、Nintendo DS、GameCube、Wii 等名称与标识为其各自所有者的商标。本项目仅在兼容性描述中使用这些名称（"可启动该平台游戏"），不使用官方 logo、字体或开机画面，与上述公司无隶属关系。

## 不包含的内容

- ROM / 游戏镜像（`.nes/.sfc/.gba/.iso/.chd/.cue/.zip` 等）
- BIOS / 固件 dump（`scph*.bin`、`bios*.bin`、`firmware.bin` 等）
- 商业游戏封面、截图、音乐
- 官方 logo / 商标素材
- 任何厂商专有二进制（Mali blob 等）

---

## 专有组件（不由本仓库分发，需用户自备）

| 组件 | 版本/来源 | 许可 | 获取方式 |
|---|---|---|---|
| ATF bl31 | 设备 uboot 分区 FIT（厂商） | 专有，不可再分发 | `system/scripts/fetch-blobs.sh` |
| OP-TEE bl32 | 同上 | 专有，不可再分发 | 同上 |
| DDR init（rkbin 片段） | 厂商固件 | 专有/许可不明 | 同上 |
| Mali libmali（GLES/Vulkan） | 设备 `/usr/lib` | ARM 专有 | 从设备拷贝（见 `system/docs/blobs.md`） |

## GPL 组件（随源码/构建脚本分发）

| 组件 | 版本 | 许可 | 源码 |
|---|---|---|---|
| Linux kernel | rockchip-linux/kernel @ `77168c8d` | GPL-2.0 | `system/sources.lock` + `system/patches/kernel/` |
| U-Boot | rockchip-linux/u-boot @ `1c535d65`（2017.09） | GPL-2.0+ | 同上 |
| Buildroot | 2025.02.20 @ `2f9129e7` | GPL-2.0 / 各包许可 | `system/sources.lock` |
| BusyBox / systemd / 其它 | 由 buildroot 选定 | 各自许可 | buildroot 包定义 |


---

## 设备 /apps 侧随附第三方库（不随本仓库分发，随设备 /apps 分区提供）

供 KRKR2（`/apps/emulators/krkr2`，自带 ffmpeg 6.0 库）使用；P2 rootfs 未提供这两项，故放在其 `lib/`。许可证全文在设备 `/apps/emulators/krkr2/lib/licenses/`。

| 组件 | 版本 / 来源 | 设备文件 | SHA-256 | 许可 |
|---|---|---|---|---|
| dav1d（libdav1d7） | 1.5.5-1；Debian arm64 包 `libdav1d7_1.5.5-1_arm64.deb`（<https://ftp.debian.org/debian/pool/main/d/dav1d/>，上游 <https://downloads.videolan.org/pub/videolan/dav1d/>） | `/apps/emulators/krkr2/lib/libdav1d.so.7.0.0`（软链 `libdav1d.so.7`） | `10df16434ecadac2fdb4c25af8d6c77abd4068abbf2f52bb240e1fba7906473a` | BSD-2-Clause（另含 AOM Patent License 1.0） |
| speex（libspeex1） | 1.2.1-3；Debian arm64 包 `libspeex1_1.2.1-3_arm64.deb`（<https://ftp.debian.org/debian/pool/main/s/speex/>，上游 <https://gitlab.xiph.org/xiph/speex>） | `/apps/emulators/krkr2/lib/libspeex.so.1.5.2`（软链 `libspeex.so.1`） | `a3e2fae4428292bc7565ae9eefe49d184317f93b738fbeb1aefa205b525158d3` | BSD-3-Clause |

> 说明：speex 1.2.1-4（Debian sid）要求 GLIBC_2.43，设备为 2.41，故选用 1.2.1-3（需 ≤2.29）；dav1d 1.5.5 需 ≤2.34，兼容。

---

## 完整版发行仓库（本仓库）随附 `/apps` 组件

> 源码仓库（本仓库）不含任何模拟器二进制。完整发行版在 <https://github.com/jy02299515/Z4OS>：
> 根目录 = 本源码仓（同版本）+ `apps/`（设备 `/apps` 应用区）+ `legal/`（完整清单/许可证全文/源码说明/书面要约）。
> 逐组件版本/许可/源码见 `legal/COMPONENT-MANIFEST.tsv`；本文只列大类。

| 类别 | 组件（完整版内） | 许可 | 说明 |
|---|---|---|---|
| 独立模拟器 | PPSSPP（GPL-2.0+）、ARMSX2 3.0.3（GPL-3.0，含 malisx2 0.7.0 Vulkan 驱动 + Vulkan loader 1.3.274）、Dolphin（GPL-2.0+）、DSperate（GPL-3.0）、Ruffle（MIT/Apache-2.0）、Ren'Py（MIT）、KrKr2（见包内 licenses/）、ONScripter（GPL-2.0+）、PortMaster（GPL-3.0 + 自带 licenses/） | 各自许可 | 随完整版仓库；对应源码/补丁见 `legal/SOURCE-OFFER.md`；完整版不含 ROM/BIOS |
| 卡上 AppImage（现已并入 /apps） | Azahar（GPL-3.0）、Flycast（GPL-2.0）、Ymir（GPL-3.0） | GPL | 原在 `/media/roms/apps`；v0.3.0 移入 `/apps/emulators/apps/`，run.sh 改路径；约 147MB |
| libretro 核心 | easyrpg（GPL-2.0+）、fbneo（**non-commercial**）、fceumm（GPL-2.0）、gambatte（GPL-2.0）、genesis_plus_gx（**non-commercial**）、mgba（MPL-2.0）、mkxp-z（GPL-2.0+/3.0）、mupen64plus_next（GPL-2.0+）、pcsx_rearmed（GPL-2.0）、snes9x（**non-commercial**）；`flycast/mednafen_saturn .disabled`（GPL，未启用） | GPL / MPL / non-commercial | **non-commercial 核心仅限非商业使用** |
| 库 | SDL2（zlib）、OpenSSL（Apache-2.0）、xkbcommon（MIT）、wiliwili（GPL-3.0，libs 内为依赖/启动）= 见清单 | 各自许可 | 见 `legal/licenses/` |
| 字体/素材 | 思源黑体 **Noto Sans SC Medium 500**（SIL OFL 1.1）、文泉驿正黑（回退，GPLv2 + 字体嵌入例外）、DejaVu（Bitstream Vera）；图标/占位图 AI 辅助自制 | — | 见 `legal/licenses/`、`frontend/assets/fonts/` |
| 不在仓库 | ROM / BIOS / 游戏封面 / 存档 / 金手指 / 用户配置；Mali 用户态驱动等厂商专有二进制（在系统镜像） | — | 不入库 |

**重要**：`/apps/emulators/ps2/` 是唯一 PS2 运行时目录（ARMSX2 3.0.3 `squashfs-root` + `malisx2/0.7.0` + `vulkan` + `run.sh`）；v0.3.0 已删除旧 `ps2-303/`、`malisx2/0.6.1`、旧 run.sh 备份。
