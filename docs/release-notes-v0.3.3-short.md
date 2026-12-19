# Z4OS v0.3.3（短版 Release Notes）

> 2026-12-20 · 音量键全局统一 + 显示/UTF-8 修复 + DC/Saturn 退出修复 + eMMC 工具（写入/备份/还原）+ 系统侧 V56 挂载修复

## 中文

v0.3.2 之后的功能 + 质量版本（无破坏性变更）。

### 新功能：ROM 卡 APPS「eMMC 工具」（写入 / 备份 / 还原）

- 位置：ROM 卡 `/media/roms/APPS/Z4OS-EMMC-Install/`（APPS 入口 **「eMMC 工具」**；删目录即移除，不改系统/不装服务）；源码 `apps/emmc-install/`（纯 C + SDL2 KMSDRM，无 Python）
- **主界面 3 选项**（十字键选择，A 进入 / B 退出）：
  1. **写入系统到 EMMC**：当前 TF Z4OS 全量写入内置 eMMC（标准布局 3.77GiB；eMMC 只需 ≥ 3776MiB，更大容量只写标准布局范围、GPT 备份表按实际容量重建、多余空间不分区）；整盘回读 memcmp + 回读 GPT 校验；**真机 23:16–23:24 写入 + 拔 TF 从 eMMC 冷启动成功**
  2. **备份 EMMC 系统到 ROM 卡**：**通用整盘 raw 镜像**，备份 eMMC 里的**原系统（任意系统/分区布局，不解析/不改 GPT）** → `/media/roms/EMMC-BACKUP/emmc-system.img` + `.info`（format v2: bytes/emmc_sectors/sha256/created）；tmp → 回读 SHA-256 → 元数据 → **全部通过才替换旧备份**；失败保留旧备份
  3. **还原备份系统**：先校验备份元数据/大小/**SHA-256**（不通过绝不写）→ 要求**当前 eMMC 容量与备份完全一致** → 整盘 raw 原样写回（不重建 GPT）→ `fsync`+`BLKFLSBUF` → **回读整盘 SHA-256 == 备份** → 成功
- **保护（重点）**：TF 身份/标准布局/源 GPT 主备 CRC+entries 校验（写入任务）；eMMC 未挂载/无 swap/holder/进程占用 + `O_RDWR|O_EXCL`；AC 三处检查 + 运行中监控告警；双确认 + **按住 A 1.5 秒**；单实例锁；sync + `FIFREEZE /data,/apps` + `/boot` remount ro（写入任务）；父子进程 `PR_SET_PDEATHSIG` + 全路径 thaw/remount rw + run.sh trap 兜底；真实 4MiB 分块进度 + >3s "设备仍在处理 I/O" 提示；失败/中止绝不报成功
- **实测（真机，均 PASS）**：写入+冷启动（COPY 331,980ms / VERIFY 72,827ms / `INSTALL_SUCCESS` / `switch_root -> /dev/mmcblk0p2`）；备份（00:05:26–00:14:55，COPY 445,824ms，sha `acdb4dd1…`，`BACKUP_SUCCESS`）；还原（00:18:41–00:28:06，备份 SHA 校验 104s，写 eMMC 338,263ms，`RESTORE_SUCCESS`，独立 `sha256sum /dev/mmcblk0` == 备份，GPT 4 分区不变）。完整日志/23 张预览：`apps/emmc-install/validation/`
- **限制**：备份单槽；还原要求 eMMC 容量与备份完全一致；镜像为 `/dev/mmcblk0` 用户区整盘，不含 `mmcblk0boot0/boot1` 硬件分区；备份大小 = eMMC 实际容量（大 eMMC 需 ROM 卡空间）；备份/还原须从 TF 启动（eMMC 离线）
- 生产二进制 md5 `8551f16a03770f3d7d710024a96609ab`（不含 `-DEMC_AUTO_TEST` 测试钩子）

### 音量键全局统一

- 新增 **`/apps/frontend/z4os-volkeyd`**（`frontend/z4os-volkeyd.c`）：全局音量键**唯一**处理者；读 `/dev/input/event2`（KEY_VOLUMEDOWN/UP=114/115），按住 400ms 后每 120ms ±5（不依赖 EV_REP；忽略 value==2 防双计）；写 `/data/config/volume`
- 前端 `input.c`：去掉音量键/连发；`vol_read()` 只观察 `/data/config/volume` → 同步 `set_volume`/`settings_save`/弹原 OSD；`vol_daemon_spawn()` 启动时拉起 daemon
- `z4run.c`：改观察 `/data/config/volume` → 弹自带 `vol_XX.png` OSD
- 独立模拟器（PPSSPP/Flycast/Ymir/Azahar/PS2…）与 Moonlight 串流：由 daemon 改 PipeWire sink → 音量键生效（不显示 OSD）
- `system/board/z4os/overlay/etc/systemd/system/z4os-volkeyd.service`：下次镜像可系统侧常驻（当前设备由前端拉起，实测 50→20 生效）

### 显示 / JSON 修复（测试反馈）

- **`aa_circle()` 走 `gcol()`**：软件亮度/伽马回退时圆点（首页分页点、机种色点、HUD 键位点）随全局变暗；`gfx_cache_reset()` 清 `circs`
- **JSON 严格 UTF-8**：`zu_json_escape()` 严格校验 UTF-8（非法 → U+FFFD）；`launch.c`/`apps_scan.c` 写 JSON 前 `utf8_display()` 把 GBK 路径转 UTF-8；单测 `test_util` 新增 GBK/混合/截断/超长/代理区/越界/合法 4 字节等用例

### DC/Saturn 退出黑屏修复

- 根因：DC/Saturn `run.sh` 在 cage 应用树里 `nohup pipewire-pulse &`，daemon 继承 cage primary-client 管道写端 → game 退出后 cage 永不退、前端不重启
- 修复：4 份 run.sh 起 pulse 改用**嵌套 `sh -c` 先关闭 fd>2 再 exec**（脱离应用树）；`kill_leftovers` 加 `/proc` 可读判断
- 验证：真机 DC「鸦-Karous」结束后 **cage 1.25s 退出 rc=0**、无残留；`pipewire-pulse` 仍存活、无 cage 管道；前端自动恢复 active

### 系统侧 V56：TF/eMMC 挂载跟随 root 设备（修复克隆后混合挂载）

- 背景：eMMC 装入 Z4OS 克隆后，TF 与 eMMC 的 label/UUID 相同 → fstab 的 `LABEL=Z4OS-APPS/DATA` 可能在 TF 启动时挂到 eMMC（`/apps`、`/data` 混挂）
- V56：`/etc/fstab` 去掉 `LABEL=BOOT/Z4OS-APPS/Z4OS-DATA` 三条；新增 systemd generator **`/usr/lib/systemd/system-generators/z4os-follow-root`**（按 `/proc/self/mountinfo` 根设备生成 boot/apps/data.mount 指向同盘 p1/p3/p4）；`90-selfcheck.sh` 加自检
- 验证：TF 启动 `/`=mmcblk1p2、/boot=p1、/apps=p3、/data=p4；拔 TF eMMC 启动 `/`=mmcblk0p2、/boot=p1、/apps=p3、/data=p4；`z4os-emmc-install --check` → READY；eMMC 仍为 v55 兜底快照（v56 仅 TF 根）
- 源码已同步进仓库（`system/board/z4os/overlay/...` + `system/build/90-selfcheck.sh`）；交付包 `z4os-system-20261213.tar.gz`（23:47，sha256 `f69be0e9…`）同版

### 升级方式

- 源码 / 完整版仓库：main 到 **`v0.3.3`**；Release 资产 `z4os-v0.3.3.tar.gz` / `z4os-v0.3.3.zip`
- 只升级现有设备：
  1. 替换 `/apps/frontend/z4os-ui`（md5 `4d57d48d9847ba9b1223e2b5480a70c3`，465,616B，0.3.3）
  2. `/apps/frontend/z4run` 应为 `cf24b59f15e5c1ad3b024e57634343a0`（185,544B，音量 OSD）；`/apps/frontend/z4os-volkeyd` 应为 `a3412256be0308cba691a6d86445f95c`（14,288B）
  3. 更新 `/apps/assets/legal/about.txt` → `Z4OS 0.3.3`；`systemctl restart z4os-frontend`
  4. eMMC 工具：ROM 卡 `APPS/Z4OS-EMMC-Install/`（md5 `8551f16a…`；已随 ROM 卡部署）
  5. 系统侧 V56：TF 根 v56（已刷；仓库源码含 fstab + generator）；eMMC 仍 v55 兜底快照（需要时插 TF 启动跑「eMMC 工具 → 写入系统到 EMMC」刷新）
- 版本号：`0.3.2 → 0.3.3`（关于页 / 系统信息 / 设置页 / about.txt / legal / manifest）
- 验证：`make dev` 零警告；`make test` + `SAN=1` 全过

---

## English

v0.3.3 (2026-12-20) — global volume keys, display/UTF-8 fixes, DC/Saturn exit fix, eMMC tool, and V56 mount fix:

- **eMMC tool (ROM card APPS `/media/roms/APPS/Z4OS-EMMC-Install`, entry "eMMC 工具")** — C + SDL2 KMSDRM, 3 main-menu options: (1) **Write system to eMMC**: clone TF Z4OS to eMMC (fixed 3776MiB layout; any eMMC ≥ 3776MiB supported, larger eMMC keeps extra space unpartitioned, GPT resized to actual eMMC), full read-back verify + GPT rebuild/verify; verified on device incl. cold boot from eMMC. (2) **Back up EMMC system to ROM card**: generic whole-disk raw image of the **original eMMC system (any OS/partition layout, no GPT parsing)** → `/media/roms/EMMC-BACKUP/emmc-system.img` + `.info` v2; temp file → SHA-256 read-back → metadata → atomically replace old backup only after success. (3) **Restore backup**: verify metadata/size/SHA-256 before writing; require eMMC capacity == backup sectors; raw whole-disk write (no repartitioning) → fsync/BLKFLSBUF → read-back full-disk SHA-256 == backup. Protections: AC checks + monitoring, hold-A 1.5s, lock, O_EXCL, freeze/thaw for write, SHA-256, failure never reported as success. Real-device tests PASS: write+cold boot (COPY 331,980ms / VERIFY 72,827ms), backup (COPY 445,824ms, sha `acdb4dd1…`), restore (write 338,263ms, `RESTORE_SUCCESS`, independent `sha256sum /dev/mmcblk0` == backup). Limits: single backup slot; restore requires identical capacity; excludes `mmcblk0boot0/1`; backup size = eMMC capacity; backup/restore must run from TF boot.
- **Global volume keys**: new `z4os-volkeyd` daemon (single reader of `/dev/input/event2`, hold-to-repeat 400ms/120ms ±5, writes `/data/config/volume`); frontend & z4run observe the file and show their OSD; independent emulators/streaming also get volume changes; systemd unit added.
- **Display/JSON fixes**: `aa_circle()` now maps through `gcol()` (software brightness/gamma); strict UTF-8 JSON escaping + GBK→UTF-8 display paths, invalid bytes → U+FFFD; new unit tests.
- **DC/Saturn exit black screen**: `pipewire-pulse` inherited cage primary-client pipe → cage never exited; fixed in 4 `run.sh` via nested `sh -c` closing fds >2 before exec; `kill_leftovers` /proc guard; verified cage exits in 1.25s, no leftovers.
- **System-side V56**: fstab drops `LABEL=BOOT/APPS/DATA`; new systemd generator `z4os-follow-root` generates boot/apps/data.mount for the disk hosting `/` → TF and eMMC boots both mount their own partitions; fixes mixed mounting after eMMC cloning; source synced into repo, delivery package `z4os-system-20261213.tar.gz` updated.
- **Upgrade**: tag `v0.3.3` / Release assets; device: replace `z4os-ui` (`4d57d48d…`, 465,616B), ensure `z4run` (`cf24b59f…`), `z4os-volkeyd` (`a3412256…`), update `about.txt` → 0.3.3, restart frontend; eMMC tool already on ROM card (`8551f16a…`); TF root v56, eMMC v55 fallback snapshot.
