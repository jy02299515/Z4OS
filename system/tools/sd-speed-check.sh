#!/bin/sh
# sd-speed-check.sh —— 检查 SD/TF 卡当前速度模式并实测读写
#
# 用法（在设备上以 root 运行）：
#   sh sd-speed-check.sh            # 检查所有 mmcblk
#   sh sd-speed-check.sh mmcblk1    # 只测某一张
#
# 判读：
#   timing spec: 2 (sd high speed)   → 被限制在 HS，约 20~25 MB/s
#   timing spec: 6 (sd uhs SDR104)   → UHS 已开启，约 55~90 MB/s
#
# 参考：docs/SD卡UHS提速.md

set -u

ms() { awk '{printf "%d", $1*1000}' /proc/uptime; }

check_one() {
    dev="$1"
    # /sys/block/mmcblk1/device ???? "mmc1:b36a" ??????????????
    mmc=$(basename "$(readlink -f "/sys/block/$dev/device" 2>/dev/null)" 2>/dev/null)
    mmc=${mmc%%:*}
    echo "== $dev ${mmc:+($mmc)} =="

    if [ -n "$mmc" ] && [ -f "/sys/kernel/debug/$mmc/ios" ]; then
        grep -E "clock|timing spec|signal voltage" "/sys/kernel/debug/$mmc/ios" | sed 's/^/   /'
    else
        echo "   (无法读取 ios，需要 debugfs 权限)"
    fi

    # 顺序读 512MB（direct 绕过缓存）
    t0=$(ms)
    dd if="/dev/$dev" of=/dev/null bs=1M count=512 iflag=direct 2>/dev/null
    t1=$(ms)
    d=$((t1 - t0))
    [ "$d" -gt 0 ] && echo "   顺序读: $((512 * 1000 / d)) MB/s (${d} ms / 512MB)"

    # 4K 随机读 1000 次
    t0=$(ms)
    dd if="/dev/$dev" of=/dev/null bs=4k count=1000 iflag=direct 2>/dev/null
    t1=$(ms)
    d=$((t1 - t0))
    [ "$d" -gt 0 ] && echo "   4K 随机读: $((1000 * 1000 / d)) IOPS"
    echo
}

if [ $# -gt 0 ]; then
    for d in "$@"; do check_one "$d"; done
    exit 0
fi

for d in /dev/mmcblk*; do
    case "$d" in
        *boot*|*rpmb*) continue ;;
    esac
    [ -b "$d" ] && check_one "$(basename "$d")"
done

echo "提示：timing spec 6 = UHS SDR104；若只有 2 = 被限制在 HS"
echo "     详见 docs/SD卡UHS提速.md"
