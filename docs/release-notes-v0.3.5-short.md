# Z4OS v0.3.5（短版 Release Notes）

> 2026-12-23 · 全机型 sway + PPSSPP 2.0.2（SDL3/Wayland）+ 系统 v72–v78 + 源码/制品分离发行

## 中文

### 下载与校验

- **源码**：tag `v0.3.5`；`main` 为纯源码树，GitHub 自动生成源码归档。旧的 `v0.3.4` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.3.5.tar.zst`：**421,954,904 字节**，SHA-256 `c8ccff47b45a18c5f63e64e4896a0662a9700b22142c40d0d1ae888a6ff296b6`；内含 `/apps` 全量载荷（root 下解包）。
- 其中 `apps/frontend/z4os-ui` 为 v0.3.5 **aarch64 ELF**：**470,200 字节**，MD5 `8cf912b1d3247b564b2a614d6ff30ba7`；`apps/assets/legal/about.txt` 首行 `Z4OS 0.3.5`。
- **通用系统镜像（clean v79）** `z4os-20261223-v79.img.zst`：**304,128,210 字节（291 MiB）**，SHA-256 `bdc4fbd22856b45467968ee187a678dd11423997c70a43bda7294190d2df599e`；zstd 解压得到 `z4os-20261223-v79.img`（3,959,422,976 字节，SHA-256 `20f407894094a9f815db0fa9ed60db11698377b9cc246eab9430a865c9691436`）。
- 二进制附件同时提供 `.sha256` 与 `.manifest.txt`；clean v79 是通用镜像（与 v78 源码/rootfs/initramfs/DTB 相同，只清除开发期 boot 内的 `wpa.conf`，仅保留 `wpa.conf.example`）。XF55H 选对 DTB（rotation=90）得 transform 90/1280×720，AIS/NGP45H 无 rotation 为 1024×768 normal。
- ⚠ **本轮只发布通用 v79，不发布任何 v78 或 XF55H hybrid 镜像**：开发期 v78 通用/hybrid boot 曾含非公开测试 WiFi 配置，已作废删除；旧 hybrid 的 `/apps`+`/data` 还是旧快照。请只使用 v79。

### 本版重点

- **三台统一 sway 显示栈（系统 v74–v78）**：buildroot 启用 sway；supervisor 支持 sway 栈；`platform.json` 输出逻辑屏/native/rotation 与 `video_modes +sway`；`z4os-sway` 按 DTB rotation 动态设置 transform，`z4os.conf` 不写死旋转；`z4os-splash` 启动图按 DT rotation 旋转。XF55H 横屏 1280×720/transform 90，AIS、NGP45H 1024×768/normal，三台 UI 均 wayland/opengles2。
- **系统累积修复（v72–v78）**：AIS/XF55H CPU/GPU OPP 档位与 GPU 电压修正；`z4os-cpu-oc` 的 stock/oc 运行期切档改用 `set_high_toggle`；idle 配置 2s 热加载，游戏/工具运行时不再误关屏；WiFi MAC 持久化到 `/data/config/wifi_mac`；XF55H rk817 音频 DTB 修复（声卡注册/双扬声器）；新启动图旋转。
- **PPSSPP 升级到 2.0.2（SDL3/Wayland）**：自编 SDL3 3.4.22（Wayland-only，无 X11/KMSDRM）+ SDL3_ttf 3.2.2 + PPSSPP `v2.0.2`（GLES+Vulkan）。修复 SDL3 在 buildroot 上加载 libmali 软链缺 `wl_egl_window_*` 的 wayland-egl 问题（改随 apps 携带真 `libwayland-egl.so.1`）；修复中文 UI 方块（文泉驿 fallback 名单 + 去掉 Fontconfig weight/slant 过滤）。旧 1.20.4 可留 `.bak.1.20.4` 回滚；可复现构建脚本 `frontend/build-ppsspp2-gles.sh` 与参考补丁已入源码。
- **KMS 组 sway 适配**：ons、renpy、krkr2、nds2、moonlight（含 `z4os-app`）等 7 个 launcher 在 `Z4OS_STACK=sway` 时用 `SDL_VIDEODRIVER=wayland`，kms 栈保持 `kmsdrm`；renpy 保留 `Z4OS_RENPY_VIDEO` 覆盖。Moonlight 软入口脚本同步 sway 条件；XF55H 配置 1280×720，AIS/NGP45H 1024×768。
- **z4watch 动态输入设备**：不再写死 `/dev/input/event3`，改读 `platform.json input.gamepad`（回退 event3）；修复 AIS 上独立模拟器 Select+Start 退出失效；z4run 自带组合键路径不变。这是 z4watch 修复首次随版本发布。
- **源码/制品分离发行**：`main` 只含源码、构建脚本、补丁、法律文档与发布工具；`/apps`、系统镜像作为校验制品发布。新增 Docker 主机开发入口、白名单打包/紧凑镜像工具、语言统计修正与仓库迁移说明。

### 实机验证摘要

- **XF55H（v78 rootfs；发布镜像为同内容的 clean v79）**：UI 1280×720 wayland/opengles2；GBA 59.1–59.6fps、audio underrun=0、drop=0；PPSSPP 2.0.2 Vulkan 与 GLES 均起 Patapon，画面/声音/Select+Start 退出经用户确认；中文 UI 用户确认正常；KMS 组 ons/renpy 全屏、KrKr2 引擎起、DSperate 运行通过、Moonlight wayland 全屏且用户确认方向/比例；启动图旋转经用户确认。
- **AIS（v78 rootfs；clean v79 同内容）**：UI 1024×768 wayland/opengles2、字体正常；PPSSPP v2.0.2 启动 Patapon 3 全屏；z4watch 监听 event5，实体 Select+Start 退出经用户确认；KMS 7/7 就绪；Moonlight 配对凭据已补（软入口未实测）。
- **NGP45H（v78 rootfs；clean v79 同内容）**：UI 1024×768 wayland/opengles2、字体正常；KMS 7/7；PPSSPP 2.0.2 就绪；z4watch 监听 event3，实体按键确认生效；旧 Moonlight 配对与 PS2 大屏配置保留；本轮无 ROM 卡，插卡游戏待验。
- 系统侧/前端在 v78 rootfs 上验证；clean v79 发布镜像仅去开发期凭据，rootfs/initramfs/DTB 与之相同。仓库侧独立核验了源码包/镜像/载荷哈希、preflight、CI、Python 字节码与发布制品一致性。

### 已知限制 / 未验证

- AIS/NGP45H 的 Moonlight 软入口尚未实测（XF55H 已验证）；AIS 缺少 PS2 大屏 config（PS2 未验）；NGP45H 本轮无 ROM 卡，插卡游戏未测；全局 layer-shell 音量/亮度 OSD 尚未实现。
- KrKr2 的商业加密/DLL 插件（如 9-nine）不兼容，需要 Wine/box64 路线；DC 斑鸠 CDI 的 REIOS 循环属游戏/BIOS 层已知问题；Wii 日文字体有缺失警告（rootfs 仅文泉驿/DejaVu，主要影响文字显示）。
- PPSSPP 2.0.2 为 SDL3 Wayland-only，KMS 栈不可用；本版 apps 载荷内 `moonlight.conf` 为 1024×768，XF55H 的 1280×720 为按机型配置，部署时勿用统一值覆盖错机型。
- 完整历史瘦身/旧 tag 迁移尚未执行；浅克隆 `--depth 1` 已可用，完整 clone 仍含历史大对象。

### 升级与刷写

> **⚠ 整卡刷写会清空整张卡（含 `/data` 与 `/apps`）。先备份 `/data`（存档、设置、WiFi 凭据等）和需要的 `/apps` 数据。**

1. 下载 `z4os-20261223-v79.img.zst`：核对上面的 SHA-256，确认主机上有足够空间，然后 `zstd -d z4os-20261223-v79.img.zst -o z4os-20261223-v79.img` 解压得到 3,959,422,976 字节的整卡镜像。
2. 把 raw 镜像整卡写入目标 TF 卡（会擦除卡内原分区/数据）；推荐使用系统侧发布的刷写流程。现有 v0.3.4/v71–v72 用户同样建议全新刷入 v79，再安装 apps，旧 `/data` 只能在刷前自行备份并人工恢复。
3. 按机型选择 DTB：boot 分区默认是 `z4os-pocket-ais`；NGP45H 选 `z4os-ngp45h`，Pocket AIS 选 `z4os-pocket-ais`，XF55H 选 `z4os-xf55h`。可用 boot 分区的 `/boot/dtbselect`（Linux）或 `dtbselect.ps1`（Windows）。transform 与启动图旋转随 DTB rotation：XF55H=90→1280×720；AIS/NGP45H=normal→1024×768。
4. WiFi：boot 分区只有 `wpa.conf.example`，**不含任何可用凭据**；请按示例格式自建 `/boot/wpa.conf`（填入你自己的 `SSID=`/`PSK=`），或使用前端网络设置写入。
5. 安装 apps：刷后 `/apps` 是空 ext4。把 `z4os-apps-v0.3.5.tar.zst` 解压到设备根 `/` 或对应的 `/apps` 分区（归档顶层目录是 `apps/`，保留权限/软链接；需完整 POSIX/GNU tar 支持）。推荐在 PC/WSL 用 GNU tar/zstd 直接解到挂载点：`zstd -dc z4os-apps-v0.3.5.tar.zst | tar -xpf - -C <设备根挂载点>`；也可先解成 `.tar` 再拷到设备。**设备 rootfs 自带 BusyBox tar 且没有 zstd，不建议在设备上直接解该归档。** 解压后 `/apps/frontend/z4os-ui`、`/apps/emulators`、`/apps/libs/sdl3` 等应完整。
6. 启用 sway：镜像的初始 `/data/config/frontend.mode` 是 `kmsdrm`（保持可回退）；apps 就绪后写入 `sway`：`echo sway > /data/config/frontend.mode`，然后重启前端/设备（`systemctl restart z4os-frontend`）。前端 UI 应显示 `wayland/opengles2`，三机各自使用对应 DTB。
7. Moonlight：载荷里的 `moonlight.conf` 是 1024×768 默认；XF55H 需按机型把 `/apps/emulators/moonlight/etc/moonlight.conf` 设为 1280×720，AIS/NGP45H 保持 1024×768。若走 ROM 卡软入口 `/media/roms/APPS/Moonlight/run.sh`，需使用带 `Z4OS_STACK=sway` 条件的版本，否则会绕过 sway。
8. 回滚：若 sway 异常可把 `/data/config/frontend.mode` 改回 `kmsdrm` 后重启前端（apps 内 PPSSPP 2.0.2 仅支持 Wayland，KMS 下不可用）；旧版 PPSSPP 1.20.4 若需回滚需使用本地备份。

---

## English

### Downloads and verification

- **Source**: tag `v0.3.5`; `main` is a source-only tree and GitHub provides the automatic source archives. Older `v0.3.4` and earlier tags/releases remain unchanged.
- **Device payload** `z4os-apps-v0.3.5.tar.zst`: **421,954,904 bytes**, SHA-256 `c8ccff47b45a18c5f63e64e4896a0662a9700b22142c40d0d1ae888a6ff296b6`; full `/apps` payload (extract relative to `/`).
- Its `apps/frontend/z4os-ui` is the v0.3.5 **aarch64 ELF**: **470,200 bytes**, MD5 `8cf912b1d3247b564b2a614d6ff30ba7`; `apps/assets/legal/about.txt` starts with `Z4OS 0.3.5`.
- **Generic clean v79 system image** `z4os-20261223-v79.img.zst`: **304,128,210 bytes (291 MiB)**, SHA-256 `bdc4fbd22856b45467968ee187a678dd11423997c70a43bda7294190d2df599e`; zstd decompresses to `z4os-20261223-v79.img` (3,959,422,976 bytes, SHA-256 `20f407894094a9f815db0fa9ed60db11698377b9cc246eab9430a865c9691436`). One generic image covers all three models; rotation follows the DTB. v79 has the same source/rootfs/initramfs/DTBs as v78 but removes the developer-only `wpa.conf` from boot; only `wpa.conf.example` remains.
- Binary assets also ship `.sha256` and `.manifest.txt` files. **Only the generic clean v79 is published; no v78 or XF55H hybrid image is published.** Development v78 images contained a non-public test WiFi profile and were discarded; the hybrid also had an old apps/data snapshot. Use v79 and the independent apps payload.

### Highlights

- **Unified sway display stack (system v74–v78)**: sway enabled in buildroot, supervisor sway stack, logical/native/rotation fields and `video_modes +sway` in `platform.json`, DT-rotation-driven transform in `z4os-sway`, and rotation-aware boot splash. XF55H: 1280×720 with transform 90; AIS/NGP45H: 1024×768 normal; UI runs wayland/opengles2 on all three.
- **System fixes (v72–v78)**: CPU/GPU OPP corrections for AIS/XF55H and GPU voltage margin; runtime stock/oc switching via `set_high_toggle`; idle settings hot-reload and no screen-off while games/tools are active; persistent WiFi MAC in `/data/config/wifi_mac`; XF55H rk817 audio DTB fix; rotated splash.
- **PPSSPP 2.0.2 (SDL3/Wayland)**: self-built SDL3 3.4.22 Wayland-only + SDL3_ttf 3.2.2 + PPSSPP v2.0.2 GLES+Vulkan. Fixes wayland-egl loading on buildroot/libmali and Chinese UI fallback (WenQuanYi list + no weight/slant filtering). Old 1.20.4 can be kept for rollback; reproducible build script and reference patches are in the source tree.
- **KMS-group apps on sway**: ons/renpy/krkr2/nds2/moonlight launchers select `SDL_VIDEODRIVER=wayland` under `Z4OS_STACK=sway` and keep kmsdrm otherwise; Moonlight soft-entry launcher and per-model config (XF55H 1280×720; AIS/NGP45H 1024×768) updated.
- **z4watch reads platform.json `input.gamepad`** instead of hard-coded event3, fixing Select+Start exit on AIS independent emulators; z4run's built-in combo path is unchanged. z4watch fix ships in a release for the first time.
- **Source/artifact split release**: `main` contains source, build scripts, patches, legal notices and release tools only; `/apps` and the system image are checksummed artifacts.

### Verified summary

- **XF55H (v78 rootfs; release image is the equivalent clean v79)**: UI 1280×720 wayland/opengles2; GBA 59.1–59.6 fps with zero audio underrun/drop; PPSSPP 2.0.2 Vulkan and GLES launch Patapon with picture/sound/Select+Start exit user-confirmed; Chinese UI confirmed; ons/renpy fullscreen, KrKr2 engine boot, DSperate pass, Moonlight wayland fullscreen with orientation/aspect confirmed by user; rotated splash confirmed.
- **AIS (v78 rootfs; clean v79 has equivalent content)**: UI 1024×768 wayland/opengles2 with fonts, PPSSPP v2.0.2 boots Patapon 3 fullscreen; z4watch event5 and physical Select+Start exit user-confirmed; KMS 7/7; Moonlight pairing credentials restored (soft entry not yet tested).
- **NGP45H (v78 rootfs; clean v79 has equivalent content)**: UI 1024×768 wayland/opengles2 with fonts; KMS 7/7; PPSSPP 2.0.2 ready; z4watch event3 and physical Select+Start confirmed; existing Moonlight pairing and PS2 big-picture config preserved; no ROM card in this round, card-game test pending.
- Verification on devices was performed by system/frontend sessions; the repository session independently verified package/image/payload hashes, preflight, CI and artifact contents.

### Known limitations

- AIS/NGP45H Moonlight soft-entry untested; AIS lacks a PS2 big-picture config; NGP45H had no ROM card this round; global layer-shell volume/brightness OSD not implemented.
- KrKr2 commercial encrypted/DLL-plugin titles such as 9-nine are incompatible (would need Wine/box64 route); DC Ikaruga CDI REIOS loop is a known game/BIOS-layer issue; Wii logs missing Japanese-font warnings (rootfs has only WenQuanYi/DejaVu).
- PPSSPP 2.0.2 is SDL3 Wayland-only and is unavailable under KMS. The apps payload's `moonlight.conf` is 1024×768; XF55H needs 1280×720 per-model override.
- Historical slim-down/tag migration is not done yet; shallow clone (`--depth 1`) is small, full clone still downloads legacy objects.

### Upgrade and flashing

**⚠ A full-card flash erases the entire card, including `/data` and `/apps`. Back up `/data` (saves, settings, WiFi credentials) and any apps data first.**

1. Download `z4os-20261223-v79.img.zst`, verify the SHA-256 above, and decompress with `zstd -d z4os-20261223-v79.img.zst -o z4os-20261223-v79.img` to obtain the 3,959,422,976-byte full-card image.
2. Write the raw image to the target TF card (this erases existing partitions/data). Existing v0.3.4/v71–v72 users should also flash v79 cleanly, then install apps; old `/data` must be backed up beforehand and restored manually.
3. Select the model DTB in the boot partition: default is `z4os-pocket-ais`; choose `z4os-ngp45h` for NGP45H, `z4os-pocket-ais` for AIS, and `z4os-xf55h` for XF55H, using `/boot/dtbselect` or `dtbselect.ps1`. Transform and splash rotation follow DTB rotation (XF55H=90 → 1280×720; AIS/NGP45H=normal → 1024×768).
4. WiFi: the boot partition has only `wpa.conf.example` and no usable credentials. Create `/boot/wpa.conf` from the example with your own `SSID=`/`PSK=` or use the frontend network settings.
5. Apps: `/apps` is an empty ext4 partition after flashing. Extract `z4os-apps-v0.3.5.tar.zst` relative to the device root `/` (or the mounted `/apps` partition); archive top-level is `apps/`, with permissions/symlinks requiring full POSIX/GNU tar support. Recommended from PC/WSL: `zstd -dc z4os-apps-v0.3.5.tar.zst | tar -xpf - -C <mounted-device-root>`; alternatively decompress to `.tar` and copy it to the device. **The device rootfs ships BusyBox tar and no zstd, so extracting this archive directly on-device is not recommended.** Expect `/apps/frontend/z4os-ui`, `/apps/emulators`, `/apps/libs/sdl3`, etc.
6. Enable sway: initial `/data/config/frontend.mode` is `kmsdrm` for fallback. With apps installed, write `sway`: `echo sway > /data/config/frontend.mode`, then restart frontend/device (`systemctl restart z4os-frontend`). UI should report `wayland/opengles2`.
7. Moonlight: the payload's default `moonlight.conf` is 1024×768. Set `/apps/emulators/moonlight/etc/moonlight.conf` to 1280×720 on XF55H; keep 1024×768 on AIS/NGP45H. If using the ROM-card soft-entry `/media/roms/APPS/Moonlight/run.sh`, it must be the `Z4OS_STACK=sway`-aware version or it bypasses sway.
8. Rollback: set `/data/config/frontend.mode` back to `kmsdrm` and restart frontend if sway fails (PPSSPP 2.0.2 is Wayland-only and will not run under KMS); rolling back PPSSPP to 1.20.4 requires your local backup.
