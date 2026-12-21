#!/usr/bin/env bash
# 拉取源码。可重复运行（已存在则跳过）。
set -euo pipefail
source "$(dirname "$0")/env.sh"

clone() { # clone <url> <branch> <dir> [depth]
  local url="$1" br="$2" dir="$3" depth="${4:-1}"
  if [ -d "$dir/.git" ]; then
    echo "==> 已存在: $dir"
    return 0
  fi
  echo "==> clone $url ($br) -> $dir"
  git clone --depth "$depth" -b "$br" "$url" "$dir"
}

mkdir -p "$SRC"

clone "$KERNEL_REPO"    "$KERNEL_BRANCH" "$SRC/kernel"
clone "$UBOOT_REPO"     "$UBOOT_BRANCH"  "$SRC/u-boot"

# Buildroot：LTS 分支名随年份变，失败时不中断其它下载
if [ ! -d "$SRC/buildroot/.git" ]; then
  echo "==> clone buildroot ($BUILDROOT_REF)"
  if ! git clone --depth 1 -b "$BUILDROOT_REF" "$BUILDROOT_REPO" "$SRC/buildroot"; then
    echo "!! Buildroot 分支 $BUILDROOT_REF 拉取失败。"
    echo "   请到 https://buildroot.org/download.html 查当前 LTS 分支名，"
    echo "   然后 BUILDROOT_REF=<分支名> build/10-fetch.sh 重跑。"
  fi
fi

# 板级 DTS：仓库很大，用稀疏检出只拿 dts 目录
if [ ! -d "$SRC/dts/.git" ]; then
  echo "==> 稀疏拉取板级 DTS ($DTS_BRANCH)"
  git clone --depth 1 --filter=blob:none --sparse -b "$DTS_BRANCH" "$DTS_REPO" "$SRC/dts" || \
    echo "!! DTS 仓库拉取失败（可后补，不影响内核编译）"
  if [ -d "$SRC/dts/.git" ]; then
    git -C "$SRC/dts" sparse-checkout set "$DTS_PATH" || true
    ls -l "$SRC/dts/$DTS_PATH" 2>/dev/null | head -20 || true
  fi
fi

# 外挂驱动（AIC8800 USB Wi-Fi）与 GPU 用户态 blob（两个来源都可，取到即可）
if [ ! -d "$SRC/aic8800/.git" ]; then
  git clone --depth 1 https://github.com/shenmintao/aic8800dc.git "$SRC/aic8800" 2>/dev/null || \
    git clone --depth 1 https://github.com/goecho/aic8800_linux_drvier.git "$SRC/aic8800" 2>/dev/null || \
    echo "!! AIC8800 驱动未拉到，稍后手动处理"
fi

echo "==> 源码清单"
du -sh "$SRC"/* 2>/dev/null || true
