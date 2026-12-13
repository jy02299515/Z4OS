# AIC8800 USB Wi-Fi 驱动（NGP45H 用）

## 来源

- 仓库：<https://github.com/AveyondFly/aic8800-usb>
- 版本：`b6ba4cbacf9657caecce26c2426880c5bb485266`（ROCKNIX 同款）
- 许可证：GPL
- 产物：`aic8800_fdrv_usb.ko`（2.8MB）+ `aic_load_fw_usb.ko`（500KB）+ 固件 `aic8800DC/`

## 在 6.1 上编译需要改两行

驱动自带版本条件编译，但 6.1 落进了参数个数不匹配的分支（6.2~6.8 的 4/6 参数版本）：

| 文件 | 行 | 改动 |
|---|---:|---|
| `aic8800_fdrv/rwnx_main.c` | 1100 | `KERNEL_VERSION(6, 9, 0)` → `KERNEL_VERSION(6, 1, 0)` |
| `aic8800_fdrv/rwnx_main.c` | 5069 | 同上 |

改完这两行，6.1 就会命中 3 参数 / 5 参数的正确分支。

## 构建

```bash
W=~/z4os/build-ext/aic8800/aic8800-usb-b6ba4cba...
cd "$W"
make -C ~/z4os/src/kernel ARCH=arm64 \
     CROSS_COMPILE=aarch64-linux-gnu- M="$W" modules
```

产物：
- `aic8800_fdrv/aic8800_fdrv_usb.ko`
- `aic_load_fw/aic_load_fw_usb.ko`

## 运行时依赖

- 固件放到 `/lib/firmware/aic8800DC/`（包内 `aic8800DC/` 整个目录）
- `modprobe` 顺序：先 `aic_load_fw_usb`，再 `aic8800_fdrv_usb`
- 设备 ID：`a69c:88dc`（USB）

## 状态

- ✅ 6.1.172 编译通过（vermagic 匹配）
- ❌ 未上机验证（等 TF 卡）

## 备注

XF550 用的是另一颗芯片（ZTopInc ZT9101），对应包是 `linux-drivers/usb-wifi-zt9101`（含固件与补丁），不在本次范围内。
