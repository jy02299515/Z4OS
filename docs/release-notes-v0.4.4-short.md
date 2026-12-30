# Z4OS v0.4.4（短版 Release Notes）

> 2026-12-30 · 补丁版：多碟游戏启动 4s 大字提示 + SELECT+R1/L1 弹换盘列表选盘（真实盘名、A 确认、B 取消）；系统镜像沿用 v105，含 v0.4.3 全部功能

## 中文

### 下载与校验

- **源码**：tag `v0.4.4`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.4.3` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.4.4.tar.zst`：**422,210,352 字节**，SHA-256 `01ce4b5e82e26951f72ffb75bfe5010152da751590bb5683d9dd00addbb8bdc6`；**4,040 成员**，内含 `/apps` 全量载荷（设备根下解包）。关键文件：`z4os-ui` **528,016B** MD5 **`cb3adce7273524fecfed24d174fb703d`**；`z4run` **195,680B** MD5 **`19c21fcacead451e0af2e1eda9618b02`**（旧 `777f4542`/190,608B）；`z4os-osd` **54,320B** MD5 **`43f533efeb68725e25ed3058fd127ee2`**（旧 `8d6742d9`/49,992B）；`ui.en-US` 词典 **11,873B / 267 条** MD5 **`d5d92afa06af9c0d5ec69d5851d53121`**；`about.en-US` MD5 `ffed60606011d441bb2fcc7a97459ffa`；`assets/legal/about.txt` MD5 `740d52679076785988453fdda835c060`；`coreopts.txt` **462,488B** MD5 `32f195bfbb9509a17331b0f498e1f0c0`（FBNeo 标准19项）；`coreopts_zh.txt` **16,204B** MD5 `cb902bc8c0900ab84d3a99e4ba4e25cc`；封面占位池20张 `adventurer2-01..20.png` 内容哈希 `0950e749fdb310b2a363fa24d42dd88b`。每个二进制附件均有 `.sha256` 与 `.manifest.txt`。
- **通用系统镜像（沿用 v0.4.2/v0.4.3 的 v105，无变化）** `z4os-20261229-v105.img.zst`：**304,381,647 字节**，SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`；zstd 解压得 `z4os-20261229-v105.img`（**3,959,422,976 字节**，SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`）。rootfs MD5 **`ab7e8b5363ed2416d98bc14d42dd4699`** / SHA-256 `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176` / 318,926,848B；`/usr/bin/z4os-inputnorm` MD5 **`0e934366866cec22449d2624011aaac5`**；DEFAULT `z4os-pocket-ais`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本版系统部分与 v0.4.2/v0.4.3 完全相同，**只更新前端/ apps**。

### 本版重点（v0.4.3 之后）

- **多碟游戏启动提示（用户要求）**：自动检测无法覆盖全部游戏，保留手动换盘；进入多碟游戏约 0.5s 后由全局 OSD 弹一次 **720×128 圆角大字提示卡**（标题 26px、快捷键行 22px，中英随系统语言），显示“多碟游戏 / SELECT + R1 打开换盘列表”，**4 秒自动消失**。仅 `num_images≥2` 弹一次；单碟/无 Disk Control/OSD 不可用（kmsdrm 等）不弹；`Z4RUN_NO_DISC_HINT=1` 可关。
- **SELECT+R1/L1 弹换盘列表选盘（取代盲切上下张）**：FF8 从 Disc 2/3/4 开新游戏会被要求插 Disc 1，FF7 说明书也要求继续游戏时插入存档所在旧盘，所以改为快捷键弹列表——**暂停游戏 + 居中显示换盘列表**，显示核心真实盘名（接 libretro ext Disk Control env 57/58 `get_image_label`，如“生化危机 2 A/B”“Final Fantasy VIII Disc 1..4”）；当前盘标“· 当前”，默认高亮下一张；`↑↓/L1/R1` 选、`A` 确认、`B` 取消；确认后关列表→恢复音频/模拟→按原顺序 `Eject(true)→set_image_index→Eject(false)`（与 v0.4.0 相同）；取消不切盘；**OSD 不可用回退旧的直接下一张/上一张**；不做自动检测。旧 SELECT+R1 直接下一张 / SELECT+L1 上一张的换盘顺序保留，交互改为列表。
- **验证（AIS `.203` 离线实测）**：RE2 m3u 启动 → 4s 提示卡（实拍 `v043-verify/AIS/hint4s-h1.png`，+2.4s 仍显示、+4.4s 消失）→ SELECT+R1 开列表（`discmenu-hotkey.png`：生化危机 2 A · 当前 / 生化危机 2 B 高亮 / ↑↓ 选择 A 确认 B 取消）→ A 确认：`eject=1 → switching to disk 1: 生化危机 2 B.cue → swap 0→1 / 2 → eject=0`，CD-ROM `SLPS_01511`，18.4fps 继续并进入游戏画面（`discmenu-confirm-frame600.png`）→ B 取消 `swap_count=0` 游戏继续 → 单碟《恶魔城 - 月下夜想曲》无提示。注：frame 60（开机加载中途）强行换盘会让核心停帧——非用户场景（应在游戏运行/提示时操作）。
- **系统/OSD/inputnorm**：本版无系统改动，系统镜像沿用 v105（inputnorm `0e934366`）；全局 OSD 仍**仅 sway 生效**（kmsdrm 下独立模拟器无全局 OSD，回退会复发）；v0.4.3 全部内容保留（游戏页排序修正、v0.4.2 全部修复）。
- **设备**：仅 **AIS `.203`** 在线完成 v0.4.4 部署/验证；**NGP `.156`、XF `.171` 离线**，待上线后补部署/验证（其当前为 v105 + v0.4.3 UI）。

### 验证摘要

- **前端**：clean rebuild host/cross/dev-z4run/dev-z4watch/dev-osd 0 warning、`make test`/`SAN=1`通过；最终 UI **cb3adce7273524fecfed24d174fb703d / 528,016B**，`strings` 仅0.4.4；z4run `19c21fca…`/195,680B、z4os-osd `43f533ef…`/54,320B；catalog **11,873B / 267条** MD5 `d5d92afa06af9c0d5ec69d5851d53121`。
- **AIS**：About `Z4OS 0.4.4`、System Info `Z4OS ver0.4.4 / z4os-shell 0.4.4 (…)`、设置 `Z4OS 0.4.4`；RE2 4s 提示 + 列表选盘 + A 确认/B 取消/单碟无提示；OSD 正常（AIS 已部署 UI `cb3adce7…`/528,016B，AIS 资产与 apps v0.4.4 一致（`legal/about.txt` 首行 `Z4OS 0.4.4`、catalog `d5d92afa…`、about.en-US `ffed6060…`）；独立核对 mode=sway、z4os-ui/z4os-osd 存活、无 dropin；RE2 4s 提示/列表/A 确认切盘/B 取消/单碟《恶魔城》不弹已实测）；回 Home、无残留进程/dropin。
- **系统镜像**：沿用 v105（不重出），SHA/rootfs/boot 校验同 v0.4.2/v0.4.3，本版不修改系统。

### 已知限制

- **全局 OSD 仅 sway**：kmsdrm 下无全局 OSD；此时换盘列表不可用，自动回退旧的直接下一张/上一张操作。
- **换盘时机**：必须在游戏运行/提示时操作；开机加载中途（如 frame 60）强行换盘可能停帧（旧直接换盘同样非为启动中设计）。
- **提示**：仅多碟游戏（Disk Control num_images≥2）弹一次 4s；不会自动检测/换盘；`Z4RUN_NO_DISC_HINT=1` 可关闭提示（列表功能仍可用）。
- **设备**：v0.4.4 仅 AIS 实测；NGP/XF 离线待上线补验；XF55H 整卡镜像未做发布级验证（勿按指南刷 XF55H）。
- 旧限制保留：FBNeo 动态 per-game DIP 不在静态 UI；OC 仅 AIS、4 核满载 75°C trip 限频、低电不自动降档；多碟不再自动换盘/不自动检测等。

### 升级与刷写

> **⚠ 本版系统镜像与 v0.4.2/v0.4.3 相同（v105 整卡）；只需更新 apps（UI/z4run/z4os-osd）即可，无需重刷系统。整卡刷写会清空 `/data`、`/apps`，先备份。**

1. 下载 `z4os-apps-v0.4.4.tar.zst`，核对 SHA-256；解包到设备根：`zstd -dc z4os-apps-v0.4.4.tar.zst | tar -xpf - -C <设备根挂载点>`（设备 BusyBox tar 不支持 zstd）。
2. 若需全新卡/系统重刷：下载 `z4os-20261229-v105.img.zst`（与 v0.4.2/v0.4.3 相同），核对 SHA-256；`zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`；写 raw 整卡（会擦除原数据）；选机型 DTB（`/boot/dtbselect` 或 Windows `dtbselect.exe`）；boot 无 WiFi 凭据。
3. 更新 apps 后重启/重新进游戏：多碟游戏启动 4s 提示；`SELECT+R1` 或 `SELECT+L1` 打开换盘列表，`↑↓/L1/R1` 选、`A` 确认、`B` 取消。保持 `/data/config/frontend.mode=sway`（全局 OSD 仅 sway 生效）。

---

## English

### Downloads and verification

- **Source**: tag `v0.4.4`; `main` source-only; GitHub supplies automatic archives. `v0.4.3` and older assets unchanged.
- **Device payload** `z4os-apps-v0.4.4.tar.zst`: **422,210,352 bytes**, SHA-256 `01ce4b5e82e26951f72ffb75bfe5010152da751590bb5683d9dd00addbb8bdc6`; **4,040 members**, complete `/apps`. Key: `z4os-ui` **528,016B** MD5 **`cb3adce7273524fecfed24d174fb703d`**; `z4run` **195,680B** MD5 **`19c21fcacead451e0af2e1eda9618b02`** (old `777f4542`/190,608B); `z4os-osd` **54,320B** MD5 **`43f533efeb68725e25ed3058fd127ee2`** (old `8d6742d9`/49,992B); `ui.en-US` **11,873B / 267 entries** MD5 `d5d92afa06af9c0d5ec69d5851d53121`; `about.en-US` `ffed60606011d441bb2fcc7a97459ffa`; `assets/legal/about.txt` `740d52679076785988453fdda835c060`; `coreopts.txt` 462,488B MD5 `32f195bfbb9509a17331b0f498e1f0c0`; `coreopts_zh.txt` 16,204B MD5 `cb902bc8c0900ab84d3a99e4ba4e25cc`; cover pool 20 `adventurer2-01..20.png` content hash `0950e749fdb310b2a363fa24d42dd88b`. `.sha256`/`.manifest.txt` each.
- **Generic system image (unchanged from v0.4.2/v0.4.3; v105)** `z4os-20261229-v105.img.zst`: **304,381,647 bytes**, SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`; decompresses to `z4os-20261229-v105.img` (3,959,422,976B, SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`). System part identical to v0.4.2/v0.4.3; **only frontend/apps change**.

### Highlights (after v0.4.3)

- **Multi-disc startup hint (user request)**: entering a multi-disc game shows a global OSD rounded card **720×128** (title 26px, shortcut line 22px; zh/EN per system language) about 0.5s after launch: "多碟游戏 / SELECT + R1 打开换盘列表" (English "Multi-disc game / SELECT + R1 Open disc menu"), auto-hides after **4 seconds**. Only when `num_images≥2`; single-disc/no Disk Control/OSD unavailable (kmsdrm) → no hint; `Z4RUN_NO_DISC_HINT=1` disables.
- **SELECT+R1/L1 opens a disc-selection list** (replaces blind prev/next): FF8 starting a new game from Disc 2/3/4 asks for Disc 1, and FF7 manual asks for the save's old disc, so the shortcut now **pauses the game and shows a centered list** with real core disc labels (libretro ext Disk Control env 57/58 `get_image_label`; e.g. "生化危机 2 A/B", "Final Fantasy VIII Disc 1..4"); current disc marked "· 当前/current", next disc highlighted by default; `↑↓/L1/R1` select, `A` confirm, `B` cancel; confirm closes list → resumes audio/emulation → same Eject(true)→set_image_index→Eject(false) order as v0.4.0 (`disc_swap_to(target)`); cancel does not swap; **with OSD unavailable (kmsdrm) falls back to old direct next/previous**; no automatic detection. Old SELECT+R1 next / SELECT+L1 prev swap order kept, interaction is now the list.
- **Verification (AIS `.203` offline test)**: RE2 m3u launch → 4s hint (`v043-verify/AIS/hint4s-h1.png`; still shown at +2.4s, gone at +4.4s) → SELECT+R1 opens list (`discmenu-hotkey.png`: 生化危机 2 A · 当前 / 生化危机 2 B highlighted / ↑↓ select A confirm B cancel) → A confirm: `eject=1 → switching to disk 1: 生化危机 2 B.cue → swap 0→1 / 2 → eject=0`, CD-ROM `SLPS_01511`, 18.4fps continues into game (`discmenu-confirm-frame600.png`) → B cancel `swap_count=0`, game continues → single-disc Castlevania SotN shows no hint. Note: forcing a swap at frame 60 (during boot loading) can stall the core — not a user scenario (swap while the game runs/at the hint).
- **System/OSD/inputnorm**: no system change; image stays v105 (inputnorm `0e934366`). Global OSD remains **sway-only** (no global OSD under kmsdrm; recurs if fallen back). All v0.4.3 content retained (game page sorting; all v0.4.2 fixes).
- **Devices**: only **AIS `.203`** was online for v0.4.4 deployment/verification; **NGP `.156` and XF `.171` are offline**, to be deployed/verified when back online (currently v105 + v0.4.3 UI).

### Verification summary

- **Frontend**: clean rebuild host/cross/dev-z4run/dev-z4watch/dev-osd 0 warnings; `make test`, `SAN=1` pass; final UI **cb3adce7273524fecfed24d174fb703d / 528,016B**, strings only0.4.4; z4run `19c21fca…`/195,680B, z4os-osd `43f533ef…`/54,320B; catalog **11,873B /267** MD5 `d5d92afa06af9c0d5ec69d5851d53121`.
- **AIS**: About `Z4OS 0.4.4`, System Info `Z4OS ver0.4.4 / z4os-shell 0.4.4 (…)`, Settings `Z4OS 0.4.4`; RE2 4s hint + list selection + A confirm/B cancel/single-disc no hint; OSD normal (AIS has UI `cb3adce7…`/528,016B; AIS assets match apps v0.4.4 (`legal/about.txt` first line `Z4OS 0.4.4`, catalog `d5d92afa…`, about.en-US `ffed6060…`); independently checked mode=sway, z4os-ui/z4os-osd alive, no drop-in; RE2 4s hint/list/A confirm swap/B cancel/single-disc Castlevania no hint verified); returned to Home, no leftover processes/drop-in.
- **System image**: v105 reused unchanged (not rebuilt); SHA/rootfs/boot checks as v0.4.2/v0.4.3; no system change.

### Known limitations

- **Global OSD on sway only**: kmsdrm has no global OSD; disc list unavailable there and automatically falls back to old direct next/previous.
- **Swap timing**: operate while the game runs/at the hint; forcing a swap during boot loading (e.g. frame 60) may stall the core (old direct swap was also not designed for mid-boot).
- **Hint**: only multi-disc games (Disk Control num_images≥2) get one 4s hint; no automatic detection/swap; `Z4RUN_NO_DISC_HINT=1` disables the hint (list still works).
- **Devices**: v0.4.4 verified on AIS only; NGP/XF offline pending; XF55H full-card image not release-validated (do not flash XF55H with this guide).
- Earlier limits retained: FBNeo dynamic per-game DIP not in static UI; OC only AIS, 4-core full load throttles at 75°C trip, no low-battery auto downgrade.

### Upgrade and flashing

> **⚠ System image is the same as v0.4.2/v0.4.3 (v105 full-card). Updating apps (UI/z4run/z4os-osd) is sufficient; no system reflash needed. A full-card flash erases `/data` and `/apps`; back up first.**

1. Download `z4os-apps-v0.4.4.tar.zst`, verify SHA-256; extract to device root: `zstd -dc z4os-apps-v0.4.4.tar.zst | tar -xpf - -C <mounted-root>` (device BusyBox tar lacks zstd).
2. For a fresh card/system: download `z4os-20261229-v105.img.zst` (same as v0.4.2/v0.4.3), verify SHA-256; `zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`; write raw to full card (erases it); pick DTB (`/boot/dtbselect` or Windows `dtbselect.exe`); boot has no WiFi credentials.
3. After updating apps, restart/re-enter a game: multi-disc launch shows the 4s hint; `SELECT+R1` or `SELECT+L1` opens the disc list; `↑↓/L1/R1` select, `A` confirm, `B` cancel. Keep `/data/config/frontend.mode=sway` (global OSD is sway-only).