#!/usr/bin/env bash
# 组装最小 initramfs（静态 busybox + 上面的 init）。
set -euo pipefail
source "$(dirname "$0")/env.sh"

BB_VER="${BB_VER:-1.36.1}"
WORK="$OUT/initramfs-build"
mkdir -p "$WORK"
cd "$WORK"

if [ ! -d "busybox-$BB_VER" ]; then
  echo "==> 下载 busybox $BB_VER"
  curl -fsSL "https://busybox.net/downloads/busybox-$BB_VER.tar.bz2" -o bb.tar.bz2
  tar xf bb.tar.bz2
fi

cd "busybox-$BB_VER"
if [ ! -f .config ]; then
  echo "==> 配置 busybox（静态）"
  make defconfig >/dev/null
  sed -i 's/^# CONFIG_STATIC is not set/CONFIG_STATIC=y/' .config
  sed -i 's/^CONFIG_TC=y/# CONFIG_TC is not set/' .config
  grep -q '^CONFIG_STATIC=y' .config || echo 'CONFIG_STATIC=y' >> .config
fi

echo "==> 编译 busybox（-j$JOBS）"
make ARCH=arm64 CROSS_COMPILE="$CROSS" -j"$JOBS" >/dev/null 2>&1
make ARCH=arm64 CROSS_COMPILE="$CROSS" CONFIG_PREFIX="$WORK/root" install >/dev/null 2>&1

echo "==> 组装 initramfs"
R="$WORK/root"
mkdir -p "$R"/{proc,sys,dev,boot,tmp,run,sysroot,etc}
cp -f "$BOARD/initramfs/init" "$R/init"
chmod +x "$R/init"
# 开机画面（静态一帧，动画交给 systemd 的 z4os-splash.service）
if [ -x "$OUT/splash/z4os-splash" ]; then
  mkdir -p "$R/sbin"
  cp -f "$OUT/splash/z4os-splash" "$R/sbin/z4os-splash"
  chmod +x "$R/sbin/z4os-splash"
  echo "    splash: $(du -h "$R/sbin/z4os-splash" | cut -f1)"
else
  echo "    !! 缺 out/splash/z4os-splash（先跑 25-splash.sh）"
fi

printf 'root:x:0:0:root:/root:/bin/sh\n' > "$R/etc/passwd"
printf 'root:x:0:\n' > "$R/etc/group"

# 外挂内核模块与固件（手柄 / Wi-Fi），供 init 里 insmod 验证
if [ -d "$OUT/modules-ext" ]; then
  mkdir -p "$R/lib/modules"
  cp -f "$OUT/modules-ext"/*.ko "$R/lib/modules/" 2>/dev/null || true
  echo "    模块: $(ls "$R/lib/modules" | tr '\n' ' ')"
fi
if [ -d "$OUT/firmware/aic8800DC" ]; then
  mkdir -p "$R/lib/firmware/aic8800DC"
  cp -f "$OUT/firmware/aic8800DC"/* "$R/lib/firmware/aic8800DC/" 2>/dev/null || true
  echo "    固件: aic8800DC ($(ls "$R/lib/firmware/aic8800DC" | wc -l) 个文件)"
fi

cd "$R"
find . -print0 | cpio --null -o --format=newc 2>/dev/null | gzip -9 > "$OUT/initramfs.cpio.gz"
ls -lh "$OUT/initramfs.cpio.gz"
echo "==> 完成"
