#!/usr/bin/env bash
# 编译硬件 gamma 应用工具（z4os-gamma-apply）
#
# 背景：VOP2 的 gamma LUT 是 CRTC 级状态，游戏 drmSetMaster + 自己 modeset 后
# 内核会复位它。实测**非 master 也能提交 GAMMA_LUT**，所以游戏起来后由
# supervisor 调 z4os-gamma apply 重放即可。
#
# 用法: bash build/86-gamma.sh
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HOST="$SRC/buildroot/output/host"
STAGING="$HOST/aarch64-buildroot-linux-gnu/sysroot"
CC="$HOST/bin/aarch64-buildroot-linux-gnu-gcc"
SRC_C="$Z4OS_ROOT/tools/z4os-gamma-apply.c"
OUTBIN="$OUT/tools/z4os-gamma-apply"

[ -f "$SRC_C" ] || { echo "缺源码: $SRC_C" >&2; exit 1; }
[ -f "$STAGING/usr/lib/libdrm.so" ] || { echo "缺 libdrm（先编 libdrm）" >&2; exit 1; }

mkdir -p "$OUT/tools"
"$CC" -O2 -Wall -o "$OUTBIN" "$SRC_C" \
    -I"$STAGING/usr/include" -I"$STAGING/usr/include/libdrm" \
    -L"$STAGING/usr/lib" -ldrm

echo "==> 产出:"
ls -lh "$OUTBIN"

# 2026-12-24: sway(Wayland) ?? gamma ?? wlr-gamma-control ???????
WL_DIR="$Z4OS_ROOT/tools/gamma-wl"
"$CC" -O2 -Wall -o "$OUT/tools/z4os-gamma-wl" "$Z4OS_ROOT/tools/z4os-gamma-wl.c" \
    "$WL_DIR/wlr-gamma-control-unstable-v1-protocol.c" \
    -I"$WL_DIR" -I"$STAGING/usr/include" -L"$STAGING/usr/lib" -lwayland-client -lm
ls -lh "$OUT/tools/z4os-gamma-wl"
