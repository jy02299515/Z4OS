# Z4OS 显示栈：多栈支持，当前日常为 Sway / Wayland

> 更新：2026-12-27 ｜ 适用于 v0.4.1（系统镜像 v104 / apps v0.4.1）及之后
> 本文是当前显示栈的权威说明。**Z4OS 的显示栈是多支持的**：KMSDRM 直连、Wayland、XWayland 都可以用；当前（v0.3.6）三台设备的日常配置是 **Sway/Wayland（含 XWayland）**。不要把“当前日常用 Sway”误解为“只支持 Sway”。

## 1. 支持范围与当前口径

| 路径 | 支持 | 说明 |
|---|---|---|
| **KMSDRM 直连** | ✅ 可用，可选模式 | `frontend.mode=kmsdrm` 时由 SDL2 直接使用 KMS/DRM（无合成器）；UI、z4run/模拟器等按其能力运行。UI/z4run 保留原内嵌/PNG OSD，`z4os-osd` layer-shell 不启用；XF55H 不旋转。是保留的受支持显示路径，不是“已移除”或“只能救砖”。 |
| **Wayland** | ✅ 可用，当前日常 | 当前合成器为 **Sway**（`frontend.mode=sway`，Sway 1.10 / wlroots 0.18.2）；`z4os-ui`、`z4run`、独立模拟器、`z4os-osd` 均作为 Wayland 客户端在 Sway 会话内显示。源码也保留通用 `wayland`（cage）/`weston` 等模式分支。 |
| **XWayland** | ✅ 可用（在 Wayland/Sway 内） | `/etc/sway/z4os.conf` 开启 `xwayland enable`；Sway 栈向客户端提供 `DISPLAY=:0`，需要 X11/XWayland 的客户端可用。属于 Wayland 合成器兼容路径，不是另起一套无合成器直连。 |

**当前 v0.3.6 的日常运行方式**：XF55H、Pocket AIS、NGP45H 三台设备均设为 `frontend.mode=sway`，所以现在看到的 UI、libretro（z4run）、独立模拟器、统一 OSD 都走 **Sway/Wayland**。这是当前部署选择，不是对其它显示栈能力的否定。

“全栈换 Sway”在本文指当前日常路径：

- 前端 `z4os-ui` 在 Sway 的 Wayland 会话里运行（`SDL_VIDEODRIVER=wayland`，实际 `wayland/opengles2`）。
- libretro 宿主 `z4run` 及核心作为 Wayland 客户端在 Sway 里显示。
- 独立模拟器、Moonlight、PortMaster、Ren'Py、ONScripter、KrKr2、DSperate、Flash、Wii/PS2 等由 `z4watch`/启动器在 Sway 栈内运行；`Z4OS_STACK=sway` 时启动脚本选 `SDL_VIDEODRIVER=wayland`。
- 全局 OSD `z4os-osd` 是同一 Sway 会话里的 layer-shell overlay（音量自动、亮度仅手动 IPC、即时存/读档 toast）。
- 退出游戏、返回 UI 的切换仍由 supervisor 管理；全局 OSD daemon 可跟随会话重连。

> Sway 自己通过内核 DRM/KMS 驱动和 Mali/GBM 输出画面；而 KMSDRM 直连是另一条**支持的**路径（应用自己持有 DRM master，无需合成器）。两条都建立在内核 DRM/KMS 之上，区别是是否经过 Wayland 合成器。

## 2. Sway 栈的组件与启动链路（当前日常）

| 组件 | 当前职责 |
|---|---|
| `z4os-frontend-supervisor.sh` | 读 `/data/config/frontend.mode`。`sway` 时走 `run_sway`/`play_in_stack sway`；先起 Sway 并等输出就绪，再以 `WAYLAND_DISPLAY=<实际 wayland-N>`、`SDL_VIDEODRIVER=wayland`、`Z4OS_STACK=sway` 启动 UI/游戏。**v92 起同 Sway 会话复用**：UI 以 rc=200 让出后不再停 Sway；`start_sway` 若 `SWAY_PID` 存活直接复用，游戏结束回 UI 也在同一 Sway 内，避免每次 UI↔游戏重建 Sway 的约0.85s无plane空窗。前端 rc=0 正常退出/非 sway 模式/兜底 UI 或目标栈为 eMMC KMS 时才停 Sway 并清理 socket/lock（eMMC 工具结束后下一轮重建 Sway）。`read_needs()` 在 sway 模式下常规 launch 统一返回 `sway`，避免游戏再抢 DRM；**唯一特例**：`system=="emmc" && needs=="kms"` 的 eMMC 工具放行 KMS。其它模式仍按 `needs`/模式分派。 |
| `/usr/bin/z4os-sway` | Sway 启动 wrapper：默认 `XDG_RUNTIME_DIR=/run/z4os`、`WLR_NO_HARDWARE_CURSORS=1`，启动 Sway 前清 `WAYLAND_DISPLAY/WAYLAND_SOCKET` 防嵌套后端；读 DTB rotation 生成 `/run/z4os/sway-z4os.conf`，必要时追加 `output DSI-1 transform <ROT>`；若 `/apps/emulators/splash.png` 可读则追加 `output * bg /apps/emulators/splash.png fit` 让会话首帧即带过渡背景，再 `exec /usr/bin/sway -c ...`。 |
| `/etc/sway/z4os.conf` | 最小 kiosk 配置：`xwayland enable`、无 border、无 bar/swaybg、Wayland(app_id) 与 XWayland(class) 窗口全屏；不写 `exec`（由 supervisor 启客户端）。不写死 transform。 |
| `z4os-ui` | C + SDL2 kiosk 前端；Sway 下 Wayland/OpenGL ES 2。音量自绘在 daemon 可用时抑制，KMSDRM 等直连模式保留旧内嵌 OSD。 |
| `z4run` | libretro 宿主；Sway 下 Wayland 客户端；音量与即时存读档提示用统一 OSD daemon，失败保留 PNG 回退。 |
| `z4watch` | 独立模拟器/游戏看护与退出键处理；只 ensure 全局 OSD daemon，不再每会话 fork/kill OSD。 |
| `z4os-osd` | 常驻 daemon + Unix socket `/run/z4os/osd.sock`；`flock(/run/z4os/osd.lock)` 单实例；自动监听 `/data/config/volume`（亮度自动关联暂移除，`bright N` 仅手动）；layer-shell overlay，空 input region/keyboard none；仅 Sway 栈启用。 |
| `z4os-splash` | initramfs 启动图按 DTB rotation 旋转；XF55H 横屏。 |

Sway 版本基线：Sway 1.10、wlroots 0.18.2、wayland-protocols 1.39、XWayland 24.1.13、seatd 0.9.1（v74 起随 Sway rootfs 提供；v0.3.6/v82 保持）。

## 3. 旋转与逻辑分辨率（当前 Sway 栈）

- `z4os-sway` 从 DTB `rotation` 属性（big-endian）读取方向；XF55H DTB rotation=90 → `output DSI-1 transform 90` → 前端逻辑分辨率 **1280×720**。AIS/NGP45H 的 DTB 无 rotation → 不追加 transform（normal）→ **1024×768**。
- `z4os-platform.sh` 的 `platform.json` 提供 `screen.w/h`（Sway 下为逻辑尺寸）、`native_w/native_h`、`rotation`；`video_modes` 同时列出 `kmsdrm`、`wayland`、`weston`、`sway`，Sway 下 `video_mode` 规范化为 `wayland`，**实际选哪条路径以 `/data/config/frontend.mode` 为准**（`sway` 当前日常；`kmsdrm` 可选直连；`wayland`/`weston` 等旧模式名保留）。
- `/boot/dtbselect`（或 `dtbselect.ps1`）选机型 DTB；旋转跟随所选 DTB。默认 DTB 是 `z4os-pocket-ais`，NGP45H 要选 `z4os-ngp45h`，XF55H 选 `z4os-xf55h`。

## 4. 如何选择显示栈（多栈能力保留）

- **当前日常配置（v0.3.6 三台均如此；v90 起新刷/空数据默认）**：`/data/config/frontend.mode` 为 `sway`（一行）。**v90 起 build/30-image 的 data seed 与 supervisor/platform/start 等缺省分支都为 `sway`，全新刷机不再需要手工 echo sway**。之前 v0.3.5/v0.3.6 镜像的旧 seed 仍是 `kmsdrm`；已有旧设备/自设 kmsdrm 的保持原值，可写回 `sway` 并重启 `z4os-frontend` 切换。
- **v90 自动安全阀**：supervisor 在 sway 模式下统计快速异常退出（本次运行不足 60 秒；`rc=0`、`rc=200` 主动让出、信号 129/130/143 部署终止不计）；稳定运行 ≥60 秒后计数清零。连续 3 次快速失败→原子写 `/data/config/frontend.mode=kmsdrm`（持久），写 `/data/logs/frontend-fallback.json` 和日志，并立即以 KMS 重试；若写 mode 失败则设 `force_kms=1` 在本 supervisor 进程内回退，日志会明确标出。要重新尝试 Sway：把 mode 写回 `sway` 并重启前端/设备；回退 KMS 下没有统一 OSD，PPSSPP2.0.2 等 Wayland-only 应用不可用，仅作安全阀。
- **KMSDRM 直连（仍受支持，可选）**：`/data/config/frontend.mode` 写 `kmsdrm` 并重启前端。UI/z4run 走旧内嵌/PNG OSD（无 Sway layer-shell OSD；`z4os-osd` 不启动），XF55H 不旋转；**PPSSPP 2.0.2 为 SDL3 Wayland-only，KMSDRM 下不可运行**，其它应用按其 Wayland/X11 需求选择。适合需要直接 KMS/DRM 的场景或不依赖合成器的环境。不要把 KMSDRM 描述成已删除/仅历史。
- **其它 Wayland/X11 合成器模式**：源码保留 `wayland`（cage）/`weston` 等分支与旧单元，按对应模式配置使用；v0.3.6 当前三台实机日常验证的是 Sway/Wayland（Sway 内 XWayland 可用）。文档中的旧 cage/weston 实验数据可作历史参考，不代表当前日常配置，也不等于删除这些路径。
- **当前平台约定**：以系统侧最后一次更新为准；本仓库当前架构说明以本文件 + v0.3.6 release notes 为准。

## 5. 相关文件

- `system/board/z4os/scripts/z4os-frontend-supervisor.sh`（sway 栈与其它模式分派）/ `z4os-platform.sh`（逻辑屏/旋转/模式字段）
- `system/board/z4os/overlay/usr/bin/z4os-sway` / `overlay/etc/sway/z4os.conf`
- `frontend/src/input.c` / `frontend/z4os-osd.c` / `frontend/include/osd_client.h`
- 验证记录：`docs/changelog.md` 的 v0.3.6 明细、`docs/release-notes-v0.3.6-short.md`
