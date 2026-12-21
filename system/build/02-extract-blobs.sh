#!/usr/bin/env bash
# 从现机 u-boot.itb（已提取到 /tmp）中取出 FIT 子镜像，隔离存档为 blob。
# 这些是 RK3562 唯一无法源码自建的部分（BL31/ATF），单独存放、标注来源。
set -e
BLOB="$HOME/z4os/out/blobs"
ITB="${1:-/tmp/uboot.itb}"
mkdir -p "$BLOB"
[ -f "$ITB" ] || { echo "找不到 $ITB"; exit 1; }

idx=1
for name in bl31.elf atf-2.bin atf-3.bin optee.bin; do
  dumpimage -T flat_dt -p "$idx" -o "$BLOB/$name" "$ITB"
  idx=$((idx+1))
done

cd "$BLOB"
echo "--- 产物 ---"
ls -l
echo "--- 校验 ---"
sha256sum bl31.elf atf-2.bin atf-3.bin optee.bin
echo "--- 类型 ---"
file bl31.elf atf-2.bin atf-3.bin optee.bin 2>/dev/null || true
