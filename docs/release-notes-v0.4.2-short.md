# Z4OS v0.4.2（短版 Release Notes）

> 2026-12-29 · 核心设置修复与 FBNeo 标准化 · 启动焦点 · 摇杆回零 fuzz 修复 · 全局 OSD 需 sway · 新冒险者封面池

## 中文

### 下载与校验

- **源码**：tag `v0.4.2`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.4.1` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.4.2.tar.zst`：**422,209,437 字节**，SHA-256 `2487b37fef39f1e0a7003622e624ff84bbf14da1fd48a2b717e6a662b334c211`；**4,040 成员**，内含 `/apps` 全量载荷（设备根下解包）。关键文件：`z4os-ui` **523,688B** MD5 **`bc987d8b551a86254c9bced3792eb2e4`**；`ui.en-US` 词典 **11,873B / 267 条** MD5 **`10bd754c3be986f34db55738e6618a89`**；`coreopts.txt` **462,488B** MD5 **`32f195bfbb9509a17331b0f498e1f0c0`**（FBNeo 标准19项）；`coreopts_zh.txt` **16,204B** MD5 `cb902bc8c0900ab84d3a99e4ba4e25cc`；封面占位池20张 `adventurer2-01..20.png` 内容哈希 `md5sum pool/*.png|md5sum` = `0950e749fdb310b2a363fa24d42dd88b`；`z4run`190,608B MD5 `777f45427be763c6ccbde21fe5328288`；`launch.sh` MD5 `84b9a024cc194e507efa26f0096c59a5`。每个二进制附件均有 `.sha256` 与 `.manifest.txt`。
- **通用系统镜像** `z4os-20261229-v105.img.zst`：**304,381,647 字节**，SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`；zstd 解压得 `z4os-20261229-v105.img`（**3,959,422,976 字节**，SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`）。rootfs MD5 **`ab7e8b5363ed2416d98bc14d42dd4699`** / SHA-256 `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176` / 318,926,848B；`/usr/bin/z4os-inputnorm` MD5 **`0e934366866cec22449d2624011aaac5`**；kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`；initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`；dtbselect.exe MD5 `d36c9743353937eca07edc53e00d8f68`；AIS dtb MD5 `e27a537907262b8905686b373af4e4afe`；NGP dtb MD5 `805ea542e4aa3edec8c37e1a499825ff`；XF dtb MD5 `04ec2e014a0611f8edfb936b36ec1500`；DEFAULT `z4os-pocket-ais`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本版只发通用镜像。

### 本版重点（v0.4.1 之后）

- **全局 OSD 在独立模拟器不显示（设备配置修复，无代码回归）**：全局 `z4os-osd` 只在 **sway** 栈启动/绘制；AIS/NGP 的 `/data/config/frontend.mode` 曾留在 **kmsdrm**（NGP 为 supervisor 自动回退后遗留），故独立模拟器无音量 OSD。已把 **AIS `.203` 与 NGP `.156` 切回 sway/wayland**并实测：AIS、NGP、XF 三台在 PPSSPP 中 `z4os-volume set` 都显示全局 OSD（41/42/42%）；`z4os-osd`/`z4os-volkeyd` 存活。**kmsdrm 仍是受支持显示栈，但全局 OSD 仅 sway**；若设备再被回退/手动设成 kmsdrm，独立模拟器会再次没有全局 OSD（发布说明明确写清）。
- **摇杆回零不稳定/游戏轻微飘（系统 inputnorm 修复）**：用户态死区是 `mag<=216` 的**径向**判断、正负对称（没有只清正值）；根因是 `z4os-inputnorm` 虚拟 uinput 的 **`CANON_ABS_FUZZ/FLAT=54`**：缩放后的小残值（AIS 虚拟 event5 静止 ABS_Y=-43）在回中发0时，增量43≤fuzz54 被内核 defuzz 过滤→轴卡-43。修复：**`fuzz/flat 54→0`**（系统 `system/board/z4os/src/z4os-inputnorm.c` 8行；死区216仍在用户态）；新 `/usr/bin/z4os-inputnorm` MD5 **`0e934366866cec22449d2624011aaac5`**（旧344da836）。AIS运行新二进制后用户实拨左右摇杆松手，两次采样虚拟四轴均 **0,0,0,0**；新rootfs/镜像含该修复；XF/NGP 需更新到该 rootfs（截至打包仍为旧 `344da836`）。
- **核心设置多词多选项“改了就回不去”**：旧coreopts.txt把多词值按逗号/空格拆token，`Copt.cur[32]`导致最长42字符的值被截断，旧token值卡死。改为设备core重导的9段完整值表、`\x1f`分隔完整值（含逗号如`TWB64 272 - Gold, Silver, and Bronze`可正常选），旧逗号兼容；`Copt.def/cur32→64`；非法cur→默认并只重存修复项，step找不到先回默认；`md genesis_plus_gx_overclock`默认100%→100。
- **FBNeo 核心设置标准化（参考 RA）**：`[fbneo]`30→**19项**=17通用Core Options（新增`diagnostic-input`）+NeoGeo共享2项（`neogeo-mode`：DIPSWITCH/MVS/AES/UNIBIOS…；`memcard-mode`：disabled/shared/per-game）；**移除全部1941专属DIP**、不收录其它动态DIP/debug-dip；其它9段不变（全文件698行，无1941）。打开核心设置时旧覆盖里已不存在的key自动清理（`fbneo.conf`31→19行），合法 `fbneo-neogeo-mode=UNIBIOS` 保留；zh词典补诊断输入/NeoGeo模式等翻译。**用户确认保留 UNIBIOS**。动态per-game DIP（1941金币难度、mslug2 BIOS等）静态清单不显示。
- **开机/返回焦点错位（显示首页第一项但按A启动别的内容）**：修复 `prewarm` 只恢复tab/focus_idx不恢复focus[]；`tab_focus_sync`/`go_back`切页残留旧focus；`return_focus_apply`找不到(act,idx)仍保留半恢复sel_*/search；Home最近行act7全库下标却按filt下标启动；坏快照现回滚干净首页第一项。AIS实机坏快照→干净首页→按A启动mslug2→退出返回再启动mslug2多次通过。
- **封面占位池换代 + README**：旧鲸鱼娘池因原型/发布合规风险整池替换为用户自制 **冒险者20张**（192×256 RGB，共1,995,251B，内容hash0950e749…）；真实封面优先；备份不入包。`tools/release/apps-payload.txt`同步20个新文件名（总4040）。README更新5张DEMO_*空ROM演示库官图：Home/Games/Settings/About/新增Core settings（FBneo19项/UNIBIOS），无商业封面。
- **v0.4.1 全部功能保留**：CPU档位持久、首局性能修复、stock默认performance、AIS有风扇机型超频2.2GHz第三档（1.3V）及热压限制等。

### 验证摘要

- **前端**：clean rebuild host/cross/dev-z4run 0 warning、`make test`/`SAN=1`通过；最终UI **bc987d8b551a86254c9bced3792eb2e4 / 523,688B**，`strings` 仅0.4.2；catalog **11,873B / 267条** MD5 `10bd754c3be986f34db55738e6618a89`。AIS/NGP/XF三台部署并核About/System Info/设置0.4.2（三台 About `Z4OS 0.4.2`、System Info `Z4OS ver0.4.2 / z4os-shell 0.4.2 (511.4KB)`、设置 `Z4OS 0.4.2`，均回 Home、无残留 dropin）。
- **OSD**：全局 OSD 仅 sway 生效。AIS/NGP frontend.mode 切回 sway 后三台PPSSPP中z4os-volume OSD实测显示（AIS v0.4.2下36%；NGP/XF在同功能候选252f577c上42%）；XF原本sway正常。**inputnorm**：AIS新binary 0e934366，用户实拨回中两次采样四轴0；截至发布打包 NGP/XF 仍为旧 `344da836`，需系统侧推送含 `0e934366` 的 rootfs 后复核。
- **核心设置**：新表与设备dumps 374个UI项逐值0差异（fbneo19/其它不变/无1941）；默认全在vals、无重复/超长；AIS `fbneo`显示19项无1941、旧conf31→19行、UNIBIOS保留、NeoGeo模式可切DIPSWITCH/UNIBIOS；GB含逗号值可选；5个保存conf bad0只修2处旧token。
- **启动焦点/封面池**：AIS坏快照回滚/mslug2多次/退出落位；新池20张hash0950e749…；真实封面不变；WARM_COVERS 113张失败0；清旧缓存重烘113失败0；README官图5张md5与readme-shots一致。独立Docker tests/check-private/preflight/diff/sync/strings过。
- **系统镜像**：rootfs MD5 `ab7e8b5363ed2416d98bc14d42dd4699`/SHA `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176`/318,926,848B，含 inputnorm `0e934366`；镜像 p2 前缀 MD5==rootfs，boot Image `1dd7c424…`/initramfs `c0e4fbef…`/dtbselect.exe `d36c9743…` 与 out 一致；`sgdisk -v` 无问题；90-selfcheck 全部通过（154 ✓ / 0 ✗）；30-image 末尾分区表打印返回 rc=2 仅管道退出码、无错误；独立复核 p2/boot/sgdisk 通过。
- **仓库**：v0.4.2源 = v0.4.1提交 b9c0642 + 之后 51fd4b8/54c5bf1/7aeb947/8a3f259/df8212a + inputnorm + release bump；v0.4.1 tag/资产未动；v0.4.2为最新。

### 已知限制

- **全局 OSD 仅 sway**：kmsdrm 可显示游戏/前端但独立模拟器无全局音量/亮度/存读档OSD；若 AIS/NGP 再发生 sway连败自动回退到 kmsdrm，需修复sway或手动改回；XF本来sway。
- **FBNeo/NeoGeo**：DIPSWITCH/MVS 首次启动会有真实MVS上电VRAM绿花屏（~3.2s）后进logo/游戏；UNIBIOS无绿花屏、区域自由但略慢；用户确认保留UNIBIOS（AIS配置，默认DIPSWITCH）。单游戏动态DIP/BIOS选择器仍不在UI。
- **摇杆**：fuzz/flat=0 + 用户态216径向死区；若旧rootfs/旧inputnorm(344da836)仍有回中卡-43问题，请刷v0.4.2镜像/更新rootfs。
- **OC/CPU（v0.4.1延续）**：OC仅AIS(pwmfa)可见；1.3V单核/游戏负载约62.8°C无限频，4核满载75°C trip限频1.8↔2.0，风扇200也压不住；低电按用户要求不自动降档/提示（LED仅提示）；1.3V有温度/寿命风险，可切stock/saver；stock始终performance，saver schedutil。XF55此前暂缓，已在候选轮实测UI/OSD/核心设置等；XF55H 工程机仅手动部署 v0.4.2 UI 并核验版本页/OSD/核心设置，本版未做 XF55H 整机全功能/长期验证。
- **v0.4.0历史限制保留**：多碟仅手动（PCSX无自动换盘信号），多轨TrackNN.bin/嵌套m3u未处理；coreopts仅启动前生效；gamelist删ROM不删旧条/大库首次未压测；封面mtime秒级/内存纹理需重启UI；current_now用户态判据修复但rk817驱动stale未改；风扇旧manual<100显示50%/温度表镜像DTS等（详见v0.4.0/0.4.1 notes）。

### 升级与刷写

> **⚠ v0.4.2 是整卡镜像；刷写会清空整张卡（含 `/data`、`/apps`）。先备份存档、设置、WiFi、Moonlight `address`、PS2 PCSX2.ini、coreopts 等。写eMMC工具会覆盖内置eMMC，先备份。**

1. 下载 `z4os-20261229-v105.img.zst`，核对 SHA-256；`zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`。
2. 将 raw 整卡写入 TF 卡（会擦除原数据）；本版 clean系统含 inputnorm fuzz0（0e934366）、v101–v104 全部系统内容。仅通用镜像；XF55请按其最终状态/指南操作（XF55H 整卡镜像未经本版发布级验证，勿按本指南直接刷写 XF55H）。
3. 选机型 DTB：boot默认 `z4os-pocket-ais`；NGP→`z4os-ngp45h`，AIS→`z4os-pocket-ais`，XF→`z4os-xf55h`（`/boot/dtbselect` 或 Windows `dtbselect.exe`/ps1）。
4. WiFi：boot只有 `wpa.conf.example`，无凭据；自建 `/boot/wpa.conf` 或前端设置。
5. apps：刷后 `/apps` 空；PC/WSL用GNU tar+zstd解 `z4os-apps-v0.4.2.tar.zst` 到设备根：`zstd -dc z4os-apps-v0.4.2.tar.zst | tar -xpf - -C <设备根挂载点>`；设备BusyBox tar不支持zstd。
6. **OSD/显示栈**：确认 `/data/config/frontend.mode` 为 `sway`（全局OSD仅sway生效）；AIS/NGP已切，XF本来sway。若使用kmsdrm，独立模拟器无全局OSD。
7. **核心设置**：进入模拟器→核心设置可改完整多词值；FBneo17通用+2 NeoGeo项；要无绿花屏可选Neo Geo模式=UNIBIOS；单游戏动态DIP未提供。
8. **启动焦点**：正常同boot退出游戏返回进入前焦点；坏快照/冷启动回干净首页第一项。
9. **封面**：新冒险者占位池；真实封面优先；旧缓存清一次/换图重开UI生效。
10. **CPU/其它**：同v0.4.1（AIS CPU出现超频2.2GHz第三档；OC仅单核/游戏负载适宜；4核满载限频；低电不自动降档）。

---

## English

### Downloads and verification

- **Source**: tag `v0.4.2`; `main` source-only; GitHub supplies automatic archives. `v0.4.1` and older assets unchanged.
- **Device payload** `z4os-apps-v0.4.2.tar.zst`: **422,209,437 bytes**, SHA-256 `2487b37fef39f1e0a7003622e624ff84bbf14da1fd48a2b717e6a662b334c211`; **4,040 members**, complete `/apps`. Key: `z4os-ui` **523,688B** MD5 **`bc987d8b551a86254c9bced3792eb2e4`**; `ui.en-US` **11,873B / 267 entries** MD5 **`10bd754c3be986f34db55738e6618a89`**; `coreopts.txt` 462,488B MD5 `32f195bfbb9509a17331b0f498e1f0c0`; `coreopts_zh.txt` 16,204B MD5 `cb902bc8c0900ab84d3a99e4ba4e25cc`; cover pool 20 `adventurer2-01..20.png` content hash `0950e749fdb310b2a363fa24d42dd88b`; `z4run`190,608B MD5 `777f45427be763c6ccbde21fe5328288`; `launch.sh` `84b9a024cc194e507efa26f0096c59a5`. `.sha256`/`.manifest.txt` each.
- **Generic clean image** `z4os-20261229-v105.img.zst`: **304,381,647 bytes**, SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`; decompresses to `z4os-20261229-v105.img` (3,959,422,976B, SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`). rootfs MD5 `ab7e8b5363ed2416d98bc14d42dd4699`/SHA-256 `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176`/318,926,848B; `/usr/bin/z4os-inputnorm` MD5 `0e934366866cec22449d2624011aaac5`; kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`；initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`；dtbselect.exe MD5 `d36c9743353937eca07edc53e00d8f68`；AIS dtb MD5 `e27a537907262b8905686b373af4e4afe`; NGP dtb MD5 `805ea542e4aa3edec8c37e1a499825ff`; XF dtb MD5 `04ec2e014a0611f8edfb936b36ec1500`; DEFAULT `z4os-pocket-ais`; boot only `wpa.conf.example`, no WiFi credentials. Generic image only.

### Highlights (since v0.4.1)

- **Global OSD missing in standalone emulators (device config, not an OSD code regression)**: the global `z4os-osd` only starts/draws on the **sway** stack; AIS/NGP `/data/config/frontend.mode` had been left at **kmsdrm** (NGP after supervisor auto-fallback). Switched **AIS `.203` and NGP `.156` back to sway/wayland** and verified AIS, NGP and XF all show the global OSD while `z4os-volume set` runs over PPSSPP (41/42/42%); osd/volkeyd alive. **kmsdrm remains supported, but has no global OSD**; if a device falls back/is set to kmsdrm, standalone emulators lose it.
- **Joystick return-to-zero unstable / slight drift (system inputnorm)**: user-space deadzone was radial `mag<=216` (symmetric); root cause was virtual uinput **`CANON_ABS_FUZZ/FLAT=54`**: a small scaled residual (AIS virtual event5 at rest ABS_Y=-43) was filtered when sending 0 because delta43≤fuzz54. Fix **fuzz/flat 54→0** (`system/board/z4os/src/z4os-inputnorm.c`; 216 deadzone retained in userspace); new `/usr/bin/z4os-inputnorm` MD5 `0e934366866cec22449d2624011aaac5` (old344da836). AIS user physically moved both sticks and released; two samples all four virtual axes **0,0,0,0**. New rootfs/image includes it; XF/NGP must be updated to this rootfs (as of packaging still old 344da836).
- **Core options multi-word values** fixed (complete core-dumped lists, US `\x1f` values incl commas, legacy comma compatible, Copt.def/cur64, invalid cur→default only-resave, step fallback). **FBNeo core options standardized** to 19 (17 common incl diagnostic-input + NeoGeo Mode 7 values and Memcard Mode3); all 1941-specific dynamic DIPs removed; other 9 sections unchanged (698 lines/no1941); old configs auto-clean unknown 1941 lines, valid UNIBIOS retained; zh translations added. User confirmed keeping UNIBIOS. Dynamic per-game DIPs not shown in static UI.
- **Focus mismatch after boot/return** fixed: prewarm focus pollution, page-switch stale focus, bad snapshot half-restore, Home act7 global-index vs filtered-index; bad snapshots roll back to clean Home first item. AIS bad snapshot→Home→A launches mslug2→exit/return/relaunch verified.
- **New cover placeholder pool**: 20 user-generated "adventurer" images replace old pool (192×256 RGB,1,995,251B, content hash0950e749…); real covers unaffected; backups excluded. `apps-payload.txt` updated to new 20 names (4040 entries). README 5 new DEMO_* screenshots incl Core settings (FBneo19/UNIBIOS), no commercial artwork.
- **All v0.4.1 features retained**: persistent CPU profiles, first-game performance, stock performance/saver schedutil, AIS fan-model OC2.2 third tier with thermal limits, etc.

### Verification summary

- **Frontend**: clean rebuild host/cross/dev-z4run 0 warnings; `make test`, `SAN=1` pass; final UI **bc987d8b551a86254c9bced3792eb2e4 / 523,688B**, strings only0.4.2; catalog **11,873B /267** MD5 `10bd754c3be986f34db55738e6618a89`. AIS/NGP/XF deployed and About/System Info/Settings show0.4.2 (all three show About `Z4OS 0.4.2`, System Info `Z4OS ver0.4.2 / z4os-shell 0.4.2 (511.4KB)`, Settings `Z4OS 0.4.2`; all returned to Home with no drop-in left).
- **OSD/inputnorm**: Global OSD is sway-only: AIS/NGP frontend.mode restored to sway; three-device PPSSPP OSD verified (AIS 36% under v0.4.2; NGP/XF 42% on same-function candidate 252f577c); XF was always sway. AIS new inputnorm 0e934366, after real stick movement both rest samples four axes0; as of packaging NGP/XF still run old 344da836; recheck after system-side rootfs with 0e934366 is pushed.
- **Core options**: new table vs device dumps 374 UI entries zero diff (fbneo19/others unchanged/no1941); defaults all in vals, no duplicate/overlong; AIS fbneo19 no1941/old conf31→19 lines/UNIBIOS kept/NeoGeo mode toggles; GB comma value works; 5 saved configs bad0 only two old token fixes. **Focus/cover**: AIS bad snapshot rollback/mslug2 relaunch; pool20 hash0950e749…, real covers unchanged, WARM_COVERS113 fail0, clean cache re-warm113 fail0; README image md5 matches. Docker tests/check-private/preflight/diff/sync/strings pass.
- **System image**: rootfs MD5 `ab7e8b5363ed2416d98bc14d42dd4699`/SHA `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176`/318,926,848B contains inputnorm `0e934366`; image p2 prefix MD5 == rootfs, boot Image `1dd7c424…`/initramfs `c0e4fbef…`/dtbselect.exe `d36c9743…` match out; `sgdisk -v` reports no problems; 90-selfcheck passed (154 ✓ / 0 ✗); 30-image tail partition print rc=2 from a pipe only, no errors; independent p2/boot/sgdisk recheck passed.
- **Repo**: v0.4.2 source = v0.4.1 b9c0642 + 51fd4b8/54c5bf1/7aeb947/8a3f259/df8212a + inputnorm + release bump; v0.4.1 tag/assets unchanged; v0.4.2 latest.

### Known limitations

- **Global OSD only on sway**: kmsdrm can show games/frontend but standalone emulators lack global volume/brightness/save OSD; if AIS/NGP fall back to kmsdrm again, fix sway or set back manually; XF natively sway.
- **FBNeo/NeoGeo**: default DIPSWITCH/MVS first boot shows real MVS power-on VRAM green garbage (~3.2s) before logo/game; UNIBIOS no green garbage and region-free but slightly slower; user keeps UNIBIOS on AIS. Per-game dynamic DIP/BIOS selector still not in UI.
- **Joystick**: fuzz/flat=0 + userspace216 radial deadzone; old rootfs/old inputnorm344da836 can still stick at-43; use v0.4.2 image/rootfs.
- **OC/CPU (v0.4.1 carry)**: OC only AIS(pwm-fan); 1.3V single/game load ~62.8°C no throttle, 4-core full load hits75°C trip throttling1.8↔2.0 even fan200; low-battery no auto CPU downgrade/prompt per user (LED only); 1.3V thermal/lifetime risk, switch stock/saver to revert; stock always performance, saver schedutil. XF previously deferred: candidate round verified UI/OSD/core settings on it; XF55H engineering unit had v0.4.2 UI deployed manually and version pages/OSD/core settings verified; no full/long-run validation of the unit in this release.
- **v0.4.0 historical limits retained**: manual disc swap only; multi-track TrackNN.bin/nested m3u unsupported; coreopts apply before launch only; gamelist deletes leave entries/no huge-library stress; cover seconds-granularity/in-memory textures need UI restart; current_now userspace fix only; fan old manual<100 shown50%/temp table mirrors DTS etc (see v0.4.0/0.4.1 notes).

### Upgrade and flashing

> **⚠ v0.4.2 is a full-card image; flashing erases `/data` and `/apps`. Back up saves, settings, WiFi, Moonlight address, PS2 PCSX2.ini, coreopts etc. eMMC tool overwrites internal eMMC; back up first.**

1. Download `z4os-20261229-v105.img.zst`, verify SHA-256; `zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`.
2. Write raw to TF card (erases it); clean system includes inputnorm fuzz0 (0e934366) and all v101–v104 system content. Generic image only; XF55 as per its final status/guide (the full-card image was not release-validated on XF55H; do not flash XF55H using this guide).
3. DTB: default `z4os-pocket-ais`; NGP→`z4os-ngp45h`, AIS→`z4os-pocket-ais`, XF→`z4os-xf55h` (`/boot/dtbselect` or Windows `dtbselect.exe`/ps1).
4. WiFi: boot only `wpa.conf.example`, no credentials; create `/boot/wpa.conf` or set in frontend.
5. Apps: after flashing `/apps` empty; on PC/WSL `zstd -dc z4os-apps-v0.4.2.tar.zst | tar -xpf - -C <mounted-root>`; device BusyBox tar lacks zstd.
6. **OSD/display stack**: ensure `/data/config/frontend.mode` is `sway` (global OSD only on sway); AIS/NGP switched, XF always sway. With kmsdrm, standalone emulators have no global OSD.
7. **Core options**: Settings→Emulators→Core Options; FBneo 17 common+2 NeoGeo options; choose NeoGeo Mode=UNIBIOS for no green garbage; per-game dynamic DIP not exposed.
8. **Focus**: same-boot exit returns previous focus; bad snapshot/cold boot → clean Home first item.
9. **Covers**: new adventurer placeholder pool; real covers priority; clear old cache once/reopen UI after replacement.
10. **CPU/other**: as v0.4.1 (AIS OC2.2GHz third tier; OC suited single/game load, 4-core full load throttles; low-battery no auto downgrade).