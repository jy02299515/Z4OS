#!/bin/sh
# 开机 ~25s 后的诊断快照（排查 SDIO/WiFi 用）
sleep 25
{
  echo "=== $(date -u +%Y-%m-%dT%H:%M:%SZ) late diag ==="
  echo "--- dmesg ---"
  dmesg
  echo "--- lsmod ---"
  lsmod
  echo "--- /sys/bus/sdio/devices ---"
  ls /sys/bus/sdio/devices 2>&1
  echo "--- /sys/class/net ---"
  ls /sys/class/net 2>&1
  echo "--- /sys/bus/mmc/devices ---"
  ls /sys/bus/mmc/devices 2>&1
} > /boot/z4os-latediag.log 2>&1