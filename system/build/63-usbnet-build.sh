#!/usr/bin/env bash
# 一次性重建：内核(gadget) → 外挂模块 → DTB(OTG peripheral) → initramfs → rootfs → 镜像
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

K="$SRC/kernel"
echo "########## 1. 合并板级内核配置 ##########"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" rockchip_linux_defconfig >/dev/null
"$K/scripts/kconfig/merge_config.sh" -m -O "$K" "$K/.config" "$BOARD/kernel/z4os.config" >/dev/null 2>&1
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" olddefconfig >/dev/null
for k in CONFIG_USB_F_ECM CONFIG_USB_F_RNDIS CONFIG_USB_U_ETHER CONFIG_USB_DWC3_GADGET CONFIG_FRAMEBUFFER_CONSOLE; do
  printf '  %-32s %s\n' "$k" "$(grep -E "^$k=" "$K/.config" || echo '未启用')"
done

echo "########## 2. 编译内核 ##########"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" -j"$JOBS" Image modules 2>&1 | tail -3
cp -f "$K/arch/arm64/boot/Image" "$OUT/kernel/"
rm -rf "$OUT/kernel/modules"
make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" INSTALL_MOD_PATH="$OUT/kernel/modules" modules_install 2>&1 | tail -1

echo "########## 3. 重编外挂模块（对齐新内核）##########"
for d in "$SRC"/build-ext/joypad3 "$SRC"/build-ext/aic8800/aic8800-usb-*; do
  [ -d "$d" ] || continue
  make -C "$K" ARCH=arm64 CROSS_COMPILE="$CROSS" M="$d" modules >/dev/null 2>&1 || echo "  !! $d 编译失败"
done
cp -f "$SRC"/build-ext/joypad3/*.ko "$OUT/modules-ext/" 2>/dev/null || true
cp -f "$SRC"/build-ext/aic8800/aic8800-usb-*/aic8800_fdrv/*.ko "$OUT/modules-ext/" 2>/dev/null || true
cp -f "$SRC"/build-ext/aic8800/aic8800-usb-*/aic_load_fw/*.ko "$OUT/modules-ext/" 2>/dev/null || true
ls -lh "$OUT/modules-ext/"

echo "########## 4. DTB（含 LED + OTG peripheral）##########"
cp -f "$OUT/dts/plain.dts" /tmp/board.dts
python3 "$BOARD/dts/fix-board-dts.py" /tmp/board.dts
dtc -I dts -O dtb -o "$OUT/kernel/rk3562-ngp45h.dtb" /tmp/board.dts 2>/dev/null
ls -l "$OUT/kernel/rk3562-ngp45h.dtb"

echo "########## 5. initramfs ##########"
bash "$(dirname "$0")/05-initramfs.sh" 2>&1 | tail -2

echo "########## 6. rootfs 注入 ##########"
bash "$(dirname "$0")/61-rootfs-inject.sh" 2>&1 | tail -4

echo "########## 7. 镜像 ##########"
export BOOT_MB=64 SYSTEM_MB=384
bash "$(dirname "$0")/30-image.sh" "$OUT/z4os-tf-dev.img" 800 2>&1 | grep -E "==> 完成"
ls -lh "$OUT/z4os-tf-dev.img"
