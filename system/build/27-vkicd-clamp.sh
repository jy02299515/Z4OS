#!/usr/bin/env bash
# 27-vkicd-clamp.sh —— 编译 Vulkan ICD 包装层（把上报降级到 1.1）
set -euo pipefail
cd "$(dirname "$0")/.."
CROSS="${CROSS:-src/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-gcc}"
S=src/buildroot/output/staging
mkdir -p out/tools
"$CROSS" -O2 -Wall -Wextra -shared -fPIC \
    -o out/tools/libMaliVulkan-clamp.so tools/vk-icd-clamp.c \
    -I"$S/usr/include" -ldl
ls -l out/tools/libMaliVulkan-clamp.so | awk '{printf "    libMaliVulkan-clamp.so %d 字节\n", $5}'
