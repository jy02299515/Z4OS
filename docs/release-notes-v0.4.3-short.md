# Z4OS v0.4.3（短版 Release Notes）

> 2026-12-29 · 补丁版：游戏页排序修正——机种优先，组内按拼音/字母/数字首字母顺序；系统镜像沿用 v105，含 v0.4.2 全部功能

## 中文

### 下载与校验

- **源码**：tag `v0.4.3`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.4.2` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.4.3.tar.zst`：**422,208,335 字节**，SHA-256 `a6c62bcbf1da80e0806cd3f3979596fedf9415b46e53b5445f6fa5981c671b2f`；**4,040 成员**，内含 `/apps` 全量载荷（设备根下解包）。关键文件：`z4os-ui` **528,016B** MD5 **`d3c6bd2f49f25c09e802785772083150`**；`ui.en-US` 词典 **11,873B / 267 条** MD5 **`0f92ce88615fcf0a8e86a187dda92d0f`**；`about.en-US` MD5 `a8c47c8d8ad20338d436eddefe4093f9`；`assets/legal/about.txt` MD5 `6fa09998a3a192c8d5f910123a087614`；`coreopts.txt` **462,488B** MD5 `32f195bfbb9509a17331b0f498e1f0c0`（FBNeo 标准19项）；`coreopts_zh.txt` **16,204B** MD5 `cb902bc8c0900ab84d3a99e4ba4e25cc`；封面占位池20张 `adventurer2-01..20.png` 内容哈希 `0950e749fdb310b2a363fa24d42dd88b`；`z4run`190,608B MD5 `777f45427be763c6ccbde21fe5328288`；`launch.sh` MD5 `84b9a024cc194e507efa26f0096c59a5`。每个二进制附件均有 `.sha256` 与 `.manifest.txt`。
- **通用系统镜像（沿用 v0.4.2 的 v105，无变化）** `z4os-20261229-v105.img.zst`：**304,381,647 字节**，SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`；zstd 解压得 `z4os-20261229-v105.img`（**3,959,422,976 字节**，SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`）。rootfs MD5 **`ab7e8b5363ed2416d98bc14d42dd4699`** / SHA-256 `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176` / 318,926,848B；`/usr/bin/z4os-inputnorm` MD5 **`0e934366866cec22449d2624011aaac5`**；kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`；initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`；dtbselect.exe MD5 `d36c9743353937eca07edc53e00d8f68`；AIS dtb MD5 `e27a537907262b8905686b373af4e4afe`；NGP dtb MD5 `805ea542e4aa3edec8c37e1a499825ff`；XF dtb MD5 `04ec2e014a0611f8edfb936b36ec1500`；DEFAULT `z4os-pocket-ais`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本版系统部分与 v0.4.2 完全相同，**只更新前端/ apps**。

### 本版重点（v0.4.2 之后）

- **游戏页排序修正（用户反馈“看着像首字母但顺序不对”）**：用户明确要求“**优先按机种顺序，然后每个机种里面游戏按首字母排序**”。旧实现在机种内用 `strcmp(name)`（UTF-8 码位序：三国志→三目童子→中东战争→人间兵器→兔宝宝…，不是拼音）；且 `qsort` 在 Ports 扫描之前，Ports 组内无序。本版新增纯 C 排序键 `game_name_cmp`（`frontend/src/game_sort.c`）：**数字 0-9 在前 → 英文 A-Z 忽略大小写 → 中文按拼音首字母（沿用既有 `PY_INIT`）**；同首字母按整名首字母序列细分（超级魂斗罗 `cjhdl` < 超级马里奥兄弟 `cjmlaxd`）；标点/★/《》跳过；表外汉字/假名排字母后；最后忽略大小写全名/原全名兜底。**机种顺序沿用 `SYS[]`/左侧机种栏**（DC→FC→GB→GBA→GBC→MD→N64→NDS→3DS→PS1→…→Ports），机种栏本身未重排；`qsort` 移到 Ports 扫描之后（Ports 排最后机种、组内同样按首字母）。新增 `test_game_sort` 单测。
- **注意**：排序仅影响显示顺序，不改库/文件名/封面/存档；"搜索·按首字筛选"旧代码不在本次范围。
- **系统/OSD/inputnorm**：本版无系统改动，系统镜像沿用 v105（inputnorm `0e934366`）；全局 OSD 仍**仅 sway 生效**（kmsdrm 无全局 OSD，AIS/NGP 已切 sway，若回退会复发）；v0.4.2 全部修复保留（核心设置多词值、FBNeo 19 项/UNIBIOS、启动焦点、新冒险者封面池、CPU 档位/OC）。

### 验证摘要

- **前端**：clean rebuild host/cross/dev-z4run 0 warning、`make test`/`SAN=1`通过（含 `ALL GAME SORT TESTS PASSED`）；最终 UI **d3c6bd2f49f25c09e802785772083150 / 528,016B**，`strings` 仅0.4.3；catalog **11,873B / 267条** MD5 `0f92ce88615fcf0a8e86a187dda92d0f`。
- **三机**：AIS/NGP/XF 部署 v0.4.3 UI 并核 About/System Info/设置 0.4.3（三台 About `Z4OS 0.4.3`、System Info `Z4OS ver0.4.3 / z4os-shell 0.4.3 (515.6KB)`、设置 `Z4OS 0.4.3`，均回 Home、dropin0、无残留进程）；排序实拍/回执（AIS 281 games 实拍顶部 斑鸠→鸦-Karous(DC)→爱的小屋→阿拉丁→兵蜂→冰山登山者→超惑星战记→超级魂斗罗(FC)，FC 尾部 杀戮战场→三目童子→…→淘金者2；与预览版 9390aca3 一致；NGP/XF 无游戏库(0)，排序仅在 AIS 视觉验证（同一代码/单测通过））；OSD 复核（PPSSPP 中音量 OSD 显示：AIS 36%、NGP 42%、XF 42%（均已恢复音量 35/40/40））。
- **系统镜像**：沿用 v105（不重出），SHA/rootfs/boot 校验同 v0.4.2（p2==rootfs、boot 哈希一致、sgdisk 无问题、90-selfcheck 154✓/0✗）。本版不修改系统。

### 已知限制

- **全局 OSD 仅 sway**：kmsdrm 下独立模拟器无全局音量/亮度/存读档 OSD；若设备回退 kmsdrm 需修复 sway 或手动切回。
- **排序口径**：数字→英文→中文拼音首字母；表外汉字/假名等排字母后；同首字母先比整名首字母序列、再忽略大小写全名、最后原名；不改变机种栏顺序（如需重排机种栏需另行确认）。
- **v0.4.2 及更早限制保留**：FBNeo 动态 per-game DIP 不在静态 UI；OC 仅 AIS、4 核满载 75°C trip 限频、低电不自动降档；多碟仅手动等（详见 v0.4.2/v0.4.1 notes）。

### 升级与刷写

> **⚠ 本版系统镜像与 v0.4.2 相同（v105 整卡）；若只需排序修复，可直接更新 apps（UI/前端）即可，无需重刷系统。整卡刷写会清空 `/data`、`/apps`，先备份。**

1. 下载 `z4os-apps-v0.4.3.tar.zst`，核对 SHA-256；解包到设备根：`zstd -dc z4os-apps-v0.4.3.tar.zst | tar -xpf - -C <设备根挂载点>`（设备 BusyBox tar 不支持 zstd）。
2. 若需全新卡/系统重刷：下载 `z4os-20261229-v105.img.zst`（与 v0.4.2 相同），核对 SHA-256；`zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`；写 raw 整卡（会擦除原数据）；选机型 DTB（`/boot/dtbselect` 或 Windows `dtbselect.exe`）；boot 无 WiFi 凭据。
3. 保持 `/data/config/frontend.mode` 为 `sway`（全局 OSD 仅 sway 生效；AIS/NGP 已切，XF 一直 sway）。
4. 更新 apps 后重新打开 UI 查看游戏页排序（机种优先，组内拼音/字母/数字首字母）；机种栏顺序沿用现状。

---

## English

### Downloads and verification

- **Source**: tag `v0.4.3`; `main` source-only; GitHub supplies automatic archives. `v0.4.2` and older assets unchanged.
- **Device payload** `z4os-apps-v0.4.3.tar.zst`: **422,208,335 bytes**, SHA-256 `a6c62bcbf1da80e0806cd3f3979596fedf9415b46e53b5445f6fa5981c671b2f`; **4,040 members**, complete `/apps`. Key: `z4os-ui` **528,016B** MD5 **`d3c6bd2f49f25c09e802785772083150`**; `ui.en-US` **11,873B / 267 entries** MD5 `0f92ce88615fcf0a8e86a187dda92d0f`; `about.en-US` `a8c47c8d8ad20338d436eddefe4093f9`; `assets/legal/about.txt` `6fa09998a3a192c8d5f910123a087614`; `coreopts.txt` 462,488B MD5 `32f195bfbb9509a17331b0f498e1f0c0`; `coreopts_zh.txt` 16,204B MD5 `cb902bc8c0900ab84d3a99e4ba4e25cc`; cover pool 20 `adventurer2-01..20.png` content hash `0950e749fdb310b2a363fa24d42dd88b`; `z4run`190,608B MD5 `777f45427be763c6ccbde21fe5328288`; `launch.sh` `84b9a024cc194e507efa26f0096c59a5`. `.sha256`/`.manifest.txt` each.
- **Generic system image (unchanged from v0.4.2; v105)** `z4os-20261229-v105.img.zst`: **304,381,647 bytes**, SHA-256 `c547b2467bc255130e6dbc2525387fd89c4be435e7c1ed9e19142522692b6040`; decompresses to `z4os-20261229-v105.img` (3,959,422,976B, SHA-256 `7ebcdec7fc6bade51f6f1399fa667b60bf9b90debffd7f35044d8192cb9c1867`). rootfs MD5 `ab7e8b5363ed2416d98bc14d42dd4699`/SHA-256 `fe9f738c969307438454f5532fb72bcd0b1484ac042a29f8a69cd1425831b176`/318,926,848B; `/usr/bin/z4os-inputnorm` MD5 `0e934366866cec22449d2624011aaac5`; kernel Image MD5 `1dd7c42454acfbb9b56ce92e15416329`; initramfs `c0e4fbefc5882d5692c22cc18d1df4b2`; dtbselect.exe `d36c9743353937eca07edc53e00d8f68`; dtbs AIS `e27a537907262b8905686b373af4e4afe`, NGP `805ea542e4aa3edec8c37e1a499825ff`, XF `04ec2e014a0611f8edfb936b36ec1500`. System part is identical to v0.4.2; **only frontend/apps change**.

### Highlights (after v0.4.2)

- **Game page sorting fixed** (user: "looks like initials but order is wrong"): console/system priority stays as `SYS[]`/left genre bar (DC→FC→GB→GBA→GBC→MD→N64→NDS→3DS→PS1→…→Ports, bar order unchanged); within each system, names sort by **digits 0-9 first → English A-Z case-insensitive → Chinese pinyin initials (`PY_INIT`)**; same initial refined by full initial sequence (超级魂斗罗 `cjhdl` before 超级马里奥兄弟 `cjmlaxd`); punctuation/★/《》 skipped; out-of-table hanzi/kana after letters; fallback case-insensitive full name then original name. `qsort` moved after Ports scan (Ports last system, also sorted internally). New pure-C key `game_name_cmp` in `frontend/src/game_sort.c` + unit test. Old behavior was UTF-8/Unicode byte order within a system and unsorted Ports.
- **No system changes**: image stays v105 (inputnorm `0e934366`). Global OSD still sway-only (no global OSD under kmsdrm; AIS/NGP switched to sway; recurs if fallen back). All v0.4.2 fixes retained (core options multi-word values, FBNeo 19 items/UNIBIOS, boot focus, adventurer cover pool, CPU profiles/OC).

### Verification summary

- **Frontend**: clean rebuild host/cross/dev-z4run 0 warnings; `make test`, `SAN=1` pass (incl `ALL GAME SORT TESTS PASSED`); final UI **d3c6bd2f49f25c09e802785772083150 / 528,016B**, strings only0.4.3; catalog **11,873B /267** MD5 `0f92ce88615fcf0a8e86a187dda92d0f`.
- **Devices**: AIS/NGP/XF deployed with v0.4.3 UI; About/System Info/Settings show 0.4.3 (all three show About `Z4OS 0.4.3`, System Info `Z4OS ver0.4.3 / z4os-shell 0.4.3 (515.6KB)`, Settings `Z4OS 0.4.3`; all returned to Home with dropin0 and no leftover processes); sorting proof (AIS 281 games top: 斑鸠→鸦-Karous(DC)→爱的小屋→阿拉丁→兵蜂→冰山登山者→超惑星战记→超级魂斗罗(FC); FC tail 杀戮战场→三目童子→…→淘金者2; consistent with preview 9390aca3; NGP/XF libraries empty(0), so visual sorting checked on AIS only (same code; unit tests pass)); OSD recheck (PPSSPP volume OSD displays: AIS 36%, NGP 42%, XF 42% (volumes restored 35/40/40)).
- **System image**: v105 reused unchanged (not rebuilt); SHA/rootfs/boot checks as v0.4.2 (p2==rootfs, boot hashes match, sgdisk clean, 90-selfcheck 154✓/0✗).

### Known limitations

- **Global OSD only on sway**: kmsdrm has no global volume/brightness/save OSD in standalone emulators; if a device falls back to kmsdrm fix sway or switch back.
- **Sorting definition**: digits→English→Chinese pinyin initials; unknown hanzi/kana after letters; same initial by full initial sequence, then case-insensitive full name, then original; console bar order unchanged (reordering the bar itself is out of scope).
- **Earlier limits retained**: FBNeo dynamic per-game DIP not in static UI; OC only AIS, 4-core full load throttles at 75°C trip, no low-battery auto downgrade; multi-disc manual only (see v0.4.2/v0.4.1 notes).

### Upgrade and flashing

> **⚠ System image is the same as v0.4.2 (v105 full-card). For the sorting fix alone, updating apps (UI/frontend) is sufficient; no system reflash needed. A full-card flash erases `/data` and `/apps`; back up first.**

1. Download `z4os-apps-v0.4.3.tar.zst`, verify SHA-256; extract to device root: `zstd -dc z4os-apps-v0.4.3.tar.zst | tar -xpf - -C <mounted-root>` (device BusyBox tar lacks zstd).
2. For a fresh card/system: download `z4os-20261229-v105.img.zst` (same as v0.4.2), verify SHA-256; `zstd -d z4os-20261229-v105.img.zst -o z4os-20261229-v105.img`; write raw to full card (erases it); pick DTB (`/boot/dtbselect` or Windows `dtbselect.exe`); boot has no WiFi credentials.
3. Keep `/data/config/frontend.mode` = `sway` (global OSD is sway-only; AIS/NGP already switched, XF always sway).
4. Reopen UI after updating apps; game page is sorted by system then initials (digits/letters/pinyin); console bar order unchanged.