# Z4OS v0.4.0（短版 Release Notes）

> 2026-12-27 · 多碟换盘 + gamelist 自动补全 + 核心选项长列表修复 + 充电/摇杆/风扇硬件体验完善

## 中文

### 下载与校验

- **源码**：tag `v0.4.0`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.3.9` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.4.0.tar.zst`：**422,243,380 字节**，SHA-256 `fcf739f8927ad675d33e8126743e7ba83184d74f8e374624337a7f1d7972ffd1`；**4,040 成员**，内含 `/apps` 全量载荷（设备根下解包）。关键文件：`z4os-ui` **523,560B** MD5 **`fe3db5b3f3753bfd7f788ab11c56d60d`**；`ui.en-US` 词典 **11,842B / 266 条** MD5 **`67be2d80a5e3bd8723bef826757938fa`**；`z4run` **190,608B** MD5 `777f45427be763c6ccbde21fe5328288`；`launch.sh` MD5 `84b9a024cc194e507efa26f0096c59a5`。每个二进制附件均有 `.sha256` 与 `.manifest.txt`。
- **通用系统镜像** `z4os-20261226-v100.img.zst`：**304,393,865 字节**，SHA-256 `14f21c03d6c809c38b3a3a946ca866b61613c9180fcfade0fafc1c313695c5c3`；zstd 解压得 `z4os-20261226-v100.img`（**3,959,422,976 字节**，SHA-256 `a5c1281e59c12e55e793ddd277f8b6bfcd9169c13596610708d742d7a9d6bdce`）。rootfs MD5 **`b634f9649eb3b7b4def855337a764e90`** / SHA-256 `71f41bff1dd8bbfd34d1d4ab13340785d27951410e030848c39c62cd37608d08`；initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`（同 v0.3.9）；kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`；AIS dtb MD5 `e27a537907262b8905686b373af4eafe`。DEFAULT `z4os-pocket-ais`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本轮只发通用 v0.4.0（v100）镜像，无 hybrid/XF55H。

### 本版重点（v0.3.9 之后）

- **多碟 `.m3u` 归并 + RE2 换盘**：扫描当前目录 m3u，归并为一张卡并隐藏被引用的同 stem 分盘（cue/bin/chd 等）与引用子目录；`.m3u` 自身不被 4KB 空占位过滤。z4run 接入 libretro Disk Control（env13）：**SELECT+R1 下一张 / SELECT+L1 上一张**（F1/F2 调试）；AIS RE2 实测 A.cue→B.cue→A.cue。**当前是一键手动换盘**（PCSX-ReARMed 无盘末自动信号，不做伪自动）。限制：支持单 bin+cue（RE2）或单 chd；多轨 cue 的独立 TrackNN.bin 未解析、可能仍单独显示；m3u 放子目录/ES-DE 式目录未支持。
- **FBNeo CPU 速度 / GB·GBC 长选项列表**：修复 `coreopts_step` items[64] 只取前值导致 FBNeo CPU 速度在 88% 后截断回绕的问题；同时扩容 `Copt.vals 600→3200`、行缓冲 1024→4096、tmp 600→3200、items 64→1024，容纳 FBNeo 约104值与 Gambatte GB/GBC TWB64 等最长约560值/~3005字符调色板列表。AIS 实测 FBNeo 88→89→100→150% 可写并生效（`fbneo-cpu-speed-adjust=150%`）；GB 宝可梦红长调色板启动正常。coreopts 仍是启动前生效（`GET_VARIABLE_UPDATE=false`）。
- **gamelist 自动补全（全核心）**：每次 UI 扫描后，对本次实际显示且 basename 不在已有 gamelist 的新游戏追加 `<game><path>./相对路径</path><name>当前显示名</name></game>`；**已有内容（中文名/`<image>`/注释/排序/未知标签）不改**，只在最后 `</gameList>` 前插入；无文件生成骨架；XML 转义、临时文件+rename、读失败/只读/无闭合跳过；`Z4OS_GAMELIST_AUTO=0` 可关；Ports 不参与。AIS 首次自动生成 19 个机种 +86 条，已有 FBNeo 8 条 md5 不变，20 个 XML 校验通过，二次重启幂等；FC 中文改名保留、新 ROM 自动补 1 条。**删除 ROM 不自动删旧条**（保护已改名，重命名会新增旧条保留）。超大库首次大量生成使用线性去重可能偏慢（未压测；AIS 正常）。
- **换封面自动失效**：封面缩略图缓存键从 path-only 改为 **path + 源文件 mtime + size**（8B小端）；同名替换/重压后不必手清 `/data/cache/coverthumb`。AIS 铁拳3 换新封面重启显示标准版新图；`touch` 源图后新增缩略图证明 mtime 生效。**运行中已缓存的内存纹理仍需重开/重启 UI**；mtime 为秒级，同秒/FAT 同粒度等长覆盖的极端边界仍可能命中旧键。
- **充电图标 + 电流判据修复**：顶栏充电时电池内画**蓝色横向闪电**（非充电仍四格按比例）。前端 `battery_charging_now()` 与系统 v99 三脚本（`z4os-status.sh`/`z4os-platform.sh`/`z4os-power.sh`）统一 **`current_now>0` 充 / `<0` 不充 / `=0`或读不到才回退 status Charging|Full**，不再依赖 stale `ac/online`。AIS 充电46%（current_now +1408000）→蓝色闪电、`z4os-status true`；NGP .156 未充92%（current_now -473000）→四格、`z4os-status false`。rk817 status/ac stale 驱动根因未改，本次修复用户态判据。
- **AIS 摇杆统一死区（系统 v99）**：`z4os-inputnorm` 归一化后加 **216/1800=12%** scaled radial 死区，对齐 NGP rocknix-joypad `adc_deadzone=0xd8`；X/Y、RX/RY 成对、clamp±1800、仅输出变化时 emit；AIS 居中 3 秒 0 ABS 事件、移动值正常；NGP 保留 driver 自带死区，无改动。
- **风扇独立设置分类（AIS only）+ 系统 v100 风扇驱动/接口**：设置左侧新增第 5 类“风扇”，仅 `z4os-fan status` 报 `present:true` 的 AIS 显示；NGP/XF 无 pwmfan 时隐藏（NGP `.156` 真机确认仅4类）。风扇模式 自动→关闭→手动，仅手动时显示转速条：**50%–100% 重映射**（50%空条/75%半条/100%满条，轨道长度不变），PWM=**100–200**（pct×2），5%步进；模式/数值由系统 `/data/config/fan_mode` 持久化。系统 v100：`CONFIG_SENSORS_PWM_FAN=y`；pwm-fan 补丁让 thermal notifier 只在 auto(2) 驱动、manual/off不被覆盖，probe默认auto且初始PWM0（消除开机满转）；AIS DTS cooling-levels 最高255→200；`z4os-fan` status/mode/boot接口 + systemd oneshot 服务。AIS `.203` 实测 100%满条PWM200、→…→50%空条PWM100（再←不再降）、55%PWM110；auto/manual/off/300拒绝/manual150 sync重启恢复通过（最后恢复auto）。
- **上一版延续**：v0.3.9 已包含轻量 Sway/Wayland 同会话、焦点/语言/设置模式1、RGB三颜色与AIS三档亮度、FBNeo旋转、eMMC工具等；本版全部保留。

### 验证摘要

- **最终前端**：host/cross 0 warning、`make test`、`SAN=1` 通过；最终 UI **fe3db5b3f3753bfd7f788ab11c56d60d / 523,560B**，`strings` 只含 0.4.0、无 0.3.9；catalog 11,842B / 266 条 MD5 `67be2d80a5e3bd8723bef826757938fa`。AIS `.203` 与 NGP `.156` 已部署最终 UI 并核 About/System Info/设置显示 `0.4.0`（已核三屏截图 v040-about/sysinfo/settings 与 v040-ngp-about/sysinfo/settings：两机均为0.4.0；NGP仅显示/声音/网络/系统4类无风扇；清场Home/ui34267(AIS)、ui42483(NGP)，mount0/dropins0/无快照。）。
- **AIS 真机**：RE2 多碟 m3u 显示1张、A↔B换盘；FBNeo CPU150%、GB宝可梦红；gamelist 19新/86条/幂等/改名保留/新ROM；铁拳封面换新/touch；充电46%蓝闪电、未充模拟四格；inputnorm死区；风扇独立分类/模式/手动50–100%/回分类/预设 absent。
- **NGP `.156` 真机**：未充92%四格（current_now -473000，z4os-status false）；`present:false` 无 `/usr/bin/z4os-fan`，设置仅4类无风扇项（按键退出/清理）；最终 UI/catalog 已部署。
- **系统镜像**：clean v100 raw SHA `a5c1281e…d6bdce`；image p2 前 318,922,752B md5==rootfs `b634f964…`；从 image boot 解出 Image/dtb/initramfs md5 与 handoff 一致；rootfs 含 `/usr/bin/z4os-fan`→z4os-fan.sh、service+wants、`/usr/bin/z4os-inputnorm` 344da836；`90-selfcheck` 全过。
- **仓库检查**：Docker tests、check-private --strict、preflight、i18n sync29、diff check（普通源码）通过；新增 kernel `.patch` 文件因补丁正文上下文缩进在“全文件新增”时会有 whitespace-check 提示，非运行代码、preflight/CI通过。
- **发布资产校验**：apps/image `.zst` roundtrip/SHA/manifest 已由 release 工具生成并核对；artifacts 同时保留 raw/out handoff（本地存档，不上Git）。

### 已知限制

- **XF55H 继续暂缓**：工程机未推送、未逐版验证（v0.4.0 未在 XF 验证）；本版只发通用 v0.4.0（v100）镜像，无 hybrid/XF55H；**勿按本版指南刷 XF55H**。
- **多碟**：PCSX 无自动换盘信号，当前仅 SELECT+R1/L1 一键手动换盘；m3u 支持单 bin+cue/单chd，多轨独立 TrackNN.bin 与嵌套/ES-DE m3u 目录未处理。
- **coreopts**：运行中改核心选项不生效（启动前生效，GET_VARIABLE_UPDATE=false）；硬件渲染核心的 SET_ROTATION 仍未处理；FBNeo 过高 CPU 超频可能触发 NeoGeo 红字警告，建议100/125/150/200%按游戏调。
- **gamelist/封面**：删除ROM不自动删旧条（重命名旧条保留）；gamelist自动追加不覆盖已有name/image；超大库首次自动生成大量条目未压测。封面缓存的秒级 mtime/size 对同秒等长覆盖可能不失效；已解码内存纹理需重开/重启 UI，无实时热刷新。
- **充电/电源**：current_now 用户态判据修复，rk817 status/ac 的 stale 根因未改；current_now=0/读不到会回退 status（旧NGP可能误报）；历史 v93 电量计哨兵限制同旧版 notes。
- **风扇**：仅AIS有pwmfan；NGP无风扇真机已验，XF未验；系统 `z4os-fan` 仍接受0–200，UI只给50–100（旧手动<100按50%显示直到调整）；自动温度表在脚本中镜像 DTS，DTS 改动需同步；sysrq 重启前需 sync，否则刚写 `/data/config/fan_mode` 可能丢。
- **历史未关闭**：英文长文法务/owner审校待；PortMaster 等外部 app 返回焦点未单独真机；eMMC B 键物理返回待验；详见 `docs/changelog.md` 与旧版 notes。

### 升级与刷写

> **⚠ v0.4.0 是整卡镜像；刷写会清空整张卡（含 `/data`、`/apps`）。先备份存档、设置、WiFi、Moonlight `address`、PS2 PCSX2.ini、coreopts 等。写 eMMC 工具会覆盖内置 eMMC，先备份。**

1. 下载 `z4os-20261226-v100.img.zst`，核对 SHA-256；`zstd -d z4os-20261226-v100.img.zst -o z4os-20261226-v100.img`。
2. 将 raw 整卡写入目标 TF 卡（会擦除原数据）；本版镜像为 clean v100，含 v93–v100 全部既有系统内容（RGB/电源、AIS死区/充电判据、AIS风扇驱动/z4os-fan）。**只有通用 v0.4.0（v100），无 hybrid/XF55H；XF55H 不要按此刷**。
3. 选机型 DTB：boot默认 `z4os-pocket-ais`；NGP45H→`z4os-ngp45h`，AIS→`z4os-pocket-ais`，XF55H→`z4os-xf55h`（`/boot/dtbselect` 或 Windows `dtbselect.exe`/ps1）。XF55H 工程机本版未验证、勿刷。
4. WiFi：boot只有 `wpa.conf.example`，无凭据；自建 `/boot/wpa.conf` 或前端设置。
5. apps：刷后 `/apps` 空；PC/WSL用GNU tar+zstd解 `z4os-apps-v0.4.0.tar.zst` 到设备根：`zstd -dc z4os-apps-v0.4.0.tar.zst | tar -xpf - -C <设备根挂载点>`；设备BusyBox tar不支持zstd。
6. **启动栈**：新刷/空数据默认 `frontend.mode=sway`；旧数据保留。连续失败自动回退kmsdrm。
7. **多碟换盘**：用 m3u；进游戏 SELECT+R1 下一张 / SELECT+L1 上一张；当前非自动换盘。多轨cue独立TrackNN.bin暂不隐藏，可先改为单bin+cue或手动整理。
8. **FBNeo/核心设置**：设置→系统→核心选项→FBNeo，CPU速度可选至150/200%等；修改后重启游戏生效。GB/GBC长调色板已可选。
9. **gamelist/封面**：每次UI扫描自动补全缺失gamelist（只追加）；要改中文名直接编辑 `<name>`（保留）；换同名封面后重开/重启UI生效，无需手清缓存。
10. **风扇**：AIS 设置左侧“风扇”独立分类；模式自动/关闭/手动；手动50–100%。NGP/XF无风扇不显示该分类；XF未验。
11. **其它界面**：设置→系统→语言（确认改语言自动重启前端；B取消）；RGB总开关+子页；充电顶栏闪电；旧版 Moonlight/eMMC/ARMSX2 说明同 v0.3.9。

---

## English

### Downloads and verification

- **Source**: tag `v0.4.0`; `main` stays source-only; GitHub supplies automatic source archives. `v0.3.9` and older release assets are unchanged.
- **Device payload** `z4os-apps-v0.4.0.tar.zst`: **422,243,380 bytes**, SHA-256 `fcf739f8927ad675d33e8126743e7ba83184d74f8e374624337a7f1d7972ffd1`; **4,040 members**, complete `/apps` payload. Key files: `z4os-ui` **523,560B** MD5 **`fe3db5b3f3753bfd7f788ab11c56d60d`**; `ui.en-US` **11,842B / 266 entries** MD5 **`67be2d80a5e3bd8723bef826757938fa`**; `z4run` **190,608B** MD5 `777f45427be763c6ccbde21fe5328288`; `launch.sh` MD5 `84b9a024cc194e507efa26f0096c59a5`. Each binary asset has `.sha256`/`.manifest.txt`.
- **Generic clean system image** `z4os-20261226-v100.img.zst`: **304,393,865 bytes**, SHA-256 `14f21c03d6c809c38b3a3a946ca866b61613c9180fcfade0fafc1c313695c5c3`; decompresses to `z4os-20261226-v100.img` (**3,959,422,976 bytes**, SHA-256 `a5c1281e59c12e55e793ddd277f8b6bfcd9169c13596610708d742d7a9d6bdce`). rootfs MD5 **`b634f9649eb3b7b4def855337a764e90`** / SHA-256 `71f41bff1dd8bbfd34d1d4ab13340785d27951410e030848c39c62cd37608d08`; initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2` (same as v0.3.9); kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`; AIS dtb MD5 `e27a537907262b8905686b373af4eafe`. DEFAULT `z4os-pocket-ais`; boot only `wpa.conf.example`, no WiFi credentials. Generic v0.4.0 (v100) only; no hybrid/XF55H.

### Highlights (since v0.3.9)

- **Multi-disc `.m3u` + RE2 disc swap**: scans m3u in the current directory, merges to one card and hides referenced same-stem disc files (cue/bin/chd etc.) and referenced subdirs; m3u itself bypasses the <4KB empty placeholder filter. z4run implements libretro Disk Control env13: **SELECT+R1 next / SELECT+L1 previous** (F1/F2 debug); AIS RE2 A.cue→B.cue→A.cue verified. **Manual one-key swap only** (PCSX-ReARMed has no disc-end auto signal; no fake auto). Limits: single bin+cue (RE2) or single chd; multi-track standalone TrackNN.bin not parsed and may still appear; m3u in subdirs/ES-DE style not supported.
- **FBNeo CPU speed / GB+GBC long core options**: fixed `coreopts_step` items[64] truncation that wrapped FBNeo CPU speed after 88%; enlarged `Copt.vals 600→3200`, line buffer 1024→4096, tmp 600→3200, items 64→1024, covering ~104 FBNeo values and Gambatte TWB64 palettes up to ~560 values/~3005 chars. AIS FBNeo 88→89→100→150% writes/works (`fbneo-cpu-speed-adjust=150%`); GB Pokémon Red long palette launches. Core options still apply before launch only (`GET_VARIABLE_UPDATE=false`).
- **Automatic gamelist completion (all cores)**: after each UI scan, for displayed games whose basename is absent append `<game><path>./relative</path><name>current display name</name></game>`; **existing Chinese names/`<image>`/comments/order/unknown tags unchanged**, insertion only before the final `</gameList>`; creates a skeleton if missing; XML escaping, tmp+rename, skip unreadable/oversized/no-close; `Z4OS_GAMELIST_AUTO=0` disables; Ports excluded. AIS first run generated 19 systems/+86 entries, existing FBNeo 8 entries md5 unchanged, 20 XMLs validated, second boot idempotent; FC Chinese rename preserved, new ROM auto +1. **Deleting a ROM does not delete old gamelist entries** (renamed ROM adds an entry, old kept). Large-library first-time linear dedup may be slow (not stress-tested; AIS fine).
- **Cover cache invalidation**: thumbnail key changed from path-only to **path + source mtime + size** (8-byte LE); same-name replacement needs no manual `/data/cache/coverthumb` cleanup. AIS Tekken 3 new cover displays standard artwork after restart; `touch` source proved mtime participates. **Decoded `covc[]` textures still need UI reopen/restart**; second-granularity mtime means same-second/same-size overwrite on same FAT granularity can still hit the old key (extreme edge).
- **Charging icon + current criterion**: top-bar battery shows a **blue horizontal lightning** while charging (non-charging remains 4 proportional segments). Frontend `battery_charging_now()` and system v99 scripts (`z4os-status.sh`/`z4os-platform.sh`/`z4os-power.sh`) now use **`current_now>0` charge / `<0` not / `=0` or unreadable fallback to status Charging|Full**, no longer stale `ac/online`. AIS charging 46% (+1408000)→blue lightning/`z4os-status true`; NGP .156 discharging 92% (-473000)→4 segments/`z4os-status false`. Root cause of rk817 stale status/ac remains in the driver; this is a userspace criterion fix.
- **AIS unified joystick deadzone (system v99)**: `z4os-inputnorm` adds **216/1800=12%** scaled radial deadzone matching NGP rocknix-joypad `adc_deadzone=0xd8`; X/Y and RX/RY paired, clamp±1800, emit only on change; AIS centered 3s 0 ABS events, movement normal; NGP keeps its driver deadzone unchanged.
- **Independent Fan settings category (AIS only) + system v100 driver/interface**: Settings gains a 5th “Fan” category only when `z4os-fan status` reports `present:true` (AIS); NGP/XF without pwmfan hide it (NGP `.156` real-device 4 categories verified). Fan mode auto→off→manual, speed slider shown only in manual: **50–100% remapped** (50% empty/75% half/100% full, same track length), PWM=**100–200** (pct×2), 5% steps; persisted by system `/data/config/fan_mode`. System v100: `CONFIG_SENSORS_PWM_FAN=y`; pwm-fan patch lets thermal notifier drive only in auto(2), manual/off not overridden; probe defaults auto and initial PWM0 (no boot full-speed blip); AIS DTS cooling-levels max 255→200; `z4os-fan` status/mode/boot + systemd oneshot. AIS `.203`: 100% full/PWM200, …→50% empty/PWM100 (further left clamps), 55%/PWM110; auto/manual100/200/off/300 rejected/manual150 sync-reboot restore pass, restored auto.
- **Carried from v0.3.9**: minimal Sway/Wayland same-session, focus/language/setting-mode1, RGB three sections + AIS three-level brightness, FBNeo rotation, eMMC tool, etc.

### Verification summary

- **Final frontend**: host/cross 0 warnings, `make test`, `SAN=1` pass; final UI **fe3db5b3f3753bfd7f788ab11c56d60d / 523,560B**, `strings` only 0.4.0, no 0.3.9; catalog 11,842B / 266 entries MD5 `67be2d80a5e3bd8723bef826757938fa`. AIS `.203` and NGP `.156` deployed final UI and confirmed About/System Info/Settings show `0.4.0` (confirmed via both machines' About/System Info/Settings screenshots (v040-* and v040-ngp-*): both show 0.4.0; NGP has only Display/Sound/Network/System (no Fan); cleaned Home ui34267(AIS)/ui42483(NGP), mount0/dropins0/no snapshot.).
- **AIS real-device**: RE2 multi-disc m3u one card, A↔B swap; FBNeo CPU150%, GB Pokémon Red; gamelist 19 new/86 entries/idempotent/rename preserved/new ROM; Tekken cover new/touch; charging 46% blue lightning, simulated discharge 4 segments; inputnorm deadzone; fan category/modes/manual50–100% return-to-category/absent simulation.
- **NGP `.156` real-device**: discharging92% four segments (current_now -473000, z4os-status false); `present:false` no `/usr/bin/z4os-fan`, Settings only 4 categories no Fan; final UI/catalog deployed and cleaned.
- **System image**: clean v100 raw SHA `a5c1281e…d6bdce`; image p2 first 318,922,752B md5==rootfs `b634f964…`; boot-extracted Image/dtb/initramfs md5 matches handoff; rootfs has `/usr/bin/z4os-fan`→z4os-fan.sh, service+wants, `/usr/bin/z4os-inputnorm` 344da836; `90-selfcheck` all pass.
- **Repo checks**: Docker tests, check-private --strict, preflight, i18n sync29, source diff check pass; new kernel `.patch` files naturally trigger whitespace-check when added whole (patch context indentation), not runtime code; preflight/CI pass.
- **Release assets**: apps/image `.zst` roundtrip/SHA/manifests generated by release tooling and verified; raw/out handoff kept locally, not in Git.

### Known limitations

- **XF55H remains deferred**: engineering unit not pushed/per-release validated; v0.4.0 not validated on XF; generic v0.4.0 (v100) only, no hybrid/XF55H; **do not flash XF55H with this guide**.
- **Disc swap**: PCSX has no auto disc-end signal; SELECT+R1/L1 manual swap only; m3u single bin+cue/single chd; multi-track standalone TrackNN.bin and nested/ES-DE m3u dirs unsupported.
- **Core options**: runtime changes require game restart (applied before launch only, GET_VARIABLE_UPDATE=false); hardware-rendered core SET_ROTATION still unhandled; excessive FBNeo CPU OC may show NeoGeo red warning; use100/125/150/200% per game.
- **gamelist/cover**: ROM deletion doesn't delete old entries; auto append never overwrites existing name/image; huge first-time auto-generation not stress-tested. Cover seconds mtime/size may not invalidate same-second equal-size overwrites; decoded in-memory textures need UI restart; no live hot refresh.
- **Charging/power**: userspace current_now criterion fixed; rk817 stale status/ac root cause remains; current_now=0/unreadable falls back to status (stale NGP could misreport); historical v93 gauge-sentinel limits as old notes.
- **Fan**: pwmfan on AIS only; NGP real-device no-fan verified, XF untested; system `z4os-fan` still accepts0–200, UI only50–100 (old manual<100 shown as50% until adjusted); auto temperature table mirrors DTS and must be kept in sync; sysrq reboot may lose just-written `/data/config/fan_mode` unless synced.
- **Historical**: English long docs legal/owner review pending; PortMaster etc. external-app return-focus not separately tested; eMMC B physical return pending; see `docs/changelog.md` and older notes.

### Upgrade and flashing

> **⚠ v0.4.0 is a full-card image; flashing erases the whole card including `/data`, `/apps`. Back up saves, settings, WiFi, Moonlight address, PS2 PCSX2.ini, coreopts etc. eMMC tool overwrites internal eMMC; back up first.**

1. Download `z4os-20261226-v100.img.zst`, verify SHA-256; `zstd -d z4os-20261226-v100.img.zst -o z4os-20261226-v100.img`.
2. Write raw to the target TF card (erases it); this is clean v100 containing all prior system content v93–v100 (RGB/power, AIS deadzone/charging criterion, AIS fan driver/z4os-fan). **Generic v0.4.0 (v100) only, no hybrid/XF55H; do not flash XF55H**.
3. Choose DTB: default `z4os-pocket-ais`; NGP45H→`z4os-ngp45h`, AIS→`z4os-pocket-ais`, XF55H→`z4os-xf55h` (`/boot/dtbselect` or Windows `dtbselect.exe`/ps1). XF55H deferred/do not flash.
4. WiFi: boot only `wpa.conf.example`, no credentials; create `/boot/wpa.conf` or set in frontend.
5. Apps: after flashing `/apps` is empty; on PC/WSL extract `z4os-apps-v0.4.0.tar.zst` to mounted root: `zstd -dc z4os-apps-v0.4.0.tar.zst | tar -xpf - -C <mounted-root>`; device BusyBox tar lacks zstd.
6. **Startup stack**: fresh/empty data defaults `frontend.mode=sway`; existing data preserved; 3 quick failures auto-fallback to kmsdrm.
7. **Multi-disc**: use m3u; in game SELECT+R1 next/SELECT+L1 previous; not automatic. Multi-track standalone TrackNN.bin not hidden yet; use single-bin cue or organize manually.
8. **FBNeo/core options**: Settings→System→Core Options→FBNeo, CPU speed up to150/200%; restart game after change. Long GB/GBC palettes selectable.
9. **gamelist/covers**: after each UI scan missing gamelist entries auto-appended (append only); edit `<name>` to rename (preserved); same-name new cover needs UI reopen/restart, no manual cache cleanup.
10. **Fan**: AIS Settings→Fan category; auto/off/manual; manual50–100%. NGP/XF no fan → category hidden; XF untested.
11. **Other UI**: Settings→System→Language (confirm changed language auto-restarts frontend; B cancels); RGB master+subpage; top-bar charging lightning; legacy Moonlight/eMMC/ARMSX2 notes as v0.3.9.