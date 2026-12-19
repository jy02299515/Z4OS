# Z4OS 写入 eMMC — 验证记录（2026-12-19）

2026-12-19 23:16–23:24 已完成一次**真实写 eMMC + 拔 TF 冷启动验收并成功**（见下）；此前各项只读/模拟验证仍保留作为保护措施证据。

| 验证 | 结果 | 记录 |
|---|---|---|
| GPT 模块 host 测试（真实 TF GPT head/tail → 重建 eMMC GPT → 回读校验 + 负例） | PASS | `gpt-host-test.log` |
| 通用性：更大 eMMC 目标 59.5GiB（124,735,488 扇区，比源 TF 大）重建/回读；过小目标 7,000,000 扇区拒绝 | PASS / 正确拒绝；sgdisk 无问题 | `gpt-host-test.log` |
| `sgdisk -v` / `fdisk -l` 检查重建后的 eMMC GPT | No problems found；4 分区布局一致 | `gpt-host-test.log` |
| 保护原语真机：eMMC O_RDWR\|O_EXCL、BLKGETSIZE64、BLKROGET、BLKFLSBUF、FIFREEZE/FITHAW(/data,/apps)、/boot remount ro/rw | 全部成功 | `primitives-probe.txt` |
| 真机 `--check`（从 ROM 卡工具目录运行） | 结构全过；AC 30% Charging → RESULT=READY | `check-device.txt` |
| 真实 KMSDRM 冒烟（停前端 → run.sh → 渲染预检页一帧 → 自动退出 → 恢复前端） | rc=0、锁获取/释放、字体、输入(event3)、`/data/logs` 副本；截图非黑 | `kms-smoke.log`, `kms-preflight-live.png` |
| 界面全状态预览（软件渲染，与 KMS 同一 `render_model`） | 11 张：preflight-ok / **preflight-ok-large-emmc** / nopower / arming / writing / writing-stall / flushing-stall / verifying / failure / fatal / success | `01..10-*.png` + `01b-*.png` |
| 启动链只读核对 | initramfs `/init` 找根：mmcblk2p2→mmcblk1p2→**mmcblk0p2**；boot 分区候选含 **mmcblk0p1**；不依赖 TF 身份 | （见工作区文档） |

## 真机验收（2026-12-19 23:16–23:24）— PASS
- 实际运行工具写入 eMMC：`COPY_DONE` 331,980 ms、`VERIFY_DONE` 72,827 ms、`INSTALL_SUCCESS`、关机；完整日志 `acceptance-emmc-install.log`，摘要 `acceptance-summary.txt`。
- 拔 TF 系统卡冷启动成功：`/`=`mmcblk0p2`、/boot=p1、/apps=p3、/data=p4；`/boot/z4os-boot.log` `switch_root -> /dev/mmcblk0p2`；前端 active；ROM 卡仍在 `mmcblk2p1`。
- eMMC GPT 4 分区与源一致，磁盘 GUID 保留；从 eMMC 启动时 `--check` 正确拒绝（`check-from-emmc.txt`）。
- 备注：真实日志保存在 ROM 卡工具目录；验收后已复制到 eMMC `/data/logs/emmc-install.log`。

## 复现
```sh
# host GPT 测试（真实 TF GPT 头/尾 + 稀疏镜像；见工作区记录）
/tmp/emmc_gpt_test src.img dst.img 60698624 7733248
# 更大 eMMC（59.5GiB，比源大）
/tmp/emmc_gpt_test src.img dst_big.img 60698624 124735488

# 设备只读预检
Z4OS_EMMC_LOG=/tmp/emmc-check.log /media/roms/APPS/Z4OS-EMMC-Install/z4os-emmc-install --check

# 界面预览（软件渲染 BMP，无需 DRM）
Z4OS_EMMC_LOG=/tmp/emmc-prev.log /media/roms/APPS/Z4OS-EMMC-Install/z4os-emmc-install --preview /tmp/emmcprev

# 真实 KMS 一帧（需停前端；仅测试）
Z4OS_EMMC_SHOT=/tmp/kms.bmp sh /media/roms/APPS/Z4OS-EMMC-Install/run.sh
```


## 定位（2026-12-19 23:30 用户确认）
- **以后修改仍在 TF 卡；eMMC 仅作兜底快照**（当前 eMMC = 23:24 验收版；日常 TF 启动，仅验收/兜底才拔 TF 从 eMMC 启动）。
- **TF 后续修改不会自动同步 eMMC**；需要刷新兜底时插 TF 启动重跑本工具。成功页/README 已同步此定位；`10-success.png` 已更新。
