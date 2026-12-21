#!/usr/bin/env bash
# Z4OS 构建参数单一来源。用法: source build/env.sh
# 所有脚本都从这里取参数，改这里即可，不要在各脚本里硬编码。

export Z4OS_ROOT="${Z4OS_ROOT:-$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)}"
export SRC="$Z4OS_ROOT/src"
export OUT="$Z4OS_ROOT/out"
export BOARD="$Z4OS_ROOT/board/z4os"

# ── 源码分支 ───────────────────────────────────────────────
export KERNEL_REPO="${KERNEL_REPO:-https://github.com/rockchip-linux/kernel.git}"
export KERNEL_BRANCH="${KERNEL_BRANCH:-develop-6.1}"      # RK3562 维护最勤的一条
export UBOOT_REPO="${UBOOT_REPO:-https://github.com/rockchip-linux/u-boot.git}"
export UBOOT_BRANCH="${UBOOT_BRANCH:-next-dev}"           # 含 rk3562 与 sdram_rk3562.c
export BUILDROOT_REPO="${BUILDROOT_REPO:-https://gitlab.com/buildroot.org/buildroot.git}"
export BUILDROOT_REF="${BUILDROOT_REF:-2025.02.x}"        # 若拉起失败，改成当前 LTS 分支名
export DTS_REPO="${DTS_REPO:-https://github.com/AveyondFly/distribution_rocknix.git}"
export DTS_BRANCH="${DTS_BRANCH:-next}"
export DTS_PATH="${DTS_PATH:-projects/ROCKNIX/devices/RK356X/linux/dts/rockchip}"

# ── 工具链 ────────────────────────────────────────────────
export CROSS="${CROSS:-aarch64-linux-gnu-}"
export JOBS="${JOBS:-$(nproc 2>/dev/null || echo 4)}"

# ── 分区参数（单位 MiB，可按需改，见方案 §5.2）─────────────
export BOOT_MB="${BOOT_MB:-128}"
export SYSTEM_MB="${SYSTEM_MB:-1152}"
export APPS_MB="${APPS_MB:-1792}"
export TOTAL_MB="${TOTAL_MB:-3776}"     # 0 = 填满目标设备

# ── 引导偏移（Rockchip BootROM 约定，勿改）────────────────
export IDB_SEEK_SECT=64                 # 32KiB
export UBOOT_SEEK_SECT=16384            # 8MiB
export PART_START_SECT=24576            # 12MiB，第一个分区起点

mkdir -p "$SRC" "$OUT" "$OUT/blobs" "$OUT/logs"
