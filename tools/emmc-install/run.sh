#!/bin/sh
# Z4OS eMMC install — 系统内入口：其他 → eMMC 工具（needs=kms；/apps/emmc-install）。
# 不再依赖 ROM 卡 APPS/Z4OS-EMMC-Install；单卡机型（如 AIS）也能用。
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
export HOME=/data
export XDG_RUNTIME_DIR=/run/z4os
export LD_LIBRARY_PATH=/usr/lib/mali/g29p1${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export SDL_VIDEODRIVER=kmsdrm
mkdir -p /data/logs 2>/dev/null
export Z4OS_EMMC_LOG=/data/logs/emmc-install.log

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
exit $rc
