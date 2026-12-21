# Z4OS eMMC 工具（写入 / 备份 / 还原）— 验证记录（2026-12-19 ~ 2026-12-20）

- 2026-12-19 23:16–23:24：**真实写 eMMC + 拔 TF 冷启动验收成功**（见下）
- 2026-12-20 00:05–00:14：**真实备份 EMMC 整盘到 ROM 卡成功**（v3 通用整盘镜像）
- 2026-12-20 00:18–00:28：**真实还原备份到 eMMC 验收成功**（整盘 SHA-256 校验；见下）
- 2026-12-19 23:50：系统侧 v56 修复（apps/data 跟随 root 设备）后复核挂载/`--check` READY。

> v3（2026-12-20）新增：主界面 3 选项（写入系统到 eMMC / 备份 EMMC 系统到 ROM 卡 / 还原备份系统）；备份/还原为**通用整盘镜像**（任意原 EMMC 系统/分区布局，不解析/不改 GPT）；新增 `emmc_sha256.c/h`。

| 验证 | 结果 | 记录 |
|---|---|---|
| GPT 模块 host 测试（真实 TF GPT head/tail → 重建 eMMC GPT → 回读校验 + 负例） | PASS | `gpt-host-test.log` |
| 通用性：更大 eMMC 目标 59.5GiB（124,735,488 扇区，比源 TF 大）重建/回读；过小目标 7,000,000 扇区拒绝 | PASS / 正确拒绝；sgdisk 无问题 | `gpt-host-test.log` |
| `sgdisk -v` / `fdisk -l` 检查重建后的 eMMC GPT | No problems found；4 分区布局一致 | `gpt-host-test.log` |
| 保护原语真机：eMMC O_RDWR\|O_EXCL、BLKGETSIZE64、BLKROGET、BLKFLSBUF、FIFREEZE/FITHAW(/data,/apps)、/boot remount ro/rw | 全部成功 | `primitives-probe.txt` |
| 真机 `--check`（从 ROM 卡工具目录运行） | 结构全过；AC 30% Charging → RESULT=READY | `check-device.txt` |
| 真实 KMSDRM 冒烟（停前端 → run.sh → 渲染预检页一帧 → 自动退出 → 恢复前端） | rc=0、锁获取/释放、字体、输入(event3)、`/data/logs` 副本；截图非黑 | `kms-smoke.log`, `kms-preflight-live.png` |
| SHA-256 host 单元测试（空串 / abc / 长向量 / 1M 个 a） | `test_sha256: OK` | `sha256-host-test.log` |
| 界面全状态预览（软件渲染，与 KMS 同一 `render_model`） | **23 张**：00-menu（有/无备份）、install 10 张 + large-emmc、11 备份确认（3.69GiB/8G 示例）、12 还原确认、13-14 备份运行/成功、15-16 还原运行/成功、17-18 备份/还原失败、19 无备份致命 | `00..19-*.png` | `01..10-*.png` + `01b-*.png` |
| 启动链只读核对 | initramfs `/init` 找根：mmcblk2p2→mmcblk1p2→**mmcblk0p2**；boot 分区候选含 **mmcblk0p1**；不依赖 TF 身份 | （见工作区文档） |

## 真机验收（2026-12-19 23:16–23:24）— PASS
- 实际运行工具写入 eMMC：`COPY_DONE` 331,980 ms、`VERIFY_DONE` 72,827 ms、`INSTALL_SUCCESS`、关机；完整日志 `acceptance-emmc-install.log`，摘要 `acceptance-summary.txt`。
- 拔 TF 系统卡冷启动成功：`/`=`mmcblk0p2`、/boot=p1、/apps=p3、/data=p4；`/boot/z4os-boot.log` `switch_root -> /dev/mmcblk0p2`；前端 active；ROM 卡仍在 `mmcblk2p1`。
- eMMC GPT 4 分区与源一致，磁盘 GUID 保留；从 eMMC 启动时 `--check` 正确拒绝（`check-from-emmc.txt`）。
- 备注：真实日志保存在 ROM 卡工具目录；验收后已复制到 eMMC `/data/logs/emmc-install.log`。

## v3 新增验证（2026-12-20）

| 验证 | 结果 | 记录 |
|---|---|---|
| 真实备份（TF 启动、eMMC 离线；整盘 3,959,422,976 字节 → ROM 卡；回读 SHA-256；写元数据；替换旧备份） | **PASS**：`BACKUP_SUCCESS` 00:14:54；COPY_DONE 445,824ms；`UI exit code=0`；镜像/元数据已落盘 | `backup-test.log`, `backup-test-summary.txt` |
| 真实还原（同一份备份；先校验备份 SHA-256，再整盘写 eMMC，回读 SHA-256；容量必须一致；不重建 GPT） | **PASS**：`RESTORE_SUCCESS` 00:28:06；写入 338,263ms；独立复核 `sha256sum /dev/mmcblk0`==备份 SHA；GPT 4 分区不变；`UI exit code=0`；前端恢复 | `restore-test.log`, `restore-test-summary.txt` |

**还原实测摘要**：00:18:41 开始 → 00:20:25 备份 SHA-256 校验通过（104s）→ 写 eMMC 338,263ms（5m38s）→ 回读校验 → 00:28:06 `RESTORE_SUCCESS`、`UI exit code=0`；独立 `sha256sum /dev/mmcblk0` = `acdb4dd1…` == 备份元数据；GPT 4 分区不变；备份文件完好；前端恢复（`frontend=active`）。完整日志 `restore-test.log`（1186 行）、摘要 `restore-test-summary.txt`。还原为整盘 raw 写回（任意原系统；要求容量一致；不重建 GPT）；本次写回的与当前 eMMC 同一份 v55 快照，内容未变；未重复拔 TF 冷启动（已于 12-19 23:24 验证）。

**备份实测摘要**：/media/roms/EMMC-BACKUP/emmc-system.img（3,959,422,976 字节）+ emmc-system.info（format=z4os-emmc-backup-v2, emmc_sectors=7733248, sha256=acdb4dd1…, created=2026-12-20 00:14:54）。备份为通用整盘镜像：不解析 GPT、不限定 Z4OS；本机当前 eMMC 内容为 v55 Z4OS 快照。

> 测试用构建：`-DEMC_AUTO_TEST`（`Z4OS_EMMC_AUTO_TASK=backup|restore` 自动走完菜单/确认/上膛，仅用于无人值守实测；**ROM 卡上的生产二进制不含该钩子**）。备份测试期间前端让出给工具，测试脚本 SSH 收尾延迟约 60s 后前端已恢复（`frontend=active`）；非工具/系统故障。

## 复现
```sh
# host GPT 测试（真实 TF GPT 头/尾 + 稀疏镜像；见工作区记录）
/tmp/emmc_gpt_test src.img dst.img 60698624 7733248
# 更大 eMMC（59.5GiB，比源大）
/tmp/emmc_gpt_test src.img dst_big.img 60698624 124735488

# 设备只读预检
Z4OS_EMMC_LOG=/tmp/emmc-check.log /media/roms/APPS/Z4OS-EMMC-Install/z4os-emmc-install --check

# 界面预览（软件渲染 BMP，无需 DRM；v3 共 23 张）
Z4OS_EMMC_LOG=/tmp/emmc-prev.log /media/roms/APPS/Z4OS-EMMC-Install/z4os-emmc-install --preview /tmp/emmcprev

# SHA-256 host 测试
/home/jy022/emmc_sha256_test   # 源码：src/emmc_sha256_test.c

# 真实 KMS 一帧（需停前端；仅测试）
Z4OS_EMMC_SHOT=/tmp/kms.bmp sh /media/roms/APPS/Z4OS-EMMC-Install/run.sh
```


## 定位（2026-12-19 23:30 用户确认）
- **以后修改仍在 TF 卡；eMMC 仅作兜底快照**（当前 eMMC = 23:24 验收版；日常 TF 启动，仅验收/兜底才拔 TF 从 eMMC 启动）。
- **TF 后续修改不会自动同步 eMMC**；需要刷新兜底时插 TF 启动重跑本工具。成功页/README 已同步此定位；`10-success.png` 已更新。

## 2026-12-20 00:38 主菜单文案简化（用户反馈）
- 去掉主菜单标题下说明（不再写「TF 为日常系统，eMMC 作为兜底快照」——有些用户就是想刷到 eMMC 用）。
- ①「写入系统到 EMMC」描述去掉「作为兜底快照」：改为「把当前 TF 系统写入 eMMC（全量写入 + 整盘校验）」。
- 底部 B 按钮「返回前端」→「退出」（与 A「进入」呼应）；提示行同步；右上角统一「Z4OS · eMMC 工具」。
- 23 张预览已更新（`00-menu.png` 等）；二进制 md5 `8551f16a03770f3d7d710024a96609ab`。


## 2026-12-22 V67 / 多机型兼容（未发版，main）
- **V67 TF 紧凑 GPT**：TF 卡 60,698,624 扇区，但 GPT 只描述 3.77GiB（backup_lba=7,733,247、last_usable=7,733,214、disk GUID `85e6a86b…`；卡尾旧备份 GPT 是残留、不读）。工具源 GPT 校验先按整卡布局，失败再按 3.77GiB 布局校验 → 两种都支持；克隆/回读固定 3.77GiB。
  - 真机 `--check`：`PREFLIGHT: source TF uses compact 3.77GiB GPT layout ...` → 源/分区/目标全过；当前 AC 未接 → `RESULT=NEED_POWER`（`check-v67-layout.txt`）
  - host：紧凑源 GPT → 3.77GiB / 59.5GiB 目标均 `GPT_TEST_PASS` + `sgdisk -v` 无问题（`gpt-host-test.log`）
- **多机型输入路径**：`z4run`、eMMC 工具、`z4os-volkeyd` 改为读 `/run/z4os/platform.json` 的 `input.gamepad/volume`（保留原 event3/event2 兜底）；`run_azahar.sh`/`run_ymir.sh`/`apps/emulators/{3ds,saturn-ymir}/run.sh` 的 `z4vmouse -d` 改为 platform.json `gamepad`。`z4os-ui` 无需改动（本就读 platform.json；返回键走 SDL SDLK_ESCAPE → go_back，L2/R2 归一化后为 312/313）。
- 新二进制（未发版）：`z4run` md5 `ec2e25d71a1fd0a340c01bcc50851a2d`（185,584B）；`z4os-volkeyd` `98584780b99e615e3940aaecbd253346`（18,576B）；eMMC 工具 `46e6740dc10e1d78cbdef490edaee3c0`（116,136B）；`z4os-ui` 不变 `4d57d48d…`。
- 测试：`make test` + `SAN=1` 全过；V67 设备 NGP45H 上 volkeyd 日志 `dev=/dev/input/event2 (platform.json=yes)`；launcher parser 实测 `Z4PAD=[/dev/input/event3]`。
