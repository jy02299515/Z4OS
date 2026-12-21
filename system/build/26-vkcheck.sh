#!/usr/bin/env bash
# 26-vkcheck.sh —— 编译 z4os-vkcheck（报告 Mali blob 的真实 Vulkan 能力）
set -euo pipefail
cd "$(dirname "$0")/.."
CROSS="${CROSS:-src/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-gcc}"
S=src/buildroot/output/staging
mkdir -p out/tools
"$CROSS" -O2 -Wall -Wextra -o out/tools/z4os-vkcheck tools/z4os-vkcheck.c \
    -I"$S/usr/include" -L"$S/usr/lib" -lvulkan
ls -l out/tools/z4os-vkcheck | awk '{printf "    z4os-vkcheck %d 字节\n", $5}'
