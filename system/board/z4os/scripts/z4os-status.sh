#!/bin/sh
# z4os-status —— 一行 JSON，前端每秒轮询（电量/充电/网络/亮度/音量/存储/时间）
#
# 约定：任何字段缺失输出 null（不是 0、不是空串）；字符串做 JSON 转义。

set -u

# JSON 字符串转义（SSID 里可能有 " 或 \）
esc() {
    printf '%s' "$1" | sed -e 's/\\/\\\\/g' -e 's/"/\\"/g'
}

# ── 电池 ───────────────────────────────────────────────────────
PCT=null
CHG=false
if [ -r /sys/class/power_supply/battery/capacity ]; then
    PCT=$(cat /sys/class/power_supply/battery/capacity 2>/dev/null)
    case "$PCT" in ''|*[!0-9]*) PCT=null ;; esac
    ST=$(cat /sys/class/power_supply/battery/status 2>/dev/null)
    # 2026-12-26: rk817 的 ac/online 与 status 在 NGP 未充电时会卡在 online=1/status=Charging；
    # 以 current_now 符号为准（>0 充电，<0 放电），=0/缺省才回退 status。
    CUR=$(cat /sys/class/power_supply/battery/current_now 2>/dev/null)
    case "$CUR" in ''|*[!0-9-]*) CUR= ;; esac
    if [ -n "$CUR" ] && [ "$CUR" -gt 0 ] 2>/dev/null; then
        CHG=true
    elif [ -n "$CUR" ] && [ "$CUR" -lt 0 ] 2>/dev/null; then
        CHG=false
    else
        case "$ST" in
            Charging|Full) CHG=true ;;
        esac
    fi
fi

# ── 网络 ───────────────────────────────────────────────────────
WUP=false
SSID=""
RSSI=null
if [ -d /sys/class/net/wlan0 ]; then
    IP=$(ip -4 addr show wlan0 2>/dev/null | sed -n 's/.*inet \([0-9.]*\).*/\1/p' | head -1)
    [ -n "$IP" ] && WUP=true
    # SSID：wpa_cli 输出原始字节；iw 会把非 ASCII 转成 \xNN，需要解码
    if command -v wpa_cli >/dev/null 2>&1; then
        RAW=$(wpa_cli -i wlan0 status 2>/dev/null | sed -n 's/^ssid=//p' | head -1)
        # busybox 的 wpa_cli 同样把非 ASCII 输出成 \xNN，必须解码
        [ -n "$RAW" ] && SSID=$(printf '%b' "$RAW")
    fi
    if [ -z "${SSID:-}" ] && command -v iw >/dev/null 2>&1; then
        RAW=$(iw dev wlan0 link 2>/dev/null | sed -n 's/.*SSID: //p' | head -1)
        [ -n "$RAW" ] && SSID=$(printf '%b' "$RAW" 2>/dev/null || echo "$RAW")
    fi
    if command -v iw >/dev/null 2>&1; then
        R=$(iw dev wlan0 link 2>/dev/null | sed -n 's/.*signal: \(-\?[0-9]*\).*/\1/p' | head -1)
        [ -n "$R" ] && RSSI="$R"
    fi
fi

# ── 亮度（本机有 pwm-backlight 硬件背光，读实际值）──────────────
BRIGHT=$(/usr/bin/z4os-brightness get 2>/dev/null)
case "$BRIGHT" in ''|*[!0-9]*) BRIGHT=$(cat /data/config/brightness 2>/dev/null || echo 80) ;; esac
case "$BRIGHT" in ''|*[!0-9]*) BRIGHT=80 ;; esac

# ── 音量：从 DAC 控件反算 0..100 ──────────────────────────────
VOL=null
if command -v amixer >/dev/null 2>&1; then
    V=$(amixer -c 0 cget name='DAC Playback Volume' 2>/dev/null | sed -n 's/^[[:space:]]*: values=\([0-9]*\).*/\1/p' | head -1)
    case "${V:-}" in
        ''|*[!0-9]*) VOL=null ;;
        *) VOL=$((V * 100 / 255)) ;;
    esac
fi

# ── 存储：ROM 卡是否挂载 / 剩余空间 ───────────────────────────
if command -v mountpoint >/dev/null 2>&1; then
    mountpoint -q /media/roms 2>/dev/null && ROM_M=true || ROM_M=false
else
    grep -q ' /media/roms ' /proc/mounts 2>/dev/null && ROM_M=true || ROM_M=false
fi
ROM_FREE=null
if [ "$ROM_M" = true ]; then
    F=$(df -m /media/roms 2>/dev/null | awk 'NR==2{print $4}')
    case "${F:-}" in ''|*[!0-9]*) ROM_FREE=null ;; *) ROM_FREE=$F ;; esac
fi

TIME=$(date -Iseconds 2>/dev/null || date)

printf '{"battery":{"percent":%s,"charging":%s},"wifi":{"up":%s,"ssid":"%s","rssi":%s},"brightness":%s,"volume":%s,"storage":{"rom_mounted":%s,"rom_free_mb":%s},"time":"%s"}\n' \
    "$PCT" "$CHG" "$WUP" "$(esc "$SSID")" "$RSSI" "$BRIGHT" "$VOL" "$ROM_M" "$ROM_FREE" "$TIME"
