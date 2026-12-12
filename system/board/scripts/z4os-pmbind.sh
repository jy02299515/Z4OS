#!/bin/sh
# z4os-pmbind.sh —— 让 PortMaster 游戏脚本能找到 controlfolder
#
# 背景（P0-12）：
#   PM 的 ports/*.sh 默认推算 controlfolder=/storage/roms/ports/PortMaster，
#   但我们的卡挂在 /media/roms，且卡上该目录只有数据（config/themes/libs），
#   没有 control.txt → `source $controlfolder/control.txt` 失败，游戏起不来。
#
# 做法：
#   把 /apps/emulators/portmaster/PortMaster（含 control.txt、PortMaster.sh）
#   bind 到 /media/roms/ports/PortMaster。
#   根分区上另有软链 /roms 和 /storage/roms → /media/roms（打进 squashfs）。
#
# 幂等：已挂载则直接返回 0；卡未插/目录不存在则安静跳过（返回 0）。
set -u

SRC=/apps/emulators/portmaster/PortMaster
MNT=/media/roms
DST="$MNT/ports/PortMaster"

[ -d "$SRC" ] || exit 0
mountpoint -q "$MNT" 2>/dev/null || exit 0

# 并发保护：pmbind.service 与 z4os-frontend 的 ExecStartPre 会同时调用本脚本，
# 没锁会重复挂载（实测出现三层叠加）
LOCK=/run/z4os/pmbind.lock
mkdir -p /run/z4os 2>/dev/null
if ! mkdir "$LOCK" 2>/dev/null; then
    exit 0        # 另一个实例正在处理
fi
trap 'rmdir "$LOCK" 2>/dev/null' EXIT INT TERM

# 已经挂过（任何路径）就不再挂：按源设备+PortMaster 判断，避免路径差异导致误判
if grep -q "PortMaster" /proc/mounts 2>/dev/null; then
    exit 0
fi

mkdir -p "$MNT/ports" 2>/dev/null || exit 0
mkdir -p "$DST" 2>/dev/null || exit 0

if mountpoint -q "$DST" 2>/dev/null; then
    exit 0
fi

if mount --bind "$SRC" "$DST" 2>/dev/null; then
    echo "z4os-pmbind: bound $SRC -> $DST"
    exit 0
fi

# 挂不上不算致命：前端照样能起，只是 PM 游戏会缺 control.txt
echo "z4os-pmbind: bind failed ($SRC -> $DST)" >&2
exit 1
