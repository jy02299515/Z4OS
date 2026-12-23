#!/bin/sh
# Z4OS eMMC install — 系统内入口：其他 → eMMC 工具（needs=kms；/apps/emmc-install）。
# 不再依赖 ROM 卡 APPS/Z4OS-EMMC-Install；单卡机型（如 AIS）也能用。
#
# 2026-12-24 死锁修复：工具会 FIFREEZE /data 与 /apps（/boot 只读）；冻结期间任何写 /data
# 的进程都会卡在 percpu_rwsem_wait（D 状态）。之前把日志/控制台放 /data/logs 导致工具在
# “冻结源数据”后自己写日志即死锁（eMMC 未开始写）。现在：
#   - 工具日志 Z4OS_EMMC_LOG → /run/z4os/emmc-install.log（/run 是 tmpfs，不被冻结）
#   - 工具/本脚本 stdout/stderr（被 supervisor 导到 /data/logs/game.log）→ exec 重定向到
#     /run/z4os/emmc-install.console.log（必须在启动工具前，冻结前完成）
#   - 冻结期间本脚本不 mkdir/cp/写任何 /data；解冻 + /boot remount rw 成功后才把 /run 日志
#     复制到 /data/logs/emmc-install.log，并把 console 追加到 /data/logs/game.log
#   - 其它 daemon（perfw/power led 等）冻结期间写 /data 会短暂 D，但解冻后自动恢复，不会阻塞工具
#
# 测试可覆盖（默认设备路径）：Z4OS_EMMC_RUN_DIR、Z4OS_EMMC_LOG_DIR、Z4OS_EMMC_LOG_NAME
DIR=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
RUNDIR=${Z4OS_EMMC_RUN_DIR:-/run/z4os}
LOGDIR=${Z4OS_EMMC_LOG_DIR:-/data/logs}
LOGNAME=${Z4OS_EMMC_LOG_NAME:-emmc-install.log}
RUN_LOG="$RUNDIR/$LOGNAME"
CONSOLE_LOG="$RUNDIR/emmc-install.console.log"
export HOME=/data
export XDG_RUNTIME_DIR=/run/z4os
export LD_LIBRARY_PATH=/usr/lib/mali/g29p1${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}
export SDL_VIDEODRIVER=kmsdrm
export Z4OS_EMMC_LOG="$RUN_LOG"

mkdir -p "$RUNDIR" 2>/dev/null || true
: > "$CONSOLE_LOG" 2>/dev/null || true
# 关键：在启动工具前把 stdout/stderr 从 /data/logs/game.log 切到 /run（tmpfs）；
# 从这一行起，本脚本/tool 的所有输出都只写 /run，直到 cleanup 解冻后才复制回 /data。
exec >>"$CONSOLE_LOG" 2>&1

echo "=== Z4OS eMMC install tool $(date '+%F %T') ===" >> "$RUN_LOG"
echo "run.sh: console=$CONSOLE_LOG runlog=$RUN_LOG"

cleanup() {
    _rc=$?
    trap - EXIT INT TERM HUP              # 防重入
    # 1) 先解冻（若已被外部解冻会返回 EINVAL，忽略）；解冻前绝不写 /data
    /usr/sbin/fsfreeze --unfreeze /data >/dev/null 2>&1
    /usr/sbin/fsfreeze --unfreeze /apps >/dev/null 2>&1
    # 2) 恢复 /boot 可写（工具预检/写入阶段会 remount ro）
    /bin/mount -o remount,rw /boot >/dev/null 2>&1
    sync
    # 3) 解冻后才允许写 /data：回拷贝日志（失败不影响退出码/流程）
    mkdir -p "$LOGDIR" 2>/dev/null
    cp -f "$RUN_LOG" "$LOGDIR/emmc-install.log" 2>/dev/null
    cp -f "$CONSOLE_LOG" "$LOGDIR/emmc-install.console.log" 2>/dev/null
    cat "$CONSOLE_LOG" >> "$LOGDIR/game.log" 2>/dev/null
    # 4) 恢复 idle（写 eMMC 可能 5~10 分钟无输入；结束后恢复自动关屏/待机）
    systemctl start z4os-idle >/dev/null 2>&1
    exit "$_rc"
}
trap cleanup EXIT
trap 'exit 143' INT TERM HUP

systemctl stop z4os-idle >/dev/null 2>&1
"$DIR/z4os-emmc-install" "$@"
rc=$?
echo "tool_exit=$rc" >> "$RUN_LOG"
exit "$rc"
