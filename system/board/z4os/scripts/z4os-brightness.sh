#!/bin/sh
# z4os-brightness get | set <0-100>
#
# 本机（NGP45）**有**硬件背光：/sys/class/backlight/backlight（pwm-backlight，max=255）。
# 所以这里是真调光：
#   set → 换算成 0..max 写进 sysfs（立即生效），同时持久化到 /data/config/brightness
#   get → 优先读硬件实际值（换算成百分比），没有背光设备时退回持久化值
#
# 越界自动 clamp，不报错（契约要求）。

set -u
CFG=/data/config/brightness
mkdir -p /data/config 2>/dev/null

bl_dev() {
    for b in /sys/class/backlight/*; do
        [ -d "$b" ] || continue
        [ -w "$b/brightness" ] || continue
        echo "$b"
        return 0
    done
    return 1
}

bl_max() {
    m=$(cat "$1/max_brightness" 2>/dev/null || echo 255)
    case "$m" in ''|*[!0-9]*) m=255 ;; esac
    [ "$m" -lt 1 ] && m=255
    echo "$m"
}

apply() {
    v=$1
    if B=$(bl_dev); then
        max=$(bl_max "$B")
        raw=$((v * max / 100))
        # 0 等于关屏，界面会"黑"但没死；保留最低 1 档避免看起来像死机
        [ "$raw" -lt 1 ] && raw=1
        [ "$raw" -gt "$max" ] && raw=$max
        echo "$raw" > "$B/brightness" 2>/dev/null
    fi
    echo "$v" > "$CFG"
    # 掌机会被强制断电/硬重启：把偏好立刻落盘，避免丢设置
    sync "$CFG" 2>/dev/null || sync 2>/dev/null || true
    echo "$v"
}

case "${1:-get}" in
    get)
        if B=$(bl_dev); then
            max=$(bl_max "$B")
            raw=$(cat "$B/actual_brightness" 2>/dev/null || cat "$B/brightness" 2>/dev/null)
            case "$raw" in
                ''|*[!0-9]*) raw="" ;;
            esac
            if [ -n "$raw" ]; then
                echo $((raw * 100 / max))
                exit 0
            fi
        fi
        v=$(cat "$CFG" 2>/dev/null || echo 80)
        case "$v" in ''|*[!0-9]*) v=80 ;; esac
        echo "$v"
        ;;
    set)
        v=${2:-}
        case "$v" in
            ''|*[!0-9]*) echo "用法: z4os-brightness set <0-100>" >&2; exit 2 ;;
        esac
        [ "$v" -lt 0 ] && v=0
        [ "$v" -gt 100 ] && v=100
        apply "$v"
        ;;
    apply)   # 内部用：开机把持久化值应用回去
        v=$(cat "$CFG" 2>/dev/null || echo "")
        case "$v" in ''|*[!0-9]*) exit 0 ;; esac
        apply "$v" >/dev/null
        ;;
    *)
        echo "用法: z4os-brightness get|set <0-100>" >&2
        exit 2
        ;;
esac
