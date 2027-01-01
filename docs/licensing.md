# Z4OS 开源素材与许可证清单

> 建立：2026-12-06 ｜ 用途：开源发布前逐项核对，避免把**有版权风险的素材**带进仓库。
> 原则：**能自制的自制，必须引用的只引用"名字"不引用"素材"**；任何来源不明的文件一律不入库。

---

## 一、红线（绝对不能入库）

| 类别 | 说明 |
|---|---|
| **ROM / 游戏镜像** | 全部在用户自己的 ROM 卡（`/media/roms`），仓库里一个都不能有 |
| **BIOS / firmware dump** | `bios9.bin`、`bios7.bin`、`firmware.bin`、Saturn BIOS、PS1 BIOS 等，均属主机固件，禁止分发 |
| **商业游戏封面 / 截图 / 音乐** | 游戏封面即使来自网络抓取也属发行商素材，只能存在用户卡上，不进仓库 |
| **官方 logo / 商标素材** | PlayStation、Nintendo、SEGA 等官方 logo、字体、开机画面 |
| **真实平台 UI 截图** | 如 DS 菜单、PS 开机画面截图（用于文档也不行） |
| **AI 生成但来源可疑的素材** | 若使用了"某角色/某作品风格"的提示词，视为有风险，替换为原创 |

---

## 二、我方原创素材（可随代码开源）

| 素材 | 位置 | 说明 |
|---|---|---|
| 前端代码 `z4os-shell.c` / `frontend/z4run.c` / `z4watch.c` 等 | `frontend/` | 自写 |
| **模拟器/机种图标**（17 张） | `/apps/assets/icons/` | 用户自制，纯设备图，**无文字、无官方 logo**；造型与真机"接近但不同"（如 GBC 已去掉红色帽子） |
| **无封面占位图**（20 张） | `/apps/assets/covers/pool/` | 原创角色（Zero4 OS 吉祥物）+ 系统标 + `NO COVER` + 通用分级角标 `ALL`（模仿分级制度，非真实分级标识） |
| 启动画面 / 主题色 / 布局 | `frontend/` | 自设计 |
| 文档 | `*.md` | 自写 |

**AI 生成素材声明**：上述图标与占位图为项目作者使用 AI 绘图工具生成并二次调整，**不含任何现有作品的角色、标志或可识别元素**；随项目以项目许可证发布。

---

## 三、第三方组件与许可证

### 3.1 随我们代码一起分发的

| 组件 | 用途 | 许可证 | 注意事项 |
|---|---|---|---|
| **SDL2** | 窗口/输入/渲染 | zlib | 保留版权声明 |
| **SDL2_ttf** | 文字渲染 | zlib | 依赖 FreeType（FTL/GPLv2 双许可，通常用 FTL） |
| **stb_image / stb_image_write** | PNG/JPEG 解码、截图 | MIT / Public Domain | 保留头部声明 |
| **libdrm** | KMS 直出 | MIT | — |
| **Noto Sans SC Medium 500** | 主 UI / OSD / eMMC 工具字体（中文、英文、数字、标点统一） | **SIL OFL 1.1** | 随 apps 载荷分发；许可 `frontend/assets/fonts/LICENSE-NotoSansSC.txt`（OFL 1.1 全文）；上游 notofonts/noto-cjk |
| **文泉驿正黑** `wqy-zenhei.ttc` | 回退字体（Noto 缺失时） | **GPLv2 + 字体嵌入例外** | 可嵌入/随系统分发；仓库需附许可证全文与出处 |
| DejaVu Sans | 备用字体 | Bitstream Vera 许可（宽松） | 附许可证 |

### 3.2 运行在系统里、不随我们仓库分发的

| 组件 | 许可证 | 说明 |
|---|---|---|
| flycast / mgba / gambatte / snes9x / genesis_plus_gx / fceumm / FBNeo / mednafen_saturn / mupen64plus-next / pcsx_rearmed / easyrpg / mkxp-z | GPL 家族（各版本） | 由系统镜像提供，**我们只调用、不分发源码**；若镜像公开则需按各自许可证提供源码 |
| PPSSPP | GPLv2+ | 同上；我们自编的版本要开源（含修改） |
| ARMSX2（PCSX2 衍生） | GPLv3 | 同上 |
| Dolphin | GPLv2+ | 同上 |
| DSperate | GPLv3 | 同上 |
| PortMaster | 见其仓库 | 仅作外部工具调用 |
| wiliwili | GPLv3 | 独立程序，放用户卡上 |
| **Mali 用户态驱动（libmali blob）** | **专有** | **不可开源**；系统镜像若公开需说明"含厂商专有二进制"，或只发布构建脚本 |

---

## 四、商标与平台名称使用

- 前端分类名（`DC / PS1 / N64 / SFC / GB / GBA / GBC / MD / Saturn / FC / 街机 / WOLF` 等）属于**兼容性描述**（"本前端可启动该平台的游戏"），属**指示性合理使用**；
- **不得**使用官方 logo、官方字体或官方开机画面来装饰这些名称；
- 图标为"接近但不同"的差异化造型，不复制真机细节与标识；
- 文档中提及商标时加注："PlayStation、Nintendo、SEGA 等为其各自所有者的商标，本项目与其无隶属关系"。

---

## 五、发布前待办

| # | 事项 | 状态 |
|---|---|---|
| 1 | 确定**项目自身许可证**（建议 GPLv3 与生态一致；或 MIT 更宽松） | **待用户决定** |
| 2 | 添加 `LICENSE` 文件 | 待做 |
| 3 | 添加 `THIRD-PARTY-NOTICES.md`（汇总上表 + 各许可证全文） | 待做 |
| 4 | 字体许可证全文放到 `frontend/assets/fonts/LICENSE-wqy.txt` | 待做 |
| 5 | 仓库初始化时确认 **`.gitignore` 排除** `/media/roms`、`*.bin`(BIOS)、`*.iso/*.chd/*.zip`(ROM)、`*.png` 中的游戏封面 | 待做 |
| 6 | 截图/演示素材自查：画面里不能出现商业游戏封面或主机 UI 截图 | 待做 |
| 7 | 清理硬编码：设备 IP、SSH key 路径、用户名（见待办 P3 #14） | 待做 |

---

## 交叉引用（2026-12-06）

系统侧侧另有一份**镜像发布检查清单**：`Z4OS/docs/发布检查清单.md`
（含 `frontend/tools/release-check.sh` 自动检查镜像里有没有个人 WiFi 凭据 / 个人数据 / 关键命令）。
两份分工：本文件管**素材与许可证**，那份管**镜像内容与发布门禁**；发版时两份都要过。

---

## 2026-12-17 状态更新（v0.3.0 完整版）

- 项目许可确定为 **GPL-3.0**（仓库 `LICENSE`；LICENSES/ 含 GPL-3.0/GPL-2.0/OFL-1.1）。
- 第三方声明：`THIRD-PARTY-NOTICES.md`（本仓库）+ 完整版仓库 `legal/`（`THIRD-PARTY-NOTICES.md`、`COMPONENT-MANIFEST.tsv`、`licenses/`、`SOURCE-OFFER.md`）。
- 完整版仓库 = 本源码仓 + `apps/`（`/apps` 应用区，含模拟器/核心/库/字体/工具）+ `legal/`；**不含 ROM/BIOS/封面/存档/厂商专有 blob（Mali 等）**。
- 三个 AppImage 模拟器（Azahar/Flycast/Ymir）已从 ROM 卡 `/media/roms/apps` 移入 `/apps/emulators/apps/`，随完整版仓库分发（GPL：Azahar 3.0、Flycast 2.0、Ymir 3.0）。
- PS2 运行时整合为单一 `/apps/emulators/ps2/`（ARMSX2 3.0.3 + malisx2 0.7.0 + Vulkan loader）；删除 `ps2-303/`、`malisx2/0.6.1`。
- **non-commercial 核心**（FBNeo / Genesis Plus GX / Snes9x 等）只限非商业使用；完整版 README/legal 有显著声明。
- 关于页文案（`/apps/assets/legal/about.txt`）已更新到 v0.3.0；兜底文案在 `frontend/src/ui_about.c` 同步。
