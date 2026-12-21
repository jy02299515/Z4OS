#!/usr/bin/env bash
# 构建最小 rootfs（Buildroot 2025.02.x + 内部工具链 + glibc + systemd）
# 产物：out/rootfs.squashfs（可直接 dd 进 system 分区）
#
# 注意：用 Buildroot 默认的"树内构建"（不传 O=）。之前用 O= 时配置被写到源码树根，导致错乱。
set -euo pipefail
source "$(dirname "$0")/env.sh"

# WSL 会把 Windows 的 PATH 拼进来（含空格），Buildroot 会直接拒绝运行
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

BR="$SRC/buildroot"
[ -d "$BR" ] || { echo "缺 buildroot，先跑 10-fetch.sh" >&2; exit 1; }

export BR2_EXTERNAL="$BOARD/buildroot"

echo "==> 使用 z4os_defconfig"
make -C "$BR" z4os_defconfig 2>&1 | tail -2

echo "==> 关键配置复核（应为 glibc + systemd）"
for k in BR2_aarch64 BR2_TOOLCHAIN_BUILDROOT_GLIBC BR2_TOOLCHAIN_USES_GLIBC BR2_INIT_SYSTEMD \
         BR2_PACKAGE_DROPBEAR BR2_TARGET_ROOTFS_SQUASHFS BR2_PACKAGE_ALSA_UTILS; do
  printf '  %-34s %s\n' "$k" "$(grep -E "^$k=" "$BR/.config" || echo '未启用')"
done

# FFmpeg 的 rkmpp 支持要用我们 external 树的 rockchip-mpp 包；上游 ffmpeg.mk 不知道它，
# 这里给 ffmpeg 补上依赖（否则 ffmpeg 可能先于 rockchip-mpp 编译，configure 找不到 rockchip_mpp.pc）
if grep -q '^BR2_PACKAGE_ROCKCHIP_MPP=y' "$BR/.config"; then
  if ! grep -q '^FFMPEG_DEPENDENCIES.*rockchip-mpp' "$BR/package/ffmpeg/ffmpeg.mk"; then
    sed -i '/^\$(eval \$(autotools-package))/i FFMPEG_DEPENDENCIES += rockchip-mpp' "$BR/package/ffmpeg/ffmpeg.mk"
    echo "==> patched ffmpeg.mk: FFMPEG_DEPENDENCIES += rockchip-mpp"
  fi
fi

echo "==> 编译（-j$JOBS，首次约 60-100 分钟）"
make -C "$BR" -j"$JOBS" 2>&1 | tee "$OUT/logs/buildroot-$(date +%Y%m%d-%H%M%S).log" | tail -5

IMG="$BR/output/images/rootfs.squashfs"
if [ -f "$IMG" ]; then
  cp -f "$IMG" "$OUT/rootfs.squashfs"
  ls -lh "$OUT/rootfs.squashfs"
else
  echo "!! 没有产出 rootfs.squashfs" >&2
  exit 1
fi
