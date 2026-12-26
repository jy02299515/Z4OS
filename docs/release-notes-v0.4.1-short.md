# Z4OS v0.4.1（短版 Release Notes）

> 2026-12-27 · 补丁版：CPU 档位持久/首局性能修复 + AIS 有风扇机型超频 2.2GHz 第三档；含 v0.4.0 全部功能

## 中文

### 下载与校验

- **源码**：tag `v0.4.1`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.4.0` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.4.1.tar.zst`：**422,244,129 字节**，SHA-256 `7e51847c0872167e09e056013242c7f8da86a19ecc155a4d331ff7a5ed49039a`；**4,040 成员**，内含 `/apps` 全量载荷（设备根下解包）。关键文件：`z4os-ui` **523,688B** MD5 **`4bd08991867a61521532bac0d1f37fff`**；`ui.en-US` 词典 **11,873B / 267 条** MD5 **`81be12af4d7f4e7390e233424f9e31e6`**；`z4run` 190,608B MD5 `777f45427be763c6ccbde21fe5328288`；`launch.sh` MD5 `84b9a024cc194e507efa26f0096c59a5`。每个二进制附件均有 `.sha256` 与 `.manifest.txt`。
- **通用系统镜像** `z4os-20261227-v104.img.zst`：**304,405,884 字节**，SHA-256 `3957f4c093354810ca06fccf48c20bcc76d509e7b9e31bc095df144dbe1a024e`；zstd 解压得 `z4os-20261227-v104.img`（**3,959,422,976 字节**，SHA-256 `a79255de37c0080ac1942ccf77876568a2e8af8d195dd2947c61358d2fd9f35f`）。rootfs MD5 **`57c792bca0add77057f49f376dbf551c`** / SHA-256 `d35133c675ddea881425ae4ac54add830a7bc52988da216552655bd2c24e2a51` / 318,926,848B；initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`（同 v0.4.0）；kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`；AIS dtb MD5 `e27a537907262b8905686b373af4eafe`。DEFAULT `z4os-pocket-ais`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本版只发通用 v0.4.1（v104）镜像，无 hybrid/XF55H。

### 本版重点（v0.4.0 之后）

- **CPU 档位持久化（v101）**：`z4os-cpu-oc.service` 删除 `ExecStop=/usr/bin/z4os-cpu-oc off`。旧逻辑关机时把用户保存的 `cpu-mode` 覆写为 stock，导致设 1.8 重启回 2.0；现在档位以 `/data/config/cpu-mode` 为权威、开机由 `z4os-cpu-oc boot` 应用。AIS/NGP 真实重启验证 saver↔stock 持久。
- **首次进游戏不再跑不满（v102）**：`z4os-cpu-oc.sh` 的 `set_gov_auto` 提前到 `set_high_toggle`/`set_max` 之前（保留先 governor 后调频次序），切档后台不再用 schedutil 覆盖游戏刚写的 performance；同秒 `mode=stock` + `launch` 首局实测 gov=performance/cur=max=2016000，游戏运行正常。
- **首次启动应用仍降频（v103）**：stock 档默认**始终 performance**（schedutil 仅 saver）；前端删除每次启动重复的 `cpu_boot_sync()`（避免 boot 的 1800→2016 toggle+verify 撞首局 governor/GPU 锁频→CPLL fallback 1800）；开机档位由 systemd 服务应用一次，前端只 `cpu_status_load()` 读状态。AIS autolaunch PS2 实测 gov=performance/max2016000、cpuclk 约1.89–1.96GHz、无 fallback；NGP 同步通过。
- **AIS 有风扇机型开放超频 2.2GHz 第三档（v104）**：`z4os-cpu-oc.sh` 与 `z4os-platform.sh` 的 OC 可用性改为 `oc-available 文件 || /sys/devices/platform/pwm-fan`：AIS DTB 有 pwm-fan → `cpu.oc_available=true`；NGP45H/XF55H 无 → 仍两档，`mode oc` rc1 被拒。OC 用 `z4os-cpu-ocvol.ko uv=1300000`（AVS 实测 vdd1300mV、等效约2.10–2.15GHz、gov=performance）；回 stock 卸载回1200mV。前端新增动态三档（**仅 AIS 显示“超频 2.2GHz”**）：读 `platform.json cpu.oc_available`、`NCPU_MODE=3`、`cpu_mode_apply oc/on`、nav按可用档循环、无能力夹回0/1且绝不发oc；修复启动顺序（先读能力再 settings_load，仅clamp改变才保存）与OC切档期间旧tier回退UI（等 platform 追上目标，每500ms重试最多约12s）；设置页/System Info/i18n 同步。系统并发 mode 用 `flock` 串行化，日志加 `caller/ppid`。**重启保持 OC/UI超频2.2**，切回 stock 2.0/saver 1.8 正常。
- **OC 热压实测与 known limits**：AIS 单核 yes 180s + fan auto → 47→56→62.8°C 稳态、PWM150、~2100MHz、cd0 无限频（≈游戏负载OK）；**4核满载** fan auto 最高78.7°C、PWM→200，约75°C passive trip(75000) 使 max 1800↔2016 抖；fan manual200 恒定 77–80°C、cd0↔1 反复限频 → **4核满载1.3V风扇200也压不住**。低电按用户明确指示不做CPU自动降档/提示（LED已有）。1.3V 高于 stock 1.2V，有温度/寿命风险，可随时 `mode stock/saver` 回退。
- **v0.4.0 全部功能保留**：多碟m3u换盘、FBNeo/GB长coreopts、gamelist自动补全、封面缓存失效、充电图标/current_now判据、摇杆死区、风扇独立UI/驱动。

### 验证摘要

- **最终前端**：clean rebuild host/cross/dev-z4run 0 warning；`make test`、`SAN=1` 通过；UI **4bd08991867a61521532bac0d1f37fff / 523,688B**，`strings` 仅 0.4.1、0.4.0计数0；catalog **11,873B / 267 条** MD5 `81be12af4d7f4e7390e233424f9e31e6`。AIS `.203` 与 NGP `.156` 已部署新 UI 并核 About/System Info/设置页 `0.4.1`（@已核两机截图 v041-ais-about/sysinfo/settings/home 与 v041-ngp-about/sysinfo/settings/home：均显示0.4.1；AIS 5类含风扇、fan manual100/RGB off60、Home ui2856；NGP 4类无风扇、RGB off20、Home ui9001；两机 mount0/dropins0/无快照@）。
- **CPU档位**：AIS/NGP 真实重启 saver→仍saver/1800、stock→仍stock/2016000；v102同秒 race 修复；v103 stock开机即performance/首局无fallback；v104 AIS OC→markeroc/vdd1300/govperformance/等效2.103GHz，**真实重启仍OC/设置页超频2.2**，切回stock/saver正常。NGP v104 TF启动、oc_available=false、modeoc拒、仅1.8↔2.0。
- **系统镜像**：clean v104 raw SHA `a79255de…d9f35f`；rootfs `57c792bc…`/sha `d35133c6…`/318,926,848B；image p2 前622904扇区 md5==rootfs；boot内 Image/dtb/initramfs md5一致；rootfs 含 `/usr/bin/flock`、`/usr/bin/z4os-cpu-oc.sh` 2625afd3…、`/usr/bin/z4os-platform.sh` 27999f39…；系统 `90-selfcheck` 通过。
- **仓库/载荷**：v101–v104 系统包（含 v104 409条/SHA `93a4ef84…`）均独立审阅合并；v104 合并提交 `57926d5` 后仅版本/legal/README/release-notes bump。独立检查：Docker tests、check-private --strict、preflight、i18n sync29、diff check、strings unique 0.4.1。发布 apps/image `.zst` 的 `.sha256`/`.manifest.txt` 由 release 工具生成并核对 roundtrip。
- **设备清场**：AIS `.203` stock/perf/2016000、fan manual100、RGB off60；NGP `.156` stock/perf/2016000、RGB off20、无风扇分类；两机 Home、mount0/dropins0/无快照；XF未动。

### 已知限制

- **OC 仅 AIS（pwm-fan）可用**；NGP45H/XF55H无 pwmfan 仍两档、mode oc拒绝、不发送oc。XF55H 继续暂缓验证/未推送，**勿按本版指南刷 XF55H**；无 hybrid 镜像。
- **4核满载 1.3V 在风扇 auto/manual200 下都会到75°C thermal trip 并限频1.8↔2.0**，不能长期保持2.1GHz+；适合单核/游戏负载（~62.8°C、PWM150、无限频），不适合长时间转码/编译满载。1.3V 高于 stock 1.2V，有寿命/温度风险；可切回 stock/saver。低电按用户决定不自动降档/提示（仅LED），低电OC续航/稳定性自负；sysrq重启前sync，否则 fan_mode/cpu_mode 等刚写数据可能丢失。
- **CPU语义变化**：stock（2.0）现在始终 performance（开机即 performance），schedutil 仅 saver（1.8）；这是 v103 有意变化。v101/v102/v103/v104 修复均需使用本版镜像/rootfs；旧 v0.4.0 镜像仍含旧问题。
- **v0.4.0 已知限制保留**：多碟换盘仅手动（PCSX无自动换盘信号），m3u多轨独立TrackNN.bin/嵌套目录未处理；coreopts仅启动前生效（GET_VARIABLE_UPDATE=false）、硬件渲染SET_ROTATION未处理；gamelist删ROM不删旧条、超大库首次生成未压测；封面mtime秒级/内存纹理需重启UI；current_now用户态判据修复但rk817驱动stale根因未改；风扇旧manual<100按50%显示、温度表镜像DTS需同步；历史英文长文审校/PortMaster返回焦点/eMMC B返回等见 `docs/release-notes-v0.4.0-short.md`。

### 升级与刷写

> **⚠ v0.4.1 是整卡镜像；刷写会清空整张卡（含 `/data`、`/apps`）。先备份存档、设置、WiFi、Moonlight `address`、PS2 PCSX2.ini、coreopts 等。写eMMC工具会覆盖内置eMMC，先备份。**

1. 下载 `z4os-20261227-v104.img.zst`，核对 SHA-256；`zstd -d z4os-20261227-v104.img.zst -o z4os-20261227-v104.img`。
2. 将 raw 整卡写入目标 TF 卡（会擦除原数据）；本版为 clean v104，含 v101–v104 CPU修复与AIS OC及全部既有系统内容。**仅通用 v0.4.1（v104）；无 hybrid/XF55H；XF55H 不要按此刷**。
3. 选机型 DTB：boot默认 `z4os-pocket-ais`；NGP45H→`z4os-ngp45h`，AIS→`z4os-pocket-ais`，XF55H→`z4os-xf55h`（`/boot/dtbselect` 或 Windows `dtbselect.exe`/ps1）。XF55H 继续暂缓/勿刷。
4. WiFi：boot只有 `wpa.conf.example`，无凭据；自建 `/boot/wpa.conf` 或前端设置。
5. apps：刷后 `/apps` 空；PC/WSL用GNU tar+zstd解 `z4os-apps-v0.4.1.tar.zst` 到设备根：`zstd -dc z4os-apps-v0.4.1.tar.zst | tar -xpf - -C <设备根挂载点>`；设备BusyBox tar不支持zstd。
6. **CPU模式**：设置→系统→CPU模式。AIS 显示默认1.8/高频2.0/超频2.2三档（有风扇才显示超频）；NGP/XF只两档。stock默认始终performance；saver schedutil；OC1.3V。4核满载会75°C限频，游戏单核更合适；可随时切回。重启应保持所选档位（v101修复）；如遇异常可 `z4os-cpu-oc mode stock` 回退。
7. **多碟/核心设置/gamelist/封面**：同 v0.4.0 说明（m3u手动换盘、FBNeo/GB长选项、gamelist自动补全、换封面重开UI生效）。
8. **启动/显示/风扇**：同 v0.4.0（Sway/Wayland默认，KMSDRM回退；风扇AIS独立分类/模式、手动50–100%）。旧版 Moonlight/eMMC/ARMSX2 说明同 v0.4.0。

---

## English

### Downloads and verification

- **Source**: tag `v0.4.1`; `main` stays source-only; GitHub supplies automatic source archives. `v0.4.0` and older release assets unchanged.
- **Device payload** `z4os-apps-v0.4.1.tar.zst`: **422,244,129 bytes**, SHA-256 `7e51847c0872167e09e056013242c7f8da86a19ecc155a4d331ff7a5ed49039a`; **4,040 members**, complete `/apps` payload. Key files: `z4os-ui` **523,688B** MD5 **`4bd08991867a61521532bac0d1f37fff`**; `ui.en-US` **11,873B / 267 entries** MD5 **`81be12af4d7f4e7390e233424f9e31e6`**; `z4run` 190,608B MD5 `777f45427be763c6ccbde21fe5328288`; `launch.sh` MD5 `84b9a024cc194e507efa26f0096c59a5`. Each binary has `.sha256`/`.manifest.txt`.
- **Generic clean system image** `z4os-20261227-v104.img.zst`: **304,405,884 bytes**, SHA-256 `3957f4c093354810ca06fccf48c20bcc76d509e7b9e31bc095df144dbe1a024e`; decompresses to `z4os-20261227-v104.img` (**3,959,422,976 bytes**, SHA-256 `a79255de37c0080ac1942ccf77876568a2e8af8d195dd2947c61358d2fd9f35f`). rootfs MD5 **`57c792bca0add77057f49f376dbf551c`** / SHA-256 `d35133c675ddea881425ae4ac54add830a7bc52988da216552655bd2c24e2a51` / 318,926,848B; initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`; kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`; AIS dtb MD5 `e27a537907262b8905686b373af4eafe`. DEFAULT `z4os-pocket-ais`; boot only `wpa.conf.example`, no WiFi credentials. Generic v0.4.1 (v104) only; no hybrid/XF55H.

### Highlights (since v0.4.0)

- **CPU mode persistence (v101)**: `z4os-cpu-oc.service` drops `ExecStop=/usr/bin/z4os-cpu-oc off`; stopping/poweroff no longer overwrites the saved `/data/config/cpu-mode` with stock. Boot applies the saved mode; AIS/NGP real reboot saver↔stock persistence verified.
- **First game no longer underclocks (v102)**: `set_gov_auto` moved before `set_high_toggle`/`set_max`; after writing governor only max changes, so a background switch no longer overwrites the game's performance governor. Same-second `mode=stock`+`launch` verified performance/2016000.
- **First app launch throttling fixed (v103)**: stock (2.0) now always uses **performance** (schedutil only for saver 1.8); frontend no longer calls `cpu_boot_sync()` at every start (the repeated boot 1800→2016 toggle+verify collided with first-game governor/GPU boost and CPLL fell back to 1800). systemd applies once at boot; frontend only reads status. AIS autolaunch PS2 verified gov=performance/max2016000/cpuclk ~1.89–1.96GHz/no fallback; NGP same.
- **AIS fan-equipped models get OC 2.2GHz third tier (v104)**: `z4os-cpu-oc.sh` and `z4os-platform.sh` availability now `oc-available file || /sys/devices/platform/pwm-fan` → AIS DTB pwm-fan → `cpu.oc_available=true`; NGP45H/XF55H have none → two modes only, `mode oc` rc1 rejected. OC uses `z4os-cpu-ocvol.ko uv=1300000` (vdd1300mV, ~2.10–2.15GHz AVS, gov performance); stock returns to1200mV. Frontend dynamic third “Overclock 2.2GHz” (AIS only): reads platform.json `cpu.oc_available`, `NCPU_MODE=3`, `oc/on`, nav available modes, clamp0/1 without oc when unavailable; fixes startup ordering (read capability before settings load; save only if clamp changed) and OC-switch UI rollback (wait for platform tier, retry every500ms up to~12s). Settings/System Info/i18n updated. System uses `flock` to serialize concurrent mode calls and adds caller/ppid logging. **Reboot preserves OC/UI Overclock 2.2GHz**; switching back to stock 2.0/saver1.8 works.
- **OC thermal results / known limits**: AIS single-core yes180s + fan auto →47→56→**62.8°C steady**, PWM150, ~2100MHz, cd0 no throttling (game-like OK). **4-core** fan auto max78.7°C, PWM200, ~75°C passive trip(75000) throttles max1800↔2016; fan manual200 steady77–80°C, cd0↔1 repeated throttling → **4-core full load at1.3V cannot be sustained even at fan200**. Per user, no automatic CPU low-battery downgrade/prompt (LED only). 1.3V is above stock1.2V with temperature/lifetime risk; switch back to stock/saver anytime.
- **All v0.4.0 features remain**: multi-disc m3u, FBNeo/GB long core options, gamelist autogen, cover cache, charging icon/current_now, joystick deadzone, fan UI/driver.

### Verification summary

- **Final frontend**: clean rebuild host/cross/dev-z4run 0 warnings; `make test`, `SAN=1` pass; UI **4bd08991867a61521532bac0d1f37fff / 523,688B**, strings only0.4.1 (0.4.0 count0); catalog **11,873B / 267 entries** MD5 `81be12af4d7f4e7390e233424f9e31e6`. AIS `.203` and NGP `.156` deployed new UI and confirmed About/System Info/Settings `0.4.1` (@verified by both machines' v041-ais-* and v041-ngp-* About/System Info/Settings/Home screenshots: both show 0.4.1; AIS has 5 categories including Fan, fan manual100/RGB off60, ui2856; NGP 4 categories no Fan, RGB off20, ui9001; both mount0/dropins0/no snapshot@).
- **CPU modes**: AIS/NGP real reboot saver→saver/1800, stock→stock/2016000; v102 same-second race fixed; v103 stock boots performance/first game no fallback; v104 AIS OC→markeroc/vdd1300/govperformance/effective2.103GHz, **real reboot still OC/UI Overclock2.2**, back to stock/saver normal. NGP v104 TF boots, oc_available=false, modeoc rejected, 1.8↔2.0 only.
- **System image**: clean v104 raw SHA `a79255de…d9f35f`; rootfs `57c792bc…`/sha `d35133c6…`/318,926,848B; image p2 622904-sector prefix md5==rootfs; boot-extracted Image/dtb/initramfs match; rootfs includes `/usr/bin/flock`, `/usr/bin/z4os-cpu-oc.sh` 2625afd3…, `/usr/bin/z4os-platform.sh` 27999f39…; `90-selfcheck` passes.
- **Repo/artifacts**: v101–v104 handoffs reviewed/merged (v104 409 members/SHA `93a4ef84…`); v104 merge commit `57926d5`; only version/legal/README/release-notes bump after. Docker tests, check-private --strict, preflight, i18n sync29, diff check, strings unique 0.4.1 all pass. `.sha256`/`.manifest.txt` generated by release tooling with roundtrip verification.
- **Device cleanup**: AIS `.203` stock/perf/2016000, fan manual100, RGB off60; NGP `.156` stock/perf/2016000, RGB off20, no fan category; both Home, mount0/dropins0/no snapshot; XF untouched.

### Known limitations

- **OC only on AIS (pwm-fan)**; NGP45H/XF55H have no pwmfan → two modes, mode oc rejected, never sends oc. XF55H remains deferred/untested/unpushed — **do not flash XF55H with this guide**; no hybrid image.
- **4-core full load at1.3V reaches 75°C thermal trip even at fan auto/manual200 and throttles1.8↔2.0**, cannot sustain2.1GHz+ long-term; suitable for single-core/game load (~62.8°C/PWM150/no throttle), not long compile/transcode.1.3V above stock1.2V with temp/lifetime risk; switch back stock/saver anytime. Per user, no low-battery auto CPU downgrade/prompt (LED only); low-battery OC endurance/stability is user's responsibility; sync before sysrq reboot or just-written fan_mode/cpu_mode may be lost.
- **CPU semantics**: stock (2.0) now always performance (boot performance), schedutil only saver (1.8) — intentional v103 change. v101–v104 fixes require this image/rootfs; old v0.4.0 image still contains old issues.
- **v0.4.0 limitations retained**: multi-disc manual swap only (no PCSX auto end signal), multi-track standalone TrackNN.bin/nested m3u unsupported; coreopts before launch only (GET_VARIABLE_UPDATE=false), hardware-rendered SET_ROTATION unhandled; gamelist deletion leaves entries and huge first-time generation untested; cover cache second-level mtime/in-memory textures need UI restart; current_now userspace criterion fixed but rk817 stale root cause remains; fan old manual<100 shown as50%, temperature table mirrors DTS; historical English long-doc review/PortMaster return-focus/eMMC B return etc. in `docs/release-notes-v0.4.0-short.md`.

### Upgrade and flashing

> **⚠ v0.4.1 is a full-card image; flashing erases the whole card including `/data`, `/apps`. Back up saves, settings, WiFi, Moonlight address, PS2 PCSX2.ini, coreopts etc. eMMC tool overwrites internal eMMC; back up first.**

1. Download `z4os-20261227-v104.img.zst`, verify SHA-256; `zstd -d z4os-20261227-v104.img.zst -o z4os-20261227-v104.img`.
2. Write raw to target TF card (erases it); clean v104 includes v101–v104 CPU fixes, AIS OC and all prior system content. **Generic v0.4.1 (v104) only, no hybrid/XF55H; do not flash XF55H**.
3. DTB: default `z4os-pocket-ais`; NGP45H→`z4os-ngp45h`, AIS→`z4os-pocket-ais`, XF55H→`z4os-xf55h` (`/boot/dtbselect` or Windows `dtbselect.exe`/ps1). XF55H deferred/do not flash.
4. WiFi: boot only `wpa.conf.example`, no credentials; create `/boot/wpa.conf` or set in frontend.
5. Apps: after flashing `/apps` is empty; on PC/WSL extract `z4os-apps-v0.4.1.tar.zst` to mounted root: `zstd -dc z4os-apps-v0.4.1.tar.zst | tar -xpf - -C <mounted-root>`; device BusyBox tar lacks zstd.
6. **CPU mode**: Settings→System→CPU Mode. AIS shows Default1.8/High2.0/Overclock2.2 (third only with fan); NGP/XF two modes. stock always performance; saver schedutil; OC1.3V. 4-core full load throttles at75°C; games/single-core more suitable; can switch back anytime. Reboot preserves selection (v101); recover with `z4os-cpu-oc mode stock` if needed.
7. **Multi-disc/core options/gamelist/covers**: as v0.4.0 (m3u manual swap, FBNeo/GB long options, gamelist autogen, cover changes after UI reopen).
8. **Startup/display/fan**: as v0.4.0 (Sway/Wayland default, KMSDRM fallback; AIS fan category/modes, manual50–100%). Legacy Moonlight/eMMC/ARMSX2 notes as v0.4.0.