#!/bin/sh
# z4os-degraded-check —— 劣化期一键取证
#
# 用法：卡顿/变慢时立刻跑（SSH 或终端）
#   sh /data/bin/z4os-degraded-check.sh
# 结果写到 /data/logs/degraded-<时间>.txt，可事后对比"正常期"同一脚本的输出。
#
# 设计目标：用 3 个"纯计算/纯内存"基准 + 现场状态，把瓶颈分离出来：
#   - SHA256 基准：CPU 计算能力（正常 ~xx MB/s）
#   - memlat：内存延迟（正常 ~100-150ns）
#   - 卡读取速度：I/O 能力（正常 >=20MB/s）
#   - D 状态任务栈：谁在阻塞

set -u
BIN=${BIN:-/usr/bin}
OUT=/data/logs/degraded-$(date +%Y%m%d-%H%M%S).txt
mkdir -p /data/logs 2>/dev/null

{
    echo "=== z4os-degraded-check @ $(date) ==="
    echo "--- kernel"; uname -r
    echo "--- loadavg"; cat /proc/loadavg
    echo "--- uptime(s)"; awk '{print $1}' /proc/uptime

    echo "--- CPU 占用（2 秒窗口，每核）"
    cat /proc/stat > /tmp/.dc1; sleep 2; cat /proc/stat > /tmp/.dc2
    awk '
        FNR==NR { if ($1=="cpu" || $1 ~ /^cpu[0-9]$/) { t=0; for(i=2;i<=9;i++) t+=$i
                   a[$1"_t"]=t; a[$1"_i"]=$5; a[$1"_w"]=$6 } next }
        { if ($1=="cpu" || $1 ~ /^cpu[0-9]$/) {
            t=0; for(i=2;i<=9;i++) t+=$i; dt=t-a[$1"_t"]; if (dt<=0) next
            diow=$6-a[$1"_w"]; busy=dt-($5-a[$1"_i"])-diow
            printf "  %-5s busy=%3.0f%% iowait=%2.0f%%\n", $1, 100*busy/dt, 100*diow/dt } }
    ' /tmp/.dc1 /tmp/.dc2

    echo "--- D 状态任务（cmdline / wchan / stack）"
    for p in /proc/[0-9]*; do
        pid=${p#/proc/}
        st=$(awk '{print $3}' "$p/stat" 2>/dev/null)
        [ "$st" = "D" ] || continue
        echo "### pid=$pid $(cat $p/comm 2>/dev/null)"
        echo "cmdline: $(tr '\0' ' ' < $p/cmdline 2>/dev/null)"
        echo "wchan: $(cat $p/wchan 2>/dev/null)"
        cat "$p/stack" 2>/dev/null | head -20
    done

    echo "--- CPU 占用前 10 进程"
    ps aux 2>/dev/null | head -1
    ps aux 2>/dev/null | tail -n +2 | sort -k3 -rn | head -10

    echo "--- CPU 频率"
    for c in 0 1 2 3; do
        printf "  cpu%s: %s kHz\n" "$c" "$(cat /sys/devices/system/cpu/cpu$c/cpufreq/scaling_cur_freq 2>/dev/null)"
    done
    echo "  governor: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_governor 2>/dev/null)"
    echo "  max_freq: $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq 2>/dev/null)"

    echo "--- GPU / DDR devfreq"
    for d in /sys/class/devfreq/*; do
        [ -d "$d" ] || continue
        echo "  $(basename $d): cur=$(cat $d/cur_freq 2>/dev/null) min=$(cat $d/min_freq 2>/dev/null) max=$(cat $d/max_freq 2>/dev/null) gov=$(cat $d/governor 2>/dev/null)"
    done

    echo "--- thermal"
    for t in /sys/class/thermal/thermal_zone*; do
        echo "  $(cat $t/type 2>/dev/null): $(cat $t/temp 2>/dev/null)"
    done

    echo "--- 电池 / 供电"
    for ps in /sys/class/power_supply/*; do
        [ -d "$ps" ] || continue
        echo "  $(basename $ps): $(cat $ps/type 2>/dev/null) online=$(cat $ps/online 2>/dev/null) v=$(cat $ps/voltage_now 2>/dev/null) i=$(cat $ps/current_now 2>/dev/null) cap=$(cat $ps/capacity 2>/dev/null)"
    done

    echo "--- MMC 速度模式"
    for m in /sys/kernel/debug/mmc*/ios; do
        [ -r "$m" ] || continue
        echo "  ### $m"
        grep -E "clock|bus width|timing spec|signal voltage" "$m" 2>/dev/null | sed 's/^/    /'
    done

    echo "--- 卡读取速度（32MB direct）"
    IF=/data/logs/.cdread.bin
    [ -f "$IF" ] || dd if=/dev/zero of="$IF" bs=1M count=32 2>/dev/null
    sync; echo 3 > /proc/sys/vm/drop_caches 2>/dev/null
    T0=$(awk '{print $1}' /proc/uptime)
    dd if="$IF" of=/dev/null bs=1M iflag=direct 2>/dev/null
    T1=$(awk '{print $1}' /proc/uptime)
    awk -v a=$T0 -v b=$T1 'BEGIN{printf "  read: %.1f MB/s\n", 32/(b-a)}'

    echo "--- SHA256 基准（CPU 计算能力）"
    # 32MB 放 tmpfs（纯 RAM），测的是 CPU+内存，不含卡 I/O
    [ -f /tmp/bench32.bin ] || dd if=/dev/urandom of=/tmp/bench32.bin bs=1M count=32 2>/dev/null
    if command -v sha256sum >/dev/null 2>&1; then
        T0=$(awk '{print $1}' /proc/uptime)
        sha256sum /tmp/bench32.bin >/dev/null 2>&1
        T1=$(awk '{print $1}' /proc/uptime)
        awk -v a=$T0 -v b=$T1 'BEGIN{printf "  32MB: %.2fs  %.1f MB/s  (正常基线 0.61s / 52.5 MB/s)\n", b-a, 32/(b-a)}'
    else
        echo "  无 sha256sum"
    fi

    echo "--- 内存延迟（DDR 延迟）"
    if [ -x "$BIN/memlat" ]; then
        "$BIN/memlat" 64
    else
        echo "  缺 $BIN/memlat"
    fi

    echo "--- interrupts"
    cat /proc/interrupts
    echo "--- softirqs"
    cat /proc/softirqs

    echo "--- sched_debug 摘要"
    head -30 /proc/sched_debug 2>/dev/null || echo "  不可用"

    echo "--- dmesg tail 300"
    dmesg 2>/dev/null | tail -300

    echo "--- pstore"
    ls -l /sys/fs/pstore 2>/dev/null
    cat /sys/fs/pstore/* 2>/dev/null | head -60
} > "$OUT" 2>&1

echo "报告已写入: $OUT"
echo "对比方法: 正常期跑一次 <-> 劣化期跑一次，diff 两个文件"
