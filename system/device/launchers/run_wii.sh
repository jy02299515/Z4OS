#!/bin/sh
# WII / GC —— Dolphin（ROCKNIX 的 aarch64 nogui 版）
# 用法：run.sh <游戏路径>
#
# 输入：z4os-inputnorm 的统一虚拟手柄 retrogame_joypad；
#       Dolphin 通过 evdev 直读（Device = evdev/0/retrogame_joypad），使用自身映射。
#       Wii Remote 统一横握（Options/Sideways Wiimote = True），不再使用 gptokeyb。
# 配置：每次启动从 apps/emulators/wii/config/ seed WiimoteNew.ini、GCPadNew.ini、GFX.ini，
#       保证 /data 被清后也能恢复；NGC（ngc/gamecube/gc 目录）启用 GCPad1（SIDevice0=6）。
# 画幅：4:3 屏（AIS/NGP 等 1024x768）强制 4:3；16:9 屏走 Auto。
# 显示：cage(Wayland) + Vulkan（fbdev 平台不显示、OGL 后端初始化失败）
set -u
GAME="${1:-}"
# 存档切换 helper（有卡→ROM 卡；无卡→内部 /data）
[ -f /apps/emulators/lib/z4os-saves.sh ] && . /apps/emulators/lib/z4os-saves.sh
[ -n "$GAME" ] || { echo "dolphin: 需要游戏参数" >&2; exit 1; }

BASE=/apps/emulators/wii
HOME_DIR=/data/dolphin-home
CONF="$HOME_DIR/.config/dolphin-emu"
mkdir -p "$CONF" "$HOME_DIR/.local/share" "$HOME_DIR/.local/share/dolphin-emu" "$HOME_DIR/.cache"

export HOME="$HOME_DIR"
export XDG_CONFIG_HOME="$HOME_DIR/.config"
export XDG_DATA_HOME="$HOME_DIR/.local/share"
export XDG_CACHE_HOME="$HOME_DIR/.cache"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export LC_ALL=C.UTF-8 LANG=C.UTF-8
export LD_LIBRARY_PATH="$BASE/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

: "${DOLPHIN_GFX:=Vulkan}"
: "${DOLPHIN_PLATFORM:=wayland}"

# 清掉重复实例（仅清理进程，不启动 gptokeyb；保留对旧版残留 gptokeyb 的清理）
for p in $(ls /proc | grep -E '^[0-9]+$'); do
    c=$(cat /proc/$p/comm 2>/dev/null)
    case "$c" in gptokeyb|dolphin-emu-nogui) kill -9 "$p" 2>/dev/null ;; esac
done

# 输入/画面配置：从 apps 固化（/data 被清也能恢复）
for cfg in WiimoteNew.ini GCPadNew.ini GFX.ini; do
    if [ -f "$BASE/config/$cfg" ]; then
        cp -f "$BASE/config/$cfg" "$CONF/$cfg" 2>/dev/null
    fi
done

# 画幅：4:3 屏强制 4:3（AspectRatio=2），宽屏走 Auto（0）
SCREEN_LINE=$(grep -m1 '"screen"' /run/z4os/platform.json 2>/dev/null || true)
SW=$(printf '%s\n' "$SCREEN_LINE" | sed -n 's/.*"w": *\([0-9][0-9]*\).*/\1/p')
SH=$(printf '%s\n' "$SCREEN_LINE" | sed -n 's/.*"h": *\([0-9][0-9]*\).*/\1/p')
if [ -n "$SW" ] && [ -n "$SH" ] && [ "$SW" -gt 0 ] && [ "$SH" -gt 0 ]; then
    if [ $((SW * 3)) -le $((SH * 4)) ]; then
        sed -i 's/^AspectRatio *=.*/AspectRatio = 2/' "$CONF/GFX.ini" 2>/dev/null
    else
        sed -i 's/^AspectRatio *=.*/AspectRatio = 0/' "$CONF/GFX.ini" 2>/dev/null
    fi
fi

# SI 设备：NGC 目录游戏启用 GCPad1（GC 手柄）；Wii 目录关闭 SI 占位，使用 Wii Remote
INI="$HOME_DIR/.config/dolphin-emu/Dolphin.ini"
case "$GAME" in
    */ngc/*|*/gamecube/*|*/gc/*) SI_DEVICE=6 ;;
    *) SI_DEVICE=0 ;;
esac
if grep -q '^SIDevice0 *=' "$INI" 2>/dev/null; then
    sed -i "s|^SIDevice0 *=.*|SIDevice0 = $SI_DEVICE|" "$INI"
elif grep -q '^\[Core\]' "$INI" 2>/dev/null; then
    sed -i "/^\[Core\]/a SIDevice0 = $SI_DEVICE" "$INI"
else
    printf '\n[Core]\nSIDevice0 = %s\n' "$SI_DEVICE" >> "$INI"
fi

# 存档切换：有卡 → GC/Wii 存档目录软链到卡；无卡 → 换回 /data 真实目录（StateSaves 见下方 helper）
GC="$HOME_DIR/.local/share/dolphin-emu/GC"
WII="$HOME_DIR/.local/share/dolphin-emu/Wii"
CARD=/media/roms/SAVES/dolphin
if grep -q '"rom_mounted": *true' /run/z4os/platform.json 2>/dev/null && [ -d /media/roms/SAVES ]; then
    mkdir -p "$CARD/gc" "$CARD/wii" "$CARD/gci" 2>/dev/null
    if [ -e "$GC" ] && [ ! -L "$GC" ]; then cp -a "$GC/." "$CARD/gc/" 2>/dev/null; rm -rf "$GC"; fi
    if [ -e "$WII" ] && [ ! -L "$WII" ]; then cp -a "$WII/." "$CARD/wii/" 2>/dev/null; rm -rf "$WII"; fi
    [ -L "$GC" ] || ln -s "$CARD/gc" "$GC"
    [ -L "$WII" ] || ln -s "$CARD/wii" "$WII"
    sed -i 's|^MemcardAPath = .*|MemcardAPath = /media/roms/SAVES/dolphin/gc/MemoryCardA.JAP.raw|' "$INI" 2>/dev/null
    sed -i 's|^MemcardBPath = .*|MemcardBPath = /media/roms/SAVES/dolphin/gc/MemoryCardB.JAP.raw|' "$INI" 2>/dev/null
    sed -i 's|^NANDRootPath = .*|NANDRootPath = '"$CARD"'/wii|' "$INI" 2>/dev/null
    sed -i 's|^GCIFolderAPath = .*|GCIFolderAPath = '"$CARD"'/gci|' "$INI" 2>/dev/null
else
    [ -L "$GC" ] && { rm -f "$GC"; mkdir -p "$GC"; }
    [ -L "$WII" ] && { rm -f "$WII"; mkdir -p "$WII"; }
    sed -i 's|^MemcardAPath = .*|MemcardAPath = |' "$INI" 2>/dev/null
    sed -i 's|^MemcardBPath = .*|MemcardBPath = |' "$INI" 2>/dev/null
    sed -i 's|^NANDRootPath = .*|NANDRootPath = |' "$INI" 2>/dev/null
    sed -i 's|^GCIFolderAPath = .*|GCIFolderAPath = |' "$INI" 2>/dev/null
fi
# 即时存档 StateSaves 同样切卡：有卡→/media/roms/SAVES/dolphin/states；无卡→内部真实目录
if command -v z4os_save_link >/dev/null 2>&1; then
    z4os_save_link "$HOME_DIR/.local/share/dolphin-emu/StateSaves" "$CARD/states" "dolphin-states"
fi
echo "dolphin: game=$GAME backend=$DOLPHIN_GFX platform=$DOLPHIN_PLATFORM"
/apps/frontend/z4watch "$BASE/dolphin-emu-nogui" -p "$DOLPHIN_PLATFORM" -v "$DOLPHIN_GFX" -e "$GAME"
exit $?
