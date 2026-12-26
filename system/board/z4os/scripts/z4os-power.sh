#!/bin/sh
# z4os-power —— 电源策略单一入口
#
# 用法:
#   z4os-power suspend          挂起
#   z4os-power reboot           重启
#   z4os-power poweroff         关机
#   z4os-power guard            低电量守护（前台循环，由 z4os-power-guard.service 拉起）
#   z4os-power guard-once       只检查一次（调试）
#
# 守护选项（跟在 guard / guard-once 后）:
#   --dry-run                   只打印动作，不真的关机
#
# 低电策略（2026-12-13 实测定稿）:
#   充电中            → 跳过，并清除告警
#   ≤5%              → 写 /run/z4os/battery-low（前端提示），记 power-history.log 一次
#   ≤1% 或 ≤3.25V    → sync → 停前端（存档落盘）→ sync → poweroff
#   不用电压做低电告警：满载跑模拟器时 50% 电量电压就会跌到 3.543V（实测），会误报
#
# 阈值覆盖: /etc/z4os/power-guard.conf
#   CAP_LOW=5  CAP_CRIT=1  V_LOW=0  V_CRIT=3250000  INTERVAL=10  LED_LOW_CAP=10
LED_LOW_CAP=10          # 红灯低电提示阈值（只影响红灯；CAP_LOW=5 的 low 状态/关机逻辑不变）
#
# 测试用假 sysfs: BAT_DIR / AC_DIR / STATE_FILE 环境变量

set -u

BAT=${BAT_DIR:-/sys/class/power_supply/battery}
AC=${AC_DIR:-/sys/class/power_supply/ac}
STATE=${STATE_FILE:-/run/z4os/battery-low}
LED_RED=${LED_RED:-/sys/class/leds/power:red/brightness}
HIST=/data/logs/power-history.log
GLOG=/data/logs/power-guard.log

CAP_LOW=5
CAP_CRIT=1
V_LOW=0                 # 0 = 关闭电压告警（满载压降会误报）
V_CRIT=3250000          # 深度欠压兜底
V_SANE_HIGH=3750000     # 电量计哨兵：cap<=CAP_CRIT 但电压>=此值 → dsoc 异常(非真没电)
INTERVAL=10

[ -f /etc/z4os/power-guard.conf ] && . /etc/z4os/power-guard.conf

mkdir -p /run/z4os /data/logs 2>/dev/null

sync_store() {
    sync
}

# 记录动作与当前电量（/data/logs/power-history.log），便于排查耗电
log_power() {
    [ -d /data/logs ] || return 0
    {
        printf '%s action=%s cap=%s v=%s st=%s\n' \
            "$(date -Iseconds 2>/dev/null || date)" "$1" \
            "$(cat "$BAT/capacity" 2>/dev/null)" \
            "$(cat "$BAT/voltage_now" 2>/dev/null)" \
            "$(cat "$BAT/status" 2>/dev/null)"
    } >> "$HIST" 2>/dev/null
}

log_guard() {
    echo "$(date '+%Y-%m-%dT%H:%M:%S%z') $*" >> "$GLOG" 2>/dev/null
    [ "${DRY:-0}" = 1 ] && echo "z4os-power: $*"
}

# power:red（摇杆以外那颗红灯，蓝灯用于开机提示不动）
#   充电中（ac online / Charging / Full） → 亮
#   低电量（<=CAP_LOW）               → 亮
#   其他                              → 灭
set_red_led() {
    [ -w "$LED_RED" ] || return 0
    printf '%s\n' "$1" > "$LED_RED" 2>/dev/null || true
}

read_bat() {
    cap=$(cat "$BAT/capacity" 2>/dev/null)
    v=$(cat "$BAT/voltage_now" 2>/dev/null)
    st=$(cat "$BAT/status" 2>/dev/null)
    ac=$(cat "$AC/online" 2>/dev/null)
    cur=$(cat "$BAT/current_now" 2>/dev/null)
    [ -n "$cap" ] || cap=100
    [ -n "$v" ] || v=0
    [ -n "$st" ] || st=Unknown
    [ -n "$ac" ] || ac=0
}

charging() {
    # 2026-12-26: current_now 符号优先（>0 充, <0 放）；=0/缺省回退 status。
    # ac/online 在 NGP 未充电时会 stale 卡 1，不能单独当依据。
    if [ -n "$cur" ] && [ "$cur" -gt 0 ] 2>/dev/null; then return 0; fi
    if [ -n "$cur" ] && [ "$cur" -lt 0 ] 2>/dev/null; then return 1; fi
    case "$st" in Charging|Full) return 0 ;; esac
    return 1
}

do_shutdown() {
    reason="$1"
    log_guard "POWEROFF: $reason (cap=${cap}% v=${v}uV st=$st)"
    log_power "low-battery-${reason}"
    if [ "${DRY:-0}" = 1 ]; then
        echo "z4os-power: [dry-run] 本应关机（$reason）"
        return 0
    fi
    # 先落盘再关机：sync → 停前端（让存档写入）→ sync → poweroff
    sync
    systemctl stop z4os-frontend 2>/dev/null
    sleep 1
    sync
    systemctl poweroff
}

led_update() {
    # 红灯快刷（guard 循环每秒一次）：只看充电/低电，不做状态落盘/关机
    read_bat
    if charging || [ "$cap" -le "$LED_LOW_CAP" ] || { [ "$V_LOW" -gt 0 ] && [ "$v" -gt 0 ] && [ "$v" -le "$V_LOW" ]; }; then
        set_red_led 1
    else
        set_red_led 0
    fi
}

# 2026-12-26: rk817 电量计 dsoc 归零 → 置 BAT_CON (0x57 bit4 "battery uninitialized")
#   → 下次开机 rk817_battery first_pwron() 会用 PWRON_VOL 做 OCV 重算
gauge_mark_reset() {
    regs=/sys/kernel/debug/regmap/0-0020/registers
    [ -r "$regs" ] || return 1
    cur=$(grep '^57:' "$regs" 2>/dev/null | sed 's/.*: *//' | tr -d ' \r\n')
    [ -n "$cur" ] || return 1
    new=$(printf '%02x' $((0x$cur | 0x10)))
    echo "w 57 $new" > /sys/pmic/rk8xx_dbg 2>/dev/null || return 1
    return 0
}

check_once() {
    read_bat

    if charging; then
        rm -f "$STATE" "$STATE.logged" 2>/dev/null
        set_red_led 1          # 充电中 → 红灯亮
        return 0
    fi

    # 2026-12-26: 电量计哨兵 —— cap 报极低但电压正常(>=V_SANE_HIGH) → dsoc 归零(非真没电)，不 critical 关机
    if [ "$cap" -le "$CAP_CRIT" ] && [ "$v" -ge "$V_SANE_HIGH" ]; then
        log_guard "GAUGE-ANOMALY: cap=${cap}% v=${v}uV (>=${V_SANE_HIGH}) -> 电量计异常，不关机"
        now=$(date +%s 2>/dev/null || echo 0)
        last=$(cat /data/config/gauge-reset.ts 2>/dev/null || echo 0)
        case "$last" in ''|*[!0-9]*) last=0 ;; esac
        if [ $((now - last)) -ge 1800 ] && gauge_mark_reset; then
            echo "$now" > /data/config/gauge-reset.ts 2>/dev/null
            log_guard "GAUGE-RESET: BAT_CON set -> reboot for OCV recompute"
            log_power "gauge-reset"
            sync
            systemctl reboot
            return 0
        fi
        set_red_led 1
        return 0
    fi

    # 关机：百分比到线，或深度欠压
    if [ "$cap" -le "$CAP_CRIT" ] || { [ "$v" -gt 0 ] && [ "$v" -le "$V_CRIT" ]; }; then
        set_red_led 1
        do_shutdown "critical"
        return 0
    fi

    # 低电提示：只看百分比（V_LOW=0 时不用电压）
    if [ "$cap" -le "$CAP_LOW" ] || { [ "$V_LOW" -gt 0 ] && [ "$v" -gt 0 ] && [ "$v" -le "$V_LOW" ]; }; then
        printf 'cap=%s\nv=%s\nstatus=%s\nsince=%s\n' "$cap" "$v" "$st" \
            "$(date -Iseconds 2>/dev/null || date)" > "$STATE"
        if [ ! -f "$STATE.logged" ]; then
            log_guard "LOW: cap=${cap}% v=${v}uV st=$st"
            log_power "low-battery-warn"
            : > "$STATE.logged"
        fi
        set_red_led 1          # 低电量 → 红灯亮
        return 0
    fi

    # 红灯低电提示：到 LED_LOW_CAP（默认 10%）就亮（比 CAP_LOW 的 low 状态阈值更早）
    if [ "$cap" -le "$LED_LOW_CAP" ]; then
        set_red_led 1
        return 0
    fi

    rm -f "$STATE" "$STATE.logged" 2>/dev/null
    set_red_led 0
    return 0
}

guard_main() {
    once="$1"; shift
    DRY=0
    for a in "$@"; do
        [ "$a" = "--dry-run" ] && DRY=1
    done
    export DRY

    log_guard "guard start (cap_low=${CAP_LOW}% cap_crit=${CAP_CRIT}% v_low=${V_LOW}uV v_crit=${V_CRIT}uV interval=${INTERVAL}s dry=$DRY)"

    if [ "$once" = 1 ]; then
        read_bat
        echo "cap=${cap}% v=${v}uV st=$st ac=$ac"
        check_once
        return 0
    fi
    while :; do
        check_once
        sleep "$INTERVAL"
    done
}

ACTION="${1:-}"
case "$ACTION" in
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
    led)
        # udev 规则在 power_supply uevent 时调用：只刷新红灯（不落盘、不关机）
        read_bat
        led_update
        ;;
    guard)
        shift; guard_main 0 "$@"
        ;;
    guard-once)
        shift; guard_main 1 "$@"
        ;;
    *)
        echo "用法: z4os-power suspend|reboot|poweroff|guard|guard-once|led [--dry-run]" >&2
        exit 2
        ;;
esac
exit 0
