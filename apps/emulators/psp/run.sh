#!/bin/sh
# PSP：自编 PPSSPP 1.20.4（SDL 2.30.12 自编，含 wayland Vulkan + GLES）
# 有 ROM → 启动该 ROM；无 ROM → 打开 PPSSPP 自己的界面
export HOME=/media/roms/SAVES/ppsspp
export XDG_CONFIG_HOME=/media/roms/SAVES/ppsspp/.config
# 注意：库目录必须带 /lib（这里才是自编 SDL，系统 SDL 的 Vulkan 窗口支持不全）
export LD_LIBRARY_PATH="/apps/libs/sdl2/lib:/usr/lib:/lib"
export SDL_VIDEODRIVER=wayland
export SDL_AUDIODRIVER=alsa
# Vulkan：显式指定系统 ICD + 隐式层路径
export VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/mali.json
export VK_ADD_IMPLICIT_LAYER_PATH=/usr/share/vulkan/implicit_layer.d
rm -f /dev/shm/PPSSPP_ID
if [ -n "${1:-}" ]; then
    exec /apps/frontend/z4watch /apps/emulators/psp/ppsspp-gles "$1"
else
    exec /apps/frontend/z4watch /apps/emulators/psp/ppsspp-gles
fi
