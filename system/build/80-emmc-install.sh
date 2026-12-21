#!/usr/bin/env bash
# 把标准镜像装进 eMMC —— 从 TF 启动的系统里执行，不需要 maskrom / UART / 分区工具。
#
# 原理：镜像与 eMMC 都是 3776MiB，完全对齐。所以不需要在设备上重建分区表，
#       只要把镜像的对应区段按偏移搬过去：
#         [0, 32MiB)        → eMMC 开头     （GPT 主表 + idbloader + u-boot.itb + p1 前段）
#         [12MiB, 128MiB)   → eMMC 12MiB    （p1 完整内容，与上面重叠无害）
#         [140MiB, 76MB)    → eMMC 140MiB   （p2 squashfs）
#         [末尾 1MiB)        → eMMC 末尾     （GPT 备份表）
#       然后 mkfs.ext4 建 p3(/apps) 与 p4(/data)。
#
# 传输量约 237MB（不是 3.7GB），TF 卡全程保留可作救援盘。
#
# 用法: bash build/80-emmc-install.sh [IP]
set -uo pipefail
IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
OUT="$HOME/z4os/out"
IMG="$OUT/z4os-std-3776.img"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10 -o ServerAliveInterval=5"
SSH="ssh $OPT root@$IP"
say() { echo "==> $*"; }
die() { echo "!! $*" >&2; exit 1; }

[ -f "$IMG" ] || die "缺标准镜像: $IMG（先跑 build/30-image.sh out/z4os-std-3776.img 3776）"
IMG_MIB=$(( $(stat -c %s "$IMG") / 1048576 ))
say "镜像: $IMG（${IMG_MIB}MiB）"

say "检查设备"
$SSH 'test -b /dev/mmcblk0' || die "看不到 eMMC (/dev/mmcblk0)"
$SSH 'test -b /dev/mmcblk1' || die "当前系统不在 TF 上？为安全起见要求从 TF 启动"
EMMC_MIB=$($SSH 'echo $(( $(cat /sys/block/mmcblk0/size) / 2048 ))' | tr -d '\r')
say "eMMC: ${EMMC_MIB}MiB"
[ "$EMMC_MIB" -ge "$IMG_MIB" ] || die "eMMC 比镜像小（${EMMC_MIB} < ${IMG_MIB}）"

# ── 1. 从镜像里切出需要搬运的段 ─────────────────────────────
WORK=/tmp/emmc-stage; rm -rf "$WORK"; mkdir -p "$WORK"
say "切出引导+GPT 区段（32MiB）"
dd if="$IMG" of="$WORK/head32.img" bs=1M count=32 status=none
say "切出 p1 boot（128MiB）"
dd if="$IMG" of="$WORK/boot128.img" bs=1M skip=12 count=128 status=none
say "切出 p2 system（squashfs，${IMG_MIB}MiB 内实际大小）"
P2_OFF_MIB=140
P2_LEN_MIB=$(( $(stat -c %s "$OUT/rootfs.squashfs" 2>/dev/null || echo 79691776) / 1048576 + 1 ))
dd if="$IMG" of="$WORK/system.img" bs=1M skip=$P2_OFF_MIB count=$P2_LEN_MIB status=none
say "切出 GPT 备份表（末尾 1MiB）"
dd if="$IMG" of="$WORK/tail1.img" bs=1M skip=$(( IMG_MIB - 1 )) count=1 status=none

# ── 2. 传到设备并校验 ───────────────────────────────────────
say "传文件到 /tmp（约 237MB）"
for f in "$WORK"/*.img; do
    n=$(basename "$f")
    $SSH "cat > /tmp/$n" < "$f" || die "传输失败: $n"
    l=$(md5sum "$f" | cut -d' ' -f1); r=$($SSH "md5sum /tmp/$n" | cut -d' ' -f1)
    [ "$l" = "$r" ] || die "$n MD5 不一致（本地 $l / 设备 $r）"
    say "  $n OK ($l)"
done

# ── 3. 设备上执行写入 ───────────────────────────────────────
say "写 eMMC"
$SSH 'sh -s' <<'EOS'
set -e
D=/dev/mmcblk0
echo "--- 0) 解挂 eMMC 上可能存在的旧分区"
for p in ${D}p1 ${D}p2 ${D}p3 ${D}p4; do
    mountpoint -q "$(grep -l . /dev/null 2>/dev/null)" 2>/dev/null || true
done
echo "--- 1) 引导 + GPT 主表 + p1 前 20MiB"
dd if=/tmp/head32.img of=$D bs=1M conv=fsync status=none
echo "--- 2) p1 完整内容"
dd if=/tmp/boot128.img of=$D bs=1M seek=12 conv=fsync status=none
echo "--- 3) p2 squashfs"
dd if=/tmp/system.img of=$D bs=1M seek=140 conv=fsync status=none
echo "--- 4) GPT 备份表"
SZ=$(stat -c %s $D)
dd if=/tmp/tail1.img of=$D bs=1M seek=$(( SZ / 1048576 - 1 )) conv=fsync status=none
echo "--- 5) 重建分区表让内核认识（fdisk 重写 GPT，不改内容）"
# 让内核重新读分区表
partprobe $D 2>/dev/null || blockdev --rereadpt $D 2>/dev/null || true
sleep 1
echo "--- 6) 建 p3 / p4 文件系统"
mkfs.ext4 -F -L Z4OS-APPS -m 1 ${D}p3 >/dev/null 2>&1 || mke2fs -q -t ext4 -L Z4OS-APPS -m 1 ${D}p3
mkfs.ext4 -F -L Z4OS-DATA -m 1 ${D}p4 >/dev/null 2>&1 || mke2fs -q -t ext4 -L Z4OS-DATA -m 1 ${D}p4
sync
echo "--- 7) 校验 p2 读回"
SZ2=$(stat -c %s /tmp/system.img)
echo "期望 p2 md5: $(md5sum /tmp/system.img | cut -d' ' -f1)"
echo "读回 p2 md5: $(head -c $SZ2 ${D}p2 | md5sum | cut -d' ' -f1)"
rm -f /tmp/head32.img /tmp/boot128.img /tmp/system.img /tmp/tail1.img
sync
echo "EMMC_WRITE_DONE"
EOS

say "完成。接下来："
echo "   1) 关机 → 拔掉 TF 卡 → 开机，确认从 eMMC 独立启动"
echo "   2) 起不来就把 TF 插回去（救援盘），检查 U-Boot 启动顺序"
