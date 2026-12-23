#!/bin/sh
# z4os-gamma get | apply
#
# 定位：**gamma 归前端管**。前端 z4os-ui 已经把 gamma 做成了可调项（设置页 R/G/B），
# 并自己用 SDL 的 drm_fd + atomic 提交生效。系统侧不再有自己的配置与 set 命令，
# 只做一件事：**游戏启动后，把前端已经保存的那份值重放一次**。
#
# 为什么需要重放：游戏 `drmSetMaster` + 自己 modeset 后，内核会复位 CRTC 状态，
# gamma 丢失（前端在 UI 里看的正常，进游戏又偏色）。
# 实测**非 master 进程也能提交 GAMMA_LUT**，所以这里不需要抢 master。
#
# 数据来源（唯一真源）：/data/config/settings.json 的 gamma_r / gamma_g / gamma_b
#   {"brightness":60,"volume":100,"standby":1,"gamma_r":100,"gamma_g":94,"gamma_b":80}
#
# 命令：
#   get    打印当前生效的 "R G B"（读 settings.json）
#   apply  按 settings.json 重新提交（supervisor 在 launch.sh 启动后调用）

set -u
SETTINGS=/data/config/settings.json
HELPER=/usr/bin/z4os-gamma-apply

json_int() {
    [ -f "$SETTINGS" ] || return 1
    sed -n 's/.*"'"$1"'"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$SETTINGS" | head -1
}

clamp() {
    case "$1" in ''|*[!0-9]*) echo "" ; return ;; esac
    v=$1
    [ "$v" -lt 50 ] && v=50
    [ "$v" -gt 150 ] && v=150
    echo "$v"
}

read_values() {
    R=$(clamp "$(json_int gamma_r)")
    G=$(clamp "$(json_int gamma_g)")
    B=$(clamp "$(json_int gamma_b)")
    if [ -z "$R" ] || [ -z "$G" ] || [ -z "$B" ]; then
        return 1
    fi
    return 0
}

case "${1:-get}" in
    get)
        if read_values; then
            echo "$R $G $B"
        else
            echo "100 100 100"   # 前端还没写过设置
        fi
        ;;
    apply)
        if ! read_values; then
            # 前端没配 gamma → 什么都不做（不要擅自改屏）
            exit 0
        fi
        if [ "$(cat /data/config/frontend.mode 2>/dev/null)" = "sway" ]; then
            # 2026-12-24: sway(Wayland) 下 DRM atomic 不再可用（sway 持 master）
            # → 用 wlr-gamma-control 客户端 z4os-gamma-wl（须常驻，断开就恢复原 gamma）
            wl="${WAYLAND_DISPLAY:-}"
            if [ -z "$wl" ]; then
                for s in /run/z4os/wayland-*; do
                    [ -S "$s" ] && { wl=$(basename "$s"); break; }
                done
            fi
            [ -z "$wl" ] && exit 1
            [ -x /usr/bin/z4os-gamma-wl ] || exit 1
            PIDF=/run/z4os/gamma-wl.pid
            [ -f "$PIDF" ] && kill "$(cat "$PIDF" 2>/dev/null)" 2>/dev/null
            XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}" WAYLAND_DISPLAY="$wl" \
                /usr/bin/z4os-gamma-wl "$R" "$G" "$B" >/dev/null 2>&1 &
            echo $! > "$PIDF"
            exit 0
        fi
        [ -f /run/z4os/gamma-wl.pid ] && kill "$(cat /run/z4os/gamma-wl.pid 2>/dev/null)" 2>/dev/null
        if [ ! -x "$HELPER" ]; then
            exit 1
        fi
        "$HELPER" "$R" "$G" "$B" 2>/dev/null
        ;;
    *)
        echo "用法: z4os-gamma get|apply   （gamma 由前端设置，这里只读取并重放）" >&2
        exit 2
        ;;
esac
