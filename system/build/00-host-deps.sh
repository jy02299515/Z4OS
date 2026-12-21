#!/usr/bin/env bash
# 装构建依赖（Debian/Ubuntu 系）。需 sudo。
set -euo pipefail
source "$(dirname "$0")/env.sh"

echo "==> 安装构建依赖"
sudo apt-get update
sudo apt-get install -y --no-install-recommends \
  build-essential git bc bison flex rsync \
  libssl-dev libncurses-dev libelf-dev libudev-dev \
  device-tree-compiler u-boot-tools \
  gcc-aarch64-linux-gnu binutils-aarch64-linux-gnu \
  gdisk dosfstools e2fsprogs squashfs-tools mtools \
  python3 python3-pip rsync curl wget ca-certificates \
  pkg-config autoconf automake libtool gettext \
  cpio unzip file

echo "==> 版本自检"
for t in gcc make dtc mkimage sgdisk mkfs.vfat mksquashfs "${CROSS}gcc"; do
  if ! command -v "$t" >/dev/null 2>&1; then
    echo "!! 缺少 $t" >&2
    MISSING=1
  fi
done
${CROSS}gcc --version | head -1
[ "${MISSING:-0}" = "1" ] && { echo "依赖不完整，请检查上面的缺失项" >&2; exit 1; }
echo "==> OK"
