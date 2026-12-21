#!/usr/bin/env bash
# 编译兜底 UI（z4os-fallback-ui）
#
# 为什么必须单独成一步：
#   61-rootfs-inject.sh 只在文件存在时拷贝，缺了会「静默跳过」。
#   一旦镜像里没有这个二进制，前端未配置/写错时 supervisor 会 exec 一个不存在的路径
#   → sh 返回 127 → 走崩溃分支 → 屏幕黑屏循环。兜底 UI 就白写了。
#
# 用法: bash build/84-fallback-ui.sh
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HOST="$SRC/buildroot/output/host"
STAGING="$HOST/aarch64-buildroot-linux-gnu/sysroot"
CC="$HOST/bin/aarch64-buildroot-linux-gnu-gcc"
SRC_C="$Z4OS_ROOT/tools/z4os-fallback-ui.c"
OUTBIN="$OUT/tools/z4os-fallback-ui"

[ -f "$SRC_C" ] || { echo "缺源码: $SRC_C" >&2; exit 1; }
[ -f "$STAGING/usr/lib/libSDL2.so" ] || {
    echo "缺 libSDL2（先编 buildroot 的 sdl2）" >&2; exit 1; }

mkdir -p "$OUT/tools" /tmp/z4os-fallback-build
cp -f "$SRC_C" /tmp/z4os-fallback-build/fallback.c
sed -i 's/\r$//' /tmp/z4os-fallback-build/fallback.c

"$CC" -O2 -Wall -o "$OUTBIN" /tmp/z4os-fallback-build/fallback.c \
    -I"$STAGING/usr/include" -I"$STAGING/usr/include/SDL2" \
    -L"$STAGING/usr/lib" -lSDL2 -lSDL2_ttf -lm

echo "==> 产出:"
ls -lh "$OUTBIN"
file "$OUTBIN" | sed 's/, BuildID.*//'
