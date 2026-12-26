# Z4OS v0.3.9（短版 Release Notes）

> 2026-12-26 · 焦点/导航与设置体验修复 · RGB 三段颜色与 AIS 三档亮度 · FBNeo 旋转/coreopts 真正生效 · 退出返回焦点

## 中文

### 下载与校验

- **源码**：tag `v0.3.9`；`main` 为纯源码树，GitHub 自动生成源码归档。`v0.3.8` 及更早 tag/Release 资产保持原样。
- **设备载荷** `z4os-apps-v0.3.9.tar.zst`：**422,182,400 字节**，SHA-256 `f67580994461ea6c65876c4bcf89e7f2469caf49c4c54967372f67d8880d1d36`；**4,040 成员**，内含 `/apps` 全量载荷（设备根下解包）。其中 `z4os-ui` 510,824B MD5 `f5eb4f3cf1b7860485bfa0de5733aad4`；ui.en-US 词典 11,577B / 259 条 / MD5 `33afbe83d88ad09834ddd082d50bb1f0`；about 129bd91e25356003ab9fef785dac8a99。其它关键载荷：`z4run` fa26fc4b0919132411ee39f33eaa3c5d，`launch.sh` 84b9a024cc194e507efa26f0096c59a5，eMMC 工具/英文 OSD 等延续 v0.3.8。
- **通用系统镜像** `z4os-20261226-v98.img.zst`：**304,278,235 字节**，SHA-256 `c4d15145523d1a8fca29b75ecf65093521004a90677e4470ec9dcdc0548dac36`；zstd 解压得 `z4os-20261226-v98.img`（3,959,422,976 字节，SHA-256 `a244869710335f6410f6fc149b71f041599957b0e3d86df54ddabf0e1c188057`）。rootfs MD5 `e7338d8454ceda442abbb78c9a0ccca5`，initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`；boot 只有 `wpa.conf.example`、无 WiFi 凭据。本轮只发通用 v0.3.9 镜像，无 hybrid/XF55H；v0.3.8/0.3.7/0.3.6/0.3.5 附件未动。二进制附件同时有 `.sha256` 与 `.manifest.txt`。

### 本版重点（v0.3.8 之后）

- **焦点/导航修复**：Games 搜索 OSK 打开时隐藏主焦点框（只留键盘自己的键焦点）；从游戏网格回机种列再右移回到第1行第1张（滚动也回顶）；**关闭/重启前端固定回首页第一项**；游戏页末行不满时从任意列下移 clamp 到最后一项（`nav_game_move` 纯逻辑+单测）。
- **语言切换自动重启 + 设置模式1**：设置→系统→语言：A 锁定 → ←→ 选择（只改待确认值，不保存不重启）→ A 确定且确实变化才保存并自动重启前端（仅 UI+Sway，不重启机器）；B 取消恢复当前语言不落盘。设置页右侧 音频输出/RGB灯效/Wi-Fi/SSH/语言 全部统一为 A 进锁/确认 + ←→ 调值；Wi-Fi扫描连接仍是动作按钮。语言切换真机 zh↔en 验证通过。
- **Gamma 滑条**：gamma R/G/B 滑条按 max=150 归一填充（150%到轨道末端、100%在2/3、50%在1/3），数值仍显示 `%`；内部仍是 50..150 校正/增益系数（100中性，LUT指数=100/系数），未改计算/范围。
- **电池与按键音效**：电池图标填充方向改为从平面侧向凸起侧铺（空电先空凸起侧），并按可用总宽均分余数（5/5/5/4）填满右侧内沿；新增按键音效开关（旧 settings 缺省开），Sound 页 act32 模式1，关闭后所有按键音效静音；`sfx_on` 持久化。
- **RGB 设置三段（亮度/效果/颜色）+ 系统 v94 颜色契约**：系统页保留 `RGB 灯效 开/关` 总开关 + `RGB 设置` 入口（总开关关时记住 `rgb_last`，开则恢复）；子页分 ①亮度 ②效果（彩虹流光/呼吸/常亮=static，只循环非关效果）③颜色（呼吸/常亮显示 `#RRGGBB`+色点，A锁定→←→9个预设色→A确定；**彩虹流光时显示“不可调”且不可更改**）。默认主题粉 `#ff5c7c`；颜色保存为6位hex，`rgb_apply` 对 `breath/static` 带颜色、`rainbow/off` 不带。颜色方案不显示颜色名，仍编码+色点。
- **AIS 三档亮度按机型显示（系统 v97）**：AIS MCU 的 RGB 亮度只有三档（0-33暗/34-66中/67-100亮），前端通过 platform.json `features` 的 `ws2812` 区分：AIS 亮度行不隐藏，显示 `暗/中/亮`（A锁→←→切档→A确认），切档写 5/50/100，同档不写以保留精确值；NGP 保持 0..100% 滑条与 ±5 调节。**实际灯光颜色用户已真机验收通过**；AIS 亮度仅档位，MCU 呼吸速度暂不可调（待作者/后续）。
- **v93 电源/电量计修复**：`z4os-pmic-off` 关机前先清 `POWER_EN_SAVE0/1`(0x99/0xa4)再写 DEV_OFF，避免 RK817 notifier 按 SAVE 恢复 POWER_EN 把电源轨拉回；`z4os-power.sh` 加电量计哨兵：`cap<=1%` 且电压 `>=3.75V` → 判为 dsoc 归零异常（GAUGE-ANOMALY），不 critical 关机，并可把 `BAT_CON` (0x57 bit4) 置位触发 reboot OCV 重算（30 分钟限一次）；真低电仍 critical 关机。AIS 已现场验证。
- **FBNeo 竖屏/coreopts 修复**：`z4run` 实现 `RETRO_ENVIRONMENT_SET_ROTATION`（env1；软件渲染路径按旋转后宽高+`SDL_RenderCopyEx`，90/270中心对齐，overlay按旋转尺寸），并修正 env2 GET_OVERSCAN/env6 SET_MESSAGE不再误读为av_info；`env_str`缓存复制key（不再存栈指针串值）；公共 `launch.sh` 读取 `/data/config/coreopts/<SYS>.conf` 逐行 `key=value` 导出 `Z4RUN_OPT_<key>`（非字母数字→_，值原样保留空格/%=/=）。结果：**竖屏模式开关真实生效**（AIS 1941 enabled↔disabled 实机验证），且**所有 libretro 核心的用户 coreopts 现在才真正生效**（正向行为变化，之前实际全是默认值）。`GET_VARIABLE_UPDATE` 仍 false（运行中改选项不生效）；硬件渲染核心的SET_ROTATION未处理（FBNeo走软件路径）。
- **退出游戏/应用恢复进入前焦点（同一次开机）**：进入前保存一次性快照 `/data/config/return_focus.txt`（boot_id、tab、焦点 act/idx、选中项、grid_first、fav_page、滚动、搜索词）；游戏/应用退出回 UI 时按**act+idx身份**恢复进入前的页面/筛选/滚动/焦点（Home的act7 idx是games[]全局下标，recent_push不改games[]）；**冷启动/关机重启（boot不同）、普通重启前端、语言重启无快照 → 仍回首页第一项**。快照字段整份校验：损坏/非法即删快照回Home；`favorites.c chip_ok/refilter/build_index` 加负值/越界防护。AIS真机 Home/游戏页验证，17/17损坏快照矩阵全拒；PortMaster等其它外部app路径未单独实测（共用函数）。
- **其他页16槽占位**：`ui_other.c` 固定 4×4 16槽，0–5为现有入口，6–15为NULL占位（不显示/不注册焦点），以后扩展功能不用重排。

### 验证摘要

- **UI**：host/cross `make` 0 warnings；`make test`、`SAN=1` 全过；最终 UI f5eb4f3cf1b7860485bfa0de5733aad4 / 510,824B，strings 仅 0.3.9。AIS/NGP 已部署并核 About/System Info/设置页 `0.3.9`（AIS/NGP 部署 `f5eb4f3c…`，About/System Info/设置版本行截图 v039-* 确认0.3.9，settings保留）。AIS当前中文（用户设置）、NGP当前英文；settings保留。
- **焦点/导航**：AIS 真机 OSK 焦点、机种返回、关闭重启回首页第一、38 games末行下移；焦点身份/返回焦点：Home第二格1941启动退出后回1941（recent重排后身份仍对），正常重启回首页第一，boot mismatch忽略；游戏页FC启动/退出回原页原焦点；grid滚动恢复同格同视口。
- **RGB/亮度**：AIS status对照：默认rainbow/15/ff0000颜色不可调→切呼吸 breath/ff0000颜色解锁→#FF9500→常亮 static/ff9500→颜色左改红 static/ff0000→恢复rainbow；NGP static/5/ff0000页面正确；AIS三档亮/中/暗对应 bright100/50/5，恢复60；用户实际灯光颜色已验。AIS三档英文实测 Brightness Medium/Bright（catalog补齐 `亮=Bright`）。
- **FBNeo**：AIS 1941 enabled→SET_ROTATION=0/aspect1.3333横躺TATE；disabled→SET_ROTATION=1/aspect0.7500转正竖画面；z4run trace确认coreopts生效（env缓存修复后）。独立coreopts导出脚本自测含空格/%/=/异常行。
- **系统**：v92同Sway会话复用延续（UI↔游戏不重建Sway，消除0.85s NOFB空窗）；本轮系统 v94/v95/v97 已由系统侧交接/合入（系统交接包 `z4os-system-20261226-v98.tar.gz` 2,600,322B/399条/SHA `f1b33583…c518ee`，已审并入 main；v98 自写 UART 已替换原厂 mcu_led（无 vendor 二进制））；XF55H未动/暂缓。
- **v98 系统自写 UART 现场（AIS）**：v98 rootfs 08:41 已推 AIS；`/usr/bin/z4os-rgb` md5 `e6b58913…`，`/usr/bin/mcu_led` 不存在；boot 后 breath/bright60/ff0000 running:true；逐项 `static green → bright5 → bright50 → bright100 → breath ff0000 → rainbow → off` 每步 status 正确（static/breath/rainbow running:true，off:false），命令 rc=0；灯效最终目视由用户确认。此前灯光颜色在 v97 已由用户验收。
- **其它**：make dev-z4run 0 warnings、sh -n launch.sh、sync29、check-private --strict、preflight、diff check全过；独立 Docker tests重试成功。AIS/NGP设置保留，无异常 dropin/mount/vtcon；备份按各批 `.bak.pre-*`。

### 已知限制

- **XF55H 继续暂缓**（工程机、无用户）：v0.3.9 内容未推XF，等系统稳定后统一推送补验；本版验证仅 AIS/NGP45H。
- **RGB**：AIS是UART MCU后端（自编 z4os-rgb.c 直接写 termios 协议，不使用原厂二进制）；颜色按通道阈值量化；呼吸速度暂不可调（等作者/系统侧）；AIS亮度仅三档；NGP WS2812真彩0..100%。实际灯光颜色用户已验收；系统 v94/v95/v97 的系统侧改动见交接说明。
- **FBNeo/coreopts**：硬件渲染核心的 SET_ROTATION 未处理；运行中修改核心选项不生效（GET_VARIABLE_UPDATE=false，仅启动前）；修复后所有libretro核心 coreopts 才真正生效（属正向行为变化，可能出现用户旧覆盖第一次生效）。
- **返回焦点**：同一次开机且快照有效才恢复；冷启动/关机重启、普通重启前端/语言重启回首页第一；PortMaster等其它外部app路径未单独真机测试；无效/损坏快照回Home。
- **eMMC/英文长文**：eMMC B键物理返回待验；英文 About/Dirs 长文为便利译文草稿，中文原文为准，法务/owner审校尚待；KMS z4run英文PNG/eMMC实际KMS写入本批未重跑。
- 其它历史限制见 `docs/changelog.md` 与旧版 notes。

### 升级与刷写

> **⚠ v0.3.9 是整卡镜像；刷写会清空整张卡（含 `/data`、`/apps`）。先备份存档、设置、WiFi、Moonlight `address`、PS2 PCSX2.ini、coreopts 等。写eMMC工具会覆盖内置eMMC，先备份。**

1. 下载 `z4os-20261226-v98.img.zst`，核对 SHA-256；`zstd -d z4os-20261226-v98.img.zst -o z4os-20261226-v98.img`。
2. 将 raw 整卡写入目标 TF 卡（会擦除原数据）；v0.3.9 镜像包含 v92 同Sway会话、v91开机震动/DTB选择、v94/v95/v97 RGB/亮度与全部既有系统内容。**本轮只发通用 v0.3.9（v??）镜像，无 hybrid/XF55H；XF55H 不要按此刷**。
3. 选机型 DTB：boot默认 `z4os-pocket-ais`；NGP45H→`z4os-ngp45h`，AIS→`z4os-pocket-ais`，XF55H→`z4os-xf55h`（`/boot/dtbselect` 或 Windows `dtbselect.exe`/ps1）。AIS/NGP45H 1024×768；XF rotation90→1280×720（XF暂缓）。
4. WiFi：boot只有 `wpa.conf.example`，无凭据；自建 `/boot/wpa.conf` 或前端设置。
5. apps：刷后 `/apps` 空；PC/WSL用GNU tar+zstd解 `z4os-apps-v0.3.9.tar.zst` 到设备根：`zstd -dc z4os-apps-v0.3.9.tar.zst | tar -xpf - -C <设备根挂载点>`；设备BusyBox tar无zstd，不建议设备上解。
6. **启动栈**：同 v0.3.8，新刷/空数据默认 `frontend.mode=sway`；旧数据保留。连续失败自动回退kmsdrm。
7. **界面语言**：设置→系统→语言；A确定有变化会保存并自动重启前端（只重启UI+Sway，不重启机器）；B取消不保存。AIS当前中文、NGP当前English；可切换。
8. **RGB**：系统页总开关 + RGB设置子页：亮度/效果（彩虹/呼吸/常亮）/颜色；彩虹时颜色不可调；AIS亮度只暗/中/亮三档；实际颜色用户已验；呼吸速度暂不可调。
9. **FBNeo竖屏**：核心设置 `fbneo-vertical-mode` 已真实生效；横屏设备日常建议 `disabled`（1941转正），竖放屏用 `enabled`/`TATE`；修改核心选项后重启游戏生效。
10. **返回焦点**：同一次开机从游戏/应用退出自动回进入前页面/焦点；关机重启/普通重启前端仍回首页第一；其它页16槽占位不显示。
11. **Moonlight/eMMC/ARMSX2**：同v0.3.8（首次迁移Moonlight配置按platform派生；eMMC工具写入/还原请接外接电源并先备份；ARMSX2实际启动效果待确认）。

---

## English

### Downloads and verification

- **Source**: tag `v0.3.9`; `main` stays source-only and GitHub supplies automatic source archives. `v0.3.8` and older release assets are unchanged.
- **Device payload** `z4os-apps-v0.3.9.tar.zst`: **422,182,400 bytes**, SHA-256 `f67580994461ea6c65876c4bcf89e7f2469caf49c4c54967372f67d8880d1d36`; **4,040 members**, complete `/apps` payload. Key files: `z4os-ui` 510,824B MD5 `f5eb4f3cf1b7860485bfa0de5733aad4`; ui.en-US 11,577B / 259 entries / MD5 `33afbe83d88ad09834ddd082d50bb1f0`; about 129bd91e25356003ab9fef785dac8a99; `z4run` fa26fc4b0919132411ee39f33eaa3c5d, `launch.sh` 84b9a024cc194e507efa26f0096c59a5.
- **Generic clean system image** `z4os-20261226-v98.img.zst`: **304,278,235 bytes**, SHA-256 `c4d15145523d1a8fca29b75ecf65093521004a90677e4470ec9dcdc0548dac36`; decompresses to `z4os-20261226-v98.img` (3,959,422,976 bytes, SHA-256 `a244869710335f6410f6fc149b71f041599957b0e3d86df54ddabf0e1c188057`), rootfs MD5 `e7338d8454ceda442abbb78c9a0ccca5`, initramfs MD5 `c0e4fbefc5882d5692c22cc18d1df4b2`; boot only `wpa.conf.example`, no WiFi credentials. Generic v0.3.9 only; no hybrid/XF55H. v0.3.8/0.3.7/0.3.6/0.3.5 assets untouched. Each binary has `.sha256`/`.manifest.txt`.

### Highlights (since v0.3.8)

- **Focus/navigation fixes**: hide main focus ring while OSK is open; returning from game grid to chip column then right starts at row1/game1 (scroll resets top); closing/restarting frontend always lands Home first focus; incomplete last grid row accepts down from other columns and clamps to last item (`nav_game_move` unit-tested).
- **Language auto-restart + setting mode1**: Settings→System→Language: A locks, ←→ selects pending (no save/restart), A confirms and only if changed saves then restarts frontend (UI+Sway only, not machine); B cancels restoring current language without saving. All right-side Audio/RGB/Wi-Fi/SSH/Language rows use A lock/confirm + ←→ adjust; scan/connect Wi-Fi stays an action button. AIS zh↔en real-device verified.
- **Gamma slider**: R/G/B sliders normalized to max=150 (150% at track end, 100% at2/3, 50% at1/3), numbers still `%`; internal gamma remains 50..150 correction/gain (100 neutral, LUT exponent=100/coefficient), no calculation/range change.
- **Battery and key sounds**: battery fills from flat side toward cap side (empty first near cap) and distributes remainder across cells (5/5/5/4) to fill right inner edge; new key-sound on/off setting (old settings default on), Sound page act32 mode1, mutes all SFX when off, persisted `sfx_on`.
- **RGB three sections + system v94 color contract**: System page keeps RGB on/off master + RGB Settings entry (master off remembers `rgb_last`, on restores); subpage has Brightness / Effect (rainbow/breath/steady=static, cycles non-off only) / Color (breath/steady show `#RRGGBB`+swatch, A lock→←→ 9 presets→A confirm; **rainbow shows Locked and is unchanged**). Default theme pink `#ff5c7c`; saved as 6-digit hex; `rgb_apply` sends color for breath/static, none for rainbow/off. Color shown as code+swatch (no localized color names).
- **AIS three-level brightness by model (system v97)**: AIS MCU brightness has three levels (0-33 dim/34-66 medium/67-100 bright); frontend distinguishes via platform.json `features` `ws2812`: AIS keeps brightness row visible showing Dim/Medium/Bright (A lock→←→ adjacent level→A confirm), writes5/50/100 on level change and preserves exact value when same; NGP keeps 0..100% slider ±5. **Actual light colors user-verified**; AIS breath speed not adjustable yet (pending author/system).
- **v93 power/gauge fixes**: `z4os-pmic-off` clears `POWER_EN_SAVE0/1` (0x99/0xa4) before DEV_OFF so the RK817 notifier does not restore POWER_EN and pull the rail back up; `z4os-power.sh` adds a gauge sentinel: `cap<=1%` with voltage `>=3.75V` is treated as dsoc-zero anomaly (GAUGE-ANOMALY), avoiding critical poweroff; sets `BAT_CON` (0x57 bit4) to trigger reboot OCV recompute (max once/30min); real low battery still critical. Validated on AIS.
- **FBNeo rotation/coreopts**: z4run implements `RETRO_ENVIRONMENT_SET_ROTATION` (env1; software path rotated dims + `SDL_RenderCopyEx`, center-aligned90/270, overlay rotated dims), fixes env2 GET_OVERSCAN/env6 SET_MESSAGE no longer read as av_info; `env_str` copies cache keys (no stack pointer alias); public `launch.sh` exports `/data/config/coreopts/<SYS>.conf` as `Z4RUN_OPT_<key>` (non-alnum→_, values preserve spaces/%). Result: **vertical-mode switch now actually works** (AIS 1941 enabled↔disabled verified) and **user coreopts for all libretro cores now actually apply** (positive behavior change; previously defaults only). `GET_VARIABLE_UPDATE` remains false (runtime option changes not applied); hardware-rendered cores' SET_ROTATION not handled (FBNeo uses software path).
- **Return to previous focus after game/app (same boot)**: one-shot snapshot `/data/config/return_focus.txt` (boot_id, tab, focus act/idx, selections, grid_first, fav_page, scrolling, search); on exit return to UI restores previous page/filter/scroll/focus by **act+idx identity** (Home act7 idx is games[] global index; recent_push does not change games[]); cold boot/power reboot (different boot), normal frontend restart, language restart without snapshot → Home first. Whole snapshot validated: corrupt/invalid → delete and Home; `favorites.c chip_ok/refilter/build_index` defensive bounds. AIS real-device Home/game page verified, 17/17 invalid snapshot matrix rejected; other external apps like PortMaster not individually tested (shared functions).
- **Other page 16 slots**: `ui_other.c` fixed 4×4 16 slots, 0–5 existing entries, 6–15 NULL placeholders (not rendered/not focusable), for future extension without relayout.

### Verification summary

- **UI**: host/cross `make` 0 warnings; `make test`, `SAN=1` pass; final UI f5eb4f3cf1b7860485bfa0de5733aad4 / 510,824B strings only 0.3.9. AIS/NGP deployed and About/System Info/settings show `0.3.9` (AIS/NGP 部署 `f5eb4f3c…`，About/System Info/设置版本行截图 v039-* 确认0.3.9，settings保留). AIS zh-CN(user setting), NGP en-US; settings preserved.
- **Focus/return**: AIS OSK focus, chip return, restart Home first, 38-game last-row down; return focus Home second 1941 returned to 1941 after recent reorder, normal restart Home first, boot mismatch ignored; game page FC filter returned same page/focus; grid scroll restored same cell/view.
- **RGB/brightness**: AIS status: default rainbow/15/ff0000 color locked→breath/ff0000 unlock→#FF9500→steady static/ff9500→color left to red static/ff0000→restored rainbow; NGP static/5/ff0000 page correct; AIS levels bright100/50/5 and restored60; user verified actual light colors; English Brightness Medium/Bright after missing `亮=Bright` fixed.
- **FBNeo**: AIS 1941 enabled→SET_ROTATION=0/aspect1.3333 TATE; disabled→SET_ROTATION=1/aspect0.7500 portrait; z4run trace confirms coreopts; standalone export self-test spaces/%/=/bad lines.
- **System**: v92 same-Sway continues (0.85s NOFB gap removed); system v94/v95/v97 handed over/merged (系统交接包 `z4os-system-20261226-v98.tar.gz` 2,600,322B/399条/SHA `f1b33583…c518ee`，已审并入 main；v98 自写 UART 已替换原厂 mcu_led（无 vendor 二进制）); XF55H untouched/deferred.
- **v98 self-written UART on-device (AIS)**: v98 rootfs pushed 08:41; `/usr/bin/z4os-rgb` md5 `e6b58913…`, no `/usr/bin/mcu_led`; boot breath/bright60/ff0000 running:true; per-step `static green → bright5 → bright50 → bright100 → breath ff0000 → rainbow → off` status correct (static/breath/rainbow running:true, off:false), commands rc=0; final visual left to user. Actual light colors were user-verified on v97.
- **Other**: make dev-z4run 0 warnings, sh -n launch.sh, sync29, check-private --strict, preflight, diff check all pass; independent Docker tests retried success. AIS/NGP settings preserved, no abnormal dropin/mount/vtcon; backups `.bak.pre-*`.

### Known limitations

- **XF55H remains deferred** (engineering unit, no users): v0.3.9 not pushed to XF; validated AIS/NGP45H only.
- **RGB**: AIS UART MCU backend (self-written termios protocol in z4os-rgb.c, no vendor binary) quantizes colors by channel thresholds; breath speed not adjustable yet (pending author/system); AIS brightness only three levels; NGP WS2812 true color 0..100%. Actual light colors user-verified; v94/v95/v97 system changes see handoff.
- **FBNeo/coreopts**: hardware-rendered core SET_ROTATION not handled; runtime core-option changes not applied (GET_VARIABLE_UPDATE=false; applies before launch only); all libretro coreopts now really effective (positive behavior change, old user overrides may take effect first time).
- **Return focus**: only same boot + valid snapshot; cold/power reboot, normal frontend restart/language restart → Home first; other external apps like PortMaster not individually tested; invalid/corrupt snapshot → Home.
- **eMMC/English long docs**: eMMC B-key physical return pending; English About/Dirs long docs are convenience translations, Chinese original prevails, legal/owner review pending; KMS z4run English PNG/eMMC actual KMS write not rerun in this batch.
- Other historical limitations in `docs/changelog.md` and old notes.

### Upgrade and flashing

> **⚠ v0.3.9 is a full-card image; flashing erases the whole card including `/data`, `/apps`. Back up saves, settings, WiFi, Moonlight address, PS2 PCSX2.ini, coreopts etc. eMMC tool overwrites internal eMMC; back up first.**

1. Download `z4os-20261226-v98.img.zst`, verify SHA-256; `zstd -d z4os-20261226-v98.img.zst -o z4os-20261226-v98.img`.
2. Write raw to the target TF card (erases it); v0.3.9 image includes v92 same-Sway, v91 boot vibration/DTB selector, v94/v95/v97 RGB/brightness and all prior system content. **Only generic v0.3.9 image; no hybrid/XF55H; do not flash XF55H**.
3. Choose DTB: default `z4os-pocket-ais`; NGP45H→`z4os-ngp45h`, AIS→`z4os-pocket-ais`, XF55H→`z4os-xf55h` (`/boot/dtbselect` or Windows `dtbselect.exe`/ps1). AIS/NGP45H 1024×768; XF deferred.
4. WiFi: boot only `wpa.conf.example`, no credentials; create `/boot/wpa.conf` or set in frontend.
5. Apps: `/apps` empty after flashing; on PC/WSL extract `z4os-apps-v0.3.9.tar.zst` to mounted device root: `zstd -dc z4os-apps-v0.3.9.tar.zst | tar -xpf - -C <mounted-root>`; device BusyBox tar no zstd.
6. **Startup stack**: fresh/empty data defaults `frontend.mode=sway`; existing data preserved. 3 quick failures auto-fallback to kmsdrm.
7. **Language**: Settings→System→Language; A confirms changed language and auto-restarts frontend (UI+Sway only); B cancels without saving. AIS currently Chinese, NGP English; switchable.
8. **RGB**: System master switch + RGB Settings subpage: brightness/effect (rainbow/breath/steady)/color; rainbow locks color; AIS three levels dim/medium/bright; actual colors user-verified; breath speed not yet adjustable.
9. **FBNeo vertical**: core option `fbneo-vertical-mode` now effective; landscape handhelds use `disabled` (1941 upright), portrait/TATE setups use `enabled`/TATE; restart game after changing core options.
10. **Return focus**: same-boot game/app exit returns previous page/focus; power reboot/normal frontend restart → Home first; other page placeholders invisible.
11. **Moonlight/eMMC/ARMSX2**: same as v0.3.8 (Moonlight auto-migrate/derive resolution; eMMC tool use external power and back up first; ARMSX2 actual launch still to confirm).