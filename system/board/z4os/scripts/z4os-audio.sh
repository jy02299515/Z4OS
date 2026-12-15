#!/bin/sh
# z4os-audio set mono|stereo | get | apply
#
# 音频输出声道模式（2026-12-15 起）：
#   stereo（默认） = 真实 ALSA sink（PipeWire 原行为，2 声道）
#   mono           = 按需起一个 filter-chain 虚拟 sink "z4os_mono_sink"：
#                    builtin mixer (Gain 0.5 + 0.5) 把 FL+FR 下混成 MONO → 真实 ALSA sink
#                    由 pipewire -c /etc/z4os/mono-fc.conf 提供（只在 mono 时跑）
#   stereo 时会把 mono filter-chain 进程杀掉（不让 ALSA sink 一直被占）
#
# 状态持久化：/data/config/audio_out（mono / stereo）
# 开机：z4os-audio-init.service -> z4os-audio apply
#
# 音量：切 mono 时真实 sink 设 100%（避免双重衰减），虚拟 sink 用保存的音量
#       （z4os-volume 操作 @DEFAULT_AUDIO_SINK@ = 虚拟 sink）；切回 stereo 时恢复
set -u
RT=/run/z4os
MODE_FILE=/data/config/audio_out
VOL_FILE=/data/config/volume
MONO_NAME=z4os_mono_sink
MONO_CONF=/etc/z4os/mono-fc.conf
MONO_PID=/run/z4os/audio-mono.pid
export XDG_RUNTIME_DIR=$RT
export PIPEWIRE_RUNTIME_DIR=$RT

wp_ok() {
    command -v wpctl >/dev/null 2>&1 || return 1
    wpctl status >/dev/null 2>&1
}

list_ids() {
    wpctl status 2>/dev/null | awk '{ for (i=1;i<=NF;i++) if ($i ~ /^[0-9]+\.$/) { s=$i; sub(/\.$/,"",s); print s } }' | sort -nu
}

node_id() {   # $1 = node.name → print id
    for id in $(list_ids); do
        if wpctl inspect "$id" 2>/dev/null | grep -qF "node.name = \"$1\""; then
            echo "$id"; return 0
        fi
    done
    return 1
}

node_mono_id() {
    node_id "$MONO_NAME"
}

real_sink_id() {   # 真实 ALSA sink（node.name 以 alsa_output. 开头）
    for id in $(list_ids); do
        info=$(wpctl inspect "$id" 2>/dev/null) || continue
        case "$info" in
            *'media.class = "Audio/Sink"'*) ;;
            *) continue ;;
        esac
        case "$info" in
            *'node.name = "alsa_output.'*) echo "$id"; return 0 ;;
        esac
    done
    return 1
}

wait_find() {   # $1 = function name（最多等 5s，节点可能稍晚出现）
    n=0
    while [ "$n" -lt 10 ]; do
        id=$($1) && { echo "$id"; return 0; }
        sleep 0.5; n=$((n+1))
    done
    return 1
}

saved_vol() {
    p=$(cat "$VOL_FILE" 2>/dev/null | tr -d ' \r\n')
    case "${p:-}" in ''|*[!0-9]*) p=90 ;; esac
    [ "$p" -gt 100 ] && p=100
    echo "$p"
}

mono_pid() {   # 已在跑的 filter-chain 进程
    p=$(cat "$MONO_PID" 2>/dev/null)
    case "${p:-}" in ''|*[!0-9]*) return 1 ;; esac
    kill -0 "$p" 2>/dev/null || return 1
    echo "$p"
    return 0
}

mono_start() {
    if mono_pid >/dev/null; then return 0; fi
    [ -r "$MONO_CONF" ] || { echo "z4os-audio: 缺 $MONO_CONF" >&2; return 1; }
    nohup pipewire -c "$MONO_CONF" >/dev/null 2>&1 &
    echo $! > "$MONO_PID"
}

mono_stop() {
    p=$(mono_pid) || { rm -f "$MONO_PID" 2>/dev/null; return 0; }
    kill "$p" 2>/dev/null
    i=0
    while [ "$i" -lt 20 ] && kill -0 "$p" 2>/dev/null; do sleep 0.1; i=$((i+1)); done
    kill -9 "$p" 2>/dev/null
    rm -f "$MONO_PID"
    return 0
}

apply_mode() {
    sv=$(saved_vol)
    case "$1" in
        mono)
            mono_start || return 1
            mid=$(wait_find node_mono_id) || { echo "z4os-audio: mono sink 未出现（filter-chain 启动失败？）" >&2; return 1; }
            rid=$(wait_find real_sink_id) || { echo "z4os-audio: 找不到 ALSA sink" >&2; return 1; }
            wpctl set-default "$mid"
            wpctl set-volume "$rid" 1.0 >/dev/null 2>&1
            wpctl set-volume "$mid" "${sv}%" >/dev/null 2>&1
            echo "z4os-audio: mono (sink id=$mid, real id=$rid, vol=${sv}%)"
            ;;
        stereo)
            rid=$(wait_find real_sink_id) || { echo "z4os-audio: 找不到 ALSA sink" >&2; return 1; }
            wpctl set-default "$rid"
            wpctl set-volume "$rid" "${sv}%" >/dev/null 2>&1
            mono_stop
            echo "z4os-audio: stereo (sink id=$rid, vol=${sv}%)"
            ;;
        *) return 2 ;;
    esac
    return 0
}

case "${1:-}" in
    set)
        case "${2:-}" in mono|stereo) ;; *) echo "用法: z4os-audio set mono|stereo" >&2; exit 2 ;; esac
        mkdir -p /data/config 2>/dev/null
        printf '%s\n' "$2" > "$MODE_FILE.tmp.$$" && mv "$MODE_FILE.tmp.$$" "$MODE_FILE"
        wp_ok || { echo "z4os-audio: wpctl/pipewire 不可用" >&2; exit 1; }
        apply_mode "$2"
        exit $?
        ;;
    get)
        m=$(cat "$MODE_FILE" 2>/dev/null | tr -d ' \r\n')
        [ "$m" = mono ] || m=stereo
        echo "$m"
        ;;
    apply)
        m=$(cat "$MODE_FILE" 2>/dev/null | tr -d ' \r\n')
        [ "$m" = mono ] || m=stereo
        wp_ok || exit 0
        apply_mode "$m"
        ;;
    *)
        echo "用法: z4os-audio set mono|stereo | get | apply" >&2
        exit 2
        ;;
esac