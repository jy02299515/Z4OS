#!/bin/sh
# DC —— Flycast 独立版（Vulkan + 系统 mali 驱动）
#  $1 = ROM 路径；不给参数则打开 Flycast GUI（GUI 本身支持手柄导航，不需要虚拟鼠标）
#  SELECT+START = 退出（z4watch）
ROM="${1:-}"
export HOME=/data/flycast-home
export XDG_RUNTIME_DIR=/run/z4os
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_DATA_HOME="$HOME/.local/share"
# 存档切换：Flycast 的 SavePath/SavestatePath/VMUPath 默认空 → 落 XDG_DATA_HOME/flycast；有卡→SAVES/dc/data
[ -f /apps/emulators/lib/z4os-saves.sh ] && . /apps/emulators/lib/z4os-saves.sh
command -v z4os_save_link >/dev/null 2>&1 && z4os_save_link "$XDG_DATA_HOME/flycast" "/media/roms/SAVES/dc/data" "flycast-data"
export QT_QPA_PLATFORM=wayland
export SDL_VIDEODRIVER=wayland
# 禁用 SDL2 Wayland 客户端装饰（libdecor）：否则 1024x768 窗口内容被扣成 1016x728 → 画面上移 + 底部黑条
export SDL_VIDEO_WAYLAND_ALLOW_LIBDECOR=0
export SDL_AUDIODRIVER=pulseaudio
# 2026-12-17：ALSA 设备由 PipeWire 占用（mono/pipewire 音频方案）→ SDL2 直接 ALSA 会
# "Device or resource busy" 无声。改走 pipewire-pulse（Pulse 兼容层）；没有 socket 时按需拉起。
export PIPEWIRE_RUNTIME_DIR=/run/z4os
if [ ! -S /run/z4os/pulse/native ] && [ -x /usr/bin/pipewire-pulse ]; then
    # 2026-12-19 修复退出黑屏：cage 靠 primary-client 管道 HANGUP 判断"应用树全退"；
    # 这里若带着继承的 fd 起常驻 pipewire-pulse，游戏退出后它还握着管道写端 → cage 永不退出。
    # 起 daemon 前关掉所有 fd>2（只留 0/1/2 并重定向），让它彻底脱离应用树的 fd。
    # 用嵌套 sh -c 关 fd：不能在被 sh 读着的脚本子 shell 里关（会连脚本 fd 一起关掉，
    # 后面的 export/exec 就读不到了）；sh -c 的脚本来自 argv，关 fd>2 安全。
    sh -c '
        for _pfd in /proc/self/fd/*; do
            _n=${_pfd##*/}
            [ "$_n" -gt 2 ] 2>/dev/null && eval "exec $_n>&-" 2>/dev/null
        done
        export XDG_RUNTIME_DIR=/run/z4os PIPEWIRE_RUNTIME_DIR=/run/z4os
        exec nohup /usr/bin/pipewire-pulse >/tmp/pipewire-pulse.log 2>&1 </dev/null
    ' &
    i=0
    while [ "$i" -lt 15 ]; do
        [ -S /run/z4os/pulse/native ] && break
        sleep 0.2
        i=$((i + 1))
    done
fi
mkdir -p "$XDG_CONFIG_HOME/flycast" "$XDG_DATA_HOME/flycast" 2>/dev/null
# 全屏：配置里 fullscreen=no + maximized=yes 会被 SDL 按带装饰窗口裁成 1016x728（上移+底部黑条）
# → 固定 fullscreen=yes；缺配置时用种子模板（emu.cfg.seed）
FC="$XDG_CONFIG_HOME/flycast/emu.cfg"
if [ ! -f "$FC" ] && [ -f /apps/emulators/dc-flycast/emu.cfg.seed ]; then
    cp -f /apps/emulators/dc-flycast/emu.cfg.seed "$FC"
fi
if [ -f "$FC" ]; then
    sed -i -E 's/^fullscreen = .*/fullscreen = yes/' "$FC" 2>/dev/null
fi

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
# AppImage(FUSE) 会留下 mount/dwarfs 进程，退出时清掉，否则 cage 卡住
kill_leftovers() {
    for p in $(ls /proc | grep -E '^[0-9]+$'); do
        [ "$p" = "$$" ] && continue
        [ -r "/proc/$p/cmdline" ] || continue
        cl=$(tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null)
        case "$cl" in *flycast*|*dwarfs*|*z4vmouse*) kill -9 "$p" 2>/dev/null;; esac
    done
}

boost

cleanup() {
    kill_leftovers
    restore
}
trap cleanup EXIT INT TERM

if [ -n "$ROM" ]; then
    /apps/frontend/z4watch /apps/emulators/apps/flycast.AppImage "$ROM"
else
    /apps/frontend/z4watch /apps/emulators/apps/flycast.AppImage
fi
cleanup
exit 0
