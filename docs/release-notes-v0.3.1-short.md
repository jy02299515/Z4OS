# Z4OS v0.3.1（短版 Release Notes）

> 2026-12-17 · v0.3.0 实机反馈修复版（DC 声音/全屏、SS 秒退/UI 闪屏、Ymir 配置固化）

## 中文

v0.3.1 是 v0.3.0 的实机修复版（没有新功能，主要修 DC / SS）：

### DC（Flycast）
- **没声音修好了**：根因是 ALSA 被 PipeWire 占用（12-15 起的 mono/pipewire 音频方案），而 `run.sh` 强制 `SDL_AUDIODRIVER=alsa` → `SDL_OpenAudioDevice failed: ALSA ... Device or resource busy` → Running without audio
  - 改为 `SDL_AUDIODRIVER=pulseaudio` + 按需拉起 `pipewire-pulse`；`[audio] backend` 从无效值 `vulkan` 改 `auto`
- **画面上移 + 底部黑条修好了**：根因是 Flycast GLES 构建无视 `fullscreen/maximized` 配置；SDL2 Wayland 的 libdecor 装饰把 1024×768 内容扣成 **1016×728**
  - `run.sh` 加 `SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR=0`；配置改 `fullscreen=yes / maximized=no / width=1024 / height=768 / left=0 / top=0`；新增 `emu.cfg.seed` 种子配置
  - 日志确认 `Screen DPI ... size 1024 x 768`

### SS（Ymir，12-09 nightly AppImage）
- **秒退修好了**：Ymir 是 SDL3 程序，`run.sh` 强制 `SDL_AUDIODRIVER=alsa` → 音频初始化失败直接 `exit(0)`（UI/游戏都秒退）
  - 改为 `SDL_AUDIODRIVER=pulseaudio` + 按需 `pipewire-pulse`；并清理残留 Ymir 实例（单实例锁会让新实例直接退出）
- **UI 动虚拟光标黑块闪屏修好了**：游戏正常，仅 Ymir GUI（无 ROM）移动光标时黑块从右上扩散
  - `GraphicsBackend` 固定 `SDLRenderer`（GLES）；**UI 模式再加 `SDL_RENDER_DRIVER=software` + `-f`**；游戏走 SDLRenderer/GLES（实测与 Vulkan 无明显差别）
  - `run.sh` 自动把 `Ymir.toml` 的 `GraphicsBackend` 设成 `SDLRenderer`；缺配置用 `Ymir.toml.seed` 种子（避免首启默认 Vulkan 又闪）
- 关于官方 v0.4.x：v0.4.2（12-13）才正式引入 Vulkan；本机 AppImage 是 pkgforge 2026-12-02 nightly（含 Vulkan 开发代码）。曾试官方 v0.4.3 aarch64 tar，本机 <1s 静默退出，未采用（manifest 已注明）
- 其他：DC 640×480 内部比例等设置不变；PS2 / 3DS / 其余功能与 v0.3.0 相同

### 升级方式
- 源码 / 完整版仓库：main 到 **`v0.3.1`**（含 `apps/` + `legal/`，同 v0.3.0 完整版结构）
- 只升级现有设备：替换 `apps/frontend/z4os-ui`（先停 `z4os-frontend`）与 `apps/assets/legal/about.txt`；并同步 `apps/emulators/dc-flycast/{run.sh,emu.cfg.seed}`、`apps/emulators/saturn-ymir/{run.sh,Ymir.toml.seed}`；然后 `systemctl restart z4os-frontend`
- 版本号：`0.3.0 → 0.3.1`（设置页/系统信息/关于页）

## English

v0.3.1 (2026-12-17) — device-test hotfix for v0.3.0 (DC sound/fullscreen, SS crash/UI flicker, Ymir config):

- **DC (Flycast)**: audio fixed (`SDL_AUDIODRIVER=pulseaudio` + on-demand `pipewire-pulse`, `[audio] backend=auto`; ALSA was held by PipeWire); fullscreen fixed (`SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR=0`, 1024×768 no-maximize config + `emu.cfg.seed`) — was 1016×728 shifted with bottom black bar
- **SS (Ymir)**: immediate exit fixed (SDL3 audio → `pulseaudio` + `pipewire-pulse`; stale single instances cleared); UI flicker fixed (global `SDLRenderer`/GLES, UI mode `SDL_RENDER_DRIVER=software` + `-f`); `run.sh` forces `GraphicsBackend='SDLRenderer'` and uses `Ymir.toml.seed` for fresh profiles
- Upstream note: Ymir v0.4.2 (12-13) introduced Vulkan; AppImage is pkgforge 2026-12-02 nightly; official v0.4.3 tar exits silently on this device, not adopted
- Same full repo structure as v0.3.0 (`apps/` + `legal/`); 关于页显示 0.3.1
