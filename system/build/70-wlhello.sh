#!/usr/bin/env bash
# 编译最小 Wayland 测试客户端 wlhello（aarch64，用 Buildroot 工具链）
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HOST="$SRC/buildroot/output/host"
STAGING="$HOST/aarch64-buildroot-linux-gnu/sysroot"
CC="$HOST/bin/aarch64-buildroot-linux-gnu-gcc"
SCANNER="$HOST/bin/wayland-scanner"
WLDIR="$STAGING/usr/share/wayland-protocols"
OUTDIR="$OUT/tools"
mkdir -p "$OUTDIR" /tmp/wlhello-build
cd /tmp/wlhello-build

[ -x "$SCANNER" ] || { echo "缺 wayland-scanner: $SCANNER" >&2; exit 1; }
XML=$(find "$WLDIR" -name xdg-shell.xml 2>/dev/null | head -1)
[ -n "$XML" ] || { echo "缺 xdg-shell.xml（在 $WLDIR 下）" >&2; exit 1; }
echo "==> 协议: $XML"

"$SCANNER" client-header "$XML" xdg-shell-client-protocol.h
"$SCANNER" private-code  "$XML" xdg-shell-protocol.c

cp -f "/mnt/g/DSH工作区/Z4OS/tools/wlhello.c" wlhello.c
sed -i 's/\r$//' wlhello.c

"$CC" -O2 -Wall -o "$OUTDIR/wlhello" wlhello.c xdg-shell-protocol.c \
    -I. -I"$STAGING/usr/include" \
    -L"$STAGING/usr/lib" -lwayland-client

echo "==> 产出:"
ls -lh "$OUTDIR/wlhello"
file "$OUTDIR/wlhello" | sed 's/, BuildID.*//'
