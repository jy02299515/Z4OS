#!/bin/sh
# volt-pass-a.sh —— Pass A：隔离 CPU，从低电压到高电压测峰值温度
#
# 前提：GPU 空闲（游戏退出），guard 已停止
# 每档：冷却到起始温度 → 4 核满载 90 秒 → 记录峰值温度/频率
set -u

OCVOL=/usr/lib/z4os/z4os-cpu-ocvol.ko
TZ=/sys/class/thermal/thermal_zone0
GPU=/sys/class/devfreq/ff320000.gpu
START_TEMP=${START_TEMP:-45}   # 冷却目标（°C）
LOAD_SEC=${LOAD_SEC:-90}
LOG=/tmp/volt-pass-a.log

: > "$LOG"
log() { echo "$*" | tee -a "$LOG"; }

temp() { awk '{printf "%.1f", $1/1000}' "$TZ/temp"; }
vdd()  { grep vdd_cpu /sys/kernel/debug/regulator/regulator_summary 2>/dev/null | head -1 | grep -o '[0-9]*mV' | head -1; }
cur()  { cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null; }
set_max() { for f in /sys/devices/system/cpu/cpu*/cpufreq/scaling_max_freq; do echo "$1" > "$f" 2>/dev/null; done; }
set_perf() { for f in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do echo performance > "$f" 2>/dev/null; done; }

start_load() {
    : > /tmp/.loops_a
    for c in 0 1 2 3; do
        if command -v taskset >/dev/null 2>&1; then
            taskset -c "$c" sh -c 'while :; do :; done' 2>/dev/null &
        else
            sh -c 'while :; do :; done' 2>/dev/null &
        fi
        echo $! >> /tmp/.loops_a
    done
}
stop_load() { [ -f /tmp/.loops_a ] && while read -r p; do kill -9 "$p" 2>/dev/null; done < /tmp/.loops_a; : > /tmp/.loops_a; }

set_volt() {
    rmmod z4os_cpu_ocvol 2>/dev/null
    if [ "$1" != "0" ]; then
        insmod "$OCVOL" uv="$1" 2>/dev/null || { log "  !! insmod 失败"; return 1; }
    fi
    set_max 1800000; sleep 1; set_max 2016000; sleep 1
}

wait_cool() {   # 冷却到 START_TEMP 以下
    i=0
    while [ "$i" -lt 40 ]; do
        t=$(temp)
        awk -v a="$t" -v b="$START_TEMP" 'BEGIN{exit !(a<=b)}' && return 0
        sleep 5; i=$((i + 1))
    done
    log "  （冷却超时，用当前 $(temp)°C 开始）"
}

log "=== Pass A 开始 $(date '+%H:%M:%S') 冷却目标 ${START_TEMP}°C，每档 ${LOAD_SEC}s ==="
log "GPU: $(cat $GPU/load)（应为 0@ 空闲）"
set_perf

for UV in 1125000 1150000 1175000 1200000; do
    label=$([ "$UV" = "1200000" ] && echo "1.200V(基准)" || echo "$((UV / 1000))mV")
    log ""
    log "--- $label ---"
    set_volt "$UV" || continue
    set_max 2016000
    wait_cool
    t0=$(temp)
    log "  起始温度 ${t0}°C  vdd=$(vdd)"

    start_load
    peak=$t0
    n=$((LOAD_SEC / 10))
    i=0
    while [ "$i" -lt "$n" ]; do
        sleep 10; i=$((i + 1))
        t=$(temp); f=$(cur)
        awk -v a="$t" -v b="$peak" 'BEGIN{exit !(a>b)}' && peak=$t
        log "  t+$((i * 10))s  ${t}°C  vdd=$(vdd)  CPU=${f}kHz"
    done
    stop_load

    d=$(awk -v a="$peak" -v b="$t0" 'BEGIN{printf "%.1f", a-b}')
    log "  → 峰值 ${peak}°C（升温 +${d}°C）"
    sleep 2
done

rmmod z4os_cpu_ocvol 2>/dev/null
set_max 2016000
log ""
log "=== Pass A 结束 $(date '+%H:%M:%S') ==="
