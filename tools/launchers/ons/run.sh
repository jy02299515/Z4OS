#!/bin/sh
# ONScripter：-r 指定游戏目录；需要 SDL2_image/mixer（在 /apps/libs/sdl2extra）
# 只追加自己的额外库；不能前置 /usr/lib，否则会顶掉 supervisor 选的 GPU 驱动
export LD_LIBRARY_PATH="/apps/libs/sdl2extra${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# 显示栈 → SDL 视频驱动：7 个 launcher 共用 /apps/emulators/lib/z4os-stack.sh
# （Z4OS_STACK=sway|wayland|wayland-input → wayland；kms/kmsdrm/空 → kmsdrm，空时按 platform.video_mode 兜底）
. /apps/emulators/lib/z4os-stack.sh
z4os_stack_sdl_video
export SDL_AUDIODRIVER=alsa     # 镜像已无 pipewire-pulse，改回 ALSA 直写
export HOME=/media/roms/SAVES/ons
mkdir -p "$HOME"
cd /apps/emulators/ons || exit 1
exec /apps/frontend/z4watch ./onscripter -r "$1"
