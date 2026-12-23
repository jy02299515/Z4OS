#!/bin/sh
# DSperate（Nintendo DS/DSi 模拟器，开源 GPLv3）
# 有 ROM → 直接启动该 ROM；无 ROM → 启动 DS 固件菜单（它自己的界面）
export XDG_RUNTIME_DIR=/run/z4os
# 显示栈 → SDL 视频驱动：7 个 launcher 共用 /apps/emulators/lib/z4os-stack.sh
# （Z4OS_STACK=sway|wayland|wayland-input → wayland；kms/kmsdrm/空 → kmsdrm，空时按 platform.video_mode 兜底）
. /apps/emulators/lib/z4os-stack.sh
z4os_stack_sdl_video
export HOME=/media/roms/SAVES/nds2
mkdir -p "$HOME" 2>/dev/null
LOG=/data/logs/game.log
[ -f "$LOG" ] && [ "$(wc -c < "$LOG" 2>/dev/null || echo 0)" -gt 8388608 ] && : > "$LOG"
if [ -n "${1:-}" ]; then
    exec /apps/frontend/z4watch /apps/emulators/nds2/dsperate "$1"
else
    exec /apps/frontend/z4watch /apps/emulators/nds2/dsperate
fi
