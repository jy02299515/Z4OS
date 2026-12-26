# v102 系统 hotfix：z4os-cpu-oc 切档与进游戏 governor 竞争（首次进游戏 CPU 跑不满）

相对 main 0d8f1f6。只改 1 个 system 文件：

| 文件 | 旧 md5 | 新 md5 |
|---|---|---|
| system/board/z4os/scripts/z4os-cpu-oc.sh | d4c5dd57e67100fa404af0b433bb0cd9 | 725a464709b0434a28e04b5c4ba3cb63 |

## 现象
用户：开机后**第一次**启动应用/游戏时 CPU 跑不满；退出再进就正常。

## 定位
- 日志时间线：01:04:37 开机 → 01:04:38 “开机应用：省电档 1800 MHz” → **01:04:55 `mode=stock max=2016000`**
  （用户把 CPU 设成 2.0：前端后台异步跑 `z4os-cpu-oc mode stock`）→ **同秒 `launch sys=ps2`**（第一个游戏）。
- `z4os-cpu-oc` do_mode stock 原序列：`oc_restore_uv` → `set_high_toggle 2016000`
  （set_max 1800 → sleep 1 → set_max 2016000）→ **`set_gov_auto`（写 schedutil）** → write_mode stock。
- 前端 `launch_game` → `cpu_boost_for_game()` → `cpu_set_gov("performance")`（4 个 scaling_governor）。
- **Race**：点 2.0 后立刻进游戏 → 后台 do_mode 末尾的 `set_gov_auto`(schedutil) 把 performance 覆盖回 schedutil
  → 第一次游戏在 schedutil 下（跑不满）。退出后前端重启（`cpu_boot_sync`→`z4os-cpu-oc boot`，boot 不改 governor）；
  再进游戏时没有 do_mode 在跑 → performance 保持 → 正常。
- 复现（修前 AIS）：`echo schedutil > scaling_governor` → 后台 `z4os-cpu-oc mode stock &` → sleep 0.2 →
  `echo performance > scaling_governor` → sleep 3 → **gov=schedutil, cur=1416000**（被覆盖）。
- 排除：do_boot 不改 governor；单独 schedutil→performance 测得 2011MHz 正常（不是老的“首切掉频”）。

## 修法（单文件）
`do_mode stock`：把 `set_gov_auto` 移到 `set_high_toggle` **之前**（先写 schedutil，再只做 max 1800→sleep1→2016）。
`do_mode saver`：`set_gov_auto` 移到 `set_max SAFE_MAX` **之前**。
→ do_mode 写完 governor 后只剩 set_max 操作，不再覆盖游戏里写的 performance；正常切档语义不变
（mode stock / saver 结束后仍 schedutil）。

## 验证（新 rootfs cb201a87…，AIS .203 + NGP .156）
- AIS 重启后 boot：marker=stock / gov=schedutil / max=2016000；复跑 race → 3s 后 **gov=performance / cur=2016000** ✓
- AIS 正常：mode stock → schedutil + 2016000；saver → schedutil + 1800000；back stock ✓
- NGP：同样 race → performance 保持 ✓；正常 stock → schedutil ✓
- 两机已推新 rootfs `cb201a87e6022c173f614616461a6546`（318,922,752B；sha256 `26346359…`）

## 构建物
- 新 clean raw：`out/z4os-20261227-v102.img` 3,959,422,976 B
  sha256 `1dfac94a6741af721a6cbb01914d466b24bb24d716bf37aa77f87d86139f480f`
  （p2 md5 == 新 rootfs ✓；DEFAULT z4os-pocket-ais；Image 1dd7c424 不变）
- 这是 v0.4.0 后 system hotfix（v101 之后再一 hotfix）：不自动 bump/tag；待用户确认补丁版。
