#!/bin/sh
# 3DS（Azahar AppImage）
#  $1 = ROM 路径；不给参数则打开 Azahar 图形界面（设置用）
#  有 ROM  → gptokeyb 键盘映射（游戏手柄）
#  无 ROM  → z4vmouse 虚拟鼠标（左摇杆光标 / A 左键 / B 右键）
#  SELECT+START = 退出（z4watch）
ROM="${1:-}"
export HOME=/data/azahar-home
export XDG_RUNTIME_DIR=/run/z4os
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_DATA_HOME="$HOME/.local/share"
# 存档切换：Azahar 的 NAND/SDMC/即时存档都在 XDG_DATA_HOME → 有卡放卡 SAVES/3ds/data；无卡回落 /data
[ -f /apps/emulators/lib/z4os-saves.sh ] && . /apps/emulators/lib/z4os-saves.sh
command -v z4os_save_link >/dev/null 2>&1 && z4os_save_link "$XDG_DATA_HOME" "/media/roms/SAVES/3ds/data" "azahar-data"
export QT_QPA_PLATFORM=wayland
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=alsa
mkdir -p "$XDG_CONFIG_HOME" "$XDG_DATA_HOME" 2>/dev/null

GPU=/sys/class/devfreq/ff320000.gpu
DDR=/sys/class/devfreq/dmc
boost() {
    [ -w "$GPU/governor" ] && { echo performance > "$GPU/governor" 2>/dev/null; echo 900000000 > "$GPU/min_freq" 2>/dev/null; }
    sleep 0.2
    mn=$(cat "$GPU/min_freq" 2>/dev/null)
    if [ -n "$mn" ] && [ "$mn" -lt 850000000 ] 2>/dev/null; then
        echo 800000000 > "$GPU/min_freq" 2>/dev/null
    fi
    [ -w "$DDR/governor" ] && { echo performance > "$DDR/governor" 2>/dev/null; echo 1056000000 > "$DDR/min_freq" 2>/dev/null; }
}
restore() {
    [ -w "$GPU/governor" ] && { echo simple_ondemand > "$GPU/governor" 2>/dev/null; echo 300000000 > "$GPU/min_freq" 2>/dev/null; }
    [ -w "$DDR/governor" ] && { echo simple_ondemand > "$DDR/governor" 2>/dev/null; echo 324000000 > "$DDR/min_freq" 2>/dev/null; }
}
kill_leftovers() {
    for p in $(ls /proc | grep -E '^[0-9]+$'); do
        [ "$p" = "$$" ] && continue
        cl=$(tr '\0' ' ' < /proc/$p/cmdline 2>/dev/null)
        case "$cl" in *azahar*|*dwarfs*|*z4vmouse*) kill -9 "$p" 2>/dev/null;; esac
    done
}

boost

HELPER_PID=
if [ -n "$ROM" ]; then
    GPTK=/apps/emulators/portmaster/PortMaster/gptokeyb
    if [ -x "$GPTK" ]; then
        "$GPTK" -1 azahar -c /apps/emulators/3ds/3ds.gptk >/tmp/3ds-gptk.log 2>&1 &
        HELPER_PID=$!
    fi
else
    if [ -x /apps/frontend/z4vmouse ]; then
        Z4PAD=$(sed -n 's/.*"gamepad"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' /run/z4os/platform.json 2>/dev/null | head -1)
        [ -n "${Z4PAD:-}" ] || Z4PAD=/dev/input/event3
        /apps/frontend/z4vmouse -d "$Z4PAD" >/tmp/3ds-vmouse.log 2>&1 &
        HELPER_PID=$!
    fi
fi
cleanup() {
    [ -n "$HELPER_PID" ] && kill "$HELPER_PID" 2>/dev/null
    kill_leftovers
    restore
}
trap cleanup EXIT INT TERM

if [ -n "$ROM" ]; then
    /apps/frontend/z4watch /apps/emulators/apps/azahar.AppImage -f "$ROM"
else
    /apps/frontend/z4watch /apps/emulators/apps/azahar.AppImage
fi
cleanup
exit 0
