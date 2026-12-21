#!/usr/bin/env bash
# 只读挂载厂商镜像（幂等）：F 盘 → /mnt/f，镜像 p1 → /mnt/z4flash
set -euo pipefail
IMG=/mnt/f/NGP45/AURKNIX-NGP45H-systemonly-20261024.img

if ! mountpoint -q /mnt/f; then
  sudo mkdir -p /mnt/f
  sudo mount -t drvfs F: /mnt/f
  echo "mounted F: -> /mnt/f"
fi

if mountpoint -q /mnt/z4flash; then
  echo "已挂载 /mnt/z4flash"; exit 0
fi

sudo mkdir -p /mnt/z4flash
LOOP=$(sudo losetup -j "$IMG" | head -1 | cut -d: -f1)
if [ -z "$LOOP" ]; then
  LOOP=$(sudo losetup -Pf --show -r "$IMG")
fi
sudo mount -o ro "${LOOP}p1" /mnt/z4flash
echo "mounted ${LOOP}p1 -> /mnt/z4flash"
ls /mnt/z4flash | head -10
