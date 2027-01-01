#!/bin/sh
# z4os-platform —— 生成 /run/z4os/platform.json（静态能力，前端启动时读一次）
#
# 契约 v2：字段尽量"探测出来"，不写死；换机型只改这里。
# 注意：**不提供 aspect**（800x480 是 5:3、1280x800 是 16:10，枚举会判错；前端用 w/h 自己算）。

set -u
OUT=/run/z4os/platform.json
mkdir -p /run/z4os 2>/dev/null

# ── 屏幕：从 DRM connector 的 modes 里取第一个 ──────────────────
W=1024; H=768; HZ=60
for f in /sys/class/drm/card*/modes; do
    [ -s "$f" ] || continue
    m=$(head -1 "$f" 2>/dev/null)
    case "$m" in
        [0-9]*x[0-9]*)
            W=${m%x*}; H=${m#*x}
            break
            ;;
    esac
done

# ── 当前显示栈模式（前端要知道自己是否独占 DRM）────────────────
VIDEO_MODE=$(head -1 /data/config/frontend.mode 2>/dev/null | tr -d '\r')
[ -n "${VIDEO_MODE:-}" ] || VIDEO_MODE=sway   # 2026-12-24 缺省 sway
SWAY_MODE=0
[ "$VIDEO_MODE" = sway ] && SWAY_MODE=1
case "$VIDEO_MODE" in
    kms|kmsdrm) VIDEO_MODE=kmsdrm ;;
    cage|wayland|sway) VIDEO_MODE=wayland ;;
    x11|weston) VIDEO_MODE=weston ;;
    *) VIDEO_MODE=kmsdrm ;;
esac

# 2026-12-23 起当前日常为三机型 Sway（多栈仍支持）；XF55H rotation=90 由 sway 输出 transform 旋转：
#   panel_orientation sysfs 告诉我们面板怎么装；sway 栈下 screen 报"逻辑"尺寸。
#   只有 frontend.mode=sway 时才交换 W/H（kms/cage 等非 sway 模式不旋转，保持 native）。
ROT=0
for f in /sys/class/drm/card*-DSI-*/panel_orientation; do
    [ -r "$f" ] || continue
    case "$(cat "$f" 2>/dev/null)" in
        *"Right Side Up"*) ROT=270 ;;
        *"Left Side Up"*)  ROT=90 ;;
        *"Upside Down"*)   ROT=180 ;;
    esac
    break
done
# 该内核的 DRM 不给 panel_orientation 这个 sysfs 文件（sysfs 里没有）→ 回退读 DT node 的 rotation
if [ "$ROT" = 0 ]; then
    rdt=$(find /sys/firmware/devicetree/base -maxdepth 4 -name rotation 2>/dev/null | head -1)
    if [ -n "$rdt" ]; then
        hx=$(od -An -tx1 "$rdt" 2>/dev/null | tr -d ' \n')
        [ -n "$hx" ] && ROT=$((0x$hx))
        # 实机：DT rotation=90 时实际需要的 sway transform 就是 90（270 会上下颠倒）
    fi
fi
LOGW=$W; LOGH=$H
if [ "$SWAY_MODE" = 1 ] && { [ "$ROT" = 90 ] || [ "$ROT" = 270 ]; }; then
    LOGW=$H; LOGH=$W
fi

# ── 输入设备：按 device/name 找 ────────────────────────────────
find_evdev() {
    for d in /sys/class/input/event*; do
        [ -e "$d/device/name" ] || continue
        n=$(cat "$d/device/name" 2>/dev/null)
        ln=$(echo "$n" | tr 'A-Z' 'a-z')
        case "$ln" in
            *"$1"*) echo "/dev/input/$(basename "$d")"; return 0 ;;
        esac
    done
    return 1
}
GAMEPAD=$(find_evdev joypad || echo "")
[ -n "$GAMEPAD" ] || GAMEPAD=$(find_evdev gamepad || echo "")
[ -n "$GAMEPAD" ] || GAMEPAD=$(find_evdev joystick || echo "")
[ -n "$GAMEPAD" ] || GAMEPAD=/dev/input/event2
POWER=$(find_evdev pwrkey || echo /dev/input/event0)
VOLUME=$(find_evdev adc-keys || find_evdev keys || echo "")

# ── LED ────────────────────────────────────────────────────────
LEDS=""
for l in /sys/class/leds/*; do
    [ -e "$l" ] || continue
    n=$(basename "$l")
    case "$n" in
        *::*|mmc*) continue ;;
    esac
    LEDS="$LEDS\"$n\","
done
LEDS="[${LEDS%,}]"
[ "$LEDS" = "[]" ] && LEDS='["power:blue","power:red"]'

# ── 字体：优先 CJK ─────────────────────────────────────────────
# 注意：主 UI 现在优先 apps 内置 Noto（frontend/src/text.c load_fonts）；
# 这里写入 platform.json 的 font_ui 仅作旧系统/回退字体字段。
FONT=""
for f in \
    /usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc \
    /usr/share/fonts/wqy-zenhei/wqy-zenhei.ttf \
    /usr/share/fonts/noto/NotoSansSC-Regular.ttf \
    /usr/share/fonts/dejavu/DejaVuSans.ttf
do
    [ -f "$f" ] && { FONT="$f"; break; }
done

# ── 存储 / 电池 / GPU ─────────────────────────────────────────
APPS_ROOT=/apps
[ -d "$APPS_ROOT" ] || APPS_ROOT=""
ROM_ROOT=/media/roms/ROM
ROM_OPT=true
# ROM ????? z4os-romcard ?? info ???tmpfs ??? /media/roms ???????????????
ROM_MOUNTED=false
ROM_LAYOUT=empty
ROM_LABEL=""
if [ -f /run/z4os/romcard.info ]; then
    # shellcheck disable=SC1091
    . /run/z4os/romcard.info 2>/dev/null || true
    ROM_LAYOUT=${LAYOUT:-empty}
    ROM_LABEL=${LABEL:-}
    [ "$ROM_LAYOUT" != "empty" ] && ROM_MOUNTED=true
fi

BATT=/sys/class/power_supply/battery
[ -d "$BATT" ] || BATT=""

# ?????????????????????? z4os-power-guard ? /run/z4os/battery-low?
BAT_CAP=$(cat "$BATT/capacity" 2>/dev/null || echo 0)
BAT_UV=$(cat "$BATT/voltage_now" 2>/dev/null || echo 0)
BAT_ST=$(cat "$BATT/status" 2>/dev/null || echo Unknown)
BAT_AC=$(cat /sys/class/power_supply/ac/online 2>/dev/null || echo 0)
BAT_CUR=$(cat "$BATT/current_now" 2>/dev/null || true)
case "$BAT_CUR" in ''|*[!0-9-]*) BAT_CUR= ;; esac
BAT_CHARGING=false
# 2026-12-26: current_now 符号优先（>0 充, <0 放）；=0/缺省回退 status。
# ac/online 在 NGP 未充电时会 stale 卡 1，不能单独当依据。
if [ -n "$BAT_CUR" ] && [ "$BAT_CUR" -gt 0 ] 2>/dev/null; then BAT_CHARGING=true
elif [ -n "$BAT_CUR" ] && [ "$BAT_CUR" -lt 0 ] 2>/dev/null; then BAT_CHARGING=false
else { [ "$BAT_ST" = "Charging" ] || [ "$BAT_ST" = "Full" ]; } && BAT_CHARGING=true; fi
BAT_LOW=false
[ -f /run/z4os/battery-low ] && BAT_LOW=true

# Mali 用户态驱动版本（多版本共存，可 per-app 选择）
GPU_BLOBS=""
GPU_DEFAULT=""
for _d in /usr/lib/mali/*/; do
    [ -d "$_d" ] || continue
    _v=$(basename "$_d")
    [ "$_v" = "current" ] && continue
    [ -f "$_d/libmali.so.1" ] || continue
    GPU_BLOBS="${GPU_BLOBS}\"$_v\","
done
GPU_BLOBS="[${GPU_BLOBS%,}]"
if [ -f /data/config/gpu.default ]; then
    GPU_DEFAULT=$(head -1 /data/config/gpu.default 2>/dev/null | tr -d ' \r\n')
fi
if [ -z "$GPU_DEFAULT" ]; then
    # 缺省跟随系统默认（/usr/lib/mali/current）
    GPU_DEFAULT=$(basename "$(readlink /usr/lib/mali/current 2>/dev/null)" 2>/dev/null)
    [ "$GPU_DEFAULT" = "current" ] && GPU_DEFAULT=""
fi

# 内存与 zram swap（前端可能想显示"可用内存/swap"）
MEM_TOTAL_MB=$(awk '/MemTotal/{printf "%d", $2/1024}' /proc/meminfo 2>/dev/null)
MEM_AVAIL_MB=$(awk '/MemAvailable/{printf "%d", $2/1024}' /proc/meminfo 2>/dev/null)
ZRAM_MB=0
SWAP_ACTIVE=false
if grep -q "^/dev/zram0" /proc/swaps 2>/dev/null; then
    SWAP_ACTIVE=true
    ZRAM_MB=$(( $(cat /sys/block/zram0/disksize 2>/dev/null || echo 0) / 1048576 ))
fi
[ -n "$MEM_TOTAL_MB" ] || MEM_TOTAL_MB=0
[ -n "$MEM_AVAIL_MB" ] || MEM_AVAIL_MB=0

# CPU 档位（超频开关）
CPU_MAX_KHZ=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_max_freq 2>/dev/null)
CPU_CUR_KHZ=$(cat /sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq 2>/dev/null)
[ -n "$CPU_MAX_KHZ" ] || CPU_MAX_KHZ=0
[ -n "$CPU_CUR_KHZ" ] || CPU_CUR_KHZ=0
CPU_OC=false
[ -f /data/config/cpu-oc ] && CPU_OC=true
# ?????????? UI ??
CPU_MODE=stock
[ -f /data/config/cpu-mode ] && CPU_MODE=$(head -1 /data/config/cpu-mode 2>/dev/null)
case "$CPU_MODE" in
    saver) CPU_NOMINAL_KHZ=1800000 ;;
    oc)    CPU_NOMINAL_KHZ=2016000 ;;
    *)     CPU_MODE=stock; CPU_NOMINAL_KHZ=2016000 ;;
esac
CPU_OC_AVAILABLE=false
{ [ -f /etc/z4os/oc-available ] || [ -d /sys/devices/platform/pwm-fan ]; } && CPU_OC_AVAILABLE=true   # 2026-12-27: AIS 有 pwm-fan → 可 OC（与 z4os-cpu-oc.sh oc_available 一致）
CPU_GUARD_ACTIVE=false
CPU_GUARD_REASON=""
if [ -f /run/z4os/cpu-cap ]; then
    _r=$(head -1 /run/z4os/cpu-cap 2>/dev/null | tr -d '"' )
    if [ -n "$_r" ] && [ "$_r" != "none" ]; then
        CPU_GUARD_ACTIVE=true
        CPU_GUARD_REASON=$_r
    fi
fi
CPU_TEMP_C=0
_t=$(cat /sys/class/thermal/thermal_zone0/temp 2>/dev/null)
[ -n "$_t" ] && CPU_TEMP_C=$((_t / 1000))

# 蓝牙状态（前端做开关 UI 用；详细信息让前端调 z4os-bt status）
BLUETOOTH_PRESENT=false
BLUETOOTH_POWERED=false
[ -e /sys/class/bluetooth/hci0 ] && BLUETOOTH_PRESENT=true
if [ "$BLUETOOTH_PRESENT" = true ]; then
    # rfkill 未软封锁 且 有 hci0 → 视为可用
    if ! rfkill list bluetooth 2>/dev/null | grep -q "Soft blocked: yes"; then
        BLUETOOTH_POWERED=true
    fi
fi

GLES=unknown
[ -e /usr/lib/libmali.so.1 ] && GLES=3.2
# Vulkan：blob 上报的 apiVersion 不等于可用能力（RK blob 报 1.3.303，
# 但缺 push_descriptor / descriptor_indexing）。用 z4os-vkcheck 实测后报告。
VK=unknown
VK_SAFE=unknown
VK_PUSH=false
VK_DI=false
VK_FEATURE=0
if [ -x /usr/bin/z4os-vkcheck ]; then
	VKJSON=$(/usr/bin/z4os-vkcheck --json 2>/dev/null)
	case "$VKJSON" in
	*'"error"'*)
		# 当前默认 blob 不含 Vulkan（例如 g24p0 是 GLES-only 构建）
		VKJSON=""
		;;
	esac
	if [ -n "$VKJSON" ]; then
		VK=$(printf '%s' "$VKJSON" | sed -n 's/.*"api":"\([0-9.]*\)".*/\1/p' | cut -d. -f1,2)
		VK_SAFE=$(printf '%s' "$VKJSON" | sed -n 's/.*"safe":"\([^"]*\)".*/\1/p')
		[ "$VK_SAFE" = "native" ] && VK_SAFE="$VK"
		case "$VKJSON" in *'"push_descriptor":true'*) VK_PUSH=true ;; esac
		case "$VKJSON" in *'"descriptor_indexing":true'*) VK_DI=true ;; esac
		[ -n "$VK" ] && VK_FEATURE=1
	fi
fi
# 注意：不再"只要有 loader+ICD 就报 1.3"——默认 blob 可能是 GLES-only（g24p0），
# 那样 Vulkan 其实不可用。只有 vkcheck 实测成功才算有 Vulkan。
if [ "$VK_FEATURE" = 0 ]; then
	VK="none"
	VK_SAFE="none"
fi

# 开机记录电量（与 z4os-power 的关机记录配对，判断"关机期间是否掉电"）
if [ -d /data/logs ]; then
	printf '%s action=boot cap=%s v=%s uptime=%s\n' \
		"$(date -Iseconds 2>/dev/null || date)" \
		"$(cat /sys/class/power_supply/battery/capacity 2>/dev/null)" \
		"$(cat /sys/class/power_supply/battery/voltage_now 2>/dev/null)" \
		"$(cut -d. -f1 /proc/uptime 2>/dev/null)" \
		>> /data/logs/power-history.log 2>/dev/null
fi

FEATURES='"rumble","suspend"'
# NW.js 运行时（chromium+node）
NWJS_VER=""
if [ -x /opt/nwjs/nw ]; then
	NWJS_VER=$(cat /opt/nwjs/z4os-nwjs-version 2>/dev/null)
	[ -n "$NWJS_VER" ] || NWJS_VER="present"
	FEATURES="$FEATURES,\"nwjs\""
fi
[ "$VK_FEATURE" = 1 ] && FEATURES="$FEATURES,\"vulkan\""
# 硬件能力：亮度背光 / 色彩伽马表（前端据此显示设置项，不用试探）
BL_MAX=$(cat /sys/class/backlight/*/max_brightness 2>/dev/null | head -1)
case "$BL_MAX" in ''|*[!0-9]*) BL_MAX=0 ;; esac
[ "$BL_MAX" -gt 0 ] && FEATURES="$FEATURES,\"brightness-hw\""
GAMMA_SIZE=0
if [ -e /dev/dri/card0 ] && grep -q "rockchip,rk3562" /proc/device-tree/compatible 2>/dev/null; then
	# RK3562 VOP2：每个视频口 1024 项 gamma LUT（RGB 各 16 位）
	GAMMA_SIZE=1024
	[ "$GAMMA_SIZE" -gt 0 ] && FEATURES="$FEATURES,\"gamma-lut\""
fi
[ -e /usr/bin/Xwayland ] && FEATURES="$FEATURES,\"xwayland\""
[ -e /dev/spidev0.0 ] && FEATURES="$FEATURES,\"ws2812\""
FEATURES="[$FEATURES]"

TMP="$OUT.$$"
cat > "$TMP" <<EOF
{
  "contract": 21,
  "screen":  { "w": $LOGW, "h": $LOGH, "hz": $HZ, "native_w": $W, "native_h": $H, "rotation": $ROT },
  "input":   { "gamepad": "$GAMEPAD", "power": "$POWER", "volume": "$VOLUME" },
  "led":     $LEDS,
  "font_ui": "$FONT",
  "video_modes": [ "kmsdrm", "wayland", "weston", "sway" ],
  "video_mode":  "$VIDEO_MODE",
  "apps_root": "$APPS_ROOT",
  "rom_root": "$ROM_ROOT",
  "rom_root_optional": $ROM_OPT,
  "rom_mounted": $ROM_MOUNTED,
  "rom_layout": "$ROM_LAYOUT",
  "rom_label": "$ROM_LABEL",
  "battery": "$BATT",
  "battery_state": { "cap": $BAT_CAP, "voltage_uv": $BAT_UV, "status": "$BAT_ST",
                     "charging": $BAT_CHARGING, "low": $BAT_LOW },
  "gpu":     { "gles": "$GLES", "vulkan": "$VK", "vulkan_safe": "$VK_SAFE",
               "blobs": $GPU_BLOBS, "default": "$GPU_DEFAULT",
               "vulkan_push_descriptor": $VK_PUSH, "vulkan_descriptor_indexing": $VK_DI },
  "brightness": { "controllable": $([ "$BL_MAX" -gt 0 ] && echo true || echo false), "max_raw": $BL_MAX },
  "color":      { "gamma_lut_size": $GAMMA_SIZE, "per_channel": $([ "$GAMMA_SIZE" -gt 0 ] && echo true || echo false) },
  "nwjs":       "$NWJS_VER",
  "cpu":        { "max_khz": $CPU_MAX_KHZ, "cur_khz": $CPU_CUR_KHZ,
                  "oc": $CPU_OC, "oc_max_khz": 2016000,
                  "saver_khz": 1800000, "stock_khz": 2016000,
                  "oc_khz": 2016000, "oc_uv": 1300000,
                  "temp_c": $CPU_TEMP_C,
                  "mode": "$CPU_MODE", "nominal_khz": $CPU_NOMINAL_KHZ,
                  "oc_available": $CPU_OC_AVAILABLE,
                  "guard": { "active": $CPU_GUARD_ACTIVE, "reason": "$CPU_GUARD_REASON" } },
  "bluetooth":  { "present": $BLUETOOTH_PRESENT, "available": $BLUETOOTH_POWERED },
  "memory":     { "total_mb": $MEM_TOTAL_MB, "available_mb": $MEM_AVAIL_MB,
                  "swap_active": $SWAP_ACTIVE, "zram_mb": $ZRAM_MB },
  "features": $FEATURES
}
EOF
mv -f "$TMP" "$OUT"
chmod 644 "$OUT"
# 开机应用持久化亮度
/usr/bin/z4os-brightness apply 2>/dev/null || true

exit 0
