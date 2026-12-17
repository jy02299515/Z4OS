#!/bin/sh
# ONScripter：-r 指定游戏目录；需要 SDL2_image/mixer（在 /apps/libs/sdl2extra）
# 只追加自己的额外库；不能前置 /usr/lib，否则会顶掉 supervisor 选的 GPU 驱动
export LD_LIBRARY_PATH="/apps/libs/sdl2extra${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=kmsdrm
export SDL_AUDIODRIVER=alsa     # 镜像已无 pipewire-pulse，改回 ALSA 直写
export HOME=/media/roms/SAVES/ons
mkdir -p "$HOME"
cd /apps/emulators/ons || exit 1
exec /apps/frontend/z4watch ./onscripter -r "$1"
