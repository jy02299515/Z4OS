#!/bin/sh
# Saturn（SS）—— Ymir 独立版（Vulkan 后端，系统 Mali 驱动）
#  $1 = ROM 路径；不给参数则打开 Ymir GUI（设置用，配虚拟鼠标）
#  SELECT+START = 退出（z4watch）
ROM="${1:-}"
export HOME=/data/ymir-home
export XDG_RUNTIME_DIR=/run/z4os
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_DATA_HOME="$HOME/.local/share"
# 存档切换：Ymir 的 BackupMemory/SaveStates 默认在 XDG_DATA_HOME/StrikerX3/Ymir；有卡→SAVES/saturn/ymir
[ -f /apps/emulators/lib/z4os-saves.sh ] && . /apps/emulators/lib/z4os-saves.sh
command -v z4os_save_link >/dev/null 2>&1 && z4os_save_link "$XDG_DATA_HOME/StrikerX3/Ymir" "/media/roms/SAVES/saturn/ymir" "ymir-data"
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=pulseaudio
# 2026-12-17：ALSA 设备由 PipeWire 占用（mono/pipewire 音频方案）→ SDL3 直接 ALSA 会 busy；
# 改走 pipewire-pulse（Pulse 兼容层）；没有 socket 时按需拉起。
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
export I_WANT_A_BROKEN_WAYLAND_UI=1
mkdir -p "$XDG_DATA_HOME/StrikerX3/Ymir/roms/ipl" 2>/dev/null
# 图形后端：全局 SDLRenderer（GLES）；UI 模式再加 SDL_RENDER_DRIVER=software（Vulkan/GLES 下移动光标重绘会黑块）
# 旧配置默认是 Vulkan → 自动改；全新配置用种子模板（Ymir.toml.seed），避免首启默认 Vulkan 闪屏
YCFG="$XDG_DATA_HOME/StrikerX3/Ymir/Ymir.toml"
if [ ! -f "$YCFG" ] && [ -f /apps/emulators/saturn-ymir/Ymir.toml.seed ]; then
    mkdir -p "$(dirname "$YCFG")"
    cp -f /apps/emulators/saturn-ymir/Ymir.toml.seed "$YCFG"
fi
if [ -f "$YCFG" ]; then
    sed -i "s/^GraphicsBackend = .*/GraphicsBackend = 'SDLRenderer'/" "$YCFG" 2>/dev/null
fi
# BIOS：优先用卡上 BIOS，其次用数据目录里已复制的
if [ -f /media/roms/BIOS/sega_101.bin ] && [ ! -f "$XDG_DATA_HOME/StrikerX3/Ymir/roms/ipl/sega_101.bin" ]; then
    cp -f /media/roms/BIOS/sega_101.bin /media/roms/BIOS/mpr-17933.bin "$XDG_DATA_HOME/StrikerX3/Ymir/roms/ipl/" 2>/dev/null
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
kill_leftovers() {
    for p in $(ls /proc | grep -E '^[0-9]+$'); do
        [ "$p" = "$$" ] && continue
        [ -r "/proc/$p/cmdline" ] || continue
        cl=$(tr '\0' ' ' < "/proc/$p/cmdline" 2>/dev/null)
        case "$cl" in *ymir*|*dwarfs*|*z4vmouse*) kill -9 "$p" 2>/dev/null;; esac
    done
}

boost

HELPER_PID=
if [ -z "$ROM" ] && [ -x /apps/frontend/z4vmouse ]; then
    Z4PAD=$(sed -n 's/.*"gamepad"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' /run/z4os/platform.json 2>/dev/null | head -1)
    [ -n "${Z4PAD:-}" ] || Z4PAD=/dev/input/event3
    /apps/frontend/z4vmouse -d "$Z4PAD" >/tmp/ymir-vmouse.log 2>&1 &
    HELPER_PID=$!
fi
cleanup() {
    [ -n "$HELPER_PID" ] && kill "$HELPER_PID" 2>/dev/null
    kill_leftovers
    restore
}
trap cleanup EXIT INT TERM

if [ -n "$ROM" ]; then
    /apps/frontend/z4watch /apps/emulators/apps/ymir.AppImage -f -d "$ROM"
else
    # UI 模式：软件 SDL renderer（GLES/Vulkan 下移动虚拟光标重绘会黑块撕裂）+ 强制全屏
    SDL_RENDER_DRIVER=software /apps/frontend/z4watch /apps/emulators/apps/ymir.AppImage -f
fi
cleanup
exit 0
