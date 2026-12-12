#!/bin/sh
# RPG Maker MV（NW.js）启动器
#
# 注意：Chromium/NW.js 的 profile 里 SingletonLock 是**符号链接**，
# 而 ROM 卡是 exFAT（不支持软链）→ profile 必须放 /data（ext4），否则：
#   Failed to create .../SingletonLock: Operation not permitted
#   Failed to create a ProcessSingleton → rc=21
#
# 兼容性修复：部分汉化/打包工具会把 package.json 的 "name" 写成空字符串，
# 而 NW.js 强制要求非空 name，启动会报：
#   required value name is missing or invalid
# 这里在启动前自动补一个合法 name（首次备份为 package.json.z4os.bak）。
export Z4OS_NWJS_OZONE=wayland
export Z4OS_NWJS_GPU="${Z4OS_NWJS_GPU:-gles}"
export Z4OS_NWJS_HOME="${Z4OS_NWJS_HOME:-/data/nwhome}"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export SDL_VIDEODRIVER=wayland
mkdir -p "$Z4OS_NWJS_HOME" 2>/dev/null

GAME="${1:-}"
[ -n "$GAME" ] || { echo "rpgmk-mv: 缺少游戏目录" >&2; exit 2; }

PKG="$GAME/package.json"
if [ -f "$PKG" ] && grep -qE '"name"[[:space:]]*:[[:space:]]*""' "$PKG"; then
    [ -f "$PKG.z4os.bak" ] || cp -f "$PKG" "$PKG.z4os.bak" 2>/dev/null
    base=$(basename "$GAME")
    safe=$(printf '%s' "$base" | tr 'A-Z' 'a-z' | tr -cs 'a-z0-9._-' '-' | sed 's/^-*//; s/-*$//')
    [ -n "$safe" ] || safe="z4os-game"
    sed -i -E "s/\"name\"[[:space:]]*:[[:space:]]*\"\"/\"name\": \"$safe\"/" "$PKG"
    echo "rpgmk-mv: package.json 的 name 为空，已补为 '$safe'（备份 package.json.z4os.bak）"
fi

exec /apps/frontend/z4watch /opt/nwjs/z4os-nw "$GAME"
