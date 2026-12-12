#!/bin/sh
# Z4OS USB gadget 配置（configfs）+ 全过程日志
#
# 用法：usb-gadget.sh [rndis|ecm|acm]
# 日志：/boot/z4os-gadget.log（无 boot 分区时写 /dev/kmsg）
set -e

MODE="${1:-rndis}"
G=/sys/kernel/config/usb_gadget/z4os
IP_ADDR="${USB_GADGET_IP:-192.168.42.1}"

# ── 日志：优先写 boot 分区 ────────────────────────────────
if ! mountpoint -q /boot 2>/dev/null; then
    mkdir -p /boot
    for d in /dev/mmcblk2p1 /dev/mmcblk1p1 /dev/mmcblk0p1; do
        [ -b "$d" ] || continue
        mount -t vfat -o rw "$d" /boot 2>/dev/null || continue
        [ -f /boot/Image ] || [ -d /boot/extlinux ] && break
        umount /boot 2>/dev/null
    done
fi
if [ -w /boot ]; then exec >>/boot/z4os-gadget.log 2>&1; else exec >>/dev/kmsg 2>&1; fi

echo ""
echo "======================================"
echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) gadget start (mode=$MODE) ==="

echo "--- DTB 里的 dr_mode（是否被 U-Boot 改回）"
for p in /proc/device-tree/usbdrd/usb@fe500000/dr_mode /proc/device-tree/usbdrd*/dr_mode; do
    [ -e "$p" ] && { printf '  %s = ' "$p"; tr -d '\0' < "$p"; echo; }
done

echo "--- UDC 列表"
ls /sys/class/udc/ 2>/dev/null || echo "  （空：说明 dr_mode 不是 peripheral）"

echo "--- dwc3 相关 dmesg"
dmesg | grep -iE "dwc3|udc|gadget" | tail -10

if [ ! -d /sys/class/udc ] || [ -z "$(ls /sys/class/udc 2>/dev/null)" ]; then
    echo "!! 没有 UDC，无法建 gadget。常见原因：dr_mode 仍为 host，或被 U-Boot fixup 覆盖。"
    exit 0
fi

mountpoint -q /sys/kernel/config || mount -t configfs none /sys/kernel/config 2>/dev/null

if [ -d "$G" ]; then
    echo "gadget 已存在，解绑重建"
    echo "" > "$G/UDC" 2>/dev/null || true
    rm -f "$G"/configs/*/rndis.usb0 "$G"/configs/*/ecm.usb0 "$G"/configs/*/acm.usb0 2>/dev/null || true
    rm -rf "$G"
fi

mkdir -p "$G"
echo 0x1d6b > "$G/idVendor"
echo 0x0104 > "$G/idProduct"
echo 0x0100 > "$G/bcdDevice"
echo 0x0200 > "$G/bcdUSB"
mkdir -p "$G/strings/0x409"
echo "Z4OS"        > "$G/strings/0x409/manufacturer"
echo "Z4OS Gadget" > "$G/strings/0x409/product"
echo "Z4OS0001"    > "$G/strings/0x409/serialnumber"

mkdir -p "$G/configs/c.1/strings/0x409"
echo 250 > "$G/configs/c.1/MaxPower"

case "$MODE" in
    rndis)
        echo "Z4OS RNDIS" > "$G/configs/c.1/strings/0x409/configuration"
        mkdir -p "$G/functions/rndis.usb0"
        # 本地管理 MAC（02: 前缀）：每次开机随机，避免写死地址
        _mac() { printf '02:%02x:%02x:%02x:%02x:%02x' \
                    $((0x11 + $$ % 0x40)) $((RANDOM % 256)) $((RANDOM % 256)) \
                    $((RANDOM % 256)) $((RANDOM % 256)); }
        echo "$(_mac)" > "$G/functions/rndis.usb0/dev_addr" 2>/dev/null || true
        echo "$(_mac)" > "$G/functions/rndis.usb0/host_addr" 2>/dev/null || true
        ln -sf "$G/functions/rndis.usb0" "$G/configs/c.1/"
        ;;
    ecm)
        echo "Z4OS ECM" > "$G/configs/c.1/strings/0x409/configuration"
        mkdir -p "$G/functions/ecm.usb0"
        ln -sf "$G/functions/ecm.usb0" "$G/configs/c.1/"
        ;;
    acm)
        echo "Z4OS Serial" > "$G/configs/c.1/strings/0x409/configuration"
        mkdir -p "$G/functions/acm.usb0"
        ln -sf "$G/functions/acm.usb0" "$G/configs/c.1/"
        ;;
esac

UDC=$(ls /sys/class/udc 2>/dev/null | head -1)
echo "--- 绑定 UDC: $UDC"
if ! echo "$UDC" > "$G/UDC" 2>/tmp/udc.err; then
    echo "!! 绑定失败: $(cat /tmp/udc.err 2>/dev/null)"
    exit 0
fi
echo "绑定成功"

# ── 网络接口 ─────────────────────────────────────────────
NETIF=""
for i in $(seq 1 25); do
    for n in /sys/class/net/usb*; do
        [ -e "$n" ] && NETIF=$(basename "$n") && break
    done
    [ -n "$NETIF" ] && break
    sleep 0.2
done
echo "--- 网卡: ${NETIF:-（无）}"
if [ -n "$NETIF" ]; then
    ip link set "$NETIF" up
    ip addr add "$IP_ADDR/24" dev "$NETIF" 2>/dev/null || true
    ip -4 addr show "$NETIF"
fi
echo "=== gadget end ==="
