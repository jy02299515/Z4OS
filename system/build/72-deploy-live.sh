#!/usr/bin/env bash
# 在线部署：不拔卡、不 Rufus，通过 SSH 把新 rootfs 和 initramfs 写到设备
#
# 做三件事：
#   1. 传 rootfs.squashfs 到 /tmp，MD5 校验后 dd 到 /dev/mmcblk1p2
#   2. 传 initramfs.cpio.gz 到 /boot，MD5 校验
#   3. 清掉调试开关，重启
#
# 用法: bash build/72-deploy-live.sh [IP]
set -uo pipefail

IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
ROOTFS="$HOME/z4os/out/rootfs.squashfs"
INITRD="$HOME/z4os/out/initramfs.cpio.gz"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"

[ -f "$ROOTFS" ] && [ -f "$INITRD" ] || { echo "缺产物" >&2; exit 1; }
SSH="ssh $OPT root@$IP"

r_rootfs=$(md5sum "$ROOTFS" | cut -d' ' -f1)
r_initrd=$(md5sum "$INITRD" | cut -d' ' -f1)
echo "本地 rootfs md5 = $r_rootfs ($(stat -c %s "$ROOTFS") 字节)"
echo "本地 initrd md5 = $r_initrd ($(stat -c %s "$INITRD") 字节)"

echo "==> [0/4] 连通性与分区布局校验"
# 先确认 SSH 真的通：否则 test -b 也会返回非零，会把"设备离线"误报成"分区不对"
if ! $SSH 'echo ok' >/dev/null 2>&1; then
    echo "!! 连不上 $IP（设备没开机 / 不在同一网络 / 密钥失效）" >&2
    exit 1
fi
echo "    SSH OK"
$SSH 'test -b /dev/mmcblk1p4' || {
    echo "!! 这是 3 分区旧卡：在线部署会把 /data 搞丢，必须整盘重刷" >&2; exit 1; }
$SSH 'blkid -s LABEL -o value /dev/mmcblk1p3' 2>/dev/null | grep -q Z4OS-APPS || {
    echo "!! p3 不是 Z4OS-APPS，分区布局不对，整盘重刷" >&2; exit 1; }
$SSH 'blkid -s LABEL -o value /dev/mmcblk1p4' 2>/dev/null | grep -q Z4OS-DATA || {
    echo "!! p4 不是 Z4OS-DATA，整盘重刷" >&2; exit 1; }
echo "    分区布局 OK（4 分区）"

echo "==> [1/4] 传 rootfs 到 /tmp（54MB）"
cat "$ROOTFS" | $SSH 'cat > /tmp/rootfs.new' || { echo "传输失败" >&2; exit 1; }

d_rootfs=$($SSH 'md5sum /tmp/rootfs.new' | cut -d' ' -f1)
echo "设备上 md5 = $d_rootfs"
[ "$r_rootfs" = "$d_rootfs" ] || { echo "!! rootfs MD5 不一致，中止"; exit 1; }

echo "==> [2/4] dd 到 /dev/mmcblk1p2"
$SSH 'dd if=/tmp/rootfs.new of=/dev/mmcblk1p2 bs=1M conv=fsync 2>&1 | tail -2; sync' || exit 1

echo "==> [3/4] 传 initramfs 到 /boot"
cat "$INITRD" | $SSH 'cat > /boot/initramfs.cpio.gz' || exit 1
d_initrd=$($SSH 'md5sum /boot/initramfs.cpio.gz' | cut -d' ' -f1)
echo "设备上 initrd md5 = $d_initrd"
[ "$r_initrd" = "$d_initrd" ] || { echo "!! initrd MD5 不一致，中止（rootfs 已写，可重试）"; exit 1; }

echo "==> [4/4] 清调试开关并重启"
# 注意：rootfs 是当前正在挂载的 squashfs，dd 之后它的页缓存已失效，
# systemctl reboot 会尝试读盘 → EIO。必须用内核级 sysrq 重启（不读盘）。
$SSH 'rm -f /boot/no-manual-root /boot/manual-root /boot/no-switch-root /boot/plain-switch-root /boot/debug-systemd; sync; echo 1 > /proc/sys/kernel/sysrq; echo b > /proc/sysrq-trigger' || true

echo "==> 完成，设备正在重启。约 60 秒后可再 SSH。"
