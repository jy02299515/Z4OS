# Z4OS v0.3.9 后系统侧交接（相对 main ad92727d）

两组修复，共 4 个文件：
- 摇杆统一死区（z4os-inputnorm.c）
- 充电判据修复（z4os-status.sh / z4os-platform.sh / z4os-power.sh）

## 文件 md5
| 文件 | md5 |
|---|---|
| system/board/z4os/src/z4os-inputnorm.c | 94fa66d8b0a4fe96162f220e45c6c344 |
| system/board/z4os/scripts/z4os-status.sh | 3d337e5ab49f5ed6c5cefe3f530d5695 |
| system/board/z4os/scripts/z4os-platform.sh | 71a3d81d04c022a6a62585b07a847bb1 |
| system/board/z4os/scripts/z4os-power.sh | bb8f32c1975bd4dc6d874caa430ed0ee |

## 1) 摇杆统一死区（z4os-inputnorm.c）
- 动机：用户反馈“游戏也会飘”。之前 12-23 的 ±100 死区只在 z4os-idle 的“活动检测”里（不改变事件值），输入路径没有死区。
- 现状：NGP45H 直出 rocknix-joypad，driver 已有 adc_deadzone=0xd8 (216) / button-adc-scale=2 → max 1800 → 12% 径向死区。
  AIS 用 z4os-inputnorm 归一化到 ±1800，没有死区。
- 实现（AIS，z4os-inputnorm.c）：
  - CANON_ABS_DEADZONE 216（1800 的 12%，对齐 NGP driver）
  - X/Y、RX/RY 成对做 scaled radial：mag<=216 → 0；否则 value *= (mag-216)/mag（按 driver 公式），最后 clamp 到 ±1800
  - 只在值变化时 emit（居中噪声不再产生事件）；按键/扳机逻辑不变
  - 用自写 canon_isqrt（不引 -lm）
- 验证 AIS：居中 3 秒 0 ABS 事件；摇杆移动有值，最大 ±1800 内；
  rootfs 64b9ea076306300c1376ab9f7f697569 已推 AIS（15:22:08）与 NGP（15:25:21）；inputnorm md5 344da836…（out/tools/z4os-inputnorm）。
- NGP 不需要改（driver 自带 216）。

## 2) 充电判据修复（NGP 未充电却报 charging:true）
- 根因（用户/前端实测）：NGP 未充电时 battery/status=Charging、ac/online=1（stale），但 current_now=-498000（放电）与 usb/online=0 是对的。
  重启后 status=Discharging、ac=0 恢复正常 → 是运行时 stale（rk817 power_supply 属性），用户态判据必须改。
- 三个脚本改成同一逻辑：
  - current_now > 0 → 充电；< 0 → 不充电；
  - =0 或读不到 → 回退 battery/status 的 Charging|Full；
  - 不再用 ac/online 作为充电依据。
  - z4os-status.sh → JSON battery.charging
  - z4os-platform.sh → /run/z4os/platform.json battery_state.charging
  - z4os-power.sh charging()（红灯/充电态判断）
- 验证：AIS 充电中（current_now +1388000）→ z4os-status charging:true、platform.json charging:true ✓
  NGP 重启后（current_now -507000, status Discharging）→ z4os-status charging:false、platform.json charging:false ✓

## 设备 / 验证状态
- rootfs 64b9ea076306300c1376ab9f7f697569（v0.3.9 v98 之后 + 以上 4 文件）已推 AIS / NGP 均重启验证。
- XF55H 未动。
- 未解决：rk817 的 status/ac stale 根因（驱动侧）——本次只把用户态判据改为可信的 current_now 符号。
- 备注：NGP 用 dropbear；多会话/高频 ssh 重试会占满未认证连接槽导致 preauth reset（我们踩过，暂停几分钟即恢复）。
