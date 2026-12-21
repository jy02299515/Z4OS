#!/usr/bin/env bash
# 编译内核 + DTB + 模块。产物落 out/kernel/。
set -euo pipefail
source "$(dirname "$0")/env.sh"

K="$SRC/kernel"
[ -d "$K" ] || { echo "缺少内核源码，先跑 10-fetch.sh" >&2; exit 1; }

LOG="$OUT/logs/kernel-$(date +%Y%m%d-%H%M%S).log"
mkdir -p "$OUT/logs"
echo "==> 配置 rockchip_linux_defconfig（日志: $LOG）"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" rockchip_linux_defconfig 2>&1 | tee "$LOG"

# ── 合入板级片段（bifrost GPU / exFAT / 日志上屏等）─────────────
# 以前靠 63-usbnet-build.sh 顺手合，导致单独跑本脚本会编出"没有 GPU 驱动"的内核。
if [ -f "$BOARD/kernel/z4os.config" ]; then
  echo "==> 合入板级内核片段: board/z4os/kernel/z4os.config"
  "$K/scripts/kconfig/merge_config.sh" -m -O "$K" "$K/.config" "$BOARD/kernel/z4os.config" 2>&1 | tail -5
  make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" olddefconfig 2>&1 | tail -3
  for o in MALI_BIFROST EXFAT_FS; do
    grep -E "^CONFIG_$o=y" "$K/.config" >/dev/null || echo "!! 警告：CONFIG_$o 未启用"
  done
else
  echo "!! 缺少 $BOARD/kernel/z4os.config，内核将没有 GPU 驱动" >&2
fi

# 板级 DTS：
#   官方 rk3562-ngp45h.dts 引用了仓库里不存在的 rk3562-darkos.dtsi，编不过 → 跳过它，
#   改用 03-dts-from-dtb.sh 从厂商 .orig DTB 反编译出的版本（一定完整）。
if [ -d "$SRC/dts/$DTS_PATH" ]; then
  echo "==> 合入其它板级 DTS（跳过 ngp45h，用反编译版）"
  for f in "$SRC/dts/$DTS_PATH"/rk3562-*; do
    case "$f" in *rk3562-ngp45h.dts) continue ;; esac
    cp -f "$f" "$K/arch/arm64/boot/dts/rockchip/" 2>/dev/null || true
  done
fi
if [ -f "$OUT/dts/rk3562-ngp45h-decompiled.dts" ]; then
  echo "==> 使用反编译版 ngp45h DTS"
  cp -f "$OUT/dts/rk3562-ngp45h-decompiled.dts" "$K/arch/arm64/boot/dts/rockchip/rk3562-ngp45h.dts"
else
  echo "!! 没有反编译版 ngp45h DTS，先跑 03-dts-from-dtb.sh" >&2
fi

# 注册板级 dtb 目标，否则 `make dtbs` 不会编译它
MK="$K/arch/arm64/boot/dts/rockchip/Makefile"
if ! grep -q 'rk3562-ngp45h.dtb' "$MK"; then
  echo "==> 注册 rk3562-ngp45h.dtb 到 dts Makefile"
  echo 'dtb-$(CONFIG_ARCH_ROCKCHIP) += rk3562-ngp45h.dtb' >> "$MK"
fi

# ── 开机画面：把生成的 logo PPM 换进内核树（必须先于编译）──
SCR_W="${SCR_W:-1024}"; SCR_H="${SCR_H:-768}"
LOGO_PPM="$OUT/splash/logo_${SCR_W}x${SCR_H}.ppm"
if [ ! -f "$LOGO_PPM" ]; then
  echo "==> 缺开机画面资源，先跑 25-splash.sh"
  bash "$(dirname "$0")/25-splash.sh" >/dev/null 2>&1 || true
fi
if [ -f "$LOGO_PPM" ]; then
  echo "==> 注入开机 logo: logo_${SCR_W}x${SCR_H}.ppm（$(du -h "$LOGO_PPM" | cut -f1)）"
  cp -f "$LOGO_PPM" "$K/drivers/video/logo/logo_linux_clut224.ppm"
else
  echo "!! 仍缺 logo PPM，内核将用默认 Tux" >&2
fi

echo "==> 编译 Image + dtbs + modules（-j$JOBS）"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" -j"$JOBS" Image dtbs modules 2>&1 | tee -a "$LOG" | tail -20

mkdir -p "$OUT/kernel"
cp -v "$K/arch/arm64/boot/Image" "$OUT/kernel/"

# DTB 必须走 fix-board-dts.py（LED 注入 / dr_mode / 音频修正），
# 不能用内核树里那份原始反编译 DTS 直接编 —— 否则会丢掉 power-leds，
# 而且历史上还混进过 rk628@50=disabled 的版本，直接把显示搞黑（无 /dev/dri）。
if [ -f "$OUT/dts/plain.dts" ] && [ -f "$BOARD/dts/fix-board-dts.py" ]; then
  echo "==> 用 fix-board-dts.py 生成板级 DTB"
  cp -f "$OUT/dts/plain.dts" /tmp/board-dtb.dts
  python3 "$BOARD/dts/fix-board-dts.py" /tmp/board-dtb.dts
  dtc -I dts -O dtb -o "$OUT/kernel/rk3562-ngp45h.dtb" /tmp/board-dtb.dts 2>/dev/null
  echo "    rk628@50 状态: $(grep -A3 'rk628@50 {' /tmp/board-dtb.dts | grep -m1 status)"
else
  cp -v "$K/arch/arm64/boot/dts/rockchip/rk3562-ngp45h.dtb" "$OUT/kernel/" 2>/dev/null || \
    echo "!! 没找到 rk3562-ngp45h.dtb"
fi

echo "==> 安装模块到 out/kernel/modules"
rm -rf "$OUT/kernel/modules"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" \
  INSTALL_MOD_PATH="$OUT/kernel/modules" modules_install 2>&1 | tail -3

echo "==> 产物"
ls -lh "$OUT/kernel/Image" "$OUT/kernel"/*.dtb 2>/dev/null || true
du -sh "$OUT/kernel/modules" 2>/dev/null || true
