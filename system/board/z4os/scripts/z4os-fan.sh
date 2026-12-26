#!/bin/sh
# z4os-fan —— 散热风扇控制接口（hwmon pwmfan）
#
# 只有 DTB 带 pwm-fan 的机型（AIS，pwm4 + fan-vcc）才有 /sys/class/hwmon/hwmonN/name=pwmfan；
# NGP45H/XF55H 没有该节点 -> status 输出 present:false，mode 命令退 2。
#
# 内核 pwm-fan 补丁（drivers/hwmon/pwm-fan.c，Z4OS 2026-12-26）语义：
#   pwm1_enable = 2  自动：system_monitor 按 DTS rockchip,temp-trips 控（默认）
#   pwm1_enable = 1  手动：pwm1 的 0..200 值，notifier 不覆盖
#   pwm1_enable = 0  关：pwm1=0，fan-vcc 关
#   probe 初始 pwm=0（不会在开机时先 255 满转一下）
# DTS 表（rk3562-pocket-ais.dts）：rockchip,temp-trips 50000->1 55000->2 60000->3 65000->4 70000->5
#   cooling-levels <0 50 100 150 200 200>  （最高 200：255 实测太吵）
#
# 用法：
#   z4os-fan status                 一行 JSON
#   z4os-fan mode auto              自动（按温度）
#   z4os-fan mode off               停
#   z4os-fan mode manual <0-200>    手动 PWM（线性；本机上限 200）
#   z4os-fan boot                   开机应用 /data/config/fan_mode（systemd 用）
# 持久化：/data/config/fan_mode = "auto" | "off" | "manual <n>"
set -u

MAX_PWM=200
MODE_FILE=/data/config/fan_mode
H=""

find_hwmon() {
    H=""
    for h in /sys/class/hwmon/hwmon*; do
        [ -f "$h/name" ] || continue
        if [ "$(cat "$h/name" 2>/dev/null)" = "pwmfan" ]; then H="$h"; return 0; fi
    done
    return 1
}

read_temp_mc() {
    cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null || echo 0
}

# 与 DTS temp-trips / cooling-levels 一致；DTS 改了要同步这里
auto_pwm_for_temp() {
    t="$1"
    if [ "$t" -lt 50000 ]; then echo 0
    elif [ "$t" -lt 55000 ]; then echo 50
    elif [ "$t" -lt 60000 ]; then echo 100
    elif [ "$t" -lt 65000 ]; then echo 150
    else echo 200
    fi
}

apply_auto() {
    echo 2 > "$H/pwm1_enable" 2>/dev/null || return 1
    # 立即按当前温度套一次（不等下次 temp 事件）；之后 notifier 接着管
    echo "$(auto_pwm_for_temp "$(read_temp_mc)")" > "$H/pwm1" 2>/dev/null || return 1
}

apply_manual() {
    p="$1"
    case "$p" in ''|*[!0-9]*) echo "z4os-fan: invalid pwm '$p' (0..$MAX_PWM)" >&2; return 2 ;; esac
    [ "$p" -le "$MAX_PWM" ] || { echo "z4os-fan: pwm $p > $MAX_PWM" >&2; return 2; }
    echo 1 > "$H/pwm1_enable" 2>/dev/null || return 1
    echo "$p" > "$H/pwm1" 2>/dev/null || return 1
}

apply_off() {
    echo 0 > "$H/pwm1_enable" 2>/dev/null || return 1
}

do_status() {
    if ! find_hwmon; then echo '{"present":false}'; return 0; fi
    en=$(cat "$H/pwm1_enable" 2>/dev/null)
    pwm=$(cat "$H/pwm1" 2>/dev/null)
    t=$(read_temp_mc)
    case "$en" in
        2) m=auto ;; 1) m=manual ;; 0) m=off ;; *) m=unknown ;;
    esac
    echo "{\"present\":true,\"mode\":\"$m\",\"enable\":${en:-0},\"pwm1\":${pwm:-0},\"max\":$MAX_PWM,\"temp_mc\":${t:-0}}"
}

do_boot() {
    find_hwmon || return 0
    [ -f "$MODE_FILE" ] || return 0       # 没存过偏好：内核 probe 默认 auto
    read -r m p < "$MODE_FILE" || return 0
    case "${m:-}" in
        auto) apply_auto || true ;;
        off) apply_off || true ;;
        manual) apply_manual "${p:-0}" || true ;;
        *) true ;;
    esac
    return 0
}

save_mode() {
    mkdir -p "$(dirname "$MODE_FILE")" 2>/dev/null
    printf '%s\n' "$1" > "$MODE_FILE"
}

cmd="${1:-status}"
case "$cmd" in
    status)
        do_status ;;
    boot)
        do_boot ;;
    mode)
        want="${2:-}"
        case "$want" in
            auto|off)
                find_hwmon || { echo "z4os-fan: no pwmfan (this model has no fan)" >&2; exit 2; }
                if [ "$want" = auto ]; then apply_auto || exit 1; else apply_off || exit 1; fi
                save_mode "$want"
                echo "z4os-fan: $want"
                ;;
            manual)
                find_hwmon || { echo "z4os-fan: no pwmfan (this model has no fan)" >&2; exit 2; }
                p="${3:-}"
                apply_manual "$p" || exit $?
                save_mode "manual $p"
                echo "z4os-fan: manual $p"
                ;;
            *)
                echo "usage: z4os-fan [status|boot|mode auto|off|manual <0-$MAX_PWM>]" >&2
                exit 2
                ;;
        esac
        ;;
    *)
        echo "usage: z4os-fan [status|boot|mode auto|off|manual <0-$MAX_PWM>]" >&2
        exit 2
        ;;
esac