# v103 hotfix：学 AURKNIX 的 2016 策略（stock 档 governor=performance）+ 去掉前端 cpu_boot_sync 重复 boot

相对 main e72de5c。改 2 个文件（1 system + 1 frontend 源码）：

| 文件 | 旧 md5 | 新 md5 |
|---|---|---|
| system/board/z4os/scripts/z4os-cpu-oc.sh | 725a464709b0434a28e04b5c4ba3cb63 | 8f02161782029ff3f5ca8acf45f35295 |
| frontend/src/app.c | a8e320d3b6c978c425d376ac23ed3275 | 23814c07c0b52dd4e7e81db473c3c8a3 |

重编前端：frontend/build-dev/z4os-ui 523,560 B md5 7e840eb94ead6910ec5825a1ccdc05f8（不进 repo 包；已部署到 AIS/NGP /apps/frontend/z4os-ui）。

## 背景：v102 之后“开机第一次进应用仍降频到 400 多”的实测根因
复现（AIS，v102）：stock 开机 → 采样器（cpuclk 20ms 每 220ms PMU 实测）→ 用前端
`Z4OS_AUTOLAUNCH_SYS=ps2`（临时 drop-in + restart frontend）走真实 launch_game。
- scaling_cur_freq=2016000 时 PMU 实测掉到 396 / 577 / 520 / 395 / 590 MHz（来回跳 = CPLL 锁不住）
- `/data/logs/cpu-oc.log`：`fallback want=2016000 ghz=0.573 -> 1800000` → scaling_max_freq 2016000→**1800000**
- 手动重启 frontend（退出游戏）后再跑 boot → verify 通过 → max 回 2016000（=“退出重进就好”）

链条：
1. 前端 `cpu_boot_sync()`（app.c:205）**每次前端启动**都后台再跑一次 `z4os-cpu-oc boot`。
2. stock 的 do_boot 做 `set_high_toggle`（max 1800 → sleep1 → 2016）+ `verify_or_fallback`
   （sleep1 → cpuclk300 实测；<1.2GHz → fallback max=1800000）。
3. 这次 boot 的 toggle 撞上第一次进游戏（cpu_boost 写 governor=performance + GPU/DDR 锁频）→
   2016 档 CPLL 锁不住 → verify 读 0.573 → **fallback 1800** → 这一局跑不满；
   退出后前端重启再 boot，verify 通过 → 恢复。
4. 与 AURKNIX 对照：AURKNIX `/usr/bin/autostart` 开机就 `performance`（+dmc performance），
   全程不切 schedutil，也没有 toggle/verify/档位这套 → 不会发生。
   （AURKNIX 2016 档 OPP=2016000000@1.15V/PVTM；我们 2016000063@1.2V 是故意为拉高实测频率改的，**保持 1.2V 不动**。）

## 修法（A+B）
- **A** `z4os-cpu-oc.sh`：
  - `do_mode stock`：governor 写 **performance**（原 schedutil；v102 的“先 governor 再 set_high_toggle”次序保留）
  - `do_boot` stock 分支（`*）`）：先 `set_gov_perf` 再 `set_high_toggle`（学 AURKNIX 开机即 performance）
  - saver 分支保持 schedutil。
- **B** `frontend/src/app.c`：删掉 `cpu_boot_sync();` 调用（不再每次前端启动重复跑 `z4os-cpu-oc boot`）；
  其后的 `cpu_status_load()` 仍然读状态。开机由 systemd `z4os-cpu-oc.service` 应用一次。

## 验证（v103）
- rootfs 5e84cebfac4984105710fb07597e185b（318,922,752 B；sha256 acc1f610…）；90-selfcheck 过。
- AIS .203 重启后：marker=stock、**gov=performance**、max=2016000、cpuclk 实测 2013 MHz ✓；新 UI 7e840eb9 已加载。
- AIS 重跑同一 autolaunch 复现（restart frontend + Z4OS_AUTOLAUNCH_SYS=ps2 → ps2 launch 01:44:17）：
  gov=performance / max=2016000 / cur=2016000；游戏运行中 cpuclk 1887/1952/1956 MHz；**cpu-oc.log 无 fallback** ✓
- NGP .156 同样：重启后 gov=performance、max=2016000、cpuclk 2081 MHz、新 UI 7e840eb9 ✓
- 已推 rootfs（AIS/NGP）+ 新 UI（/apps/frontend/z4os-ui，旧 fe3db5b3 备份为 z4os-ui.bak.pre-v103）。

## 构建物
- 新 clean raw：out/z4os-20261227-v103.img 3,959,422,976 B
  sha256 fa55666bdebf8063260d68c0c5dfa6f6608229904982a00173bd77425eddfae8（p2 md5 == rootfs ✓）
- v0.4.0 之后 hotfix 链：v101 → v102 → v103；未 bump/tag（v0.4.1 待用户确认）。
