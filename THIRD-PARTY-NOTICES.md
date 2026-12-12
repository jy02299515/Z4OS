# 第三方组件与许可证

本项目以 **GPL-3.0** 发布。以下组件随代码分发或作为运行时依赖；各自的许可证与出处如下。

## 随仓库分发

| 组件 | 用途 | 许可证 | 位置 |
|---|---|---|---|
| **Source Han Sans Lite**（思源黑体） | 中文 UI 字体（可选回退） | SIL Open Font License 1.1（见 `frontend/assets/fonts/LICENSE-SourceHanSans.txt`） | `frontend/assets/fonts/SourceHanSansLite.ttf` |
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
| **文泉驿正黑** `wqy-zenhei.ttc` | 中文 UI 字体（系统字体） | GPLv2 + 字体嵌入例外 |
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
