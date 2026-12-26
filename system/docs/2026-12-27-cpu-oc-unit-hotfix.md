# v101 系统 hotfix：z4os-cpu-oc.service 去掉 ExecStop（CPU 档位不固化）

相对 main 462bf00（v0.4.0）。只改 1 个 system 文件：

| 文件 | 旧 md5 | 新 md5 |
|---|---|---|
| system/board/z4os/overlay/etc/systemd/system/z4os-cpu-oc.service | 702c92243f0fcb0df12b326238c80ddd | 504ab88904a1ce04ab5b4a8c43a7316c |

## 现象
前端设 CPU 模式 1.8GHz（settings cpu_mode:0 → `/data/logs/cpu-oc.log` `mode=saver max=1800000`，
`/data/config/cpu-mode=saver`、max=1800000、schedutil）→ 重启后 marker 变 `stock`、max=2016000、
boot 日志 “开机应用：标准档 2016 MHz”，UI 回 2.0。

## 根因
`z4os-cpu-oc.service` 原来有 `ExecStop=/usr/bin/z4os-cpu-oc off`。
脚本 `off` = `do_mode stock` → `write_mode stock` 会覆写 `/data/config/cpu-mode`。
关机/重启时 systemd 执行 ExecStop → 把用户保存的 `saver` 覆写为 `stock` → 下次 boot 读 stock。
证据：仅 `systemctl stop z4os-cpu-oc.service`（不改用户设置）→ marker 立刻 saver→stock、
max 1800→2016、cpu-oc.log 记 `mode=stock`。

## 修法（单文件）
删除 `ExecStop` 行（另加 3 行注释说明原因）。unit 停止/关机关不再写 marker、不改 CPU 设置；
档位以 `/data/config/cpu-mode` 为权威，在 boot 时由 `z4os-cpu-oc boot` 应用。
不再用 `off` 作 ExecStop（必要时可新增不写 marker 的非持久化 stop 子命令；本次直接删）。

## 改动 diff
```
@@ [Service]
+# 2026-12-27: no ExecStop. Previously ExecStop=z4os-cpu-oc off -> do_mode stock ->
+# write_mode stock, which overwrote the saved cpu-mode (saver) on every shutdown/reboot.
+# Stopping the unit must not persist a different user mode; boot applies the saved one.
 Type=oneshot
 RemainAfterExit=yes
 ExecStart=/usr/bin/z4os-cpu-oc boot
-ExecStop=/usr/bin/z4os-cpu-oc off
```

## 回归验证（真实重启）
- AIS .203（新 rootfs 8e1b1a5d）：设 saver → 重启 → `marker=saver`、`max=1800000`、`gov=schedutil`、
  boot 日志 “开机应用：省电档 1800 MHz” ✓
- AIS：设 stock → 重启 → `marker=stock`、`max=2016000`、“标准档 2016 MHz” ✓
- AIS：再设 saver → 重启 → saver ✓（最终 AIS 留 saver，符合用户设置 1.8；fan manual100 保留）
- NGP .156（新 rootfs 8e1b1a5d）：设 saver → 重启 → saver ✓；随后恢复它原来的 stock。
- 安装后 unit：`grep '^ExecStop'` 无、`systemctl show z4os-cpu-oc -p ExecStop` 空 ✓

## 构建物
- rootfs：旧 v0.4.0 `b634f9649eb3b7b4def855337a764e90` → 新 `8e1b1a5d7eb9a09f7005397ec977073d`（318,922,752 B）
- 新 clean raw：`out/z4os-20261227-v101.img` 3,959,422,976 B sha256
  `bb4a8edb63b8ea3c13f18c918dc50c405de0cef0611af99b79c21a2e2916a425`
  （p2 md5 == 新 rootfs ✓；DEFAULT z4os-pocket-ais；仅 wpa.conf.example；Image 1dd7c424 不变）
- 已推 AIS（00:48:16 重启）与 NGP（00:55:11 重启）。
- 这是 v0.4.0 后 system hotfix：不自动 bump/tag；若发补丁版按 v0.4.1。
