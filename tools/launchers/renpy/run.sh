#!/bin/sh
# RENPY —— Ren'Py（视觉小说引擎）启动器
#   引擎：/apps/emulators/renpy（官方 ARM Linux SDK，多游戏共用一套引擎）
#   用法：run.sh <游戏目录>
#
# 关键点（实测得出）：
#   * Ren'Py 的 pygame 层默认 dlopen `libGL.so.1`（桌面 GL），我们只有 GLES，
#     必须用 SDL_OPENGL_LIBRARY / SDL_EGL_LIBRARY 把它指到 GLES + EGL
#   * Ren'Py 8.6 用 SDL3，其 KMSDRM 后端走原子模式设置，需要 CRTC 的 ACTIVE 属性，
#     我们的 Rockchip 内核缺该属性 → `Flip failed: no crtc property: active`
#     → 优先使用 Ren'Py 8.5.x（SDL2，legacy modeset，不需要 ACTIVE）
set -u
GAME="${1:-}"
[ -n "$GAME" ] || { echo "renpy: 需要游戏目录参数" >&2; exit 1; }
[ -d "$GAME" ] || { echo "renpy: 游戏目录不存在: $GAME" >&2; exit 1; }

BASE=/apps/emulators/renpy
HOME_DIR=/data/renpy-home
NAME=$(basename "$GAME")
SAVE="/media/roms/SAVES/renpy/$NAME"

[ -x "$BASE/renpy.sh" ] || { echo "renpy: 缺少 $BASE/renpy.sh" >&2; exit 1; }

mkdir -p "$HOME_DIR/.config" "$HOME_DIR/.cache" "$HOME_DIR/.local/share"
export HOME="$HOME_DIR"
export XDG_CONFIG_HOME="$HOME_DIR/.config"
export XDG_CACHE_HOME="$HOME_DIR/.cache"
export XDG_DATA_HOME="$HOME_DIR/.local/share"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export LC_ALL=C.UTF-8 LANG=C.UTF-8

# KMS 直连（不套合成器）：SDL2 的 kmsdrm 后端走 legacy modeset，兼容我们的内核
# 显示栈判断走共享库 /apps/emulators/lib/z4os-stack.sh；Z4OS_RENPY_VIDEO 显式覆盖仍优先
. /apps/emulators/lib/z4os-stack.sh
if z4os_stack_is_wayland && [ -z "${Z4OS_RENPY_VIDEO:-}" ]; then
    export SDL_VIDEODRIVER=wayland
else
    export SDL_VIDEODRIVER="${Z4OS_RENPY_VIDEO:-kmsdrm}"
fi
export RENPY_RENDERER="${Z4OS_RENPY_RENDERER:-gles2}"
export SDL_OPENGL_LIBRARY=/usr/lib/libGLESv2.so.2
export SDL_EGL_LIBRARY=/usr/lib/libEGL.so.1

# 清掉遗留 gptokeyb（Ren'Py 自己读 SDL 手柄/键盘，不需要映射）
for p in $(ls /proc | grep -E '^[0-9]+$'); do
    [ "$(cat /proc/$p/comm 2>/dev/null)" = "gptokeyb" ] && kill -9 "$p" 2>/dev/null
done

# 存档：不传 --savedir，让 Ren'Py 用默认位置（<游戏>/game/saves）
# 理由：实测传了 --savedir 后 Ren'Py 仍会在游戏目录里写一份（8.6 的 sync 机制），
#       两份并存容易不同步；统一用游戏目录更直观（游戏目录在卡上，可写）
echo "renpy: game=$GAME video=$SDL_VIDEODRIVER renderer=$RENPY_RENDERER saves=<game>/game/saves"
exec /apps/frontend/z4watch "$BASE/renpy.sh" "$GAME"
