#!/usr/bin/env bash
# 校验组好的镜像：GPT 一致性、引导区内容、各分区文件系统。
set -euo pipefail
source "$(dirname "$0")/env.sh"

IMG="${1:?用法: 31-verify-image.sh <镜像文件>}"
[ -f "$IMG" ] || { echo "找不到 $IMG" >&2; exit 1; }

echo "=== 大小 ==="
ls -l "$IMG"

echo
echo "=== GPT 校验（应无错误）==="
sgdisk -v "$IMG" 2>&1 | tail -6

echo
echo "=== 分区表 ==="
sgdisk -p "$IMG" 2>&1 | tail -8

echo
echo "=== 引导区 ==="
idb_off=$(( IDB_SEEK_SECT * 512 ))
idb_len=$(stat -c %s "$OUT/uboot/idbloader.img" 2>/dev/null || echo 0)
if [ "$idb_len" -gt 0 ]; then
  a=$(dd if="$IMG" bs=1 skip=$idb_off count=$idb_len status=none | md5sum | cut -d' ' -f1)
  b=$(md5sum "$OUT/uboot/idbloader.img" | cut -d' ' -f1)
  echo "idbloader @32KiB: img=$a  src=$b  $([ "$a" = "$b" ] && echo OK || echo MISMATCH)"
fi
ub_off=$(( UBOOT_SEEK_SECT * 512 ))
echo -n "u-boot.itb @8MiB magic: "
dd if="$IMG" bs=1 skip=$ub_off count=4 status=none | od -An -tx4 --endian=big

echo
echo "=== boot 分区（FAT）==="
WORK=$(mktemp -d); trap 'rm -rf "$WORK"' EXIT
dd if="$IMG" of="$WORK/boot.img" bs=512 skip=$(( PART_START_SECT )) count=$(( BOOT_MB * 2048 )) status=none
mdir -i "$WORK/boot.img" ::/ 2>&1 | head -12
echo "--- dtbs ---"
mdir -i "$WORK/boot.img" ::/dtbs 2>&1 | head -8
echo "--- extlinux ---"
mtype -i "$WORK/boot.img" ::/extlinux/extlinux.conf 2>&1 | head -6

echo
echo "=== system 分区（squashfs 头）==="
sys_off=$(( (PART_START_SECT + BOOT_MB * 2048) ))
dd if="$IMG" bs=512 skip=$sys_off count=8 status=none | od -An -tx1 | head -2

echo
echo "=== data 分区（ext4 超级块）==="
data_off=$(( PART_START_SECT + BOOT_MB * 2048 + SYSTEM_MB * 2048 ))
dd if="$IMG" of="$WORK/data_head.img" bs=512 skip="$data_off" count=16384 status=none
dumpe2fs -h "$WORK/data_head.img" 2>/dev/null | grep -E "Filesystem volume name|Block count|Block size|Filesystem features" | head -5 \
  || echo "（超级块读取失败）"
