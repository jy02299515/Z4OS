#!/usr/bin/env bash
# 25-splash.sh —— 生成开机画面资源并交叉编译 z4os-splash
#
# 产物：
#   out/splash/logo_<W>x<H>.ppm   内核启动 logo（<=224 色 P6）
#   out/splash/splash_assets.h    文字蒙版（编进二进制）
#   out/splash/splash_<W>x<H>.png 预览图
#   out/splash/z4os-splash        静态可执行（initramfs + rootfs 共用）
#
# 分辨率来自 board 配置（默认 1024x768）。换 16:9 板子只改这里。
set -euo pipefail
cd "$(dirname "$0")/.."

FONT="${FONT:-out/fonts/Audiowide-Regular.ttf}"
SCR_W="${SCR_W:-1024}"
SCR_H="${SCR_H:-768}"
TEXT_RATIO="${TEXT_RATIO:-0.62}"
TEXT_Y="${TEXT_Y:-0.44}"
OUT="out/splash"

CROSS="${CROSS:-src/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-gcc}"

[ -f "$FONT" ] || { echo "!! 缺字体: $FONT" >&2; exit 1; }
[ -x "$CROSS" ] || { echo "!! 缺交叉编译器: $CROSS" >&2; exit 1; }

mkdir -p "$OUT"

echo "==> 生成资源 ${SCR_W}x${SCR_H}"
python3 tools/gen-splash-assets.py \
    --font "$FONT" \
    --width "$SCR_W" --height "$SCR_H" \
    --text-ratio "$TEXT_RATIO" --text-y "$TEXT_Y" \
    --outdir "$OUT"

echo "==> 交叉编译 z4os-splash（静态）"
"$CROSS" -O2 -Wall -Wextra -static \
    -o "$OUT/z4os-splash" tools/z4os-splash.c \
    -I"$OUT" -lm

ls -l "$OUT/z4os-splash" | awk '{printf "    z4os-splash %d 字节\n", $5}'
file "$OUT/z4os-splash" | cut -c1-90
echo "==> 完成"
