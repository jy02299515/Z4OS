#!/bin/sh
# PS1 —— DuckStation 独立版（上游 arm64 AppImage，已解包）
#
# 为什么用独立版而不是 libretro 核心：独立版有完整 Vulkan/OpenGL 后端、
# 分辨率倍频、纹理替换等，且是上游原生 aarch64 构建。
#
# 显示栈：NEEDS=wayland（cage 提供 Wayland，Qt 走 wayland 平台插件）
# 配置/存档：HOME 放 /data（ext4），memcard/savestate 由 settings.ini 指到卡上
set -u
ROM="$1"

BASE=/apps/emulators/psx
APP="$BASE/squashfs-root/AppRun"

export HOME="/data/duckstation"   # 强制：supervisor 会给 /root，Qt/fontconfig 需要可写 HOME
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_CACHE_HOME="$HOME/.cache"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
mkdir -p "$XDG_CONFIG_HOME/duckstation" "$XDG_CACHE_HOME/fontconfig" 2>/dev/null

# Qt 要求 UTF-8 locale（系统没装 locale 数据，用 C.UTF-8）
export LC_ALL=C.UTF-8 LANG=C.UTF-8

export LD_LIBRARY_PATH="$BASE/extra-libs:$BASE/squashfs-root/usr/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# 字体（复用系统已配好的 fontconfig，避免 Qt 找字体失败）
export FONTCONFIG_FILE=/apps/fonts/fonts.conf
export FONTCONFIG_PATH=/etc/fonts

# Vulkan：Mali-G52 的 ICD
export VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/mali.json
export VK_ADD_IMPLICIT_LAYER_PATH=/usr/share/vulkan/implicit_layer.d

# Qt 平台：优先 wayland；没有 wayland 时退回 xcb(Xwayland)
if [ -n "${WAYLAND_DISPLAY:-}" ]; then
    export QT_QPA_PLATFORM=wayland
else
    export QT_QPA_PLATFORM=${QT_QPA_PLATFORM:-xcb}
fi
export QT_QPA_PLATFORMTHEME=none
export SDL_VIDEODRIVER=wayland

[ -x "$APP" ] || { echo "duckstation: 找不到 $APP" >&2; exit 1; }

# -batch: 退出时关闭整机；-nogui: 不显示 Qt 主窗口，直接进游戏；-fastboot: 跳过 BIOS 自检动画
exec /apps/frontend/z4watch "$APP" -batch -nogui -fullscreen -fastboot -- "$ROM"
