#!/bin/sh
# Z4OS: 按设备选择 AIC8800 驱动
#   Pocket AIS  : AIC8800D80 SDIO  -> aic8800_bsp + aic8800_fdrv
#   NGP45H      : AIC8800DC USB   -> aic_load_fw_usb + aic8800_fdrv_usb
# 两套模块导出符号重名，不能同时加载。
LOGF=/boot/z4os-wifimod.log
exec >>"$LOGF" 2>&1

echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) wifimod start ==="
model=$(cat /proc/device-tree/model 2>/dev/null | tr -d '\0')
compat=$(tr '\0' '\n' < /proc/device-tree/compatible 2>/dev/null | head -1)
echo "model=[$model] compatible=[$compat]"

sdio=0
if [ "${1:-}" = "nowait" ]; then
    ls /sys/bus/sdio/devices 2>/dev/null | grep -q . && sdio=1
else
    for i in 1 2 3 4 5 6 7 8 9 10; do
        if ls /sys/bus/sdio/devices 2>/dev/null | grep -q .; then sdio=1; break; fi
        sleep 1
    done
fi
echo "after wait: sdio=$sdio devices=[$(ls /sys/bus/sdio/devices 2>/dev/null | tr '\n' ' ')]"

case "$model" in
    *Pocket*) echo "model says Pocket -> SDIO"; sdio=1 ;;
esac

# XF55H / engineering sample: ZT9101 USB WiFi (350b:9101). The stock FW model
# string is generic "Rockchip RK3562 EVB1 LP4X V10 Board", so also match by
# USB id when the DTB model doesn't say XF55H.
zt=0
for d in /sys/bus/usb/devices/*; do
    [ -f "$d/idVendor" ] || continue
    if [ "$(cat "$d/idVendor" 2>/dev/null)" = "350b" ] && [ "$(cat "$d/idProduct" 2>/dev/null)" = "9101" ]; then zt=1; break; fi
done
case "$model" in
    *XF55H*) echo "model says XF55H -> ZT9101"; zt=1 ;;
esac
echo "zt9101 usb id present: $zt"

USB_DIR=/usr/lib/z4os/wifi-usb
SDIO_DIR=/usr/lib/z4os/wifi-sdio
if [ "$zt" = 1 ]; then
    echo "loading ZT9101: /usr/lib/z4os/wifi-zt9101/zt9101_ztopmac_usb.ko"
    insmod /usr/lib/z4os/wifi-zt9101/zt9101_ztopmac_usb.ko cfg=/lib/firmware/zt9101/wifi.cfg; echo "insmod zt9101 rc=$?"
elif [ "$sdio" = 1 ]; then
    echo "loading SDIO: $SDIO_DIR/aic8800_bsp.ko + aic8800_fdrv.ko (insmod)"
    insmod "$SDIO_DIR/aic8800_bsp.ko"; echo "insmod bsp rc=$?"
    insmod "$SDIO_DIR/aic8800_fdrv.ko"; echo "insmod fdrv rc=$?"
else
    echo "loading USB: $USB_DIR/aic_load_fw_usb.ko + aic8800_fdrv_usb.ko (insmod)"
    insmod "$USB_DIR/aic_load_fw_usb.ko"; echo "insmod load_fw_usb rc=$?"
    insmod "$USB_DIR/aic8800_fdrv_usb.ko"; echo "insmod fdrv_usb rc=$?"
fi
echo "net: $(ls /sys/class/net 2>/dev/null | tr '\n' ' ')"
lsmod | grep -iE 'aic|zt9101|rocknix' | head -10
echo "=== end ==="
exit 0