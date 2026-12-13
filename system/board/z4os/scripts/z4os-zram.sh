#!/bin/sh
# z4os-zram —— zram swap 管理（系统级）
#
# 背景：设备 2GB RAM，多开模拟器（两个 PPSSPP 曾达 1GB RSS）会紧张。
#       内核已内置 zram（CONFIG_ZRAM=y，默认 lzo-rle），系统负责开机启用。
#
# 用法：
#   z4os-zram start [MB]    启用（默认读 /data/config/zram_mb，缺省 256）
#   z4os-zram stop          关闭
#   z4os-zram status        查看状态
#
# 配置（可选）：
#   /data/config/zram_mb          zram 大小（MB，缺省 256；范围 128~2048）
#   /data/config/zram_swappiness  vm.swappiness（缺省 100，zram-only 场景推荐）
#   /data/config/zram_algorithm   压缩算法（缺省 lzo-rle，可选 lzo / zstd）
set -u

ZRAM=/dev/zram0
SYS=/sys/block/zram0
CFG_DIR=/data/config

def_mb() {
    v=$(cat "$CFG_DIR/zram_mb" 2>/dev/null | tr -d ' \r\n')
    case "$v" in ''|*[!0-9]*) v=256 ;; esac
    [ "$v" -lt 128 ] && v=128
    [ "$v" -gt 2048 ] && v=2048
    echo "$v"
}

def_swappiness() {
    v=$(cat "$CFG_DIR/zram_swappiness" 2>/dev/null | tr -d ' \r\n')
    case "$v" in ''|*[!0-9]*) v=100 ;; esac
    [ "$v" -gt 200 ] && v=100
    echo "$v"
}

def_algo() {
    v=$(cat "$CFG_DIR/zram_algorithm" 2>/dev/null | tr -d ' \r\n')
    [ -n "$v" ] || v=lzo-rle
    # 只有内核支持才用
    if [ -f "$SYS/comp_algorithm" ] && grep -q "\[*$v" "$SYS/comp_algorithm" 2>/dev/null; then
        echo "$v"
    else
        echo lzo-rle
    fi
}

is_active() {
    grep -q "^$ZRAM" /proc/swaps 2>/dev/null
}

do_status() {
    if is_active; then
        echo "状态: 已启用"
        grep "^$ZRAM" /proc/swaps | sed 's/^/  /'
    else
        echo "状态: 未启用"
    fi
    echo "  算法: $(sed 's/.*\[\(.*\)\].*/\1/' "$SYS/comp_algorithm" 2>/dev/null)"
    echo "  大小: $(( $(cat "$SYS/disksize" 2>/dev/null || echo 0) / 1048576 )) MiB"
    echo "  swappiness: $(cat /proc/sys/vm/swappiness 2>/dev/null)"
    echo "  内存:"; free -m 2>/dev/null | sed -n '1,3p' | sed 's/^/    /'
    if [ -f "$SYS/mm_stat" ]; then
        echo "  zram 统计(orig_data_size/compr_data_size/mem_used_total):"
        awk '{printf "    %d / %d / %d 字节\n", $1, $2, $3}' "$SYS/mm_stat" 2>/dev/null
    fi
}

do_start() {
    MB="${1:-$(def_mb)}"
    case "$MB" in ''|*[!0-9]*) echo "z4os-zram: 无效大小: $MB" >&2; return 1 ;; esac
    [ "$MB" -lt 128 ] && MB=128
    [ "$MB" -gt 2048 ] && MB=2048

    if [ ! -b "$ZRAM" ]; then
        echo "z4os-zram: 没有 $ZRAM（内核未启用 zram）" >&2
        return 1
    fi
    if is_active; then
        echo "z4os-zram: 已经是启用状态（$(( $(cat "$SYS/disksize") / 1048576 )) MiB），跳过"
        return 0
    fi

    ALGO=$(def_algo)
    # 复位（上一次用过但没 swapoff 干净时会失败，忽略）
    [ -f "$SYS/reset" ] && echo 1 > "$SYS/reset" 2>/dev/null || true

    if [ -w "$SYS/comp_algorithm" ]; then
        echo "$ALGO" > "$SYS/comp_algorithm" 2>/dev/null || true
    fi
    echo $(( MB * 1048576 )) > "$SYS/disksize" || { echo "z4os-zram: 设置 disksize 失败" >&2; return 1; }
    mkswap "$ZRAM" >/dev/null 2>&1 || { echo "z4os-zram: mkswap 失败" >&2; return 1; }
    # busybox 的 swapon 不支持 -p（单 swap 设备也不需要优先级）
    swapon "$ZRAM" || { echo "z4os-zram: swapon 失败" >&2; return 1; }

    echo "$(def_swappiness)" > /proc/sys/vm/swappiness 2>/dev/null || true
    echo "z4os-zram: 已启用 ${MB} MiB（$ALGO，swappiness=$(cat /proc/sys/vm/swappiness)）"
}

do_stop() {
    if is_active; then
        swapoff "$ZRAM" 2>/dev/null && echo "z4os-zram: 已关闭 swap"
    fi
    [ -f "$SYS/reset" ] && echo 1 > "$SYS/reset" 2>/dev/null || true
    echo "z4os-zram: 已停止"
}

case "${1:-start}" in
    start)  do_start "${2:-}" ;;
    stop)   do_stop ;;
    status) do_status ;;
    *) echo "用法: z4os-zram [start [MB]|stop|status]" >&2; exit 2 ;;
esac
