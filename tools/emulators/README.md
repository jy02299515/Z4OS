# tools/emulators — 通用模拟器 launch.sh 的 tracked canonical 源

- `launch.sh`：`/apps/emulators/launch.sh` 的 tracked 源（此前只在 apps ignored 载荷中）。
- 2026-12-25：Sway 栈下跳过旧 `z4splash`（写 `/dev/fb0`；会与 Sway 背景层重复、造成额外黑帧/闪）；仅 `Z4OS_STACK != sway`（KMS 回退等）仍铺帧。Sway 过渡由前端/`launch.sh` 的 `swaymsg output * bg splash fit` + `z4os-sway` wrapper 的配置背景负责。
- 同步：`cp tools/emulators/launch.sh apps/emulators/launch.sh`（payload 第 440 行已含 `apps/emulators/launch.sh`；无新增 payload 行）；部署到 `AIS/NGP` 的 `/apps/emulators/launch.sh`。
