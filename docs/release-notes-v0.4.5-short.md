# Z4OS v0.4.5（短版 Release Notes）

> 2026-12-31 · 机种栏重排 + NGC 独立机种/目录 · Wii/GC Dolphin 配置自动 seed（直读 retrogame_joypad、统一横握、4:3/宽屏自适应、VISkip=True、GCPadNew、NGC SIDevice0=6）；系统镜像沿用 v105

## 中文

### 下载与校验

- **源码**：tag `v0.4.5`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.4.4` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.4.5.tar.zst`：**422,103,483 字节**，SHA-256 `187b7b62c898366405828a57d499b16aaf1cbefc9660eb34e0fc9dcbfd15884a`；**4,041 成员**，内含 `/apps` 全量载荷（设备根下解包）。关键文件：`z4os-ui` **528,048B** MD5 **`e4f8298096cae858979297d1e3f890e6`**；`z4run` 195,680B MD5 `19c21fcacead451e0af2e1eda9618b02`（不变）；`z4os-osd` 54,320B MD5 `43f533efeb68725e25ed3058fd127ee2`（不变）；`ui.en-US` 词典 **11,873B / 267 条** MD5 **`790080cabd543ead123141279cda6a03`**；`about.en-US` MD5 `8b6d94c17e5282b9e9a03c20fb0dd1a8`；`assets/legal/about.txt` MD5 `2f4241592eab170e5a3337c92b5b080f`；`assets/help/dirs.txt` MD5 `cb595a69530ba6ab38ccdaabcf3db19f`；`assets/i18n/dirs.en-US.txt` MD5 `1d85583817e1d1875230b8cb3766a1dc`；`emulators/conf/ngc.conf` 426B MD5 `bbb4a2dff4ca422aaa18b4ad9c6e4c44`；`emulators/wii/run.sh` 4,702B MD5 `2a5c321ebec7624318f4745a98cfb6ae`；`emulators/wii/config/WiimoteNew.ini` 531B `f4237aa594bca2b3eac39cd534767a78`、`GFX.ini` 63B `7b23949387f650a29a29d5f6e3135e75`、`GCPadNew.ini` 970B `666aeebaad28ef7b16f11c4ed9ba1bc2`；`coreopts.txt` 462,488B MD5 `32f195bfbb9509a17331b0f498e1f0c0`；`coreopts_zh.txt` 16,204B `cb902bc8c0900ab84d3a99e4ba4e25cc`；封面占位池20张 `adventurer2-01..20.png` 内容哈希 `0950e749fdb310b2a363fa24d42dd88b`。每个二进制附件均有 `.sha256` 与 `.manifest.txt`。
- **通用系统镜像（沿用 v0.4.2–v0.4.4 的 v105，无变化）** `z4os-20261229-v105.img.zst`：**304,381,647 字节**，SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`；zstd 解压得 `z4os-20261229-v105.img`（**3,959,422,976 字节**，SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`）。rootfs MD5 `ab7e8b5363ed2416d98bc14d42dd4699` / SHA-256 `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176` / 318,926,848B；`/usr/bin/z4os-inputnorm` MD5 `0e934366866cec22449d2624011aaac5`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本版系统部分与 v0.4.2–v0.4.4 完全相同，**只更新前端/apps**。

### 本版重点（v0.4.4 之后）

- **机种栏重排（用户两轮确认）**：**全部 → PSP → PS1 → PS2 → FC → SFC → GB → GBC → GBA → NDS → 3DS → N64 → NGC → WII → MD → SS → DC → 街机 → Flash → RPGMK → ONS → KRKR → RENPY → WOLF → Ports**（厂商：索尼→任天堂→世嘉→街机→其他；索尼组 PSP 最前）。`NSYS 24→25`、`SYSC 25`、`CI_ROMSYSTEMS 23` 目录；J2ME 先不做。
- **NGC 独立机种/目录**：NGC 新独立机种（`ngc/`，兼容 `gamecube/`、`gc/` 别名）；WII 保持 `wii/`；两者共用 Dolphin（`/apps/emulators/wii/run.sh`）；新增 `/apps/emulators/conf/ngc.conf`；目录帮助/内置回退/英文字典同步。
- **Wii/GC 输入：Dolphin evdev 直读我们的虚拟手柄 `retrogame_joypad`（彻底移除 gptokeyb）**：根因链 = 本 Dolphin 构建仅 evdev 输入后端（无 SDL）→ `SDL/0/...` 无效；控件名含空格需反引号（如 `` `Button 1` ``）；设备名正确拼写是 **`retrogame_joypad`**（retro+game）。`WiimoteNew.ini` 使用 `Device = evdev/0/retrogame_joypad` + Sideways；`GCPadNew.ini` 用标准 GC 映射（A=Button1、B=0、X=3、Y=2、Z=7、Start=9、Hotkey=8、D-pad=13–16、Main=Axis1/0、C-Stick=Axis3/2、L/R=4/5、L/R-Analog=4/5；无扳机轴/FF/Rumble）。`run.sh` 不再启动 gptokeyb（仅清理旧残留）；废弃的 `wii/bin/gptokeyb`、`wii/bin/control-gen`、`wii/run.sh.z4os.bak` 已从 repo/apps/payload 移除。
- **统一横握 + 4:3 画幅 + VISkip（用户要求）**：全部 Wii 固定 `Options/Sideways Wiimote = True`（不做按游戏切换）；`GFX.ini`（63B `7b239493…`）`AspectRatio=2`（4:3）、`Crop=False`、`[Hacks] VISkip=True`；`run.sh` 按 `platform.json` screen 自适应（4:3→`AspectRatio=2`，宽屏→`0` Auto）。Dolphin 无固定“每 2 帧跳 1 帧”数值项，仅 **VISkip**（自动 VI skip，落后约 40ms 跳一次 VI），用户已确认接受并实测“不闪了、更流畅”保留。标题闪烁随直读+统一横握+4:3 消失，与 VISkip 无关。
- **Dolphin 配置自动 seed（`/data` 被清后可恢复）**：`run.sh` 每次启动从 `apps/emulators/wii/config/` seed `WiimoteNew.ini`、`GCPadNew.ini`、`GFX.ini`，并写 Dolphin.ini：**NGC 路径（`ngc/|gamecube/|gc/`）→ `[Core] SIDevice0=6`（GCPad1），Wii→0**；保留存档软链。
- **修复/验证**：SELECT+START 退出曾出现“又重进游戏”——是测试残留（旧 supervisor 环境仍带 `Z4OS_AUTOLAUNCH_SYS=wii`；autolaunch 测试后除删 dropin 还须 `systemctl restart z4os-frontend`），非产品 bug，复测退出正常；配置 seed 重建实测通过；标题画面不闪；4:3 铺满 1024×768。
- **原有内容保留**：v0.4.4 多碟启动 4s 大字提示 + SELECT+R1 换盘列表选盘、v0.4.3 游戏页排序、v0.4.2 核心设置/FBNeo/焦点/OSD sway/inputnorm/封面池全部保留；系统镜像沿用 v105。

### 验证摘要

- **前端**：clean rebuild host/cross/dev-z4run/dev-z4watch/dev-osd 0 warning、`make test`/`SAN=1`通过；最终 UI **e4f8298096cae858979297d1e3f890e6 / 528,048B**，`strings` 仅0.4.5；z4run `19c21fca…`/195,680B、z4os-osd `43f533ef…`/54,320B（未改）；catalog **11,873B / 267条** MD5 `790080cabd543ead123141279cda6a03`；apps 包解包核 4041 成员及 UI/z4run/z4os-osd/run.sh/三份 wii config/ngc.conf/catalog/about/legal/dirs/coreopts 全部哈希一致；AIS 已部署 UI e4f82980…/528,048B 并核 About Z4OS 0.4.5（System Info/设置同版本串）、回到 Home
- **AIS `.203` 实机**：机种顺序（PSP 最前）与 NGC/WII 独立入口/目录（`gamecube/` 别名 `[sys] NGC 1`）；Wii《星之卡比 Wii》全键用户确认通过（Dolphin 直读 `retrogame_joypad`、gptokeyb 消除、CI 仅 `evdev/0/retrogame_joypad`、统一横握、4:3 铺满、VISkip 不闪更流畅）；SELECT+START 正常回 Home；三配置 seed 重建通过；**真实 NGC《塞尔达传说 黄昏公主》ISO**（1,053,171,712B）从 UI 启动：`SIDevice0=6`、GCPadNew 被读，用户按 A 通过存档提示进入 “Choose a Quest Log” 并确认按键没问题（NGC 真实《塞尔达传说 黄昏公主》ISO 1,053,171,712B 从 UI 启动：SIDevice0=6、GCPadNew 被读，用户按 A 通过存档提示进入“Choose a Quest Log”并确认按键没问题；慢但可玩（用户接受）；《水晶防线R2》统一横握可玩）；《最终幻想 水晶防线R2》在统一横握下可玩（用户“已经在玩了，没问题”）。
- **NGC 性能**：慢但可玩（用户接受“能跑就行了”）；诊断 CPU 满频 2,016,000kHz/performance、可用内存约 714MB、55.5°C、load ~2.1、无 OOM/GPU/IO 报错、无拷贝进程；**不做** `EnableGPUTextureDecoding`/`EFBAccessEnable` 性能试验（用户决定）。
- **设备**：仅 **AIS `.203`** 在线完成 v0.4.5 验证；**NGP `.156`、XF `.171` 发布时离线且仍为 v0.4.3**（需上线后先补 v0.4.4 再补本批 v0.4.5）。
- **系统镜像**：沿用 v105（不重出），SHA/rootfs/boot 校验同 v0.4.2–v0.4.4，本版不修改系统。

### 已知限制

- **NGC 在 AIS 上较慢但可玩**（《黄昏公主》）；用户接受当前配置，不做性能 hack。其他 GC 游戏兼容/性能未逐个验证。
- **Dolphin 输入为 evdev 直读**：本构建无 SDL；`SDL/0/...` 预设无效；控件名含空格需要反引号；设备名 `retrogame_joypad` 不得拼错。
- **统一横握**：全部 Wii 固定 `Sideways Wiimote=True`（不做按游戏切换）；《星之卡比 Wii》原生只支持横握 Wii Remote（标准手柄需社区补丁）；其他 Wii 游戏以横握模拟 Wiimote。
- **VISkip 为自动 VI skip**（非固定每 2 帧跳 1）；个别游戏可能 freeze/兼容问题（官方提示）。
- **v0.4.2–v0.4.4 限制保留**：全局 OSD 仅 sway；FBNeo 动态 per-game DIP 不在静态 UI；OC 仅 AIS、4 核满载 75°C trip 限频、低电不自动降档；XF55H 整卡镜像未做发布级验证（勿按指南刷 XF55H）。

### 升级与刷写

> **⚠ 本版系统镜像与 v0.4.2–v0.4.4 相同（v105 整卡）；只需更新 apps 即可，无需重刷系统。整卡刷写会清空 `/data`、`/apps`，先备份。**

1. 下载 `z4os-apps-v0.4.5.tar.zst`，核对 SHA-256；解包到设备根：`zstd -dc z4os-apps-v0.4.5.tar.zst | tar -xpf - -C <设备根挂载点>`（设备 BusyBox tar 不支持 zstd）。
2. 若需全新卡/系统重刷：下载 `z4os-20261229-v105.img.zst`（与 v0.4.2–v0.4.4 相同），核对 SHA-256；`zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`；写 raw 整卡（会擦除原数据）；选机型 DTB；boot 无 WiFi 凭据。
3. 更新 apps 后：游戏页机种栏顺序更新（PSP 最前）；NGC 游戏放 `/media/roms/ROM/ngc/`（或 `gamecube/`、`gc/`）；Wii 游戏在 `wii/`；首次启动 Wii/NGC 会自动 seed Dolphin 配置到 `/data/dolphin-home`（Dolphin 直读 `retrogame_joypad`，Wii 统一横握、4:3、VISkip；NGC 使用 GCPad1，Wii 使用 Wiimote）。
4. 保持 `/data/config/frontend.mode=sway`（全局 OSD 仅 sway 生效）；SELECT+START 退出后应回 Home，不再自动重进。

---

## English

### Downloads and verification

- **Source**: tag `v0.4.5`; `main` source-only; GitHub supplies automatic archives. `v0.4.4` and older assets unchanged.
- **Device payload** `z4os-apps-v0.4.5.tar.zst`: **422,103,483 bytes**, SHA-256 `187b7b62c898366405828a57d499b16aaf1cbefc9660eb34e0fc9dcbfd15884a`; **4,041 members**, complete `/apps`. Key: `z4os-ui` **528,048B** MD5 **`e4f8298096cae858979297d1e3f890e6`**; `z4run` 195,680B `19c21fca…`; `z4os-osd` 54,320B `43f533ef…`; `ui.en-US` **11,873B / 267 entries** MD5 `790080cabd543ead123141279cda6a03`; `about.en-US` `8b6d94c17e5282b9e9a03c20fb0dd1a8`; `assets/legal/about.txt` `2f4241592eab170e5a3337c92b5b080f`; `assets/help/dirs.txt` `cb595a69…`; `assets/i18n/dirs.en-US.txt` `1d855838…`; `emulators/conf/ngc.conf` 426B `bbb4a2df…`; `emulators/wii/run.sh` 4,702B `2a5c321e…`; `wii/config/WiimoteNew.ini` 531B `f4237aa5…`, `GFX.ini` 63B `7b239493…`, `GCPadNew.ini` 970B `666aeeba…`; `coreopts.txt` 462,488B `32f195bf…`; `coreopts_zh.txt` 16,204B `cb902bc8…`; cover pool 20 `adventurer2-01..20.png` content hash `0950e749…`. `.sha256`/`.manifest.txt` each.
- **Generic system image (unchanged from v0.4.2–v0.4.4; v105)** `z4os-20261229-v105.img.zst`: **304,381,647 bytes**, SHA-256 `c547b246…`; decompresses to `z4os-20261229-v105.img` (3,959,422,976B, SHA-256 `7ebcdec7…`). System part identical; **only frontend/apps change**.

### Highlights (after v0.4.4)

- **System bar reordered**: **All → PSP → PS1 → PS2 → FC → SFC → GB → GBC → GBA → NDS → 3DS → N64 → NGC → WII → MD → SS → DC → Arcade → Flash → RPGMK → ONS → KRKR → RENPY → WOLF → Ports** (vendor grouping Sony→Nintendo→Sega→Arcade→Other; PSP first); NSYS 24→25, SYSC 25, CI_ROMSYSTEMS 23 dirs.
- **NGC as its own system/directory**: new NGC system with `ngc/` (aliases `gamecube/`, `gc/`), WII stays `wii/`; both share Dolphin (`/apps/emulators/wii/run.sh`); new `ngc.conf`; dirs help/i18n updated.
- **Wii/GC input: Dolphin evdev reads our virtual `retrogame_joypad` directly (gptokeyb removed)**: root-cause chain = this Dolphin build is evdev-only (no SDL) so `SDL/0/...` never matches; control names with spaces need backticks (`` `Button 1` ``); correct device name is **`retrogame_joypad`** (retro+game). Wiimote config uses `Device = evdev/0/retrogame_joypad` + Sideways; GCPadNew uses standard GC mapping. `run.sh` no longer starts gptokeyb (only cleans legacy); obsolete `wii/bin/gptokeyb`, `wii/bin/control-gen`, `wii/run.sh.z4os.bak` removed from repo/apps/payload.
- **Unified sideways + 4:3 + VISkip**: all Wii fixed `Options/Sideways Wiimote=True`; `GFX.ini` (63B `7b239493…`) `AspectRatio=2`, `Crop=False`, `[Hacks] VISkip=True`; `run.sh` adapts by `platform.json` screen (4:3→2, widescreen→0 Auto). Dolphin has no fixed frame-skip value; only VISkip (auto VI skip when lagging ~40ms), user accepted and verified “no flicker, smoother”. Title flicker disappeared with direct-read+sideways+4:3, unrelated to VISkip.
- **Auto-seed of Dolphin configs**: each launch seeds `WiimoteNew.ini`, `GCPadNew.ini`, `GFX.ini` from `apps/emulators/wii/config/`; writes Dolphin.ini: NGC paths (`ngc/|gamecube/|gc/`) → `[Core] SIDevice0=6` (GCPad1), Wii→0; save symlink preserved.
- **Fixes/tests**: SELECT+START re-launch was a test residue (old supervisor still had `Z4OS_AUTOLAUNCH_SYS=wii`; after autolaunch tests delete drop-in **and** `systemctl restart z4os-frontend`), not a product bug; seed rebuild verified; no title flicker; 4:3 fills 1024×768. All v0.4.4/v0.4.3/v0.4.2 content retained; image stays v105.

### Verification summary

- **Frontend**: clean rebuild 0 warnings; `make test`, `SAN=1` pass; final UI **e4f8298096cae858979297d1e3f890e6 / 528,048B**, strings only0.4.5; z4run `19c21fca…`, z4os-osd `43f533ef…` unchanged; catalog **11,873B /267** MD5 `790080cabd543ead123141279cda6a03`; apps package verified 4,041 members and all key hashes (UI/z4run/z4os-osd/run.sh/wii configs/ngc.conf/catalog/about/legal/dirs/coreopts); AIS deployed UI e4f82980…/528,048B and shows About Z4OS 0.4.5 (System Info/Settings same version string), returned Home
- **AIS `.203`**: bar order (PSP first), NGC/WII separate entries/dirs (`gamecube/` alias `[sys] NGC 1`); Kirby Wii all buttons user-confirmed (direct `retrogame_joypad`, gptokeyb gone, CI only `evdev/0/retrogame_joypad`, unified sideways, 4:3 full, VISkip no flicker & smoother); SELECT+START returns Home; seed rebuild verified; **real NGC The Legend of Zelda: Twilight Princess ISO** (1,053,171,712B) launched from UI: `SIDevice0=6`, GCPadNew read, user pressed A through memory-card prompt into “Choose a Quest Log” and confirmed buttons OK (real NGC The Legend of Zelda: Twilight Princess ISO 1,053,171,712B launched from UI: SIDevice0=6, GCPadNew read; user pressed A through memory-card prompt into Choose a Quest Log and confirmed buttons OK; slow but playable (user accepts); Crystal Chronicles R2 playable under unified sideways); Final Fantasy Crystal Chronicles R2 playable under unified sideways (user “already playing, no problem”).
- **NGC performance**: slow but playable (user accepts); diagnostics CPU max 2,016,000kHz/performance, ~714MB available, 55.5°C, load ~2.1, no OOM/GPU/IO errors, no copy process; **no** `EnableGPUTextureDecoding`/`EFBAccessEnable` experiments (user decision).
- **Devices**: only **AIS `.203`** online for v0.4.5; **NGP `.156`, XF `.171` offline and still v0.4.3** at release (need v0.4.4 then this batch when online).
- **System image**: v105 reused unchanged; no system change.

### Known limitations

- NGC slow but playable on AIS (`Twilight Princess`); user accepts; other GC games untested individually.
- Dolphin input is evdev direct (no SDL); `SDL/0/...` presets invalid; backtick names; device name `retrogame_joypad`.
- Unified sideways for all Wii (no per-game switch); Kirby Wii natively supports only sideways Wii Remote (standard controllers need community patches).
- VISkip = auto VI skip (not fixed every-2-frame skip); some games may freeze (upstream note).
- Earlier limits retained: global OSD sway-only; FBNeo dynamic per-game DIP not in static UI; OC only AIS, 4-core 75°C trip, no low-battery auto downgrade; XF55H full-card image not release-validated.

### Upgrade and flashing

> **⚠ System image is the same as v0.4.2–v0.4.4 (v105 full-card). Updating apps is sufficient; no system reflash needed. A full-card flash erases `/data` and `/apps`; back up first.**

1. Download `z4os-apps-v0.4.5.tar.zst`, verify SHA-256; extract to device root: `zstd -dc z4os-apps-v0.4.5.tar.zst | tar -xpf - -C <mounted-root>` (device BusyBox tar lacks zstd).
2. For a fresh card/system: download `z4os-20261229-v105.img.zst` (same as v0.4.2–v0.4.4), verify SHA-256; `zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`; write raw to full card (erases it); pick DTB; boot has no WiFi credentials.
3. After updating apps: system bar order updated (PSP first); NGC games in `/media/roms/ROM/ngc/` (or `gamecube/`, `gc/`); Wii games in `wii/`; first Wii/NGC launch seeds Dolphin configs to `/data/dolphin-home` (direct `retrogame_joypad`, unified sideways, 4:3, VISkip; NGC GCPad1, Wii Wiimote).
4. Keep `/data/config/frontend.mode=sway`; SELECT+START should return Home without relaunching the game.