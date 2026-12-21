#!/usr/bin/env bash
# 取出厂商引导二进制（L2 过渡用，不进发布物）。产物写进 out/uboot/。
#   来源 1: idbloader v107（官方备份文件）
#   来源 2: 16MiB bootarea 里的 u-boot.itb（按 FIT 头部 totalsize 精确截断）
set -euo pipefail
source "$(dirname "$0")/env.sh"

IDB_SRC="${IDB_SRC:-/mnt/f/NGP45/AURKNIX-NGP45H-emmc-idbloader-v107-20261024.bin}"
BOOTAREA="${BOOTAREA:-/mnt/f/NGP45/AURKNIX-NGP45H-emmc-bootarea-v107-20261024.bin}"
mkdir -p "$OUT/uboot"

[ -f "$IDB_SRC" ]   || { echo "缺 idbloader: $IDB_SRC" >&2; exit 1; }
[ -f "$BOOTAREA" ]  || { echo "缺 bootarea: $BOOTAREA" >&2; exit 1; }

cp -f "$IDB_SRC" "$OUT/uboot/idbloader.img"
echo "idbloader: $(stat -c %s "$OUT/uboot/idbloader.img") bytes"

# u-boot.itb 在 8MiB 偏移，占 8MiB–12MiB（p1 起点即 12MiB，不会溢出）。
# 该 FIT 的 totalsize 字段只覆盖头部（外挂数据），不能按它截断 → 固定取 4MiB。
OFF=$((8*1024*1024))
MAGIC=$(od -An -tx4 -j "$OFF" -N 4 --endian=big "$BOOTAREA" | tr -d ' ')
echo "FIT magic @8MiB: $MAGIC"
[ "$MAGIC" = "d00dfeed" ] || { echo "8MiB 处不是 FIT 镜像，停手" >&2; exit 1; }

dd if="$BOOTAREA" of="$OUT/uboot/u-boot.itb" bs=512 skip=$((OFF/512)) count=8192 status=none
echo "u-boot.itb: $(stat -c %s "$OUT/uboot/u-boot.itb") bytes (8MiB..12MiB 区段)"
dumpimage -l "$OUT/uboot/u-boot.itb" | head -6
