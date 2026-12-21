#!/usr/bin/env bash
# 编译 SDL2 测试客户端 sdlhello（aarch64，Buildroot 工具链）
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HOST="$SRC/buildroot/output/host"
STAGING="$HOST/aarch64-buildroot-linux-gnu/sysroot"
CC="$HOST/bin/aarch64-buildroot-linux-gnu-gcc"
OUTDIR="$OUT/tools"
mkdir -p "$OUTDIR" /tmp/sdlhello-build
cd /tmp/sdlhello-build

[ -f "$STAGING/usr/lib/libSDL2.so" ] || { echo "缺 libSDL2.so（先编 sdl2）" >&2; exit 1; }

cp -f "/mnt/g/DSH工作区/Z4OS/tools/sdlhello.c" sdlhello.c
sed -i 's/\r$//' sdlhello.c

"$CC" -O2 -Wall -o "$OUTDIR/sdlhello" sdlhello.c \
    -I"$STAGING/usr/include" -I"$STAGING/usr/include/SDL2" \
    -L"$STAGING/usr/lib" -lSDL2 -lSDL2_ttf -lGLESv2 -lm

echo "==> 产出:"
ls -lh "$OUTDIR/sdlhello"
file "$OUTDIR/sdlhello" | sed 's/, BuildID.*//'
