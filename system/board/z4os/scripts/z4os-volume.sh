#!/bin/sh
# z4os-volume get | set <0-100> | apply
#
# 2026-12-03 起音频走 PipeWire：
#   - 用户音量 = PipeWire sink volume（wpctl）
#   - codec DAC 固定在 ~95%（242/255），避免"PipeWire 100% × 硬件 95%"二次衰减
#   - PipeWire 不可用时回退到直接控 codec（老行为）
#   - 音量值持久化在 /data/config/volume，开机由 z4os-audio-init.service 应用
set -u
CFG=/data/config/volume
RT=/run/z4os
mkdir -p /data/config 2>/dev/null

pw_ok() {
    command -v wpctl >/dev/null 2>&1 || return 1
    XDG_RUNTIME_DIR=$RT wpctl get-volume @DEFAULT_AUDIO_SINK@ >/dev/null 2>&1
}

hw_fix() {  # 硬件音量固定在接近最大，控制权交给 PipeWire
    amixer -c 0 sset 'Playback Path' 'SPK' >/dev/null 2>&1
    amixer -c 0 cset name='DAC Playback Volume' '242,242' >/dev/null 2>&1
}

mix_raw() {
    amixer -c 0 cget name='DAC Playback Volume' 2>/dev/null |
        sed -n 's/^[[:space:]]*: values=\([0-9]*\).*/\1/p' | head -1
}

mix_set() {
    raw=$(( $1 * 255 / 100 ))
    [ "$raw" -lt 1 ] && raw=1
    amixer -c 0 sset 'Playback Path' 'SPK' >/dev/null 2>&1
    amixer -c 0 cset name='DAC Playback Volume' "$raw,$raw" >/dev/null 2>&1
}

pw_get() {
    XDG_RUNTIME_DIR=$RT wpctl get-volume @DEFAULT_AUDIO_SINK@ 2>/dev/null |
        awk '{printf "%d\n", $2*100}'
}

pw_set() {
    XDG_RUNTIME_DIR=$RT wpctl set-volume @DEFAULT_AUDIO_SINK@ "$1%" >/dev/null 2>&1
}

do_get() {
    if pw_ok; then
        pw_get
        return
    fi
    v=$(mix_raw)
    case "${v:-}" in
        ''|*[!0-9]*) echo null ;;
        *) echo $((v * 100 / 255)) ;;
    esac
}

do_set() {
    p=$1
    case "$p" in ''|*[!0-9]*) echo "用法: z4os-volume set <0-100>" >&2; exit 2 ;; esac
    [ "$p" -gt 100 ] && p=100
    hw_fix
    if pw_ok; then
        pw_set "$p"
    else
        mix_set "$p"
    fi
    echo "$p" > "$CFG" 2>/dev/null
    echo "$p"
}

do_apply() {  # 开机应用保存的音量（静默）
    p=$(cat "$CFG" 2>/dev/null)
    case "${p:-}" in ''|*[!0-9]*) p=90 ;; esac
    [ "$p" -gt 100 ] && p=100
    do_set "$p" >/dev/null 2>&1
}

case "${1:-get}" in
    get)   do_get ;;
    set)   do_set "${2:-}" ;;
    apply) do_apply ;;
    *) echo "用法: z4os-volume get|set <0-100>|apply" >&2; exit 2 ;;
esac
