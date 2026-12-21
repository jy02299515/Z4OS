#!/usr/bin/env bash
# 编译 z4os-dtbselect —— Z4OS 机型（DTB）选择器（改 extlinux.conf 的 DEFAULT）
# 用法: bash build/89-dtbselect.sh
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HOST="$SRC/buildroot/output/host"
CC="$HOST/bin/aarch64-buildroot-linux-gnu-gcc"
SRC_C="$BOARD/src/z4os-dtbselect.c"
OUTBIN="$OUT/tools/z4os-dtbselect"

[ -f "$SRC_C" ] || { echo "缺源码: $SRC_C" >&2; exit 1; }
mkdir -p "$OUT/tools"
"$CC" -O2 -Wall -Wextra -static -o "$OUTBIN" "$SRC_C"
ls -lh "$OUTBIN"