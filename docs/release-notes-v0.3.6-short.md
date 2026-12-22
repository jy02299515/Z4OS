# Z4OS v0.3.6（短版 Release Notes）

> 2026-12-23 · 统一 OSD（常驻守护：自动音量、手动亮度、即时存/读档 toast）+ v0.3.6 UI + 系统 v82（AIS 待机漂移死区、待机恢复音频修复）

## 中文

### 下载与校验

- **源码**：tag `v0.3.6`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.3.5` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.3.6.tar.zst`：**421,963,606 字节**，SHA-256 `605c260681bd01748c95a629a43df693681b5b373459d84364e97404002171cd`；4,004 成员，内含 `/apps` 全量载荷（root 下解包）。其中 `z4os-ui` 470,488B MD5 `e05139de2adc441f21b7448199a80d8e`；`z4run` 186,176B `dcba1a4104a678c5897dcc0a30b449e1`；`z4watch` 18,664B `5ffc3fbf5037a80080375451717918a7`；`z4os-osd` 49,896B `ba82254b6f08c6321bb6eefbeb8e1783`；about MD5 `3a7c4146de9980a5bc5a3a94556be88a`（`Z4OS 0.3.6`）。
- **通用系统镜像** `z4os-20261223-v82.img.zst`：**304,129,950 字节（291 MiB）**，SHA-256 `5e06b08950731677fec20ff03327436ecc4ecc762ea7591676ec4cf4cd67059e`；zstd 解压得到 `z4os-20261223-v82.img`（3,959,422,976 字节，SHA-256 `090e1f7f24351d849da54140925edf8237d699c58f471a9c1db6be841dea882d`）。rootfs MD5 `f0880522cc6bbb2fa7e8dc37fab8ce6a`，initramfs MD5 `967e358054b808c0241cbddd522eabba`，DTB 与 v79 相同。
- 二进制附件同时提供 `.sha256` 与 `.manifest.txt`。**本轮只发布通用 v82 镜像，不发布 hybrid/XF55H 专属镜像**；v0.3.5（clean v79）附件未动。

### 本版重点

- **统一全局 OSD（常驻 daemon + IPC）**：常驻 `z4os-osd --daemon` 以 `/run/z4os/osd.sock` 接收 `vol N` / `bright N` / `toast …`，`flock(/run/z4os/osd.lock)` 保证单实例，sway 断开/会话切换自动重连。全屏透明 overlay、空 input region、keyboard none，不抢焦点/不挡输入。UI 音量不再自绘（daemon 退出动态回退内嵌）；z4run 音量与即时存/读档提示使用 daemon（失败回退原 PNG）；z4watch 仅 ensure daemon，不再每会话 fork/kill。UI/z4run/z4watch 共用一套实现。
- **OSD 行为（按用户要求）**：自动监听 `/data/config/volume`（volkeyd 仍是唯一音量按键处理者），音量/亮度卡底部居中 **300×58**、圆角14、15px 绝对像素按墨迹居中、2s 隐藏；即时存/读档 toast 顶部居中 **420×84**、20px、1.5s 隐藏，文案沿用「即时存档成功／即时读档成功／没有即时存档／存档失败／读档失败」，可与音量卡同屏。**亮度 OSD 自动关联暂移除**（调节亮度/idle 亮灭屏不再自动弹卡），需要时仍可手动 `z4os-osd --send "bright 70"` 或 `--render-png --kind bright`。
- **系统 v82 · AIS 待机修复**：`z4os-idle` 对 `EV_ABS` 增加 `|value|<=100` 死区；ABS_HAT0X/Y 非0仍算活动，EV_KEY 仍算、EV_REL 非0算、EV_SYN/MSC 不算。修复 AIS 虚拟手柄 ABS 轴微小漂移被误判 activity 导致待机不关屏/不挂起。
- **系统 v82 · 待机恢复音频修复**：新增 systemd sleep hook `z4os-audio`；resume（post）后重启 PipeWire/WirePlumber、重启 `z4os-audio.service` 并重放 `z4os-audio apply` / `z4os-volume apply`，修复挂起恢复后 PCM 卡 RUNNING/xrun 但无声。
- **版本/交付**：UI/关于/系统信息显示与 about/legal 文档升至 **0.3.6**；首个统一 OSD 正式版。`v0.3.5` tag/Release 保持不动；源码、`apps` 载荷、系统镜像仍分离交付。

### 验证摘要

- OSD：host `make`/`make osd` 0 warnings、普通+SAN 单测全过；交叉构建 0 warnings 且 MD5 与设备一致；仓库侧 Docker 重建独立通过。三台 UI 显示 0.3.6、about 首行 0.3.6、daemon ppid=1；XF55H 实机关于页截图显示 `Z4OS 0.3.6`。统一 OSD 经 XF55H/AIS/NGP45H 验证：紧凑单卡、顶部 toast、GBA（z4run）不再双显、PSP（z4watch）正常；背光变化时 osd.log 不变（自动关联已断）、手动 `bright 70` 正常、音量58自动显示正常。**用户已实机按键确认 OSD（含 z4run SELECT+L2/R2 即时存/读档 toast）正常。**
- 系统 v82：交接包 384 条目/2,553,304B/SHA `517f6f63…`，逐文件比对仅 `system/tools/z4os-idle.c` 修改 + `system-sleep/z4os-audio` 新增；`preflight.sh` 6/6、`sh -n`/`bash -n` 通过；旧/新 `z4os-idle` host 编译告警相同（无新增）。v82 raw 校验一致；独立 `mdir` 确认 boot 只有 `wpa.conf.example`、无 `wpa.conf`；紧凑镜像回读 SHA-256 与 raw 一致。
- 版本 bump 后前端 host/SAN 通过、交叉 UI aarch64 含4处0.3.6版本串，三台部署成功并确认关于页版本；其它 apps 哈希不变。

### 已知限制 / 未验

- 亮度 OSD 自动关联暂不启用（保留手动调用）；UI 其它内嵌 toast 尚未纳入统一 OSD；非 sway/KMS 仍用 UI/z4run 旧内嵌 OSD，z4watch 无 OSD；无淡入淡出/静音图标。
- 充电时默认不挂起（suspend_on_ac=0，设计如此）；XF55H 按键归一化（摇杆 ±32767、L2/R2）为后续项，不在本版。AIS 缺少 PS2 大屏 config、NGP45H 无 ROM 卡游戏会话、AIS/NGP Moonlight 软入口等历史未验项仍以对应设备条件为准。
- Moonlight `moonlight.conf` 在 apps 默认 1024×768；XF55H 需按机型设 1280×720。若走 ROM 卡软入口 `/media/roms/APPS/Moonlight/run.sh`，需使用 `Z4OS_STACK=sway` 条件版本。
- 其他历史兼容限制（KrKr2 商业加密/DLL 插件、DC 斑鸠 CDI REIOS、Wii 日文字体等）见 `docs/changelog.md` 与 v0.3.5 notes。

### 升级与刷写

> **⚠ v82 是整卡镜像；刷写会清空整张卡（含 `/data` 与 `/apps`）。先备份存档、设置、WiFi 等 `/data` 数据和需要的 `/apps`。**

1. 下载 `z4os-20261223-v82.img.zst`，核对上面 SHA-256；用 `zstd -d z4os-20261223-v82.img.zst -o z4os-20261223-v82.img` 解压得到 3,959,422,976 字节 raw 镜像。
2. 将 raw 整卡写入目标 TF 卡（会擦除原分区/数据）。已有 v0.3.5/更早用户要获得 v82 系统修复需按系统侧流程刷入 v82；仅更新 apps 只能获得统一 OSD/0.3.6 UI，不会获得 AIS 待机/恢复音频修复。**本轮无 XF55H 专属 hybrid，三台都用通用 v82。**
3. 选机型 DTB：boot 默认 `z4os-pocket-ais`；NGP45H 选 `z4os-ngp45h`，AIS 选 `z4os-pocket-ais`，XF55H 选 `z4os-xf55h`（`/boot/dtbselect` 或 `dtbselect.ps1`）。XF55H rotation=90→transform90/1280×720；AIS/NGP45H normal→1024×768。
4. WiFi：boot 只有 `wpa.conf.example`，**不含任何可用凭据**；按示例自建 `/boot/wpa.conf`（自己的 `SSID=`/`PSK=`）或使用前端网络设置。
5. 安装 apps：刷后 `/apps` 是空 ext4。把 `z4os-apps-v0.3.6.tar.zst` 解压到设备根 `/`（顶层目录 `apps/`，保留权限/软链接；需完整 POSIX/GNU tar 支持）。推荐在 PC/WSL 用 GNU tar/zstd 解到挂载点：`zstd -dc z4os-apps-v0.3.6.tar.zst | tar -xpf - -C <设备根挂载点>`。**设备 rootfs 自带 BusyBox tar 且无 zstd，不建议设备上直接解该归档。** 解压后 `/apps/frontend/z4os-ui`、`/apps/frontend/z4os-osd`、`/apps/frontend/z4run`、`/apps/frontend/z4watch` 等应齐全且为最新0.3.6载荷。
6. 启用 sway：初始 `/data/config/frontend.mode` 为 `kmsdrm`（可回退）；apps 就绪后写入 `sway`：`echo sway > /data/config/frontend.mode`，重启前端/设备。UI 应显示 wayland/opengles2（XF55H 1280×720；AIS/NGP45H 1024×768），osd daemon 由 UI ensure `ppid=1`。
7. Moonlight：XF55H 按机型将 `moonlight.conf` 设1280×720；AIS/NGP45H保持1024×768；ROM卡软入口请用带 `Z4OS_STACK=sway` 条件的脚本。
8. 回滚：sway 异常可把 `/data/config/frontend.mode` 改回 `kmsdrm` 重启前端（统一 OSD/PPSSPP2.0.2 仅wayland适配；KMS 回退保留旧内嵌 OSD，PPSSPP2需回滚旧版备份）；整体回滚可用官方 v0.3.5 apps/clean v79 镜像（刷镜像同样清卡，先备份）。

---

## English

### Downloads and verification

- **Source**: tag `v0.3.6`; `main` remains source-only and GitHub provides automatic source archives. Older `v0.3.5` and earlier releases are unchanged.
- **Device payload** `z4os-apps-v0.3.6.tar.zst`: **421,963,606 bytes**, SHA-256 `605c260681bd01748c95a629a43df693681b5b373459d84364e97404002171cd`; 4,004 members. Key binaries: `z4os-ui` 470,488B MD5 `e05139de2adc441f21b7448199a80d8e`; `z4run` 186,176B `dcba1a4104a678c5897dcc0a30b449e1`; `z4watch` 18,664B `5ffc3fbf5037a80080375451717918a7`; `z4os-osd` 49,896B `ba82254b6f08c6321bb6eefbeb8e1783`; about `Z4OS 0.3.6`, MD5 `3a7c4146de9980a5bc5a3a94556be88a`.
- **Generic clean system image** `z4os-20261223-v82.img.zst`: **304,129,950 bytes (291 MiB)**, SHA-256 `5e06b08950731677fec20ff03327436ecc4ecc762ea7591676ec4cf4cd67059e`; decompresses to `z4os-20261223-v82.img` (3,959,422,976 bytes, SHA-256 `090e1f7f24351d849da54140925edf8237d699c58f471a9c1db6be841dea882d`), rootfs MD5 `f0880522cc6bbb2fa7e8dc37fab8ce6a`, initramfs MD5 `967e358054b808c0241cbddd522eabba`. Only the generic v82 image ships; there is no hybrid/XF55H-specific image in this release.
- Each binary also has `.sha256` and `.manifest.txt` attachments. The v0.3.5 tag and release assets are untouched.

### Highlights

- **Unified global OSD daemon + IPC**: `z4os-osd --daemon` listens on `/run/z4os/osd.sock` for `vol N`/`bright N`/`toast …`, uses `flock(/run/z4os/osd.lock)` for a single instance, and reconnects across sway sessions. Fullscreen transparent overlay layer with empty input region and keyboard-none; does not take focus or block input. UI volume self-draw is suppressed while the daemon is reachable (dynamic fallback to embedded OSD if it exits); z4run volume and save/load toasts use the daemon with PNG fallback; z4watch only ensures the daemon (no per-session fork/kill). One implementation is shared by UI/z4run/z4watch.
- **OSD behaviour**: auto-monitors `/data/config/volume` only (volkeyd remains the sole volume key handler). Volume/brightness card is bottom-centered **300×58**, radius 14, 15px absolute-pixel text ink-centered, hides after 2s. Save/load toast is top-centered **420×84**, 20px text, 1.5s, preserving the five original messages, and can appear together with the volume card. **Automatic brightness OSD association is temporarily removed** per user request (brightness/idle changes no longer auto-show it); manual `z4os-osd --send "bright 70"` and `--render-png --kind bright` remain available.
- **System v82 · AIS idle fix**: `z4os-idle` adds an `EV_ABS` dead zone of `|value|<=100`; nonzero hat axes still count, EV_KEY counts, nonzero EV_REL counts, EV_SYN/MSC does not. Fixes small stick-axis drift being treated as activity so AIS reaches screen-off/suspend correctly.
- **System v82 · audio after resume**: new systemd sleep hook `z4os-audio` restarts PipeWire/WirePlumber, restarts `z4os-audio.service`, and reapplies audio/volume after resume, fixing silent playback with PCM RUNNING/xrun after suspend.
- **Version/packaging**: UI/about/system information and legal notices now say **0.3.6**; this is the first stable release with unified OSD. Source/apps/system image remain separately delivered; v0.3.5 assets remain unchanged.

### Verification summary

- OSD: host `make`/`make osd` zero warnings, normal and SAN unit tests pass; cross builds zero warnings and MD5s match devices; independent repository Docker rebuild passes. All three devices show UI/about `0.3.6`, daemon ppid=1; XF55H About screenshot confirms `Z4OS 0.3.6`. Unified OSD verified on all three (compact card, top toast, no duplicate PNG under z4run/GBA, z4watch/PSP works); brightness changes leave osd.log unchanged, manual `bright 70` works, volume auto 58 works. **User physically pressed keys on device and confirmed OSD, including z4run SELECT+L2/R2 instant save/load toast.**
- System v82: handoff archive 384 entries / 2,553,304B / SHA `517f6f63…`; per-file compare shows only `system/tools/z4os-idle.c` modified and `system-sleep/z4os-audio` added. `preflight.sh` 6/6; `sh -n`/`bash -n` pass; old/new host `z4os-idle` produce the same pre-existing compiler warnings (no new warning). raw hash independently checked; `mdir` confirms boot has only `wpa.conf.example`, no `wpa.conf`; compact image roundtrip hash equals raw.
- Version-bump UI rebuilt as aarch64 with four `0.3.6` strings and deployed on three devices; other apps hashes unchanged.

### Known limitations

- Automatic brightness OSD is intentionally disabled for now (manual call retained); other embedded UI toasts are not unified; KMS/non-sway keeps legacy UI/z4run OSD and z4watch has no OSD; no fade/mute icon.
- Charging does not suspend by default (`suspend_on_ac=0` by design). XF55H button normalization (stick ±32767, L2/R2) is a future item, not in this release. AIS lacks a PS2 big-picture config, NGP45H had no ROM card, and AIS/NGP Moonlight soft-entry remain device-condition-dependent historical unverified items.
- Moonlight's packaged `moonlight.conf` is 1024×768; XF55H needs per-model 1280×720. A ROM-card soft-entry `/media/roms/APPS/Moonlight/run.sh` must be the `Z4OS_STACK=sway`-aware version.
- Other historical limitations (KrKr2 commercial encrypted/DLL plugins, DC Ikaruga CDI REIOS, Wii Japanese font, etc.) are documented in `docs/changelog.md` and the v0.3.5 notes.

### Upgrade and flashing

**⚠ v82 is a full-card image; flashing erases the whole card, including `/data` and `/apps`. Back up saves, settings, WiFi credentials and needed apps data first.**

1. Download `z4os-20261223-v82.img.zst`, verify the SHA-256 above, and decompress (`zstd -d z4os-20261223-v82.img.zst -o z4os-20261223-v82.img`) to the 3,959,422,976-byte raw image.
2. Write the raw image to the target TF card (erases existing partitions/data). Existing v0.3.5/older users need v82 to get the system fixes; updating apps alone only adds unified OSD/0.3.6 UI, not the AIS idle/audio-resume fixes. **There is no XF55H hybrid in this release; use the generic v82 on all models.**
3. Choose model DTB in boot: default `z4os-pocket-ais`; NGP45H → `z4os-ngp45h`, AIS → `z4os-pocket-ais`, XF55H → `z4os-xf55h` (`/boot/dtbselect` or `dtbselect.ps1`). XF55H rotation=90 → transform 90/1280×720; AIS/NGP45H normal → 1024×768.
4. WiFi: boot only contains `wpa.conf.example` and **no usable credentials**; create `/boot/wpa.conf` with your own SSID/PSK or use frontend network settings.
5. Apps: `/apps` is an empty ext4 partition after flashing. Extract `z4os-apps-v0.3.6.tar.zst` relative to the device root `/` (top-level `apps/`, preserve permissions/symlinks with full POSIX/GNU tar support). Recommended from PC/WSL: `zstd -dc z4os-apps-v0.3.6.tar.zst | tar -xpf - -C <mounted-device-root>`. **The device rootfs has BusyBox tar and no zstd, so on-device extraction of this archive is not recommended.** Result should contain `/apps/frontend/z4os-ui`, `/apps/frontend/z4os-osd`, `/apps/frontend/z4run`, `/apps/frontend/z4watch`, etc.
6. Enable sway: initial `/data/config/frontend.mode` is `kmsdrm` (fallback). With apps installed write `sway`: `echo sway > /data/config/frontend.mode`, then restart frontend/device. UI should show wayland/opengles2 and the OSD daemon ppid=1.
7. Moonlight: set 1280×720 on XF55H (per-model), keep 1024×768 on AIS/NGP45H; use a sway-aware ROM-card soft-entry script.
8. Rollback: set `/data/config/frontend.mode` back to `kmsdrm` if sway fails (unified OSD/PPSSPP 2.0.2 are wayland-targeted; KMS keeps legacy embedded OSD and PPSSPP 2 needs its old backup to roll back). Full rollback can use official v0.3.5 apps/clean v79 image (flashing also erases card; back up first).