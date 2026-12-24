# Z4OS v0.3.8（短版 Release Notes）

> 2026-12-25 · 同 Sway 会话过渡（消除 Sway 重建空窗）· English UI / OSD / eMMC 工具 · ARMSX2 设置固化 · v91 开机震动 GPIO + 电源重启前端

## 中文

### 下载与校验

- **源码**：tag `v0.3.8`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.3.7` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.3.8.tar.zst`：**422,233,752 字节**，SHA-256 `58e693e02581cd705bea3775628eaeeb55f9d40ae469728256c8ce1c62387098`；**4,040 成员**，内含 `/apps` 全量载荷（root 下解包）。其中 `z4os-ui` 501,552B MD5 `842cc0d18c2aa86c8bdfdd15dbb280a1`；about `5f17733895d5de104b20deb251de4dbc`（`Z4OS 0.3.8`）；当前版本 UI 词典251条、英文 About/Dirs 文件、26张英文OSD PNG等见清单。
- **通用系统镜像** `z4os-20261225-v92.img.zst`：**304,244,206 字节**，SHA-256 `750443c5eb1855636b2b57ee8c36f7006476896f229cfc15dcd44f083784ad0d`；zstd 解压得到 `z4os-20261225-v92.img`（3,959,422,976 字节，SHA-256 `47ebb8b1a8dcc0f3469a11dbcd458f84b91e89d8b070ccb549ea5796823c52b5`）。rootfs MD5 `f48d5d5517cd3d385d074571fdd63861`，initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`；boot 只有 `wpa.conf.example`、无任何 WiFi 凭据。**本轮只发通用 v92 镜像，无 hybrid/XF55H 专属镜像**；v0.3.7/v0.3.6/v0.3.5 附件未动。二进制附件同时提供 `.sha256` 与 `.manifest.txt`。

### 本版重点

- **v92 · 同 Sway 会话复用**：`z4os-frontend-supervisor.sh` 在 UI rc=200 让出后保留 Sway；`start_sway` 检测存活直接复用；游戏结束回 UI仍同一 Sway；只有 rc=0/模式非 sway/兜底 UI/目标栈 eMMC KMS 时才停 Sway。消除每次 UI↔游戏重建 Sway 的约0.85s无活跃 plane空窗（AIS DC/NGP PortMaster 30fps录屏验证，Sway PID全程不变、nofb=0；回UI同Sway）。eMMC KMS仍正常停保留Sway并恢复。
- **v91 · 开机震动与 Windows DTB 选择器**：initramfs 读 DTB `z4os-boot-moto-line`（大端 cell，AIS=103=gpio3_7），缺省15给NGP45H（原行为）；AIS/NGP真机开机震动确认。新增 Windows `dtbselect.exe`（自编C#源同tracked）+README双击说明；v92系统包/设备rootfs内wrapper版本说明见 docs/display-stack。
- **UI English（Batch1/2A/2B + OSD + eMMC）**：独立 `ui_lang` 词典（当前UI词典 **251条/11,444B/md5 7d5a5aefca032c41bf7f07937a8c7e12**，本次版本key bump后）；设置→系统→语言（简体中文/English，next-launch保存）与 `Z4OS_LANG` 调试；壳层/HUD/设置/其他/系统信息/电源/空卡/首页/游戏/搜索/模拟器/核心设置壳/OSK/Viewer/InputTest/Files/Wi-Fi/About/Dirs 英文。核心项原文英文经en旁路显示，**不需要 coreopts_en**。英文OSD：Sway daemon toast/Volume/Brightness + KMS z4run 26 PNG + UI内嵌音量；英文长文为便利译文、中文原文为准，法务/owner审校尚待。eMMC工具英文310条（TAB词典、按词换行、错误/帮助/日志）已英文；中文回退保留。
- **ARMSX2（PS2）设置固化**：新增 `system/device/ps2/`：验证过的 PCSX2.ini 模板、只三组键 overlay（大屏/全屏/手柄 SDL-0）、幂等 awk 合并器；`run_ps2.sh` 每次启动恢复，缺失/向导未完成/被重置时用模板重建；用户其它设置不强制（只读/写入/校验逻辑未动）。AIS ini已恢复 `3464144c…`；NGP原本即好配置；实际ARMSX2启动画面/手柄按键尚待用户确认。
- **电源“重启前端” + Sway过渡图**：电源菜单顺序按用户：关机/重启/待机/**重启前端**/取消；确认后仅退出UI让supervisor立即重启UI+Sway，不重启机器。过渡图修复：解绑 fbcon 防 dmesg 盖图、UI启动清 `/dev/fb0` 防旧z4splash残留；Sway背景+wrapper首帧splash、公共launch.sh在Sway不再写fb0、生成launch.sh不再重复swaybg preamble。最终v92下无Sway重建空窗；剩余0.47s(AIS Flycast)/0.60s(NGP PortMaster)为应用窗口自身黑帧，非过渡/Sway。
- **eMMC工具**：保留v0.3.7功能并可切英文；另有XF55H工程机的eMMC KMS旋转（90/270显示层）已包含于本版（AIS/NGP rotation=0原路径）；eMMC真实写/校验/GPT/备份还原逻辑未变（v0.3.7时AIS已实测写+冷启动）。KMS旋转只在显示层。

### 验证摘要

- **系统 v92**：交接包 2,583,980B/398条目/SHA `4f25ddcc…`，相对7483ca2 system MOD1；临时preflight6/6；AIS/NGP v92 rootfs（ea83f2e4…）已推、supervisor同Sway验证：AIS DC PIDs不变/nofb0/连续splash1.43–7.17→0.47s应用窗黑→内容；NGP PortMaster PIDs不变/nofb0/1.53–7.13→0.60s应用窗黑→内容；eMMC→kms正常。正式包合入时修复tar内脚本mode644→755，内容md5 `3582c21d…`（设备验证注释差 `6af27099…`，执行代码一致）。
- **v91**：initramfs+DTB GPIO103 AIS实测6下✓、NGP新initramfs缺省15✓（均已推/boot；XF未推）；dtbselect.exe 6,656B/md5 `d36c9743…`+source；DTS旧副本由系统侧独立repo commit56f3e02同步，20-kernel拷贝no-op。
- **i18n/OSD/eMMC**：用户确认OSD英文（Sway，AIS）与实际eMMC英文界面OK；AIS+NGP均部署English UI/词典/26 en PNG更新z4run/osd；AIS当前zh-CN、NGP当前en-US（settings各自保留，均可切换）。eMMC真机字体预览23张0 miss/0 overflow（AIS/NGP）、用户确认实际英文；OSD z4run KMS PNG与eMMC实际KMS写入未在本批重跑。英文长文需法务/owner审校。
- **ARMSX2/电源/过渡**：host/cross0 warnings、make test+SAN；AIS/NGP真机电源5项、重启前端 rc0 uptime连续；过渡录屏30fps z4grab2；AIS/NGP ARMSX2 config-only（AIS恢复3464144c/自定义StandardVolume保留；未实际启动ARMSX2）。证据见工作区记录与i18n-shots/。
- **其它**：kmsgrab无法跨plane连续录屏，30fps z4grab2用drmDropMaster避免抓帧伪影；未逐一测所有模拟器/Ports；XF55H工程机未推送/未验（暂缓，后续统一补验）。

### 已知限制

- **XF55H 暂缓**：用户决定不再逐批推三台；XF当前保持旧状态（工程机、无用户），等系统基本稳定后一次性推最新并集中回归（i18n/OSD/eMMC旋转等）。本版验证仅 AIS/NGP45H。v0.3.7已有XF补验记录，但v0.3.8新内容未推XF。
- **英文本地化**：英文长文 About/Dirs 为便利译文草稿（中文原文为准；法务/owner审校：non-commercial措辞、发行载荷、Trademark/Asset Notice、免责声明等）；C fallback（仅英文文件缺失时）、cardinit生成README/中文文件名仍中文。核心项英文原文，`coreopts_en` 不建立。
- **ARMSX2**实际大屏/全屏/手柄效果尚待用户启动确认；模板/overlay已配置，用户其它设置不强制。
- **过渡**：v92剩余0.47/0.60s为应用窗口自身黑帧（非Sway / NOFB）；游戏内splash回跳=窗口unmap；eMMC B键物理返回待验；eMMC KMS过渡/ KMS z4run英文PNG未单独实机录制。
- 历史限制（KrKr2 加密/DLL插件、DC 斑鸠 CDI REIOS、Wii 日文字体等）见 docs/changelog.md 与旧notes。

### 升级与刷写

> **⚠ v92 是整卡镜像；刷写会清空整张卡（含 `/data`、`/apps`）。先备份存档、设置、WiFi、Moonlight `address`、PS2 PCSX2.ini等。写eMMC工具会覆盖内置eMMC，先备份。**

1. 下载 `z4os-20261225-v92.img.zst` 并核对 SHA-256；`zstd -d z4os-20261225-v92.img.zst -o z4os-20261225-v92.img` 得 raw。
2. 将 raw 整卡写入目标 TF 卡（会擦除原数据）。v0.3.8 系统包含 v91 开机震动/DTB选择器和 v92 同Sway会话；仅更新 apps 不会得到系统改动。本轮只发通用 v92，无 hybrid/XF55H；**XF55H 本版暂缓，不要按本说明刷XF**。
3. 选机型 DTB：boot默认 `z4os-pocket-ais`；NGP45H→`z4os-ngp45h`，AIS→`z4os-pocket-ais`，XF55H→`z4os-xf55h`（`/boot/dtbselect` 或 Windows双击`dtbselect.exe`/ps1）。XF55H rotation90→1280×720；AIS/NGP45H 1024×768。
4. WiFi：boot只有`wpa.conf.example`，无凭据；自行创建 `/boot/wpa.conf` 或前端网络设置。
5. apps：刷后 `/apps` 空；在PC/WSL用GNU tar+zstd解 `z4os-apps-v0.3.8.tar.zst` 到挂载的设备根（顶层apps/，保留权限/软链）：`zstd -dc z4os-apps-v0.3.8.tar.zst | tar -xpf - -C <设备根挂载点>`；设备BusyBox tar无zstd，不建议设备上直接解。
6. **启动栈**：v90起新刷/空数据 seed 默认 `frontend.mode=sway`，无需手工echo。旧数据若为kmsdrm，设置保留；想用Sway请写sway并重启前端/设备；连续快速失败3次会自动回退kmsdrm。
7. **界面语言**：设置→系统→语言（简体中文/English），A切换保存，重启后生效；AIS当前简体中文（用户设置）、NGP当前English；均可切换。英文长文为便利稿，中文原文为准。
8. **Moonlight**：首次运行自动从旧 `/apps/emulators/moonlight/etc/moonlight.conf` 迁移/模板seed到 `/data/moonlight/moonlight.conf`，分辨率按platform派生（AIS/NGP1024×768；XF55待统一补验）；旧卡APPS/Moonlight被内置入口忽略。
9. **eMMC工具**：其他→eMMC工具，从TF启动接外接电源；写入/还原会覆盖目标盘；支持English（语言跟随设置）；AIS已实测写入+回读校验+冷启动。v0.3.8在XF工程机上新增KMS旋正显示（未推）。
10. **PS2/ARMSX2**：其他设置不强制，仅固化大屏/全屏/手柄三组；首次启动或PCSX2.ini重置时从模板恢复；模板/overlay已含。实际ARMSX2启动效果尚待确认。
11. **回滚**：可回v0.3.7 assets/镜像（刷镜像同样清卡；v0.3.7 apps资源仍可用）；本次v0.3.8为未移动旧tag/new release。`v0.3.7` Release资产未动。

- **v0.3.8 版本收尾**：clean host `make`/cross `make dev` 0 warnings、`make test` 与 `SAN=1` 全过；最终 UI **842cc0d18c2aa86c8bdfdd15dbb280a1/501,552B**（strings仅0.3.8、0.3.7计数0）；ui.en-US `7d5a5aef…`/11,444B/251条、about.en-US `7b96da40…`、中文about `5f177338…`；AIS/NGP实际部署并核 About `Z4OS 0.3.8`、系统信息 `Z4OS ver0.3.8`/`z4os-shell 0.3.8 (489.8KB)`（AIS zh-CN、NGP en-US，settings保留）；旧UI备份`.bak.pre-v038`=0e7276aa；XF未动。

- **v0.3.8 final verification**: clean host `make` / cross `make dev` 0 warnings, `make test` and `SAN=1` pass; final UI **842cc0d18c2aa86c8bdfdd15dbb280a1/501,552B** (strings only 0.3.8; 0.3.7 count 0); ui.en-US `7d5a5aef…`/11,444B/251 entries, about.en-US `7b96da40…`, Chinese about `5f177338…`; deployed on AIS/NGP and confirmed About `Z4OS 0.3.8`, System Info `Z4OS ver0.3.8`/`z4os-shell 0.3.8 (489.8KB)` (AIS zh-CN, NGP en-US; settings preserved); old UI backup `.bak.pre-v038`=0e7276aa; XF untouched.

---

## English

### Downloads and verification

- **Source**: tag `v0.3.8`; `main` stays source-only and GitHub supplies automatic source archives. `v0.3.7` and older release assets are unchanged.
- **Device payload** `z4os-apps-v0.3.8.tar.zst`: **422,233,752 bytes**, SHA-256 `58e693e02581cd705bea3775628eaeeb55f9d40ae469728256c8ce1c62387098`; **4,040 members**, complete `/apps` payload. Key files: `z4os-ui` 501,552B MD5 `842cc0d18c2aa86c8bdfdd15dbb280a1`; about `5f17733895d5de104b20deb251de4dbc` (`Z4OS 0.3.8`); English catalogs and 26 English OSD PNGs included as listed.
- **Generic clean system image** `z4os-20261225-v92.img.zst`: **304,244,206 bytes**, SHA-256 `750443c5eb1855636b2b57ee8c36f7006476896f229cfc15dcd44f083784ad0d`; decompresses to `z4os-20261225-v92.img` (3,959,422,976 bytes, SHA-256 `47ebb8b1a8dcc0f3469a11dbcd458f84b91e89d8b070ccb549ea5796823c52b5`), rootfs MD5 `f48d5d5517cd3d385d074571fdd63861`, initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`; boot only `wpa.conf.example`, no WiFi credentials. Only generic v92 image; no hybrid/XF55H. v0.3.7/v0.3.6/v0.3.5 assets untouched. Each binary has `.sha256`/`.manifest.txt`.

### Highlights

- **v92 same-Sway session reuse**: after UI rc=200 hand-off, supervisor keeps Sway; `start_sway` reuses live PID; returning to UI stays in same Sway; only rc=0/non-sway mode/fallback UI/eMMC KMS stops it. Removes the ~0.85s no-active-plane gap on each UI↔game Sway rebuild (AIS DC and NGP PortMaster 30fps recordings: Sway PIDs unchanged, nofb=0, same-Sway return). eMMC KMS still works.
- **v91 boot vibration + Windows DTB selector**: initramfs reads DTB `z4os-boot-moto-line` (big-endian; AIS=103=gpio3_7), default 15 for NGP45H; verified AIS/NGP. New Windows `dtbselect.exe` (C# source tracked) and README; see display-stack for wrapper package notes.
- **English UI (Batch1/2A/2B + OSD + eMMC)**: independent `ui_lang` catalog (current UI catalog **251 entries/11,444B/MD5 7d5a5aefca032c41bf7f07937a8c7e12**, after release version bump), Settings→System→Language (简体中文/English, next-launch save) plus `Z4OS_LANG`; shell/HUD/settings/Other/sysinfo/power/cardinit/Home screen/games/search/emulator/core-settings shell/OSK/Viewer/InputTest/Files/Wi-Fi/About/Dirs English. Core option raw names are already English (Batch2A bypasses zh dictionary; no `coreopts_en`). English OSD: Sway daemon toasts/Volume/Brightness + KMS z4run 26 PNGs + embedded UI volume; English long docs are convenience drafts (Chinese original prevails; legal/owner review pending). eMMC tool English 310 entries (TAB catalog, word wrap, errors/help/logs).
- **ARMSX2 PS2 fixed settings**: `system/device/ps2/` template, three-group overlay (Big Picture/Fullscreen/gamepad SDL-0), idempotent awk merger; `run_ps2.sh` restores each launch, rebuilds from template if missing/reset; other user settings preserved. AIS config restored `3464144c…`; NGP already good; actual ARMSX2 launch/gamepad still to be user-confirmed.
- **Power "Restart frontend" + Sway transition**: power menu order Power off/Restart/Standby/**Restart frontend**/Cancel; confirming only exits UI so supervisor restarts UI+Sway immediately, not the machine. Transition fixes: fbcon unbind, clear `/dev/fb0`, Sway background + wrapper first-frame splash, public launch.sh skips fb0 on Sway, no repeated swaybg preamble. With v92 no Sway-rebuild gap; residual 0.47s AIS Flycast / 0.60s NGP PortMaster is app window's own black, not transition/Sway.
- **eMMC tool**: retains v0.3.7 functions and adds English UI; also includes KMS rotation for XF55H engineering unit (90/270 display only; AIS/NGP rotation0 unchanged); write/verify/GPT/backup/restore logic unchanged (AIS write+cold boot verified at v0.3.7).

### Verification summary

- **System v92**: package 2,583,980B/398 entries/SHA `4f25ddcc…`, system MOD1 vs 7483ca2; temp preflight6/6; AIS/NGP v92 rootfs (ea83f2e4…) pushed; same-Sway validation: AIS DC PIDs unchanged/nofb0/continuous splash1.43–7.17s→0.47s app-window black→content; NGP PortMaster PIDs unchanged/nofb0/1.53–7.13→0.60s app-window black→content; eMMC KMS normal. Formal package file mode644 fixed to755; content md5 `3582c21d…` (device test comment-only diff `6af27099…`, execution identical).
- **v91**: initramfs/package GPIO103 AIS real 6-shake test ✓, NGP new initramfs default15 ✓ (pushed /boot; XF not pushed); dtbselect.exe 6,656B/MD5 `d36c9743…` + source; old DTS copies synced in external repo commit56f3e02 (20-kernel copy no-op).
- **i18n/OSD/eMMC**: user confirmed English OSD (AIS Sway) and actual English eMMC UI; AIS+NGP deployed English UI/catalogs and 26 en PNGs, updated z4run/osd; AIS currently zh-CN, NGP en-US (settings preserved, both switchable). eMMC real-device font preview23 states0 miss/0 overflow; actual eMMC KMS write flow not rerun here; KMS z4run PNG not separately triggered. Legal review of English long docs pending.
- **ARMSX2/power/transition**: host/cross0 warnings, make test+SAN; AIS/NGP real power5 menu, restart frontend rc0 uptime continuous; 30fps z4grab2 recordings; ARMSX2 config-only (AIS3464144c, custom StandardVolume preserved; actual launch not run). Evidence in workspace records/i18n-shots.
- **Other**: kmsgrab cannot record continuously across DRM plane; custom30fps z4grab2 uses drmDropMaster; no per-emulator exhaustive test; XF55H engineering unit not pushed/tested (deferred).

### Known limitations

- **XF55H deferred**: user decided stop pushing three units; XF remains old state (engineering unit/no users) until system stabilizes then one-shot update/central regression. This release validated AIS/NGP45H only; v0.3.7 had XF validation but v0.3.8 content not pushed there.
- **English**: about/dirs long docs are convenience translations, Chinese original prevails; legal/owner review pending (non-commercial wording, distribution payload, trademark/asset notice, disclaimer). C fallback (only when English files missing), cardinit-generated README/Chinese filenames remain Chinese. Core options show raw English; no `coreopts_en`.
- **ARMSX2** actual Big Picture/Fullscreen/gamepad behavior still awaits user launch confirmation; other settings not enforced.
- **Transition**: v92 residual 0.47s/0.60s is app-window own black (not NOFB); in-game splash jump = window unmap; eMMC B-key physical return pending; eMMC KMS transition / KMS z4run English PNG not separately captured.
- Historical limitations (KrKr2 encrypted/DLL plugins, DC Ikaruga CDI REIOS, Wii Japanese font etc) in docs/changelog.md and older notes.

### Upgrade and flashing

> **⚠ v92 is full-card image; flashing erases entire card including `/data`, `/apps`. Back up saves, settings, WiFi, Moonlight address, PS2 PCSX2.ini etc. eMMC tool overwrites internal eMMC; back up first.**

1. Download `z4os-20261225-v92.img.zst`, verify SHA-256; `zstd -d z4os-20261225-v92.img.zst -o z4os-20261225-v92.img`.
2. Write raw to target TF card (erases it). v0.3.8 system includes v91 boot vibration/DTB selector and v92 same-Sway; apps-only update does not. Only generic v92 image, no hybrid/XF55H; **XF55H deferred — do not flash XF with this guide**.
3. Choose DTB: default `z4os-pocket-ais`; NGP45H→`z4os-ngp45h`, AIS→`z4os-pocket-ais`, XF55H→`z4os-xf55h` (`/boot/dtbselect`, Windows double-click `dtbselect.exe`/ps1). XF rotation90→1280×720; AIS/NGP45H1024×768.
4. WiFi: boot has only `wpa.conf.example`, no credentials; create `/boot/wpa.conf` with own SSID/PSK or use frontend.
5. Apps: `/apps` empty after flashing; on PC/WSL extract `z4os-apps-v0.3.8.tar.zst` to mounted device root with GNU tar+zstd: `zstd -dc z4os-apps-v0.3.8.tar.zst | tar -xpf - -C <mounted-device-root>`. Device BusyBox tar no zstd; on-device extraction not recommended.
6. **Startup stack**: v90+ fresh/empty data seeds `frontend.mode=sway`, no manual echo needed. Existing data set to kmsdrm preserved; write sway and restart frontend/device to use Sway; 3 quick failures auto-fallback to kmsdrm.
7. **UI language**: Settings→System→Language (简体中文/English), A toggles & saves, applies next launch; AIS currently Simplified Chinese (user setting), NGP English; both switchable. English long documents are convenience; Chinese original prevails.
8. **Moonlight**: first run migrates old `/apps/emulators/moonlight/etc/moonlight.conf` or template-seeds `/data/moonlight/moonlight.conf`; resolution derived from platform (AIS/NGP1024×768; XF pending unified validation); old card APPS/Moonlight ignored by built-in entry.
9. **eMMC tool**: Other→eMMC tool, booted from TF with external power; write/restore overwrites target; English follows settings; AIS real write+verify+cold boot verified at v0.3.7. v0.3.8 adds KMS-rotated display only for XF engineering unit (not pushed).
10. **PS2/ARMSX2**: only three groups enforced (Big Picture/Fullscreen/gamepad); template/overlay restore on reset; actual ARMSX2 launch to be confirmed.
11. **Rollback**: can use v0.3.7 assets/image (flashing erases card); v0.3.8 leaves old tags/release assets untouched.