#!/usr/bin/env bash
# 编译 z4os-inputnorm —— 按机型归一化 evdev（Pocket AIS -> NGP45H 规范键码）
# 用法: bash build/88-inputnorm.sh
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

HOST="$SRC/buildroot/output/host"
CC="$HOST/bin/aarch64-buildroot-linux-gnu-gcc"
SRC_C="$BOARD/src/z4os-inputnorm.c"
OUTBIN="$OUT/tools/z4os-inputnorm"

[ -f "$SRC_C" ] || { echo "缺源码: $SRC_C" >&2; exit 1; }
mkdir -p "$OUT/tools"
"$CC" -O2 -Wall -Wextra -static -o "$OUTBIN" "$SRC_C"
ls -lh "$OUTBIN"