#!/usr/bin/env bash
# initramfs 自带网络 + SSH 的镜像构建链
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HERE="$(dirname "$0")"

echo "########## 1. 基础 initramfs（先清空旧树）##########"
rm -rf "$OUT/initramfs-build/root"
bash "$HERE/05-initramfs.sh" 2>&1 | tail -2

echo "########## 2. 注入网络/SSH ##########"
bash "$HERE/64-initramfs-net.sh" 2>&1 | tail -6

echo "########## 3. 镜像 ##########"
export BOOT_MB=64 SYSTEM_MB=384
bash "$HERE/30-image.sh" "$OUT/z4os-tf-dev.img" 800 2>&1 | grep -E "==> 完成"
ls -lh "$OUT/z4os-tf-dev.img" "$OUT/initramfs.cpio.gz"
