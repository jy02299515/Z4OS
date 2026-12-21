#!/usr/bin/env bash
# 在线部署内核 + DTB（只写 p1，不动 rootfs）
#
# 用法: bash build/76-deploy-kernel.sh [IP]
set -uo pipefail

IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
IMG="$HOME/z4os/out/kernel/Image"
DTB="$HOME/z4os/out/kernel/rk3562-ngp45h.dtb"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
SSH="ssh $OPT root@$IP"

[ -f "$IMG" ] && [ -f "$DTB" ] || { echo "缺产物（先跑 build/20-kernel.sh）" >&2; exit 1; }

m_img=$(md5sum "$IMG" | cut -d' ' -f1)
m_dtb=$(md5sum "$DTB" | cut -d' ' -f1)
echo "本地 Image md5 = $m_img ($(stat -c %s "$IMG") 字节)"
echo "本地 DTB   md5 = $m_dtb"

$SSH 'echo ok' >/dev/null 2>&1 || { echo "!! 连不上 $IP" >&2; exit 1; }

echo "==> [1/4] 传 Image 到 /boot"
cat "$IMG" | $SSH 'cat > /boot/Image.new' || exit 1
d=$($SSH 'md5sum /boot/Image.new' | cut -d' ' -f1)
[ "$m_img" = "$d" ] || { echo "!! Image MD5 不一致" >&2; exit 1; }

echo "==> [2/4] 传 DTB 到 /boot/dtbs"
cat "$DTB" | $SSH 'mkdir -p /boot/dtbs; cat > /boot/dtbs/rk3562-ngp45h.dtb.new' || exit 1
d=$($SSH 'md5sum /boot/dtbs/rk3562-ngp45h.dtb.new' | cut -d' ' -f1)
[ "$m_dtb" = "$d" ] || { echo "!! DTB MD5 不一致" >&2; exit 1; }

echo "==> [3/4] 原子替换 + 校验"
$SSH 'set -e
mv /boot/Image.new /boot/Image
mv /boot/dtbs/rk3562-ngp45h.dtb.new /boot/dtbs/rk3562-ngp45h.dtb
md5sum /boot/Image /boot/dtbs/rk3562-ngp45h.dtb
sync' || exit 1

echo "==> [4/4] 重启"
# ???? /boot?p1??rootfs ?? ? ????????? sysrq b ? p3/p4 ??
# ???????????? ext4 journal ???? 2~4 ??
if ! $SSH 'sync; systemctl reboot' >/dev/null 2>&1; then
    echo "    ????????? sysrq"
    $SSH 'echo 1 > /proc/sys/kernel/sysrq; echo b > /proc/sysrq-trigger' || true
fi
echo "==> 完成，约 60 秒后可再 SSH"
