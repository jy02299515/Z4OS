# Z4OS 显示栈（v0.3.6 起）：三机型统一 Sway / Wayland

> 更新：2026-12-24 ｜ 适用于 v0.3.6（系统镜像 v82 / apps v0.3.6）及之后
> 本文是当前显示架构的权威说明；旧设计评审、早期实验记录中的 KMSDRM / cage / Weston 描述属于历史或回退说明。

## 1. 当前结论：日常显示栈是 Sway

**XF55H、Pocket AIS、NGP45H 三台机型统一使用 Sway（Wayland 合成器）**。这里的“全栈换 Sway”指：

- 前端 `z4os-ui` 在 Sway 的 Wayland 会话里运行（`SDL_VIDEODRIVER=wayland`，实际 `wayland/opengles2`）。
- libretro 宿主 `z4run` 及核心作为 Wayland 客户端在 Sway 里显示。
- 独立模拟器、Moonlight、PortMaster、Ren'Py、ONScripter、KrKr2、DSperate、Flash、Wii/PS2 等由 `z4watch`/启动器在 Sway 栈内运行；`Z4OS_STACK=sway` 时启动脚本选 `SDL_VIDEODRIVER=wayland`。
- 全局 OSD `z4os-osd` 是同一 Sway 会话里的 layer-shell overlay（音量自动、亮度仅手动 IPC、即时存/读档 toast）。
- 退出游戏、返回 UI 的切换仍由 supervisor 管理；全局 OSD daemon 可跟随会话重连。

**KMSDRM 直连不再是日常路径**。`frontend.mode=kmsdrm`（以及历史上 cage/weston 分支）仅为恢复/回退或旧工具保留，不能当作当前三机型目标架构。少数离线/恢复工具（如 eMMC 工具）自身仍直接用 SDL2 KMSDRM，这是独立工具属性。

> Sway 自己当然仍通过内核 DRM/KMS 驱动和 Mali/GBM 输出画面；说“KMSDRM 只是回退”指的是 **应用直接独占 KMS/DRM 的旧客户端路径**，不是去掉内核 DRM 驱动。

## 2. 组件与启动链路

| 组件 | 当前职责 |
|---|---|
| `z4os-frontend-supervisor.sh` | 读 `/data/config/frontend.mode`。`sway` 时走 `run_sway`/`play_in_stack sway`；先起 Sway 并等输出就绪，再以 `WAYLAND_DISPLAY=<实际 wayland-N>`、`SDL_VIDEODRIVER=wayland`、`Z4OS_STACK=sway` 启动 UI/游戏。退出时关 Sway 并清理 socket/lock。`read_needs()` 在 sway 模式下对所有 launch 统一返回 `sway`，避免游戏再抢 DRM。 |
| `/usr/bin/z4os-sway` | Sway 启动 wrapper：默认 `XDG_RUNTIME_DIR=/run/z4os`、`WLR_NO_HARDWARE_CURSORS=1`，启动 Sway 前清 `WAYLAND_DISPLAY/WAYLAND_SOCKET` 防嵌套后端；读 DTB rotation 生成 `/run/z4os/sway-z4os.conf`，必要时追加 `output DSI-1 transform <ROT>`，再 `exec /usr/bin/sway -c ...`。 |
| `/etc/sway/z4os.conf` | 最小 kiosk 配置：`xwayland enable`、无 border、无 bar/swaybg、Wayland(app_id) 与 XWayland(class) 窗口全屏；不写 `exec`（由 supervisor 启客户端）。不写死 transform。 |
| `z4os-ui` | C + SDL2 kiosk 前端；Sway 下 Wayland/OpenGL ES 2。音量自绘在 daemon 可用时抑制，KMS 回退保留旧内嵌 OSD。 |
| `z4run` | libretro 宿主；Sway 下 Wayland 客户端；音量与即时存读档提示用统一 OSD daemon，失败保留 PNG 回退。 |
| `z4watch` | 独立模拟器/游戏看护与退出键处理；只 ensure 全局 OSD daemon，不再每会话 fork/kill OSD。 |
| `z4os-osd` | 常驻 daemon + Unix socket `/run/z4os/osd.sock`；`flock(/run/z4os/osd.lock)` 单实例；自动监听 `/data/config/volume`（亮度自动关联暂移除，`bright N` 仅手动）；layer-shell overlay，空 input region/keyboard none。 |
| `z4os-splash` | initramfs 启动图按 DTB rotation 旋转；XF55H 横屏。 |

Sway 版本基线：Sway 1.10、wlroots 0.18.2、wayland-protocols 1.39、XWayland 24.1.13、seatd 0.9.1（v74 起随 rootfs 提供；v0.3.6/v82 保持）。

## 3. 旋转与逻辑分辨率

- `z4os-sway` 从 DTB `rotation` 属性（big-endian）读取方向；XF55H DTB rotation=90 → `output DSI-1 transform 90` → 前端逻辑分辨率 **1280×720**。AIS/NGP45H 的 DTB 无 rotation → 不追加 transform（normal）→ **1024×768**。
- `z4os-platform.sh` 的 `platform.json` 提供 `screen.w/h`（Sway 下为逻辑尺寸）、`native_w/native_h`、`rotation`；`video_modes` 仍包含 `kmsdrm`、`wayland`、`weston`、`sway`（历史兼容值），Sway 下 `video_mode` 规范化为 `wayland`，**是否切换 sway 以 `/data/config/frontend.mode` 为准**。不要仅凭 `video_modes` 列表认为四条栈都是当前受支持路径。
- `/boot/dtbselect`（或 `dtbselect.ps1`）选机型 DTB；旋转跟随所选 DTB。默认 DTB 是 `z4os-pocket-ais`，NGP45H 要选 `z4os-ngp45h`，XF55H 选 `z4os-xf55h`。

## 4. 如何启用 Sway / 回退

- **当前发布目标路径**：`/data/config/frontend.mode` 内容为 `sway`（一行）。v0.3.6/v82 的通用镜像数据 seed 仍保留 `kmsdrm` 作为安全回退；刷 v0.3.5/v0.3.6 通用镜像后按发布说明安装 apps、选对 DTB、把 mode 写成 `sway` 并重启 `z4os-frontend`/设备，日常显示栈才是 Sway。现有已配置的三台开发设备均已设为 sway。
- **KMSDRM 回退**：把 `/data/config/frontend.mode` 改回 `kmsdrm` 并重启前端。此时走旧的直接 KMS/DRM 路径，UI/z4run 保留旧内嵌 OSD（无 Sway layer-shell OSD；`z4os-osd` 不启动），XF55H 不旋转，且 **PPSSPP 2.0.2 为 SDL3 Wayland-only，KMS 下不可运行**。只在 Sway 故障/恢复时使用。
- **历史 cage/weston 分支**：源码与旧 systemd 单元可能仍有轨迹（用于旧实验或兼容），不是 v0.3.6 发布验证路径；不要用旧文档的 `cage`/`weston`/三栈并存说明判断当前架构。当前平台文档以系统侧 `docs/平台接口约定.md` 最新版本和本仓库 `docs/display-stack.md` 为准。

## 5. 相关文件

- `system/board/z4os/scripts/z4os-frontend-supervisor.sh`（sway 栈）/ `z4os-platform.sh`（逻辑屏/旋转）
- `system/board/z4os/overlay/usr/bin/z4os-sway` / `overlay/etc/sway/z4os.conf`
- `frontend/src/input.c` / `frontend/z4os-osd.c` / `frontend/include/osd_client.h`
- 验证记录：`docs/changelog.md` 的 v0.3.6 明细、`docs/release-notes-v0.3.6-short.md`
