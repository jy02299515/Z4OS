#!/bin/sh
# Z4OS Wi-Fi 连接（带诊断日志与重试）
#
# 凭据来源（按优先级）：
#   1) /data/config/wpa.conf   用户在机器上连过的网络（由 z4wifi 维护）
#   2) /boot/wpa.conf          工厂默认值（主线所有，前端禁止写）
# 全过程写入 /boot/z4os-wifi.log，便于无串口时排查。
#
# v14（2026-12-06）：
#   - 支持 /data 优先、**失败自动回退 /boot**（避免配置坏了永久失联）
#   - 用 pidof+kill 替代不存在的 pkill
#   - 每次尝试前清理控制 socket，避免 "another wpa_supplicant already running"

IFACE="${WIFI_IFACE:-wlan0}"
LOGF=/boot/z4os-wifi.log

# 若 /boot 没挂上（fstab 失败等），自己找 boot 分区挂上，保证日志能落盘
if ! mountpoint -q /boot 2>/dev/null; then
    mkdir -p /boot
    for d in /dev/mmcblk2p1 /dev/mmcblk1p1 /dev/mmcblk0p1; do
        [ -b "$d" ] || continue
        if mount -t vfat -o rw "$d" /boot 2>/dev/null; then
            [ -f /boot/Image ] || [ -d /boot/extlinux ] || { umount /boot 2>/dev/null; continue; }
            break
        fi
    done
fi

if [ -d /boot ] && [ -w /boot ]; then
    exec >>"$LOGF" 2>&1
else
    exec >>/dev/kmsg 2>&1
fi

echo ""
echo "======================================"
echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) wifi start ==="
echo "--- 网卡"
ls /sys/class/net/ 2>/dev/null
[ -e "/sys/class/net/$IFACE" ] || { echo "!! 没有 $IFACE，退出"; exit 0; }

# 2026-12-23 AIS: aic8800 SDIO 驱动默认 MAC 随机（每次开机变 → IP 变）
# 用 /data/config/wifi_mac 固定：首次把当前 MAC 存下来，之后每次开机在 wpa 前设回。
MACFILE=/data/config/wifi_mac
if [ -d /data/config ]; then
    if [ ! -s "$MACFILE" ]; then
        cat "/sys/class/net/$IFACE/address" > "$MACFILE" 2>/dev/null
        echo "--- 首次保存 MAC: $(cat "$MACFILE" 2>/dev/null)"
    fi
    if [ -s "$MACFILE" ]; then
        MACFIX=$(tr -d ' \r\n' < "$MACFILE")
        if [ -n "$MACFIX" ] && [ "$(cat "/sys/class/net/$IFACE/address" 2>/dev/null)" != "$MACFIX" ]; then
            # up 状态设 MAC 会 Device or resource busy → 失败就先 down 再设，然后 up
            ip link set "$IFACE" address "$MACFIX" 2>/dev/null || {
                ip link set "$IFACE" down 2>/dev/null
                ip link set "$IFACE" address "$MACFIX" 2>/dev/null
                ip link set "$IFACE" up 2>/dev/null
            }
            [ "$(cat "/sys/class/net/$IFACE/address" 2>/dev/null)" = "$MACFIX" ] && echo "--- MAC 固定: $MACFIX"
        fi
    fi
fi
echo "--- 驱动/固件"
dmesg | grep -iE "aic|firmware" | tail -10

# 用户在 UI 里把 WiFi 关掉了 → 开机不要自动连
if [ -f /data/config/wifi.disabled ]; then
    echo "--- 用户已关闭 WiFi（/data/config/wifi.disabled），跳过自动连接"
    echo "=== end ==="
    exit 0
fi

conf_ssid() { sed -n 's/^SSID=//p' "$1" 2>/dev/null | head -1 | tr -d '\r'; }
conf_psk()  { sed -n 's/^PSK=//p'  "$1" 2>/dev/null | head -1 | tr -d '\r'; }

stop_supplicant() {
    pids=$(pidof wpa_supplicant 2>/dev/null)
    [ -n "$pids" ] && kill -TERM $pids 2>/dev/null
    i=0
    while [ -n "$(pidof wpa_supplicant 2>/dev/null)" ] && [ "$i" -lt 6 ]; do
        sleep 1; i=$((i + 1))
    done
    pids=$(pidof wpa_supplicant 2>/dev/null)
    [ -n "$pids" ] && kill -KILL $pids 2>/dev/null
    rm -f "/run/wpa_supplicant/$IFACE" 2>/dev/null
    sleep 1
}

# 用某个凭据文件尝试连接；成功返回 0
try_connect() {
    conf="$1"
    SSID=$(conf_ssid "$conf")
    PSK=$(conf_psk "$conf")
    [ -n "$SSID" ] || { echo "  !! $conf 里没有 SSID"; return 1; }

    echo "--- 凭据来源: $conf"
    echo "    ssid=[$SSID]  psk_len=${#PSK}"

    umask 077
    cat > /tmp/wpa.conf <<EOF
ctrl_interface=/run/wpa_supplicant
update_config=1
network={
    ssid="$SSID"
    psk="$PSK"
}
EOF

    ip link set "$IFACE" up 2>/dev/null
    iw dev "$IFACE" set power_save off 2>/dev/null
    echo "--- 扫描到的 AP"
    iw dev "$IFACE" scan 2>/dev/null | grep -E "SSID:" | head -10

    for try in 1 2; do
        echo "--- 尝试 $try"
        stop_supplicant
        mkdir -p /run/wpa_supplicant
        # 交给独立单元（cgroup 稳定；重启前端不会波及）
        systemctl reset-failed z4os-wpa.service 2>/dev/null
        systemctl start z4os-wpa.service 2>&1 || \
            wpa_supplicant -B -i "$IFACE" -c /tmp/wpa.conf -f /tmp/wpa.log 2>&1
        sleep 8
        echo "wpa 状态:"
        wpa_cli -i "$IFACE" status 2>&1 | head -8
        if udhcpc -i "$IFACE" -b -q -t 5 -T 3 2>&1; then
            echo "dhcp ok"
            return 0
        fi
        echo "dhcp 失败"
        [ -f /tmp/wpa.log ] && tail -5 /tmp/wpa.log
        sleep 3
    done
    return 1
}

# ── 按优先级尝试；/data 失败自动回退 /boot ──
ok=0
for conf in /data/config/wpa.conf /boot/wpa.conf; do
    [ -f "$conf" ] || { echo "--- 跳过（不存在）: $conf"; continue; }
    if try_connect "$conf"; then
        ok=1
        break
    fi
    echo "!! $conf 连接失败，尝试下一个来源"
done

if [ "$ok" != 1 ]; then
    echo "!! 所有凭据源都失败"
fi

echo "--- 最终状态"
ip -4 addr show "$IFACE" 2>&1
iw dev "$IFACE" link 2>&1
echo "=== end ==="
