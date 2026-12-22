# Z4OS v0.3.4（短版 Release Notes）

> 2026-12-22 · 多机型 Pocket AIS（V67–V71 输入归一化 / 音频 / 紧凑 GPT）+ XF55H 基础支持 + 大 ROM 卡扫描修复

## 中文

v0.3.3 之后的**跨机型 + 性能**版本（无破坏性接口变更）。

### 多机型：Pocket AIS 接入（系统侧 V67–V71 + 前端适配）

- **platform.json 路径统一**：`z4run`、`z4os-volkeyd`、eMMC 工具、4 个 `z4vmouse` launcher 不再写死 `eventN`；读 `/run/z4os/platform.json` 的 `input.gamepad/volume/power`（保留 event3/event2 兜底）。`z4os-ui` 无需改代码（返回键走已有 `SDLK_ESCAPE → go_back`；L2/R2 已是 312/313；输入路径本就读 platform.json）。
- **输入归一化**（系统侧 `z4os-inputnorm`）：Pocket AIS 的 `rk3562-joystick` → 虚拟 `retrogame_joypad`（键码/17 键/id/轴同 NGP45H）+ `z4os-keys`（704→KEY_ESC；L2/R2 `ABS_Z/RZ`→312/313，60%/40% 迟滞）。v71 起 grab 后隐藏物理 `event/js` 节点 → SDL 只剩 1 个手柄；**AIS 实机 SDL 17 键 + 4 轴全部命中**。NGP45H profile 不匹配 → idle。
- **AIS 音频**：DTB 修正（去 `rockchip,audio-routing`/`spk-con-gpios`，codec 用 `spk-ctl-gpios=<gpio3 PC3>`）→ `rk817` 声卡注册；AIS 双扬声器 stereo 可用（系统侧 v69 已合入源 DTS）。`data` 首次启动 seed `/data/config/frontend.cmd` + `frontend.mode`（新卡不再进兜底 UI）。
- **eMMC 工具**：兼容 V67 紧凑 3.77GiB TF GPT（源 GPT 先按整卡、再按布局尾校验，两种都支持）；输入读 platform.json；md5 `46e6740dc10e1d78cbdef490edaee3c0`（116,136B）。
- **XF55H 基础支持**（系统侧）：`rk3562-xf55h.dtb`（720×1280@60）、zt9101 USB WiFi + `10-z4os-zt9101.link`、extlinux `z4os-xf55h` label、`z4os-dtbselect`/`dtbselect.ps1` 三机型切换、`z4os-wifimod` 按机型驱动目录。
- ⚠ **XF55H 旋转尚未实现**：720×1280 原生竖屏横用待后续版本（Weston / SDL KMSDRM / 合成器方案评估中）；v0.3.4 在 XF55H 上仍是竖屏 720×1280。

### XF55H 大 ROM 卡扫描修复

- 真 55 卡（EEROMS vfat，**19,413 个游戏**）：启动扫描 ~2 分 47 秒 → **冷扫 3.78s / 热扫 1.44s**；不再在 16384 截断；FC 4177 全扫到（SFC 4732 / MD 3815 / GBC 2122 / 街机 2120 / GBA 2019 / N64 186 / NDS 139 / PS1 48 / PSP 34 / DC 17 / PS2 3 / Ports 1）。
- 修复：`parse_gamelist` 256 条/1MB 上限 → 全量读 + 动态 `GLent` + 排序二分；新增 `cover_index` 目录一次 readdir 索引替代每游戏 16 次 FAT `access()`；`d_type` 免 stat + gamelist 命中 ROM 零 stat；`xml_tag` 有界；`games` 动态扩容（上限 65536，BSS 2.19MB）。
- 合成 FAT32（3404 ROM + 4500 条 1.27MB gamelist）：旧版 >25s 未完成 → 最终 377–534ms；无 image 兜底场景 115ms。

### 系统侧 2026-12-22 交接包（v69–v71）

- 合入 `z4os-system-20261222.tar.gz`（379 条目，preflight 6/6）：inputnorm、platform.sh joystick、dtbselect、XF55H/zt9101、wifimod、data seed、latediag、audio DTS 源等。
- 修复 `.gitignore`：根 `build/` 误吞 `system/build/` → 加 `!system/build/**`，补回全部系统构建脚本（此前仓库未跟踪）。

### 升级方式

- 源码/完整版仓库：main 到 **`v0.3.4`**；Release 资产 `z4os-v0.3.4.tar.gz` / `z4os-v0.3.4.zip`；系统镜像 `z4os-20261222-v71.img`（三 LABEL：ngp45h/pocket-ais/xf55h）。
- 只升级现有设备：
  1. `/apps/frontend/z4os-ui` → **`6b90e6f4eeee677fdd1594865ec1d9d9`**（470,200B，0.3.4）
  2. `/apps/frontend/z4run` → `ec2e25d71a1fd0a340c01bcc50851a2d`（185,584B）；`z4os-volkeyd` → `98584780b99e615e3940aaecbd253346`（18,576B）；eMMC 工具 → `46e6740dc10e1d78cbdef490edaee3c0`（116,136B）；4 个 z4vmouse launcher 同步
  3. `/apps/assets/legal/about.txt` → `Z4OS 0.3.4`；`systemctl restart z4os-frontend`
  4. 系统侧需 v69+（AIS 音频/输入归一化/XF55H/data seed）；v71 镜像已含；V67 紧凑 GPT 旧镜像也可用 eMMC 工具新二进制
- 验证：`make test` + `SAN=1` 全过；真机 NGP45H / AIS v71 验证输入、音频、扫描、SDL 17 键+4 轴。

### 已知限制 / 未做

- **XF55H 旋转未实现**（待定：全 Wayland labwc/sway + layer-shell，或全 kmsdrm + SDL KMSDRM 旋转补丁；见工作区旋转评估文档）
- 全局音量 OSD 仅 `z4os-ui` / `z4run`（独立模拟器/PortMaster 无 OSD，全局 OSD 方案待定）
- AIS 虚拟手柄无 FF（震动）；AIS Wi-Fi MAC 随机 → IP 每次开机变
- PortMaster 在无 ROM 卡（`/media/roms/ports` 不存在）时报错，可考虑空卡提示
- AIS 单卡槽：AIS 卡作为系统卡时无 ROM 卡，真游戏内 SDL 按键待有卡再验（SDL 层已实机验证）

---

## English

v0.3.4 (2026-12-22) — multi-model Pocket AIS support, XF55H support, and big ROM-card scan fix:

- **Multi-model**: `z4run`, `z4os-volkeyd`, eMMC installer and `z4vmouse` launchers now read `/run/z4os/platform.json` (`input.gamepad/volume/power`) instead of hard-coded event nodes; `z4os-ui` unchanged. System `z4os-inputnorm` normalizes Pocket AIS `rk3562-joystick` into a virtual `retrogame_joypad` + `z4os-keys` (704→ESC; ABS_Z/RZ→312/313 with hysteresis); v71 hides the grabbed physical event/js nodes so SDL sees a single gamepad — verified on AIS with all 17 buttons + 4 axes. AIS audio DTB fixed (rk817 card registers; stereo on dual speakers); fresh data gets `frontend.cmd`/`frontend.mode`; eMMC installer accepts V67 compact 3.77GiB TF GPT; XF55H DTB/zt9101/dtselect support added.
- **XF55H big ROM card**: real 55 card with **19,413 games** now scans in **3.78s cold / 1.44s warm** (was ~2m47s; no 16384 truncation; FC 4177 complete). Fixes: full gamelist read with dynamic `GLent` + sorted lookup, `cover_index` directory index replacing 16× FAT `access()` per game, `d_type` stat avoidance, bounded `xml_tag`, dynamic games array (cap 65536, BSS 2.19MB).
- **System package v69–v71** merged (inputnorm, platform.sh joystick, dtbselect, XF55H/zt9101, wifimod, data seed, latediag, audio DTS); `.gitignore` fixed so `system/build/` scripts are tracked.
- **XF55H rotation is NOT implemented yet** (native 720×1280 portrait; Weston/compositor/SDL-KMSDRM approach under evaluation). Global volume OSD only in `z4os-ui`/`z4run`; AIS virtual pad has no FF; AIS WiFi MAC randomizes per boot; PortMaster errors without a ROM card.
- **Upgrade**: tag `v0.3.4` / Release assets; device: replace `z4os-ui` (`6b90e6f4eeee677fdd1594865ec1d9d9`, 470,200B), ensure `z4run` (`ec2e25d7…`), `z4os-volkeyd` (`98584780…`), eMMC tool (`46e6740d…`), launchers; update `about.txt` → 0.3.4; system v69+ (v71 image includes).
