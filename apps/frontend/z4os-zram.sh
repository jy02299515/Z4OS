#!/bin/sh
# z4os-zram.sh —— 启用 ZRAM 作为 swap（建议由 systemd 开机调用）
#
# 背景：RK3562 只有 2GB 内存，PS2/PSP/Wii 模拟器峰值容易吃满。
# ZRAM 把内存压缩后当 swap 用，在 2GB 机器上收益明显（压缩比通常 2~3 倍）。
#
# 用法：
#   sh z4os-zram.sh            # 默认 512MB
#   sh z4os-zram.sh 1024       # 指定 MB
#
# 注意（本机踩过的坑）：
#   - busybox 的 swapon 不支持 `-p` 优先级参数，只能 `swapon <dev>`
#   - zram 已编进内核（CONFIG_ZRAM=y），不需要 modprobe
#   - 内核默认压缩算法是 lzo-rle，这里显式指定
#   - 本内核没有 CONFIG_ZSWAP，也没有 zram 的 mem_used_total 节点；
#     用量看 /proc/swaps 和 /sys/block/zram0/mm_stat（若存在）
set -u

SIZE_MB="${1:-512}"
DEV=/dev/zram0

[ -e "$DEV" ] || { echo "z4os-zram: 没有 $DEV（内核没编 zram？）" >&2; exit 1; }

# 已经启用就跳过（幂等）
if grep -q "zram0" /proc/swaps 2>/dev/null; then
    echo "z4os-zram: $DEV 已在用，跳过"
    exit 0
fi

# 压缩算法：lzo-rle（速度快；如果内核支持 zstd 且更看重压缩比可改）
echo lzo-rle > /sys/block/zram0/comp_algorithm 2>/dev/null || true

BYTES=$((SIZE_MB * 1024 * 1024))
echo "$BYTES" > /sys/block/zram0/disksize 2>/dev/null || {
    echo "z4os-zram: 写 disksize 失败" >&2
    exit 1
}

mkswap "$DEV" >/dev/null 2>&1 || { echo "z4os-zram: mkswap 失败" >&2; exit 1; }
swapon "$DEV" 2>/dev/null || { echo "z4os-zram: swapon 失败" >&2; exit 1; }

# zram 场景 swappiness 调高，让内核更愿意把冷页压进去
sysctl -w vm.swappiness=100 >/dev/null 2>&1 || echo 100 > /proc/sys/vm/swappiness 2>/dev/null

echo "z4os-zram: 已启用 ${SIZE_MB}MB ($DEV, lzo-rle, swappiness=100)"
