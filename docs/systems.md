# Z4OS 机种支持总表

> 更新：2026-12-24（仅显示栈列/显示后端行更新为 v0.3.6 三机型当前日常 Sway/Wayland；多栈能力见 display-stack.md；其他性能与备注保留历史实测记录）
> 设备：Xifan NGP45H / Pocket AIS / XF55H（RK3562 4×A53 / Mali-G52 / 2GB）
> 前端：z4os-ui（自研 C/SDL2，Sway/Wayland）

## 一、总览

| 项 | 数量 |
|---|---|
| 前端展示机种 | **20**（含"全部"标签则 21） |
| 已验证可玩 | **20 / 20** ✅ |
| 已配置但未上前端展示 | 6（easyrpg / lynx / pce / ws / r18 / wolf） |
| 引擎形态 | libretro 核心 **16** + 独立程序 **10** |

## 二、已验证机种（20）

### A. libretro 核心（走 z4run 宿主）

| 机种 | 核心 | 显示 | 存档 | 状态 | 实测/备注 |
|---|---|---|---|---|---|
| **GBA** | mgba | Sway（Wayland） | `SAVES/gba/` | ✅ | 正常 |
| **SFC** | snes9x | Sway（Wayland） | `SAVES/sfc/` | ✅ | 正常 |
| **FC** | fceumm | Sway（Wayland） | `SAVES/fc/` | ✅ | 正常 |
| **GB** | gambatte | Sway（Wayland） | `SAVES/gb/` | ✅ | 59fps，音频欠载 0 |
| **GBC** | gambatte | Sway（Wayland） | `SAVES/gbc/` | ✅ | 正常 |
| **MD** | genesis_plus_gx | Sway（Wayland） | `SAVES/md/` | ✅ | 正常 |
| **街机** | fbneo | Sway（Wayland） | `SAVES/fbneo/` | ✅ | 正常 |
| **PS1** | pcsx_rearmed | Sway（Wayland） | `SAVES/psx/` | ✅ | 铁拳 3 可跑 |
| **N64** | mupen64plus_next | Sway（Wayland） | `SAVES/n64/` | ✅ | **43~45fps** |
| **RPGMK** | mkxp-z | Sway（Wayland） | `SAVES/easyrpg/`、`SAVES/mkxp/`（按识别引擎；兜底 `SAVES/rpgmk/`） | ✅ | 正常 |

### B. 独立程序（自带启动器）

| 机种 | 引擎 | 显示 | 存档 | 状态 | 实测/备注 |
|---|---|---|---|---|---|
| **NDS** | **DSperate v4.2.0**（GPLv3，内置 FreeBIOS） | **Sway（Wayland）** | `SAVES/nds2/.config/dsperate/` | ✅ 运行正常 | **2026-12-05 从 DraStic 换装**：中文菜单、GPU 3D(Vulkan) 可用、L1+START 呼菜单；旧 DraStic 保留可回滚（见 `Z4OS-NDS-DSperate.md`） |
| **PSP** | PPSSPP | Sway（Wayland）+ GLES/Vulkan | `SAVES/ppsspp/` | ✅ | **30fps 满速**（啪嗒砰/战神） |
| **PS2** | ARMSX2（Qt + **GLES**） | Sway（Wayland） | 卡 `SAVES/ps2/{memcards,sstates}`（有卡；无卡 `/data/ps2-home`） | ✅ | **超频 2.2GHz 后：复杂场景 50fps、简单场景满 60fps**（合金弹头5，2026-12-05 实测）。**分场景**：AVG/2D 日常正常（传颂之物）；**FMV 过场动画卡顿**（IPU 视频解码吃 CPU）。Vulkan 不可用 |
| **KRKR** | KiriKiri2 | Sway（Wayland） | 游戏目录 | ✅ | 正常 |
| **ONS** | ONScripter | Sway（Wayland） | `SAVES/ons/` | ✅ | 正常 |
| **Flash** | Ruffle/flash | Sway（Wayland） | `SAVES/flash/` | ✅ | 正常 |
| **DC** | Flycast 独立版 | Sway（Wayland） | 卡 `SAVES/dc/data`（无卡 `/data/flycast-home`） | ✅ | **49~53fps**；旧 libretro flycast 已 `.disabled`，旧 `SAVES/dc/*.srm` 为遗留 |
| **SS** | Ymir 独立版 | Sway（Wayland） | 卡 `SAVES/saturn/ymir`（无卡 `/data/ymir-home`） | ✅ | **33.6fps**；旧 mednafen_saturn 已 `.disabled`，旧 `SAVES/saturn/*.srm` 为遗留 |
| **Ren'Py** ⭐ | 官方 ARM SDK 8.6.2 | **Sway（Wayland）+ GLES** | 游戏目录 `game/saves/` | ✅ | 2026-12-01 打通 |
| **Wii / GC** ⭐ | Dolphin（ROCKNIX nogui） | Sway（Wayland）+ Vulkan | 卡 `SAVES/dolphin/{gc,wii}`（有卡；无卡 `/data/dolphin-home`）；即时存档 `StateSaves` 同步切卡 `SAVES/dolphin/states` | ✅ | 2026-12-02 打通输入。**分游戏**：**水晶防线R2（WiiWare）** Speed 100% / 50fps（满速）；星之卡比 Wii 60~67% / 35~49fps（CPU 单核受限） |

## 三、已配置待验证（6）

| 机种 | 引擎 | 说明 |
|---|---|---|
| **easyrpg** | easyrpg（libretro） | RPG Maker 2000/2003，无素材 |
| **Lynx** | handy（libretro） | 雅达利 Lynx，无素材 |
| **PCE** | mednafen_pce_fast | PC Engine，无素材 |
| **WS** | beetle_wswan | WonderSwan，无素材 |
| **R18** | NW.js | 独立程序，已配置未系统验证 |
| **WOLF** | 自研 Rust 运行时 | 另一会话开发中，未集成 |

## 四、关键技术决策（速查）

| 主题 | 结论 |
|---|---|
| **显示后端（多栈支持）** | **KMSDRM 直连、Wayland、XWayland 均可用**；v0.3.6 三台当前日常配置均为 **Sway/Wayland（含 XWayland）**：UI、z4run、独立模拟器、统一 OSD 都是 Sway 会话内 Wayland 客户端（`frontend.mode=sway`）。KMSDRM 直连等是保留的可选模式，不是已移除。详见 `docs/display-stack.md` |
| **GPU 驱动** | 系统默认 **g29p1**（Vulkan 1.3.303 + GLES 3.2）；G24p0 已移除。malisx2 仅备选（Wii/PSP 实测无提升） |
| **音频** | 纯 **ALSA**（无守护进程）。各引擎音量留余量：z4run 80%、PPSSPP 78%、PCSX2 78%、Dolphin 70% |
| **音频欠载** | 根因＝核心按帧产音频而帧率不足；z4run 用「缓冲 4096 + 预填 100ms + 欠载保持样本」缓解 |
| **退出方式** | SELECT+START（z4watch 看护，独立于模拟器） |
| **存档约定** | libretro 系 `SAVES/<引擎>/<rom>.srm+.state`；PSP `SAVES/ppsspp`；NDS `SAVES/nds2`；ONS `SAVES/ons`；Flash `SAVES/flash`；PS2 `SAVES/ps2`；Dolphin `SAVES/dolphin`（含即时存档 `states`）；3DS `SAVES/3ds/data`；DC `SAVES/dc/data`；SS `SAVES/saturn/ymir`；PS2/Dolphin 由自身脚本有卡→卡、无卡→`/data`；3DS/DC/SS 由 `z4os-saves.sh` 软链切换（有卡→卡、无卡→`/data`）；PSP/NDS/ONS/Flash 直接指卡 HOME（无卡无回退）；Ren'Py/KrKr/RPGMK-MV 跟随游戏目录；WOLF 暂内部 profile。旧 `SAVES/dc/*.srm`、`SAVES/saturn/*.srm` 为 libretro 时代遗留，现独立版不读。 |

## 五、性能一览（实测）

| 机种 | 帧率 | 瓶颈判定 |
|---|---|---|
| GB / GBA / FC / SFC / MD / 街机 | 满速（~60） | 无 |
| PS1 | 满速 | 无 |
| N64 | 43~45 | CPU |
| SS | 33.6 | CPU |
| DC | 49~53（重载场景 40） | **CPU 单核** |
| PSP | 30（满速） | 无 |
| PS2 | 50~60（合金弹头5，**已开 2.2G 超频**）｜AVG 正常｜**FMV 卡顿** | GPU/CPU 混合；**FMV 是 IPU 软解，CPU 重** |
| Wii/GC | **分游戏**：水晶防线R2(WiiWare) 50fps@Speed100%；卡比 Wii 35~49（Speed 60~67%） | 重载作品 **CPU 单核（cpu3 100%）**；轻量作品满速 |

## 六、待办

1. ~~WiiWare 小游戏性能测试~~ ✅ 已完成：水晶防线 R2 满速（Speed 100% / 50fps）
2. 每游戏设置功能（分辨率/后端/音量，见接续点设计草案）
3. 系统级 ALSA dmix + 大缓冲兜底（建议系统侧）
4. 4 个无素材机种补测试（Lynx/PCE/WS/easyrpg）
5. WOLF 集成（另一会话）
6. 官方 Dolphin arm64 阻塞点：X11 需要 `VK_KHR_xcb_surface`，当前驱动只有 wayland 表面


## 附：评估过但**不做**的机种

| 机种 | 结论 | 理由 |
|---|---|---|
| **3DS** | ❌ 不做（2026-12-05 评估） | ①**官方没有 Linux aarch64 构建**（只有 x86_64 AppImage + Android arm64 核心，后者依赖 bionic 无法在 glibc 加载）②2127.0"重大性能更新"里对我们有效的只有**性能回归修复**；Mali +15% 那条是 **Android ADPF 专属**，Linux 用不上 ③需自己交叉编译（CMake≥3.25 + C++20 + Qt6 + oaknut），工具链大概率不满足 ④即便编出来，3DS（2×ARM11@268MHz + PICA200）在 A53@2.2GHz / 2GB 上预期 **5~15fps**，硬件瓶颈无法绕过 |
| 来源 | 若将来换更强硬件再评估 | `azahar-emu/azahar` 2127.1 release 资产清单、Void/Arch aarch64 打包、`azahar-libretro-android-arm64` 资产 |

> 判断原则：**能官方拿到 aarch64 构建 + 预期能到 20fps 以上** 才值得投入；否则不折腾。
