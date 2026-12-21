#!/usr/bin/env bash
# 在 WSL 内初始化构建树（ext4 上，不在 NTFS）
set -e

echo "==> 安装缺失依赖"
sudo -n apt-get update -qq
sudo -n apt-get install -y -qq --no-install-recommends \
  u-boot-tools device-tree-compiler gdisk dosfstools e2fsprogs squashfs-tools \
  bc bison flex libssl-dev libncurses-dev libelf-dev cpio rsync unzip file

echo "==> 建 ~/z4os"
mkdir -p "$HOME/z4os"
SRC_WIN="/mnt/g/DSH工作区/Z4OS"
for d in build board collect; do
  if [ -d "$SRC_WIN/$d" ]; then
    cp -r "$SRC_WIN/$d" "$HOME/z4os/"
    echo "   copied $d"
  fi
done

echo "==> 修 CRLF 与执行位"
find "$HOME/z4os" -name '*.sh' -exec sed -i 's/\r$//' {} \;
find "$HOME/z4os" -name '*.sh' -exec chmod +x {} \;

echo "==> 结果"
ls -la "$HOME/z4os"
for t in mkimage dtc sgdisk mksquashfs aarch64-linux-gnu-gcc; do
  printf '%s: ' "$t"; command -v "$t"
done
df -h "$HOME" | tail -1
