#!/usr/bin/env bash
# WSL 内的统一执行入口：同步 G 盘脚本 → 以固定根目录执行指定脚本。
# 用法（WSL 内）: sudo bash ~/z4os/run.sh <脚本名> [参数...]
set -e
SRC="/mnt/g/DSH工作区/Z4OS"
Z4OS_ROOT=/home/jy022/z4os
export Z4OS_ROOT

mkdir -p "$Z4OS_ROOT/build" "$Z4OS_ROOT/board"
cp -f "$SRC"/build/*.sh "$Z4OS_ROOT/build/" 2>/dev/null || true
cp -rf "$SRC"/board/. "$Z4OS_ROOT/board/"
find "$Z4OS_ROOT/build" -name '*.sh' -exec sed -i 's/\r$//' {} +
chmod +x "$Z4OS_ROOT/build"/*.sh

cd "$Z4OS_ROOT"
exec bash "$Z4OS_ROOT/build/$1" "${@:2}"
