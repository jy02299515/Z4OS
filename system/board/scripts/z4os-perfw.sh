#!/bin/sh
# z4os-perfw —— 性能/IO 黑匣子
#
# 每 30 秒往 /data/logs/perf-YYYYmmdd.csv 追加一行：
#   负载、每核占用、iowait、CPU/GPU/DDR 频率、温度、SD 卡速度模式、dw-mci 中断增量、可用内存
#
# 触发条件（任意）：
#   load1 > 4.0 且 CPU 总占用 < 70%   ← "负载高但 CPU 空" 的阻塞特征
#   iowait > 15%
#   dw-mci 中断 30 秒内 > 5000
# 触发后把现场写到 /data/logs/stall-<ts>.log：
#   D 状态任务的 cmdline/wchan/stack、dmesg、中断、softirqs、mmc ios、devfreq
#
# 保留最近 20 份 stall 日志。
set -u

DIR=/data/logs
mkdir -p "$DIR" 2>/dev/null
CSV="$DIR/perf-$(date +%Y%m%d).csv"
[ -f "$CSV" ] || echo "ts,load1,load5,cpu_pct,iowait_pct,c0,c1,c2,c3,cpu_mhz,gpu_mhz,ddr_mhz,soc_c,gpu_load,mmc1_hz,mmc1_timing,mci_irq,mem_avail_mb,bat_mv,bat_ma,bat_pct,chg,mmc2_hz,mmc2_tm" > "$CSV"

TRIG_LOAD=4.0
TRIG_IO=15
TRIG_MCI=5000
last_mci=0
stall_count=0

read_mci() {
    awk '/dw-mci/ {s+=$2+$3+$4+$5} END {print s+0}' /proc/interrupts 2>/dev/null
}

cpu_snapshot() {
    cat /proc/stat > /tmp/.pf_s1 2>/dev/null
    sleep 1
    cat /proc/stat > /tmp/.pf_s2 2>/dev/null
    awk '
        FNR==NR {
            if ($1=="cpu" || $1 ~ /^cpu[0-9]$/) {
                t=0; for(i=2;i<=9;i++) t+=$i
                a[$1"_t"]=t; a[$1"_i"]=$5; a[$1"_w"]=$6
            }
            next
        }
        {
            if ($1=="cpu" || $1 ~ /^cpu[0-9]$/) {
                t=0; for(i=2;i<=9;i++) t+=$i
                dt=t-a[$1"_t"]
                if (dt <= 0) next
                diow=$6-a[$1"_w"]
                busy=dt-($5-a[$1"_i"])-diow
                if ($1=="cpu") { printf "TOTAL %.0f %.0f\n", 100*busy/dt, 100*diow/dt }
                else { sub(/^cpu/,"",$1); printf "C%s %.0f\n", $1, 100*busy/dt }
            }
        }' /tmp/.pf_s1 /tmp/.pf_s2
}

grab_snapshot() {
    reason="$1"
    TS=$(date +%Y%m%d-%H%M%S)
    F="$DIR/stall-$TS.log"
    {
        echo "=== z4os-perfw stall @ $(date) ==="
        echo "reason: $reason"
        echo "--- loadavg"; cat /proc/loadavg
        echo "--- uptime"; cat /proc/uptime
        echo "--- D 状态任务（cmdline / wchan / stack）"
        for p in /proc/[0-9]*; do
            pid=${p#/proc/}
            st=$(awk '{print $3}' "$p/stat" 2>/dev/null)
            [ "$st" = "D" ] || continue
            echo "### pid=$pid state=D comm=$(cat $p/comm 2>/dev/null)"
            echo "cmdline: $(tr '\0' ' ' < $p/cmdline 2>/dev/null)"
            echo "wchan: $(cat $p/wchan 2>/dev/null)"
            cat "$p/stack" 2>/dev/null | head -25
        done
        echo "--- 全部进程前 15（按 CPU）"
        ps aux 2>/dev/null | head -1
        ps aux 2>/dev/null | tail -n +2 | sort -k3 -rn | head -15
        echo "--- interrupts"; cat /proc/interrupts
        echo "--- softirqs"; cat /proc/softirqs
        echo "--- SD 卡速度测试（32MB 写+读）"
        IOF=/data/logs/.iotest.bin
        if [ ! -f "$IOF" ]; then dd if=/dev/zero of="$IOF" bs=1M count=32 2>/dev/null; fi
        T0=$(awk '{print $1}' /proc/uptime)
        dd if=/dev/zero of="$IOF" bs=1M count=32 conv=fsync 2>/dev/null
        T1=$(awk '{print $1}' /proc/uptime)
        echo 3 > /proc/sys/vm/drop_caches 2>/dev/null
        dd if="$IOF" of=/dev/null bs=1M 2>/dev/null
        T2=$(awk '{print $1}' /proc/uptime)
        awk -v a="$T0" -v b="$T1" -v c="$T2" 'BEGIN{printf "write: %.1f MB/s   read: %.1f MB/s\n", 32/(b-a), 32/(c-b)}'
        echo "--- MMC ios"
        for m in /sys/kernel/debug/mmc*/ios; do
            [ -r "$m" ] || continue
            echo "### $m"
            grep -E "clock|bus width|timing spec|signal voltage" "$m" 2>/dev/null
        done
        echo "--- devfreq"
        for d in /sys/class/devfreq/*; do
            [ -d "$d" ] || continue
            echo "$(basename $d): cur=$(cat $d/cur_freq 2>/dev/null) gov=$(cat $d/governor 2>/dev/null)"
        done
        echo "--- thermal"
        for t in /sys/class/thermal/thermal_zone*; do
            echo "$(basename $t): $(cat $t/temp 2>/dev/null) ($(cat $t/type 2>/dev/null))"
        done
        echo "--- cpufreq"
        for c in 0 1 2 3; do echo "cpu$c: $(cat /sys/devices/system/cpu/cpu$c/cpufreq/scaling_cur_freq 2>/dev/null)"; done
        echo "--- dmesg tail 400"; dmesg 2>/dev/null | tail -400
    } > "$F" 2>&1
    sync
    echo "$(date) stall: $reason -> $F" >> "$DIR/perfw.log"
    ls -t "$DIR"/stall-*.log 2>/dev/null | tail -n +21 | while read -r old; do rm -f "$old"; done
}

echo "$(date) z4os-perfw start (trig: load>$TRIG_LOAD io>$TRIG_IO mci>$TRIG_MCI)" >> "$DIR/perfw.log"

while :; do
    # 1) CPU 占用（1 秒窗口）
    SNAP_CPU=$(cpu_snapshot)
    TOTAL=$(echo "$SNAP_CPU" | awk '$1=="TOTAL"{print $2" "$3}')
    CPU_PCT=${TOTAL%% *}
    IOW_PCT=${TOTAL##* }
    C0=$(echo "$SNAP_CPU" | awk '$1=="C0"{print $2}')
    C1=$(echo "$SNAP_CPU" | awk '$1=="C1"{print $2}')
    C2=$(echo "$SNAP_CPU" | awk '$1=="C2"{print $2}')
    C3=$(echo "$SNAP_CPU" | awk '$1=="C3"{print $2}')

    # 2) 其它指标
    LOAD=$(awk '{print $1","$2}' /proc/loadavg)
    L1=$(awk '{print $1}' /proc/loadavg)
    CPU_MHZ=$(awk '{s+=$1} END {printf "%d", s/4/1000}' /sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq 2>/dev/null)
    GPU_MHZ=$(cat /sys/class/devfreq/*gpu*/cur_freq 2>/dev/null | head -1)
    GPU_MHZ=$(( ${GPU_MHZ:-0} / 1000000 ))
    DDR_MHZ=$(cat /sys/class/devfreq/dmc/cur_freq 2>/dev/null | head -1)
    DDR_MHZ=$(( ${DDR_MHZ:-0} / 1000000 ))
    SOC_C=$(awk '{printf "%d", $1/1000}' /sys/class/thermal/thermal_zone0/temp 2>/dev/null)
    GPU_LOAD=$(cat /sys/class/devfreq/*gpu*/load 2>/dev/null | head -1 | sed 's/@.*//')
    case "${GPU_LOAD:-}" in ''|*[!0-9]*) GPU_LOAD=0 ;; esac
    _m1=$(sed -n 's/^clock:[[:space:]]*\([0-9]*\).*/\1/p' /sys/kernel/debug/mmc1/ios 2>/dev/null | head -1)
    case "${_m1:-}" in ''|*[!0-9]*) _m1=0 ;; esac
    MMC1_HZ=$(( _m1 / 1000000 ))
    _m2=$(sed -n 's/^clock:[[:space:]]*\([0-9]*\).*/\1/p' /sys/kernel/debug/mmc2/ios 2>/dev/null | head -1)
    case "${_m2:-}" in ''|*[!0-9]*) _m2=0 ;; esac
    MMC2_HZ=$(( _m2 / 1000000 ))
    MMC2_TM=$(sed -n 's/^timing spec:[[:space:]]*\([0-9]*\).*/\1/p' /sys/kernel/debug/mmc2/ios 2>/dev/null | head -1)
    MMC1_TM=$(sed -n 's/^timing spec:[[:space:]]*\([0-9]*\).*/\1/p' /sys/kernel/debug/mmc1/ios 2>/dev/null | head -1)
    MCI=$(read_mci)
    MCI=${MCI:-0}; case "$MCI" in ''|*[!0-9]*) MCI=0 ;; esac
    LMO=${last_mci:-0}; case "$LMO" in ''|*[!0-9]*) LMO=0 ;; esac
    MCI_D=$(( MCI - LMO ))
    last_mci=${MCI:-0}
    MEM_AVAIL=$(awk '/MemAvailable/{printf "%d", $2/1024}' /proc/meminfo)
    BAT_MV=$(cat /sys/class/power_supply/battery/voltage_now 2>/dev/null | awk '{printf "%d", $1/1000}')
    BAT_MA=$(cat /sys/class/power_supply/battery/current_now 2>/dev/null | awk '{printf "%d", $1/1000}')
    BAT_PCT=$(cat /sys/class/power_supply/battery/capacity 2>/dev/null)
    CHG=$(cat /sys/class/power_supply/*/online 2>/dev/null | tr '\n' '/' )

    # 3) 写一行
    echo "$(date +%H:%M:%S),$LOAD,$CPU_PCT,$IOW_PCT,${C0:-0},${C1:-0},${C2:-0},${C3:-0},${CPU_MHZ:-0},${GPU_MHZ:-0},${DDR_MHZ:-0},${SOC_C:-0},${GPU_LOAD:-0},${MMC1_HZ:-0},${MMC1_TM:-0},$MCI_D,${MEM_AVAIL:-0},${BAT_MV:-0},${BAT_MA:-0},${BAT_PCT:-0},${CHG:-},${MMC2_HZ:-0},${MMC2_TM:-0}" >> "$CSV"

    # 4) 触发判断
    reason=""
    is_over=$(awk -v l="$L1" -v t="$TRIG_LOAD" 'BEGIN{print (l>t)?1:0}')
    if [ "$is_over" = 1 ] && [ "${CPU_PCT:-100}" -lt 70 ]; then
        reason="load=$L1 但 CPU 只 ${CPU_PCT}%（疑似阻塞）"
    elif [ "${IOW_PCT:-0}" -gt "$TRIG_IO" ]; then
        reason="iowait=${IOW_PCT}%"
    elif [ "$MCI_D" -gt "$TRIG_MCI" ]; then
        reason="dw-mci 中断 ${MCI_D} 次/30s"
    fi
    if [ -n "$reason" ]; then
        grab_snapshot "$reason"
        stall_count=$((stall_count + 1))
        sleep 60   # 冷却，避免刷屏
    else
        sleep 29
    fi
done
