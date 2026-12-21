#!/usr/bin/env bash
# 分块在线部署：适合大 rootfs（NW.js 进来后 ~274MB）
#
# 为什么不用 72-deploy-live.sh：单个 `ssh 'cat > file'` 传 274MB 会卡死
# （实测 /tmp/rootfs.new 一直是 0 字节）。分块 16MB 每块一次 SSH，稳定且有进度。
#
# 用法: bash build/73-deploy-chunked.sh [IP]
set -uo pipefail

IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
ROOTFS="$HOME/z4os/out/rootfs.squashfs"
INITRD="$HOME/z4os/out/initramfs.cpio.gz"
CHUNK_MB="${CHUNK_MB:-8}"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10 -o ServerAliveInterval=10"
SSH="ssh $OPT root@$IP"

[ -f "$ROOTFS" ] && [ -f "$INITRD" ] || { echo "缺产物" >&2; exit 1; }
SIZE=$(stat -c %s "$ROOTFS")
MD5=$(md5sum "$ROOTFS" | cut -d' ' -f1)
echo "本地 rootfs: $SIZE 字节 ($((SIZE/1024/1024)) MB) md5=$MD5"

$SSH 'echo ok' >/dev/null 2>&1 || { echo "!! 连不上 $IP" >&2; exit 1; }
$SSH 'test -b /dev/mmcblk1p4' || { echo "!! 非 4 分区，整盘重刷" >&2; exit 1; }
# 分区布局校验（p3/p4 的 LABEL），防止旧 3 分区卡或手建分区
$SSH 'blkid -s LABEL -o value /dev/mmcblk1p3' 2>/dev/null | grep -q Z4OS-APPS || {
    echo "!! p3 不是 Z4OS-APPS，分区布局不对" >&2; exit 1; }
$SSH 'blkid -s LABEL -o value /dev/mmcblk1p4' 2>/dev/null | grep -q Z4OS-DATA || {
    echo "!! p4 不是 Z4OS-DATA，分区布局不对" >&2; exit 1; }
echo "    分区布局 OK（4 分区 + LABEL）"

# 失败/中断时把前端拉回来，避免设备停在"黑屏"状态
FRONTEND_STOPPED=0
restore_frontend() {
    if [ "$FRONTEND_STOPPED" = 1 ]; then
        $SSH 'systemctl start z4os-frontend 2>/dev/null' >/dev/null 2>&1 || true
        echo "!! 中断，已尝试恢复前端"
    fi
}
trap restore_frontend EXIT

echo "==> 停前端（释放带宽/CPU）"
$SSH 'systemctl stop z4os-frontend 2>/dev/null; true'
FRONTEND_STOPPED=1

echo "==> 分块传输（每块 ${CHUNK_MB}MB）"
$SSH "rm -f /tmp/rootfs.new /tmp/nw.part"
WORK=$(mktemp -d)
split -b "${CHUNK_MB}M" -d "$ROOTFS" "$WORK/part-"
n=0; total=$(ls "$WORK" | wc -l); sent=0
MAXTRY="${CHUNK_TRIES:-6}"
for p in "$WORK"/part-*; do
    n=$((n+1))
    sz=$(stat -c %s "$p")
    base=$sent
    ok=0
    try=1
    while [ "$try" -le "$MAXTRY" ]; do
        # ?????????????????busybox dd ? seek+count=0 ??
        $SSH "dd if=/dev/zero of=/tmp/rootfs.new bs=1 count=0 seek=$base 2>/dev/null" >/dev/null 2>&1 || true
        if cat "$p" | $SSH 'cat >> /tmp/rootfs.new' 2>/dev/null; then
            rsz=$($SSH 'wc -c < /tmp/rootfs.new' 2>/dev/null | tr -d ' ')
            if [ "$rsz" = "$((base+sz))" ]; then ok=1; break; fi
        fi
        echo "    ? $n ?? $try ??????..." >&2
        try=$((try+1))
        sleep 2
    done
    if [ "$ok" != "1" ]; then
        echo "!! ? $n ??? $MAXTRY ???" >&2; rm -rf "$WORK"; exit 1
    fi
    sent=$((base+sz))
    printf "    [%2d/%2d] %5d MB / %d MB\n" "$n" "$total" "$((sent/1024/1024))" "$((SIZE/1024/1024))"
done
rm -rf "$WORK"

echo "==> 校验 md5（rootfs 已传到 /tmp）"
RMD5=$($SSH 'md5sum /tmp/rootfs.new' | cut -d' ' -f1)
[ "$RMD5" = "$MD5" ] || { echo "!! md5 不符：$RMD5 != $MD5" >&2; exit 1; }
echo "    一致"

# ── 先传 initramfs：必须在 dd 之前，dd 之后系统会立刻不稳定 ──
echo "==> 传 initramfs（先于 dd）"
IMSIZE=$(stat -c %s "$INITRD")
IMD5=$(md5sum "$INITRD" | cut -d' ' -f1)
cat "$INITRD" | $SSH 'cat > /boot/initramfs.new && mv /boot/initramfs.new /boot/initramfs.cpio.gz'
RIMD5=$($SSH 'md5sum /boot/initramfs.cpio.gz' | cut -d' ' -f1)
if [ "$RIMD5" != "$IMD5" ]; then
    echo "!! initramfs md5 不符（远端 $RIMD5），中止，不写 rootfs" >&2
    $SSH 'rm -f /boot/initramfs.new' 2>/dev/null
    exit 1
fi
echo "    ok ($IMSIZE 字节)"

echo "==> dd rootfs 到 /dev/mmcblk1p2（之后系统会不稳定，立刻重启）"
$SSH 'dd if=/tmp/rootfs.new of=/dev/mmcblk1p2 bs=1M conv=fsync 2>&1 | tail -1; rm -f /tmp/rootfs.new' || true

echo "==> 重启"
FRONTEND_STOPPED=0
$SSH 'sync; echo 1 > /proc/sys/kernel/sysrq; echo b > /proc/sysrq-trigger' 2>/dev/null || true
echo "完成，约 60 秒后可 SSH"
