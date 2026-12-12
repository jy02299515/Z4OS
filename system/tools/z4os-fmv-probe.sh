#!/bin/sh
# z4os-fmv-probe —— 卡顿现场采样（CPU/IO/内存/线程/GPU）
#
# 用法：z4os-fmv-probe [秒数] [输出文件]
#   默认 20 秒，输出 /data/logs/fmv-probe.log
#
# 设计：每 2 秒一行 CSV，方便事后用 awk/python 分析；不依赖 pgrep（busybox 可能没有）。
set -u

SECS="${1:-20}"
OUT="${2:-/data/logs/fmv-probe.log}"
STEP=2
mkdir -p "$(dirname "$OUT")" 2>/dev/null
: > "$OUT"

# 找模拟器主进程（ARMSX2 / PCSX2 / 通用 AppRun）
find_emu() {
    ps 2>/dev/null | grep -v grep | grep -E "armsx2|pcsx2|ps2-.*AppRun|dolphin|flycast|ppsspp|retroarch" \
        | head -1 | awk '{print $1}'
}

cpu_busy() { # $1=前一行 $2=后一行 -> "busy total"
    echo "$1 $2" | awk '{
        split($0,x," "); n=0
        for (i=1;i<=9;i++) a[i]=x[i]
        for (i=10;i<=18;i++) b[i-9]=x[i]
        ta=0; tb=0
        for (i=1;i<=8;i++){ ta+=a[i+1]; tb+=b[i+1] }
        da=tb-ta
        ba=(a[2]+a[3]+a[4]+a[7]+a[8]+a[9]); bb=(b[2]+b[3]+b[4]+b[7]+b[8]+b[9])
        printf "%d %d", bb-ba, da
    }'
}

echo "# t cpu_total% iowait_delta swap_used_kB zram_used_kB majfault_delta emu_pid emu_threads emu_rss_kB emu_swap_kB gpu_cur_mhz gpu_load" >> "$OUT"

i=0
while [ "$i" -lt "$SECS" ]; do
    T0=$(date +%s)
    C0=$(grep "^cpu " /proc/stat)
    V0=$(grep -E "pgmajfault|pswpin|pswpout" /proc/vmstat)
    sleep "$STEP"
    C1=$(grep "^cpu " /proc/stat)
    V1=$(grep -E "pgmajfault|pswpin|pswpout" /proc/vmstat)

    B=$(cpu_busy "$C0" "$C1"); busy=$(echo "$B" | awk '{print $1}'); tot=$(echo "$B" | awk '{print $2}')
    PCPU=$(awk -v b="$busy" -v t="$tot" 'BEGIN{ if(t>0) printf "%.1f", b*100/t; else print 0 }')
    # iowait 增量（第 5 字段是 iowait，索引按 "cpu " 后第 5 个数）
    IO0=$(echo "$C0" | awk '{print $6}'); IO1=$(echo "$C1" | awk '{print $6}')
    IOD=$((IO1 - IO0))

    MF0=$(echo "$V0" | awk '/pgmajfault/{print $2}'); MF1=$(echo "$V1" | awk '/pgmajfault/{print $2}')
    MFD=$(( ${MF1:-0} - ${MF0:-0} ))

    SWAP_USED=$(awk '/^Swap:/{print $3}' /proc/meminfo 2>/dev/null)
    ZRAM_USED=$(awk '/^\/dev\/zram0/{print $4}' /proc/swaps 2>/dev/null)

    PID=$(find_emu)
    TH=0; RSS=0; SWK=0
    if [ -n "$PID" ]; then
        TH=$(ls /proc/$PID/task 2>/dev/null | wc -l)
        RSS=$(awk '/^VmRSS:/{print $2}' /proc/$PID/status 2>/dev/null)
        SWK=$(awk '/^VmSwap:/{print $2}' /proc/$PID/status 2>/dev/null)
    fi

    GF=$(cat /sys/class/devfreq/ff320000.gpu/cur_freq 2>/dev/null)
    GL=$(cat /sys/class/devfreq/ff320000.gpu/load 2>/dev/null | cut -d@ -f1)

    echo "$T0 $PCPU $IOD ${SWAP_USED:-0} ${ZRAM_USED:-0} $MFD ${PID:-0} $TH ${RSS:-0} ${SWK:-0} ${GF:-0} ${GL:-0}" >> "$OUT"
    i=$((i + STEP))
done

echo "已写入 $OUT（$SECS 秒，每 ${STEP}s 一行）"
head -3 "$OUT"
