#!/bin/sh
# Z4OS eMMC install — ROM-card APPS entry (needs=kms).
# Removable: delete the Z4OS-EMMC-Install folder on the ROM card.
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export HOME=/data
export XDG_RUNTIME_DIR=/run/z4os
export LD_LIBRARY_PATH=/usr/lib/mali/g29p1${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export SDL_VIDEODRIVER=kmsdrm
export Z4OS_EMMC_LOG="$DIR/emmc-install.log"

cleanup() {
    # 写 eMMC 可能 5~10 分钟无输入；先停 idle，避免它关背光/挂起
    systemctl start z4os-idle >/dev/null 2>&1
    # Fallback if the tool was killed/crashed: thaw source mounts and restore /boot rw.
    /usr/sbin/fsfreeze --unfreeze /data >/dev/null 2>&1
    /usr/sbin/fsfreeze --unfreeze /apps >/dev/null 2>&1
    /bin/mount -o remount,rw /boot >/dev/null 2>&1
    sync
}
trap cleanup EXIT
trap 'exit 143' INT TERM HUP

echo "=== Z4OS eMMC install tool $(date '+%F %T') ===" >> "$Z4OS_EMMC_LOG"
systemctl stop z4os-idle >/dev/null 2>&1
"$DIR/z4os-emmc-install" "$@"
rc=$?
cleanup
trap - EXIT INT TERM HUP
echo "tool_exit=$rc" >> "$Z4OS_EMMC_LOG"
# Keep a copy in /data/logs for later inspection (after thaw /data is writable again).
mkdir -p /data/logs 2>/dev/null
cp -f "$Z4OS_EMMC_LOG" /data/logs/emmc-install.log 2>/dev/null
exit $rc
