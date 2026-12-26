# v104 hotfix：AIS 超频档（OC 1.3V）按 DTB 能力开放 + flock 串行化 + caller 日志

相对 main b759aca。**system 2 个文件**（前端 v104 UI 由前端侧单独提交，不在本包）：

| 文件 | 旧 md5 | 新 md5 |
|---|---|---|
| system/board/z4os/scripts/z4os-cpu-oc.sh | 8f02161782029ff3f5ca8acf45f35295 | 2625afd301356bd1c582421298d3c014 |
| system/board/z4os/scripts/z4os-platform.sh | 71a3d81d04c022a6a62585b07a847bb1 | 27999f3900bcecacfa086e056168c962 |

## 改动
1. **超频档可用性跟 DTB 走**（不再只看 /etc/z4os/oc-available）：
   - `z4os-cpu-oc.sh`：`oc_available() { [ -f "$OC_AVAILABLE_FILE" ] || [ -d /sys/devices/platform/pwm-fan ]; }`
   - `z4os-platform.sh`：`CPU_OC_AVAILABLE` 同样 `|| [ -d /sys/devices/platform/pwm-fan ]` → platform.json `cpu.oc_available` 布尔
   - AIS 的 DTB 有 pwm-fan（有风扇）→ oc_available=true → 可 `z4os-cpu-oc mode oc`；
     NGP45H / XF55H 无 pwm-fan 节点 → false，`mode oc` 返回 rc=1「本机未开放超频档」，marker 不变。
2. **flock 串行化**：前端 `cpu_mode_apply` 用 `( … ) &` 异步；快速连切三档时多个
   `z4os-cpu-oc mode` 会并行、各 set_gov_* 互相覆盖 → 出现过 marker=oc 但 gov=schedutil。
   脚本顶部（set -u 后）加：`exec 9>/run/z4os/cpu-oc.lock; flock 9` → 排队执行、后到者最后生效。
3. **日志加 caller**：`cpu-oc.log` 的 mode 行加 `caller=<comm> ppid=<ppid>`，以后异常切档可定位来源。

## OC 是什么（1.3V）
- `z4os-cpu-oc mode oc`：set_gov_perf → set_high_toggle(1800→2016) → verify → `insmod z4os-cpu-ocvol.ko uv=1300000`
  （OPP 2016000063 的电压抬到 1.3V，AVS 把实际频率拉到 ~2.1GHz+）。
- 实测：vdd_cpu **1300mV**、cpuclk **2146–2153MHz**（单/轻载 ~2100）、gov=performance、marker=oc。
- 重启：boot 时 do_boot oc 分支 → “开机应用：超频档 2016 MHz”，marker=oc / vdd 1300 保持（新 v104 UI 不再强制落回）。
- 回退：`z4os-cpu-oc mode stock`（2.0，卸载 ocvol、vdd 1200）或 `mode saver`（1.8）；或把 marker 改回 stock 重启。

## 热压实测（AIS，OC 1.3V，2026-12-27 02:15~02:26，插电充电）
| 负载 | 风扇 | 温度 | PWM | 实测频率 | 限频 |
|---|---|---|---|---|---|
| 单核 yes 180s（≈游戏负载） | auto | 47→56→**62.8°C 稳态** | 100→150 | **~2100MHz**（2076–2126） | **无**（cooling state 0） |
| 4 核 yes 180s | auto | 41→最高 **78.7°C** | →200（~76°C 才到顶） | 到 ~75°C 后掉 | **thermal trip** |
| 4 核 yes 180s | manual 200（从头满） | 51→**77–80°C** | 200 恒定 | 900–1900 抖 | **thermal trip 反复**（cd 0↔1） |

## Known limits / 风险
- **4 核满载 1.3V，风扇 200 拉满也压不住**：`thermal_zone0 trip0=75000 (passive)` — 到 75°C 后
  `cpufreq-cpu0` cooling 生效，`scaling_max` 在 1800↔2016 抖（vdd 1300↔1075 也在跳）。fan auto 到 76°C 才到 200，manual200 恒定也一样 → 4 核满载无法长期保持 2.1GHz+。
- **单核/游戏负载 OK**（62.8°C、pwm150、~2100MHz、无限频）→ OC 按“游戏日常负载”可用；4 核
  持续满载（转码/编译）会撞 75°C 限频，属已知上界。
- 1.3V 高于 stock 1.2V：抬压提频（AVS 拉高实测频率）有寿命/温度风险；会卸载回 1200mV 正常。
- **低电量**：用户明确不再做 CPU 低电自动降档/提示（原 .disabled 的 z4os-cpu-guard 保留不动；低电量已有 LED 灯提示）。
  本轮热压时出现过 battery 21% 时 saver×2→stock×2 的未知来源切换，已确认不是系统脚本（后经用户确认是 UI 按键
  在切档），**非低电策略**；已加 caller 日志以后定位。

## 构建物
- rootfs：`57c792bca0add77057f49f376dbf551c`（318,926,848 B；sha256 `d35133c6…`）
- 新 clean raw：`out/z4os-20261227-v104.img` 3,959,422,976 B sha256
  `a79255de37c0080ac1942ccf77876568a2e8af8d195dd2947c61358d2fd9f35f`（p2 md5==rootfs ✓；DEFAULT z4os-pocket-ais）
- 设备：**AIS** `.203` 已推 rootfs 57c792bc（02:31:47 重启）→ 验证 OC 重启保持（marker=oc、gov=performance、vdd1300）；
  **NGP** `.156`：卡插 PC 直接写 p2（md5 读回一致）→ 从 TF `/dev/mmcblk1p2` 启动 v104，oc_available=false、mode oc rc=1。
  （插曲：NGP TF 曾被半写 → 回退从 eMMC 老 rootfs 启动，造成“前端回归”假象；已用 PC 写卡修复。）
- 前端 v104 UI（`70483477…`，三档/oc_available 读取）由前端侧提交与部署；不在本 system 包内。
- v0.4.0 之后 hotfix 链 v101→v104；未 bump/tag/Release，v0.4.1 待用户确认。
