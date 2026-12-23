#!/bin/sh
# 启动 Z4OS 前端 / 模拟器
#
# 三种模式，由 /data/config/frontend.mode 决定（缺省 kmsdrm）：
#
#   kmsdrm  ：前端直接独占 DRM（不跑合成器）。SDL2 程序首选：
#             SDL_VIDEODRIVER=kmsdrm，2D/GLES 都可用，帧率最好，依赖最少。
#   weston  ：跑 weston（DRM 后端 + XWayland），前端可以：
#               - 作为 Wayland 客户端（WAYLAND_DISPLAY=wayland-0）
#               - 或作为 X11 客户端（DISPLAY=:0）← 老 ports / 只认 X11 的模拟器
#   cage    ：cage 合成器（Wayland，单窗口 kiosk，无 XWayland）
#
# 前端命令来自 /data/config/frontend.cmd 第一行（或 /boot/frontend.cmd）。
#
# 注意：kmsdrm / weston 都独占 DRM，同一时刻只能有一个；
#       模拟器全屏时前端应退出，退出后 service 会把它再拉起来（Restart=always）。

set -u

MODE=$(head -1 /data/config/frontend.mode 2>/dev/null | tr -d '\r')
[ -n "$MODE" ] || MODE=sway   # 2026-12-24 缺省 sway

CMD=""
if [ -f /data/config/frontend.cmd ]; then
    CMD=$(head -1 /data/config/frontend.cmd | tr -d '\r')
fi
if [ -z "$CMD" ] && [ -f /boot/frontend.cmd ]; then
    CMD=$(head -1 /boot/frontend.cmd | tr -d '\r')
fi

mkdir -p /run/z4os 2>/dev/null
chmod 700 /run/z4os 2>/dev/null
export XDG_RUNTIME_DIR=/run/z4os
# 只读 rootfs：把缓存指到 tmpfs，避免 fontconfig 报 "No writable cache directories"
export XDG_CACHE_HOME=/run/z4os/cache
mkdir -p "$XDG_CACHE_HOME" 2>/dev/null

case "$MODE" in
cage)
    export XKB_CONFIG_ROOT=/usr/share/X11/xkb
    export WLR_LIBINPUT_NO_DEVICES=1
    if [ -z "$CMD" ]; then
        echo "Z4OS: [cage] 没有配置前端，空闲等待"
        exec /usr/bin/cage -- /bin/sleep 86400
    fi
    echo "Z4OS: [cage] 启动前端: $CMD"
    exec /usr/bin/cage -- "$CMD"
    ;;

weston)
    if [ -z "$CMD" ]; then
        echo "Z4OS: [weston] 没有配置前端，只跑合成器"
    fi
    echo "Z4OS: [weston] 启动 weston(DRM+XWayland)…"
    /usr/bin/weston --backend=drm --xwayland --socket=wayland-0 \
                    --idle-time=0 >>/run/z4os/weston.log 2>&1 &
    WPID=$!
    # 等 socket 就绪（最多 5 秒）
    i=0
    while [ $i -lt 50 ]; do
        [ -S /run/z4os/wayland-0 ] && break
        sleep 0.1
        i=$((i + 1))
    done
    echo "Z4OS: [weston] 就绪（wayland-0: $([ -S /run/z4os/wayland-0 ] && echo 是 || echo 否)）"
    if [ -z "$CMD" ]; then
        wait $WPID
        exit $?
    fi
    echo "Z4OS: [weston] 运行: $CMD"
    DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 SDL_VIDEODRIVER=wayland "$CMD"
    RC=$?
    echo "Z4OS: [weston] 前端退出 rc=$RC，关闭 weston"
    kill $WPID 2>/dev/null
    exit $RC
    ;;

*)
    # ── kmsdrm 模式（默认）──
    export SDL_VIDEODRIVER=kmsdrm
    if [ -z "$CMD" ]; then
        echo "Z4OS: [kmsdrm] 没有配置前端，空闲等待（屏幕保持黑）"
        echo "Z4OS: 把前端命令写进 /data/config/frontend.cmd 即可"
        exec /bin/sleep 86400
    fi
    echo "Z4OS: [kmsdrm] 启动前端: $CMD"
    exec "$CMD"
    ;;
esac
