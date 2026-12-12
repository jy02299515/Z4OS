#!/bin/sh
# volt-sweep.sh —— 扫 2016 档的 OPP 电压，测双满载下的温度/频率/降频
#
# 前提：设备上跑着 GPU 负载（游戏），本脚本自己起 4 个 CPU 忙等
# 用法：sh volt-sweep.sh [每次采样时长秒，默认 90]
set -u

DUR=${1:-90}
OCVOL=/usr/lib/z4os/z4os-cpu-ocvol.ko
GPU=/sys/class/devfreq/ff320000.gpu
TZ=/sys/class/thermal/thermal_zone0
LOG=/tmp/volt-sweep.log

: > "$LOG"
log() { echo "$*" | tee -a "$LOG"; }

cpu_max() { cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq; }
set_max() { for f in /sys/devices/system/cpu/cpu*/cpufreq/scaling_max_freq; do echo "$1" > "$f" 2>/dev/null; done; }
set_perf() { for f in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do echo performance > "$f" 2>/dev/null; done; }
temp() { awk '{printf "%.1f", $1/1000}' "$TZ/temp"; }
vdd() { grep vdd_cpu /sys/kernel/debug/regulator/regulator_summary 2>/dev/null | head -1 | grep -o '[0-9]*mV' | head -1; }
gpu_cur() { cat "$GPU/cur_freq" 2>/dev/null; }
gpu_load() { cat "$GPU/load" 2>/dev/null; }

# 起 4 个忙等（尽量绑到各核）
start_load() {
    : > /tmp/.loops
    for c in 0 1 2 3; do
        if command -v taskset >/dev/null 2>&1; then
            taskset -c "$c" sh -c 'while :; do :; done' &
        else
            sh -c 'while :; do :; done' &
        fi
        echo $! >> /tmp/.loops
    done
}
stop_load() { [ -f /tmp/.loops ] && while read -r p; do kill -9 "$p" 2>/dev/null; done < /tmp/.loops; : > /tmp/.loops; }

set_volt() {   # $1 = uV ; 0 表示恢复默认（卸载模块）
    if [ "$1" = "0" ]; then
        rmmod z4os_cpu_ocvol 2>/dev/null
    else
        rmmod z4os_cpu_ocvol 2>/dev/null
        insmod "$OCVOL" uv="$1" 2>/dev/null || { log "  !! insmod 失败"; return 1; }
    fi
    # 逼一次频率切换，让新电压真正下发
    set_max 1800000; sleep 1; set_max 2016000; sleep 1
}

log "=== 电压扫描开始 $(date '+%H:%M:%S') 每档 ${DUR}s ==="
log "GPU 上限=$(cat $GPU/max_freq)  初始温度=$(temp)°C"
[ "$(gpu_load 2>/dev/null | cut -d@ -f1)" != "0" ] && log "GPU 负载: $(gpu_load)" || log "⚠ GPU 当前无负载（游戏没在跑？）"

set_perf
for UV in 1200000 1175000 1150000 1125000; do
    log ""
    if [ "$UV" = "1200000" ]; then
        log "--- 基准 1.200V（DTB 原值，不加载模块）---"
    else
        log "--- 测试 $((UV/1000))mV ---"
    fi
    set_volt "$UV" || continue
    set_max 2016000
    start_load
    sleep 5

    i=0
    tmax=0
    n=$((DUR / 10))
    [ "$n" -lt 1 ] && n=1
    while [ "$i" -lt "$n" ]; do
        sleep 10
        i=$((i + 1))
        t=$(temp); v=$(vdd)
        f=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)
        g=$(gpu_cur); gl=$(gpu_load)
        log "  t+$((i * 10))s  温度=${t}°C  vdd=${v}  CPU=${f}kHz  GPU=${g}  ${gl}"
        awk -v a="$t" -v b="$tmax" 'BEGIN{exit !(a>b)}' && tmax=$t
    done
    stop_load
    log "  → 峰值温度 ${tmax}°C"
    sleep 3
done

rmmod z4os_cpu_ocvol 2>/dev/null
set_max 2016000
log ""
log "=== 扫描结束 $(date '+%H:%M:%S')，日志 $LOG ==="
