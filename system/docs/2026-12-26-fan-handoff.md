# Z4OS v100 系统交接：AIS 风扇 PWM 驱动 + z4os-fan 接口（相对 main e0a60b8）

4 个 repo(system) 文件 + 2 个源头补丁（内核 pwm-fan.c、DTS cooling-levels）。

## 文件 md5
| 文件 | md5 |
|---|---|
| system/board/z4os/kernel/z4os.config | b710c9276de2d28514f9ee6754643a96 |
| system/build/61-rootfs-inject.sh | c41b66bb017682f96d7e4e809e154c91 |
| system/board/z4os/overlay/etc/systemd/system/z4os-fan.service | de9753b94d7d526b9861a0c5bac70fd4 |
| system/board/z4os/scripts/z4os-fan.sh | fef35abb559ea614312970f77b86025b |
| system/board/z4os/kernel/patches/0002-pwm-fan-control.patch | 6a491a9a219f44379ecf866d2978a308 |
| system/board/z4os/kernel/patches/0003-ais-fan-cooling-levels-200.patch | 3b831017f59a269996610d9e99263984 |

## 1) CONFIG_SENSORS_PWM_FAN=y（board kernel fragment）
AIS 的 DTS 本来就有 pwm-fan 节点（pwm4 20kHz、fan_vcc GPIO3_B0、cooling-levels 6 档、
rockchip,temp-trips 50/55/60/65/70°C）。之前 CONFIG_SENSORS_PWM_FAN 未开 → 设备 waiting_for_supplier，
没有 hwmon。打开后 AIS 出现 hwmon pwmfan：pwm1、pwm1_enable、fan1_input。
其它机型（NGP/XF）DTB 没有 pwm-fan 节点 → 无设备、无 hwmon。

## 2) 内核补丁 drivers/hwmon/pwm-fan.c（见 system/board/z4os/kernel/patches/0002-pwm-fan-control.patch）
- thermal notifier 只在 pwm1_enable==2 (pwm_enable_reg_enable) 时驱动；手动(1)/关(0) 不被覆盖。
- probe 默认 enable_mode = 2（auto）。
- probe 初始 set_pwm(ctx, 0) 而不是 MAX_PWM(255)：消除开机时风扇“轰”一下满速。
- 语义：pwm1_enable 0=off(pwm1=0 且 fan-vcc 断)，1=manual(用 pwm1 的值)，2=auto（DTS temp-trips）。

## 3) DTS cooling-levels：末档 255 → 200
cooling-levels = <0 50 100 150 200 200>（temp-trips 不变 50000→1 … 70000→5）。
用户实测 255 满速太吵，200 可接受。改了两处：src/kernel/.../rk3562-pocket-ais.dts 与
src/dts/.../rk3562-pocket-ais.dts（见 system/board/z4os/kernel/patches/0003-ais-fan-cooling-levels-200.patch，
此补丁按 src/dts 仓库路径生成；src/kernel 里的同名 dts 是未跟踪文件，同样把该行 255→200）。
自动表效果：<50°C 停，50→50，55→100，60→150，65→200，70→200。

## 4) z4os-fan（前端调用）
```
z4os-fan status                 # 一行 JSON
z4os-fan mode auto|off|manual <0-200>
z4os-fan boot                   # systemd 用，读 /data/config/fan_mode
```
- status: {"present":true,"mode":"auto","enable":2,"pwm1":0,"max":200,"temp_mc":41176}
  无 pwmfan 机型: {"present":false}；mode 命令退 2。
- 持久化 /data/config/fan_mode = auto | off | manual N；z4os-fan.service 开机 apply。
- auto 先按当前温度套一次 DTS 表（脚本内镜像），之后内核 notifier 接管。
- service: oneshot, ExecStart=/usr/bin/z4os-fan boot, ConditionPathExists=/sys/devices/platform/pwm-fan,
  After=local-fs.target, Before=z4os-frontend.service, WantedBy=multi-user.target。
- 61-rootfs-inject.sh：no-.sh 软链名单加 z4os-fan；wants 加 z4os-fan.service。

## 验证（AIS .203）
- Image md5 1dd7c424…（CONFIG_SENSORS_PWM_FAN=y + pwm-fan.c 补丁）；dtb e27a5379…（cooling-levels 200）。
- rootfs 7dfacd67… 已推 AIS，重启后：/usr/bin/z4os-fan -> z4os-fan.sh、z4os-fan.service active、
  status auto/enable2/pwm1=0（41°C）。
- manual 100 保持 5s 仍 100；manual 200 ok；300 被拒 rc2；off → enable0/pwm1=0；auto ✓；
  manual 150 + sync + 重启 → 开机恢复 manual/1/150 ✓（最后恢复 auto）。
- NGP .157 当前离线（不是换 IP）；其 DTB 无 pwm-fan，上线后预期无“风扇”UI 分类（前端已模拟）。
- 注意：sysrq 重启前要 sync，否则刚写的 /data/config/fan_mode 会丢。
