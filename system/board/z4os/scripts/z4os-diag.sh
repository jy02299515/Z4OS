#!/bin/sh
# Z4OS 早期诊断：systemd 一起来就把状态写到 boot 分区
# 用于"屏幕无登录界面"这类问题定位。

# 找 boot 分区（rootfs 里 /boot 可能没挂上）
if ! mountpoint -q /boot 2>/dev/null; then
    mkdir -p /boot
    for d in /dev/mmcblk1p1 /dev/mmcblk0p1 /dev/mmcblk2p1; do
        [ -b "$d" ] || continue
        mount -t vfat -o rw "$d" /boot 2>/dev/null || continue
        [ -f /boot/Image ] || [ -d /boot/extlinux ] && break
        umount /boot 2>/dev/null
    done
fi

LOG=/boot/z4os-diag.log
{
    echo "===== Z4OS systemd diag ====="
    echo "time: $(date -u +%Y-%m-%dT%H:%M:%SZ)"
    echo "cmdline: $(cat /proc/cmdline)"
    echo "pid1: $(cat /proc/1/comm 2>/dev/null)"
    echo
    echo "--- system state"
    systemctl is-system-running 2>&1
    echo
    echo "--- failed units"
    systemctl --failed --no-legend --no-pager 2>&1
    echo
    echo "--- pending jobs"
    systemctl list-jobs --no-legend --no-pager 2>&1
    echo
    echo "--- getty / tty"
    systemctl status getty@tty0.service --no-pager -n 10 2>&1
    ls -l /dev/tty0 /dev/tty1 /dev/console 2>&1
    echo
    echo "--- mounts"
    cat /proc/mounts | grep -E "boot|data|sysroot" 
    echo
    echo "--- leds"
    ls /sys/class/leds/ 2>&1
    echo
    echo "--- dmesg tail 120"
    dmesg | tail -120
    echo "===== end ====="
} > "$LOG" 2>&1
sync
