#!/usr/bin/env bash
# 一次性完成：增量加 BlueZ → 注入 Z4OS 内容 → 生成整卡镜像
set -euo pipefail
source "$(dirname "$0")/env.sh"

# ???????"????/???"????????? build/90-selfcheck.sh?
if [ -x "$Z4OS_ROOT/build/90-selfcheck.sh" ]; then
    bash "$Z4OS_ROOT/build/90-selfcheck.sh" || {
        echo "!! ??????????????" >&2; exit 1; }
fi


# ── 两棵树同步检查（G: 交付快照 vs WSL 构建树）──────────────
# 只告警不阻塞：我们主要在 WSL 里迭代，构建后再同步回 G: 是常态。
# 但出正式镜像前必须两边一致（tools/tree-sync.sh sync）。
if [ -x "$Z4OS_ROOT/tools/tree-sync.sh" ]; then
    echo "==> 检查 G: 与构建树是否一致"
    bash "$Z4OS_ROOT/tools/tree-sync.sh" check || echo "   !! 两棵树有差异，构建完成后请跑 tools/tree-sync.sh sync"
fi

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

BR="$SRC/buildroot"

echo "########## 1. 应用 z4os_defconfig（含 BlueZ）##########"
make -C "$BR" z4os_defconfig 2>&1 | tail -2
for k in BR2_PACKAGE_BLUEZ5_UTILS BR2_PACKAGE_BLUEZ5_UTILS_CLIENT BR2_PACKAGE_BLUEZ5_UTILS_PLUGINS_INPUT BR2_PACKAGE_DBUS; do
  printf '  %-40s %s\n' "$k" "$(grep -E "^$k=" "$BR/.config" || echo '未启用')"
done

echo "########## 3. 增量编译（只编新增包）##########"
make -C "$BR" -j"$JOBS" 2>&1 | tee "$OUT/logs/buildroot-bt-$(date +%Y%m%d-%H%M%S).log" | tail -4

echo "########## 4. 注入 Z4OS 内容 ##########"
bash "$(dirname "$0")/61-rootfs-inject.sh" 2>&1 | tail -12

echo "########## 5. 生成整卡镜像 ##########"
bash "$(dirname "$0")/30-image.sh" "$OUT/z4os-tf-full.img" 4096 2>&1 | grep -E "==>|problems" | tail -10
ls -lh "$OUT/z4os-tf-full.img" "$OUT/rootfs.squashfs"
