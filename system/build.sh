#!/usr/bin/env bash
# build.sh —— Z4OS 系统侧一键构建
#
# 用法:
#   ./system/build.sh                 # 完整构建
#   ./system/build.sh kernel          # 只编内核 + DTB + U-Boot
#   ./system/build.sh rootfs          # 只做 buildroot + rootfs 注入
#   ./system/build.sh image [日期]    # 只重打镜像
#   ./system/build.sh check           # 只跑自检（31 段）
#
# 前置:
#   system/scripts/fetch-sources.sh        # 拉源码（浅克隆，按 sources.lock）
#   system/scripts/fetch-blobs.sh ...      # 取 ATF/OP-TEE（见 docs/blobs.md）
#   libmali *.so 放入 buildroot-external/package/z4os-libmali/files/
#
# 产物: system/output/z4os-baseline-<日期>-v<N>.img (+ .sha256 / .manifest.txt)
set -euo pipefail

HERE=$(cd "$(dirname "$0")" && pwd)          # => system/
# shellcheck disable=SC1091
source "$HERE/build/env.sh"

STEP="${1:-all}"
DATE="${2:-$(date +%Y%m%d)}"
B="$Z4OS_ROOT/build"

say() { printf '\n\033[1m==> %s\033[0m\n' "$*"; }

need_sources() {
    miss=""
    for d in kernel u-boot buildroot; do
        [ -d "$SRC/$d" ] || miss="$miss $d"
    done
    if [ -n "$miss" ]; then
        echo "缺少源码树:$miss"
        echo "先运行: system/scripts/fetch-sources.sh"
        exit 1
    fi
}

run_check()  { say "自检"; bash "$B/90-selfcheck.sh"; }
run_kernel() { need_sources; say "内核 + DTB"; bash "$B/20-kernel.sh"; say "U-Boot + FIT"; bash "$B/21-uboot.sh"; }
run_rootfs() { need_sources; say "buildroot + rootfs 注入"; bash "$B/60-buildroot.sh"; bash "$B/61-rootfs-inject.sh"; }

run_image() {
    need_sources
    IMG="$OUT/z4os-baseline-${DATE}-v99.img"
    say "打包镜像 -> $IMG"
    BOOT_MB="$BOOT_MB" SYSTEM_MB="$SYSTEM_MB" APPS_MB="$APPS_MB" \
        bash "$B/30-image.sh" "$IMG" "$TOTAL_MB"
    [ -x "$B/31-verify-image.sh" ] && bash "$B/31-verify-image.sh" "$IMG" || true
}

case "$STEP" in
    all)    run_check; run_kernel; run_rootfs; run_image ;;
    kernel) run_kernel ;;
    rootfs) run_rootfs ;;
    image)  run_image ;;
    check)  run_check ;;
    *)      echo "未知步骤: $STEP" >&2; sed -n '2,16p' "$0"; exit 2 ;;
esac

say "完成"
echo "产物目录: $OUT"
ls -lh "$OUT"/*.img 2>/dev/null | tail -3 || true
