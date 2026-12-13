#!/bin/sh
# WII / GC —— Dolphin（ROCKNIX 的 aarch64 nogui 版）
# 用法：run.sh <游戏路径>
#
# 输入方案（照搬 ROCKNIX，实测可用）：
#   1) gptokeyb 以 xbox360 模式创建虚拟手柄 "Microsoft X-Box 360 pad"
#   2) Dolphin 通过 evdev 读该虚拟设备（用 ROCKNIX 预置 profile）
#   3) 退出时 kill gptokeyb
# 显示：cage(Wayland) + Vulkan（fbdev 平台不显示、OGL 后端初始化失败）
set -u
GAME="${1:-}"
[ -n "$GAME" ] || { echo "dolphin: 需要游戏参数" >&2; exit 1; }

BASE=/apps/emulators/wii
HOME_DIR=/data/dolphin-home
CONF="$HOME_DIR/.config/dolphin-emu"
GPTO_DIR=/data/gptokeyb
mkdir -p "$CONF" "$HOME_DIR/.local/share" "$HOME_DIR/.cache" "$GPTO_DIR"

export HOME="$HOME_DIR"
export XDG_CONFIG_HOME="$HOME_DIR/.config"
export XDG_DATA_HOME="$HOME_DIR/.local/share"
export XDG_CACHE_HOME="$HOME_DIR/.cache"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export LC_ALL=C.UTF-8 LANG=C.UTF-8
export LD_LIBRARY_PATH="$BASE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_GAMECONTROLLERCONFIG_FILE="$GPTO_DIR/gamecontrollerdb.txt"

: "${DOLPHIN_GFX:=Vulkan}"
: "${DOLPHIN_PLATFORM:=wayland}"

GPTO_PID=""
cleanup() {
    [ -n "$GPTO_PID" ] && kill -9 "$GPTO_PID" 2>/dev/null
}
trap cleanup INT TERM HUP EXIT

# 清掉重复实例
for p in $(ls /proc | grep -E '^[0-9]+$'); do
    c=$(cat /proc/$p/comm 2>/dev/null)
    case "$c" in gptokeyb|dolphin-emu-nogui) kill -9 "$p" 2>/dev/null ;; esac
done

# 输入：gptokeyb 创建虚拟 Xbox 手柄（Dolphin 读它）
if [ -x "$BASE/bin/gptokeyb" ]; then
    "$BASE/bin/gptokeyb" -sudokill dolphin-emu-nogui xbox360 >/tmp/gptokeyb.log 2>&1 &
    GPTO_PID=$!
    echo "dolphin: gptokeyb started (pid $GPTO_PID, xbox360 mode)"
    sleep 2
else
    echo "dolphin: 缺少 gptokeyb，输入可能无效" >&2
fi

# Z4OS_SAVES_SWITCH：有卡 → 存档/NAND 放卡；无卡 → 回落 /data 默认
INI="$HOME_DIR/.config/dolphin-emu/Dolphin.ini"
if grep -q '"rom_mounted": *true' /run/z4os/platform.json 2>/dev/null && [ -d /media/roms/SAVES ]; then
    mkdir -p /media/roms/SAVES/dolphin/gci /media/roms/SAVES/dolphin/wii 2>/dev/null
    sed -i 's|^MemcardAPath = .*|MemcardAPath = /media/roms/SAVES/dolphin/MemoryCardA.JAP.raw|' "$INI" 2>/dev/null
    sed -i 's|^MemcardBPath = .*|MemcardBPath = /media/roms/SAVES/dolphin/MemoryCardB.JAP.raw|' "$INI" 2>/dev/null
    sed -i 's|^NANDRootPath = .*|NANDRootPath = /media/roms/SAVES/dolphin/wii|' "$INI" 2>/dev/null
    sed -i 's|^GCIFolderAPath = .*|GCIFolderAPath = /media/roms/SAVES/dolphin/gci|' "$INI" 2>/dev/null
else
    sed -i 's|^MemcardAPath = .*|MemcardAPath = |' "$INI" 2>/dev/null
    sed -i 's|^MemcardBPath = .*|MemcardBPath = |' "$INI" 2>/dev/null
    sed -i 's|^NANDRootPath = .*|NANDRootPath = |' "$INI" 2>/dev/null
    sed -i 's|^GCIFolderAPath = .*|GCIFolderAPath = |' "$INI" 2>/dev/null
fi
echo "dolphin: game=$GAME backend=$DOLPHIN_GFX platform=$DOLPHIN_PLATFORM"
/apps/frontend/z4watch "$BASE/dolphin-emu-nogui" -p "$DOLPHIN_PLATFORM" -v "$DOLPHIN_GFX" -e "$GAME"
RC=$?
cleanup
GPTO_PID=""
exit "$RC"
