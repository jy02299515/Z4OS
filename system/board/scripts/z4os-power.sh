#!/bin/sh
# z4os-power suspend | reboot | poweroff
#
# 同步返回"已受理"（前端不需要等待真正完成）。

set -u

sync_store() {
    sync
}

# 记录动作与当前电量（/data/logs/power-history.log），便于排查耗电
log_power() {
    [ -d /data/logs ] || return 0
    {
        printf '%s action=%s cap=%s v=%s st=%s\n' \
            "$(date -Iseconds 2>/dev/null || date)" "$1" \
            "$(cat /sys/class/power_supply/battery/capacity 2>/dev/null)" \
            "$(cat /sys/class/power_supply/battery/voltage_now 2>/dev/null)" \
            "$(cat /sys/class/power_supply/battery/status 2>/dev/null)"
    } >> /data/logs/power-history.log 2>/dev/null
}

case "${1:-}" in
    suspend)
        log_power suspend
        sync_store
        echo "accepted: suspend"
        systemctl suspend >/dev/null 2>&1 &
        ;;
    reboot)
        log_power reboot
        sync_store
        echo "accepted: reboot"
        systemctl reboot >/dev/null 2>&1 &
        ;;
    poweroff)
        log_power poweroff
        sync_store
        echo "accepted: poweroff"
        systemctl poweroff >/dev/null 2>&1 &
        ;;
    *)
        echo "用法: z4os-power suspend|reboot|poweroff" >&2
        exit 2
        ;;
esac
exit 0
