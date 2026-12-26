#!/bin/sh
# z4os-cpu-oc —— CPU 档位控制（省电 / 标准 / 超频）
#
# 三档：
#   saver  1800MHz @1.075V   实测 ~1845MHz（低电量保护也会自动切到这里）
#   stock  2016MHz @1.200V   实测 ~2086MHz（默认）
#   oc     2016MHz @1.300V   实测 ~2240MHz（ATF 表内无更高频点，靠抬压让 AVS 拉高）
#
# 用法：
#   z4os-cpu-oc status              查看状态
#   z4os-cpu-oc mode saver|stock|oc 切档（持久化）
#   z4os-cpu-oc on                  等价 mode oc
#   z4os-cpu-oc off                 等价 mode stock
#   z4os-cpu-oc boot                开机应用（systemd 调用，前端不要调）
#
# 持久化：
#   /data/config/cpu-mode   内容 saver|stock|oc
#   /data/config/cpu-oc     兼容旧标记（存在 = oc）
#
# 安全：
#   - /boot/no-oc 存在时拒绝超频（开机前在 PC 上建该文件即可禁用）
#   - 连续 3 次启动失败（/data/.oc-fail）自动关闭超频
#   - 高频档实测失效会自动回退到 1800
set -u

# 2026-12-27 v104: 串行化并发调用。前端 cpu_mode_apply 是 "(... ) &" 异步；快速连切三档时
# 多个 z4os-cpu-oc mode 会并行 → 各 mode 的 set_gov_* 互相覆盖 → marker 与 governor 不一致
# （实测出现 marker=oc 但 gov=schedutil）。flock 让它们排队，后到者最后执行（最后设置生效）。
LOCKF=/run/z4os/cpu-oc.lock
mkdir -p /run/z4os 2>/dev/null
exec 9>"$LOCKF" 2>/dev/null
flock 9 2>/dev/null || true

MAX_OC=2016000          # 超频档目标频率（固件精确值 2016000063，见 clk-scmi 补丁）
MAX_STOCK=2016000       # 标准档
SAFE_MAX=1800000        # 省电档 / 失效回退档
OC_UV=1300000           # 超频电压（1.30V）
OCVOL_MOD=/usr/lib/z4os/z4os-cpu-ocvol.ko
# 本机是否开放超频档。NGP45H 无独立 CPU 散热，四核满载 1.3V 会撞温度墙 → 默认关闭。
# 移植到散热更好的机型时，打包 /etc/z4os/oc-available 即可开启（无需改脚本）。
OC_AVAILABLE_FILE=/etc/z4os/oc-available

FLAG=/data/config/cpu-oc        # 旧标记（兼容）
MODE_FILE=/data/config/cpu-mode # 新标记：saver|stock|oc
NOOC=/boot/no-oc
FAILDIR=/data/.oc-fail
CAP_STATE=/run/z4os/cpu-cap     # 由 z4os-cpu-guard 写入降档原因
LOG=/data/logs/cpu-oc.log

mkdir -p /data/logs /data/config 2>/dev/null

cpuclk_bin() {
    for b in /usr/bin/cpuclk /data/bin/cpuclk; do
        [ -x "$b" ] && { echo "$b"; return 0; }
    done
    return 1
}

freqs() { ls /sys/devices/system/cpu/cpu*/cpufreq/scaling_max_freq 2>/dev/null; }

set_max() {
    for f in $(freqs); do echo "$1" > "$f" 2>/dev/null; done
}

set_gov_perf() {
    for c in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
        [ -w "$c" ] && echo performance > "$c" 2>/dev/null
    done
}

set_gov_auto() {
    for c in /sys/devices/system/cpu/cpu*/cpufreq/scaling_governor; do
        [ -w "$c" ] && echo schedutil > "$c" 2>/dev/null
    done
}

cur_max() { cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq 2>/dev/null || echo 0; }
cur_freq() { cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null || echo 0; }

vdd_cpu() {
    awk '/vdd_cpu/ {for (i = 1; i <= NF; i++) if ($i ~ /mV$/) {print $i; exit}}' \
        /sys/kernel/debug/regulator/regulator_summary 2>/dev/null
}

temp() {
    t=$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)
    [ -n "$t" ] && echo $((t / 1000)) || echo 0
}

# 实测等效频率（GHz）。注意：这是 120ms 的瞬时采样，空载时会很低（正常降频）
measure_ghz() {
    # 2026-12-14: cpuclk 改为 PMU 版，输出「实测 NNNN MHz」→ 转成 GHz 数值
    bin=$(cpuclk_bin) || { echo ""; return 0; }
    "$bin" 300 2>/dev/null | awk 'match($0, /[0-9]+ MHz/) { m=substr($0, RSTART, RLENGTH-4); printf "%.3f", m/1000; exit }'
}

verify_or_fallback() {
    want="$1"
    [ "$want" -gt "$SAFE_MAX" ] || return 0
    sleep 1
    ghz=$(measure_ghz)
    [ -n "$ghz" ] || return 0
    if awk -v g="$ghz" 'BEGIN{exit !(g < 1.20)}'; then
        set_max "$SAFE_MAX"
        echo "⚠ 高频档 ${want} 失效：实测 ${ghz} GHz（应 >1.2）→ 已回退 ${SAFE_MAX} MHz"
        echo "$(date '+%Y-%m-%dT%H:%M:%S%z') fallback want=$want ghz=$ghz -> $SAFE_MAX" >> "$LOG" 2>/dev/null
        return 1
    fi
    return 0
}

ocvol_loaded() { lsmod 2>/dev/null | grep -q z4os_cpu_ocvol; }

oc_apply_uv() {
    [ -f "$OCVOL_MOD" ] || { echo "  警告：缺少 $OCVOL_MOD，超频只能到 2016@1.2V"; return 1; }
    ocvol_loaded && rmmod z4os_cpu_ocvol 2>/dev/null
    insmod "$OCVOL_MOD" uv="$OC_UV" 2>/dev/null || { echo "  警告：加载 ocvol 失败"; return 1; }
    # OPP 在频率不变时不下发电压，逼一次 1800 -> 2016 的切换
    set_max 1800000; sleep 1; set_max "$MAX_STOCK"; sleep 1
    echo "  vdd_cpu 已抬到 ${OC_UV}uV（固件按 AVS 提升实际频率）"
    return 0
}

oc_restore_uv() {
    if ocvol_loaded; then
        rmmod z4os_cpu_ocvol 2>/dev/null
        set_max 1800000; sleep 1
        echo "  vdd_cpu 已复位"
    fi
}

oc_enabled() { [ -f "$FLAG" ]; }

# 当前持久化档位：saver|stock|oc
saved_mode() {
    if [ -f "$MODE_FILE" ]; then
        cat "$MODE_FILE" 2>/dev/null | head -1
    elif oc_enabled; then
        echo oc
    else
        echo ""
    fi
}

write_mode() {
    case "$1" in
        saver) echo saver > "$MODE_FILE"; rm -f "$FLAG" ;;
        stock) echo stock > "$MODE_FILE"; rm -f "$FLAG" ;;
        oc)    echo oc    > "$MODE_FILE"; : > "$FLAG" ;;
    esac
}

# 实际档位（看当前 max + 是否抬压），用于 status
actual_mode() {
    m=$(cur_max)
    if [ "${m:-0}" -ge 2016000 ] 2>/dev/null; then
        if ocvol_loaded; then echo "oc"; else echo "stock"; fi
    else
        echo "saver"
    fi
}

mode_label() {
    case "$1" in
        saver) echo "省电（1800）" ;;
        stock) echo "标准（2016）" ;;
        oc)    echo "超频（2016 + 1.30V）" ;;
        *)     echo "未知" ;;
    esac
}

guard_reason() {
    [ -f "$CAP_STATE" ] || return 0
    head -1 "$CAP_STATE" 2>/dev/null
}

# ????? platform.json???????????? 600ms?
# 本机是否开放超频（散热限制）
# 2026-12-27: AIS 有散热风扇（DTB 有 pwm-fan / hwmon pwmfan）→ 允许超频；
#             NGP45H / XF55H 没有 pwm-fan 节点 → 仍不开放。
oc_available() { [ -f "$OC_AVAILABLE_FILE" ] || [ -d /sys/devices/platform/pwm-fan ]; }

refresh_platform() {
    [ -x /usr/bin/z4os-platform.sh ] || return 0
    /usr/bin/z4os-platform.sh >/dev/null 2>&1 || true
}

do_status() {
    a=$(actual_mode)
    echo "模式     : $(mode_label "$a")"
    echo "超频标记: $(oc_enabled && echo 已开启 || echo 未开启)"
    echo "  max_freq : $(cur_max) ($(($(cur_max) / 1000)) MHz)"
    echo "  当前频率 : $(cur_freq) ($(($(cur_freq) / 1000)) MHz)"
    echo "  vdd_cpu  : $(vdd_cpu)"
    echo "  温度     : $(temp)C"
    echo "  可用频率 : $(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_available_frequencies 2>/dev/null)"
    case "$a" in saver) nom=1800000 ;; *) nom=2016000 ;; esac
    echo "  档位标称 : $((nom / 1000)) MHz（UI 显示用这个）"
    g=$(measure_ghz); [ -n "$g" ] && echo "  实测等效 : ${g} GHz（瞬时采样，空载偏低属正常）"
    r=$(guard_reason)
    [ -n "$r" ] && [ "$r" != "none" ] && echo "  限频原因 : $r"
    oc_available || echo "  超频档   : 本机未开放（散热限制）"
    [ -f "$NOOC" ] && echo "  ⚠ /boot/no-oc 存在，超频被禁止"
    if [ -d "$FAILDIR" ]; then
        echo "  启动失败记录: $(ls "$FAILDIR" 2>/dev/null | wc -l) 次"
    fi
}

do_mode() {
    want="${1:-}"
    case "$want" in
        saver)
            oc_restore_uv
            # 2026-12-27: 同 stock——governor 先写，避免覆盖刚进游戏的 performance
            set_gov_auto
            set_max "$SAFE_MAX"
            write_mode saver
            echo "已切到省电档：$(($(cur_max) / 1000)) MHz（vdd_cpu $(vdd_cpu)）"
            ;;
        stock)
            oc_restore_uv
            # 2026-12-27 v103 (A, 学 AURKNIX): stock 档 governor 直接 performance（不再 schedutil）。
            # 之前 boot 后是 schedutil，第一次进游戏才切 performance；实测该切换若与前端启动时
            # cpu_boot_sync 的 1800→2016 toggle+verify 撞上 → CPLL 锁不住（PMU 实测 396/577/520MHz，
            # verify 读 0.573 → fallback 1800）。改成 performance 后没有这个切换。
            # 仍保持 v102 次序：先 governor 再 set_high_toggle（中间 sleep 1s），不会覆盖游戏的 performance。
            set_gov_perf
            # 2026-12-23: 运行期切档也要 1800→2016 两步（低电量首切会掉到 ~0.4GHz）；
            # v42 只给 do_boot 加了 set_high_toggle，mode 路径漏了。
            set_high_toggle "$MAX_STOCK"
            write_mode stock
            echo "已切到标准档：$(($(cur_max) / 1000)) MHz（vdd_cpu $(vdd_cpu)）"
            ;;
        oc)
            if [ -f "$NOOC" ]; then
                echo "拒绝：/boot/no-oc 存在（安全模式）" >&2
                return 1
            fi
            if ! oc_available; then
                echo "本机未开放超频档（散热限制：四核满载 1.3V 会撞温度墙）" >&2
                echo "已保持当前档位；散热更好的机型可通过 /etc/z4os/oc-available 开启" >&2
                return 1
            fi
            set_gov_perf
            set_high_toggle "$MAX_OC"
            verify_or_fallback "$MAX_OC" || true
            oc_apply_uv || true
            write_mode oc
            echo "已切到超频档：$(($(cur_max) / 1000)) MHz（vdd_cpu $(vdd_cpu)，$(temp)C）"
            ;;
        *)
            echo "用法: z4os-cpu-oc mode saver|stock|oc" >&2
            return 2
            ;;
    esac
    echo "$(date '+%Y-%m-%dT%H:%M:%S%z') mode=$want max=$(cur_max) caller=$(cat /proc/$PPID/comm 2>/dev/null) ppid=$PPID" >> "$LOG" 2>/dev/null
    rm -f "$CAP_STATE" 2>/dev/null
    refresh_platform
    return 0
}

# 2026-12-14 实测：低电量（≤25%）时首次切到 2016 会掉到 ~390-590MHz；
# 先切 1800 再切 2016（经过一次 OPP 切换）即可恢复到 ~2GHz。
# 用在开机应用标准档/超频档的地方。
set_high_toggle() {
    set_max 1800000
    sleep 1
    set_max "$1"
}

do_boot() {
    if [ -f "$NOOC" ]; then
        echo "安全模式：/boot/no-oc 存在，保持标准档"
        set_max "$MAX_STOCK"
        return 0
    fi
    m=$(saved_mode)
    case "$m" in
        saver)
            set_max "$SAFE_MAX"
            echo "开机应用：省电档 $(($(cur_max) / 1000)) MHz"
            ;;
        oc)
            if ! oc_available; then
                echo "开机：本机未开放超频，回落标准档"
                set_max "$MAX_STOCK"
                echo stock > "$MODE_FILE" 2>/dev/null
                rm -f "$FLAG" 2>/dev/null
                break
            fi
            set_gov_perf
            set_high_toggle "$MAX_OC"
            verify_or_fallback "$MAX_OC" || true
            oc_apply_uv || true
            echo "开机应用：超频档 $(($(cur_max) / 1000)) MHz"
            ;;
        *)
            # 2026-12-27 v103 (A): stock 档开机就 performance（学 AURKNIX autostart 的 performance()）。
            set_gov_perf
            set_high_toggle "$MAX_STOCK"
            verify_or_fallback "$MAX_STOCK" || true
            echo "开机应用：标准档 $(($(cur_max) / 1000)) MHz"
            ;;
    esac
}

case "${1:-status}" in
    status)  do_status ;;
    mode)    do_mode "${2:-}" ;;
    on)      do_mode oc ;;
    off)     do_mode stock ;;
    safe)    do_mode saver ;;
    boot)    do_boot ;;
    *)
        echo "用法: z4os-cpu-oc [status|mode saver|stock|oc|on|off|boot]" >&2
        exit 2
        ;;
esac
