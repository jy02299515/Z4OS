# 硬件说明（RK3562 掌机）

## SoC

| 项 | 值 |
|---|---|
| 型号 | Rockchip **RK3562**（4×Cortex-A53，22nm） |
| GPU | **Mali-G52**（Bifrost，g29p1 用户态驱动） |
| NPU | **1 TOPS INT8**（DTB 里默认 `status = "disabled"`，见 `NPU能力备忘`） |
| 内存 | 2GB LPDDR4X（另有 2GB 版本机型） |
| 存储 | 4GB eMMC + 双 TF 槽（TF1 系统卡 / TF2 ROM 卡） |

## 显示

| 项 | 值 |
|---|---|
| 面板 | MIPI-DSI，**1024×768 @ 60Hz** |
| 像素时钟 | 61,043,008 Hz（htotal 1274 × vtotal 800） |
| 时序 | hfp 90 / hsync 80 / hbp 80；vfp 16 / vsync 8 / vbp 8 |
| DSI | 4 lane，`dsi,flags = 0xa03`，RGB888 |

## 电源

| 器件 | 说明 |
|---|---|
| PMIC | **RK817**（I2C-0 0x20），含 codec / RTC / 充电 |
| CPU 供电 | `vdd_cpu`（DCDC_REG2，0.5~1.35V 可调） |
| GPU 供电 | `vdd_gpu`（0.8~1.1V） |
| SD IO | `vccio_sd`（LDO_REG5；**需放开 1.8V 才能跑 UHS**） |

## 无线

| 项 | 值 |
|---|---|
| WiFi/BT | **AIC8800DC**（USB 接口，2.4GHz，BLE） |
| 驱动 | `aic8800_fdrv_usb`（源码树 `src/aic8800`） |
| 用户态 | `z4wifi` 命令（connect/scan/off/on/apply） |

## 输入与其它

- 手柄：`rocknix-joypad`（内核驱动，ADC + GPIO 组合）
- 音量键：ADC 按键
- 电池：`/sys/class/power_supply/battery`（RK817 fuel gauge）
- 震动：GPIO 马达
- 摇杆灯：8 颗 WS2812，SPI0（`/dev/spidev0.0`，8MHz）→ `z4os-rgb`（用户态 spidev，无内核驱动；off/rainbow/breath/static、bright、status）
- 电源灯：`power:blue` 开机提示（heartbeat 闪 3 下后常亮）；`power:red` 充电中/Full 或低电量 ≤10% 亮（udev 事件驱动 + guard 10s 兜底）
- 音频：RK817 codec + PipeWire 1.2.8；单扬声器；`z4os-audio set mono|stereo`（mono=filter-chain 下混 FL+FR→MONO）

## 热设计

| 项 | 值 |
|---|---|
| 温度传感器 | `soc-thermal`（thermal_zone0） |
| passive trip | **75°C**（到点后 GPU/CPU 降频），85°C 第二级 |
| 四核满载 | 76~79°C（1.2V 下），撞 75°C 会降频 |
| 超频（1.3V） | 本机不稳（撞墙），已在系统侧关闭（`/etc/z4os/oc-available` 门禁） |

## 存储接口

| 控制器 | 设备 | 说明 |
|---|---|---|
| `mmc@ff870000` | eMMC | 8bit HS200 |
| `mmc@ff880000` | TF1（系统卡） | 4bit，UHS SDR104 可用（需 vccio_sd 1.8V） |
| `mmc@ff890000` | TF2（ROM 卡） | 4bit，同上 |

> 两槽共用 `vccio_sd`，开 UHS 必须**两槽同时**开，否则一张卡失效。
