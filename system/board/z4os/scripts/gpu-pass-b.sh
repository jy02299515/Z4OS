#!/bin/sh
# gpu-pass-b.sh —— GPU 档位对照测试
#   A: CPU1800 + GPU800   B: CPU1800 + GPU900
#   C: CPU2016 + GPU900   D: CPU2016 + GPU800
# 每组 120 秒，采样 12 次；输出末段稳态（最后 30 秒）
set -u

TZ=/sys/class/thermal/thermal_zone0
GPU=/sys/class/devfreq/ff320000.gpu
LOG=/tmp/gpu-pass-b.log
SETTLE=25
SAMPLE=10
COUNT=12

: > "$LOG"
log() { echo "$*" | tee -a "$LOG"; }

temp() { awk '{printf "%.1f", $1/1000}' "$TZ/temp"; }
gcur() { cat "$GPU/cur_freq" 2>/dev/null; }
gload() { cat "$GPU/load" 2>/dev/null; }
cmax() { cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq; }

set_cpu() {
    for f in /sys/devices/system/cpu/cpu*/cpufreq/scaling_max_freq; do echo "$1" > "$f" 2>/dev/null; done
}
set_gpu() { echo "$1" > "$GPU/max_freq" 2>/dev/null; }

run_case() {   # $1=label $2=cpu_khz $3=gpu_hz
    label="$1"; c=$2; g=$3
    log ""
    log "--- $label (CPU ${c}kHz / GPU ${g}) ---"
    set_cpu "$c"
    set_gpu "$g"
    sleep "$SETTLE"
    log "  稳定 ${SETTLE}s 后: temp=$(temp)°C GPU=$(gload)"

    i=0
    tmpfile=/tmp/.case_$label
    : > "$tmpfile"
    while [ "$i" -lt "$COUNT" ]; do
        sleep "$SAMPLE"; i=$((i + 1))
        t=$(temp); gc=$(gcur); gl=$(gload); cc=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)
        log "  t+$((i * SAMPLE))s  ${t}°C  GPU=${gc}  ${gl}  CPU=${cc}kHz"
        echo "$t|$gc|$gl" >> "$tmpfile"
    done

    # 末段稳态（最后 3 个采样）
    tail -3 "$tmpfile" | awk -F'|' -v lbl="$label" '
        { s += $1; n++; last_gpu = $2; last_load = $3 }
        END { if (n) printf "  → %s 稳态: %.1f°C  GPU=%s  load=%s\n", lbl, s/n, last_gpu, last_load }
    ' | tee -a "$LOG"
    rm -f "$tmpfile"
}

log "=== GPU Pass B 开始 $(date '+%H:%M:%S') ==="
log "GPU available: $(cat $GPU/available_frequencies)"
log "初始: temp=$(temp)°C  CPU=$(cmax)  GPU_max=$(cat $GPU/max_freq)"

run_case A_CPU1800_GPU800 1800000 800000000
run_case B_CPU1800_GPU900 1800000 900000063
run_case C_CPU2016_GPU900 2016000 900000063
run_case D_CPU2016_GPU800 2016000 800000000

log ""
log "=== Pass B 结束 $(date '+%H:%M:%S') ==="
