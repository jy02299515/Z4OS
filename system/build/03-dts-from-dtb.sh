#!/usr/bin/env bash
# 板级 DTS 基线：从厂商 DTB 反编译（官方 .dts 引用了仓库里不存在的 rk3562-darkos.dtsi，编不过）
set -euo pipefail
source "$(dirname "$0")/env.sh"

K="$SRC/kernel"
DTB="${1:-/mnt/z4flash/device_trees/rk3562-ngp45h.dtb.orig}"
[ -f "$DTB" ] || { echo "找不到 DTB: $DTB" >&2; exit 1; }

WORK="$OUT/dts"
mkdir -p "$WORK"
export DTC=/usr/bin/dtc

echo "==> 反编译 $DTB"
dtc -I dtb -O dts -o "$WORK/rk3562-ngp45h-decompiled.dts" "$DTB" 2>"$WORK/dtc.log" || true
grep -c '' "$WORK/rk3562-ngp45h-decompiled.dts" | sed 's/^/    行数: /'
grep -i -E 'warning' "$WORK/dtc.log" | head -5 || true

# 定点修正 vendor DTB 里带的两个问题（eMMC 限速、RK628 抢占 I2S 引脚）
if [ -f "$BOARD/dts/fix-board-dts.py" ]; then
  echo "==> 应用板级 DTS 修正"
  python3 "$BOARD/dts/fix-board-dts.py" "$WORK/rk3562-ngp45h-decompiled.dts"
fi

echo "==> 装进内核树（替换官方但编不过的那份）"
cp -f "$WORK/rk3562-ngp45h-decompiled.dts" "$K/arch/arm64/boot/dts/rockchip/rk3562-ngp45h.dts"

MK="$K/arch/arm64/boot/dts/rockchip/Makefile"
grep -q 'rk3562-ngp45h.dtb' "$MK" || echo 'dtb-$(CONFIG_ARCH_ROCKCHIP) += rk3562-ngp45h.dtb' >> "$MK"

echo "==> 只编 dtbs"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" -j"$JOBS" dtbs 2>&1 | tail -15

mkdir -p "$OUT/kernel"
cp -v "$K/arch/arm64/boot/dts/rockchip/rk3562-ngp45h.dtb" "$OUT/kernel/" 2>/dev/null || {
  echo "!! 仍未产出 dtb" >&2; exit 1; }
ls -lh "$OUT/kernel/rk3562-ngp45h.dtb"
