#!/usr/bin/env bash
# 把 AURKNIX（来自 F 盘的 systemonly 镜像 /flash 分区）重排成 eMMC 尺寸的镜像。
#
# 布局沿用 eMMC 现状：
#   raw 64 扇区      idbloader
#   raw 16384 扇区   u-boot.itb
#   p1  16384..      uboot   4MiB   （覆盖 u-boot 区域，保持与厂商一致）
#   p2  24576..      boot    64MiB  FAT32
#   p3  ...          AURKNIX 1660MiB vfat（KERNEL + SYSTEM + extlinux + device_trees）
#   p4  ...          STORAGE 剩余   ext4
#
# 关键：强制 p3 的 FAT 卷 ID = 16104656（对应 UUID 1610-4656），
#       p4 的 ext4 UUID = c6dc5414-c893-4a42-bc52-94e7e1c3a747，
#       这样 AURKNIX 的 extlinux.conf（boot=UUID / disk=UUID）无需修改。
set -euo pipefail
source "$(dirname "$0")/env.sh"

SRC_FLASH="${SRC_FLASH:-/mnt/z4flash}"
IMG="${1:-$OUT/aurknix-emmc.img}"
TOTAL_SEC=7733248                 # eMMC 实际扇区数
VFA_UUID=16104656                 # 卷序列号（blkid 显示为 1610-4656）
EXT4_UUID=c6dc5414-c893-4a42-bc52-94e7e1c3a747

[ -d "$SRC_FLASH" ] || { echo "找不到 $SRC_FLASH，先跑 04-mount-vendor.sh" >&2; exit 1; }
[ -f "$OUT/uboot/idbloader.img" ] || { echo "缺 idbloader，先跑 06-vendor-boot.sh" >&2; exit 1; }

echo "==> 创建 $IMG (${TOTAL_SEC} 扇区 = $((TOTAL_SEC*512/1024/1024)) MiB)"
rm -f "$IMG"
truncate -s "$((TOTAL_SEC * 512))" "$IMG"

# 分区（与 eMMC 现状对齐）
P2_START=24576                      # 12MiB
P2_SIZE=$((64 * 2048))              # 64MiB
P3_START=$((P2_START + P2_SIZE))
P3_SIZE=$((1660 * 2048))            # 1660MiB
P4_START=$((P3_START + P3_SIZE))
P4_SIZE=$((TOTAL_SEC - 34 - P4_START))

echo "==> GPT"
sgdisk --zap-all "$IMG" >/dev/null
sgdisk -n 1:16384:24575            -t 1:8300 -c 1:uboot   "$IMG" >/dev/null
sgdisk -n 2:${P2_START}:+64M       -t 2:0c00 -c 2:boot    "$IMG" >/dev/null
sgdisk -n 3:${P3_START}:+1660M     -t 3:0c00 -c 3:AURKNIX "$IMG" >/dev/null
sgdisk -n 4:${P4_START}:0          -t 4:8300 -c 4:STORAGE "$IMG" >/dev/null

W=$(mktemp -d); trap 'rm -rf "$W"' EXIT

# ── p2 boot：放 AURKNIX 的开机图与 dtb 备份（非必需，保持可用）──
echo "==> 构建 p2 boot (FAT32)"
truncate -s 64MiB "$W/boot.img"
mkfs.vfat -F 32 -n BOOT "$W/boot.img" >/dev/null
mkdir -p "$W/bt"
for f in logo.bmp logo_kernel.bmp battery_0.bmp; do
  [ -f "$SRC_FLASH/$f" ] && cp "$SRC_FLASH/$f" "$W/bt/"
done
[ -d "$SRC_FLASH/device_trees" ] && cp -r "$SRC_FLASH/device_trees" "$W/bt/"
[ -n "$(ls -A "$W/bt")" ] && mcopy -s -i "$W/boot.img" "$W/bt"/* ::/

# ── p3 AURKNIX：KERNEL + SYSTEM + extlinux + 资产 ──
echo "==> 构建 p3 AURKNIX (FAT32, UUID 1610-4656)"
truncate -s 1660MiB "$W/aur.img"
mkfs.vfat -F 32 -n AURKNIX -i "$VFA_UUID" "$W/aur.img" >/dev/null
mkdir -p "$W/aur"
cp "$SRC_FLASH/KERNEL" "$SRC_FLASH/SYSTEM" "$W/aur/"
for f in KERNEL.md5 SYSTEM.md5; do [ -f "$SRC_FLASH/$f" ] && cp "$SRC_FLASH/$f" "$W/aur/"; done
cp -r "$SRC_FLASH/extlinux" "$SRC_FLASH/device_trees" "$W/aur/"
for f in logo.bmp logo_kernel.bmp dtb_selector.py dtbselect; do
  [ -f "$SRC_FLASH/$f" ] && cp "$SRC_FLASH/$f" "$W/aur/"
done
for f in "$SRC_FLASH"/battery_*.bmp; do [ -f "$f" ] && cp "$f" "$W/aur/"; done
mcopy -s -i "$W/aur.img" "$W/aur"/* ::/
echo "   p3 占用: $(du -sh "$W/aur" | cut -f1)"

# ── p4 STORAGE：ext4，UUID 与 TF 卡一致 ──
echo "==> 构建 p4 STORAGE (ext4, ${P4_SIZE} 扇区)"
truncate -s "$((P4_SIZE * 512))" "$W/stor.img"
mkdir -p "$W/empty"
mke2fs -q -t ext4 -L STORAGE -U "$EXT4_UUID" -m 1 -d "$W/empty" "$W/stor.img"

# ── 写入 ──
echo "==> 写入各段"
dd if="$OUT/uboot/idbloader.img" of="$IMG" bs=512 seek=64 conv=notrunc status=none
[ -f "$OUT/uboot/u-boot.itb" ] && dd if="$OUT/uboot/u-boot.itb" of="$IMG" bs=512 seek=16384 conv=notrunc status=none
dd if="$W/boot.img" of="$IMG" bs=512 seek=$P2_START conv=notrunc status=none
dd if="$W/aur.img"  of="$IMG" bs=512 seek=$P3_START conv=notrunc status=none
dd if="$W/stor.img" of="$IMG" bs=512 seek=$P4_START conv=notrunc status=none

echo "==> 校验"
sgdisk -v "$IMG" 2>&1 | tail -3
sgdisk -p "$IMG" | tail -7
ls -lh "$IMG"
