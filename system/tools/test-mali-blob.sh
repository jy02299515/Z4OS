#!/usr/bin/env bash
# test-mali-blob.sh —— 给定任意 libmali blob，在设备上快速判定能力
#
# 用法: bash tools/test-mali-blob.sh <本地blob路径> [标签]
#   1) 推送到设备 /tmp/cand-mali.so
#   2) 打印版本串 / 是否含 Vulkan ICD 入口
#   3) 直接当 ICD 跑 z4os-vkcheck（绕开壳，最可信）
#   4) GLES 冒烟（sdlglstep，期间暂停前端，结束后恢复）
set -uo pipefail
cd "$(dirname "$0")/.."

BLOB="${1:?用法: $0 <blob> [标签]}"
TAG="${2:-cand}"
KEY=out/ssh/z4os_key
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
IP="${Z4OS_IP:?请设置环境变量 Z4OS_IP 为设备地址}"

[ -f "$BLOB" ] || { echo "找不到 $BLOB"; exit 1; }
echo "=== 本地 blob ==="
ls -l "$BLOB" | awk '{printf "  %s  %.1f MB\n", $9, $5/1048576}'
md5sum "$BLOB" | awk '{print "  md5 " $1}'

echo "=== 推送（$(du -h "$BLOB" | cut -f1)）==="
cat "$BLOB" | ssh $OPT root@$IP 'cat > /tmp/cand-mali.so' || { echo "推送失败"; exit 1; }
ssh $OPT root@$IP 'ls -l /tmp/cand-mali.so | awk "{printf \"  远端 %s 字节\n\", \$5}"'

echo "=== 版本串 ==="
ssh $OPT root@$IP 'strings /tmp/cand-mali.so 2>/dev/null | grep -m2 -E "arm_release_ver" || echo "  (无)"'

echo "=== Vulkan ICD 入口 ==="
HASVK=$(ssh $OPT root@$IP 'grep -ac "vk_icdGetInstanceProcAddr" /tmp/cand-mali.so 2>/dev/null || echo 0')
echo "  vk_icdGetInstanceProcAddr 命中: $HASVK"

if [ "${HASVK:-0}" != "0" ]; then
    echo "=== Vulkan 能力（直接当 ICD）==="
    ssh $OPT root@$IP '
      cat > /tmp/cand-icd.json <<EOF
{ "file_format_version": "1.0.0",
  "ICD": { "library_path": "/tmp/cand-mali.so", "api_version": "1.0.0" } }
EOF
      VK_ICD_FILENAMES=/tmp/cand-icd.json VK_LOADER_LAYERS_DISABLE="*" \
        /usr/bin/z4os-vkcheck 2>&1 | grep -v arm_release
    '
else
    echo "  → 这个 blob 不含 Vulkan（GLES-only 构建），跳过 Vulkan 测试"
fi

echo "=== GLES 冒烟 ==="
ssh $OPT root@$IP '
TAG="$1"
mkdir -p /tmp/cand-lib
ln -sf /tmp/cand-mali.so /tmp/cand-lib/libmali.so.1
for s in libEGL.so.1 libEGL.so libGLESv2.so.2 libGLESv2.so libgbm.so.1 libgbm.so \
         libGLESv1_CM.so.1 libGLESv1_CM.so libMali.so; do
  ln -sf /tmp/cand-mali.so "/tmp/cand-lib/$s"
done
systemctl stop z4os-frontend 2>/dev/null
sleep 1
LD_LIBRARY_PATH=/tmp/cand-lib SDL_VIDEODRIVER=kmsdrm /apps/selftest/sdlglstep > /tmp/cand-gl.log 2>&1 &
P=$!
sleep 6
if kill -0 $P 2>/dev/null; then echo "  仍在运行（GLES 初始化成功）"; kill -9 $P 2>/dev/null
else wait $P; echo "  退出 rc=$?"; fi
grep -E "VENDOR|RENDERER|VERSION|STEP\] 6|arm_release" /tmp/cand-gl.log 2>/dev/null | sed "s/^/    /" | head -6
systemctl start z4os-frontend 2>/dev/null
sleep 3
echo "  前端: $(systemctl is-active z4os-frontend)"
' _ "$TAG"

echo "=== 完成 ==="
