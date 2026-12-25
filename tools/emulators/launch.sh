#!/bin/sh
# launch.sh —— Z4OS 统一模拟器启动器
#
# 用法：  launch.sh <系统名> <ROM 路径>
# 例：    launch.sh gba "/media/roms/ROM/gba/某某.zip"
#
# 配置分两层：
#   1) 能力配置（随模拟器发布）：/apps/emulators/conf/<系统>.conf
#        KIND=libretro|exec     默认 libretro
#        CORE=<核心名>          对应 /apps/cores/<CORE>_libretro.so
#        EXTRACT=zip|none       zip 是否需要解压（arcade 的 zip 直通 = none）
#        EXEC=<脚本路径>        KIND=exec 时要执行的脚本（如 psp）
#   2) 用户设置（前端「显示」页写）：/data/config/emulators/<系统>.json
#        "scale": "fit|integer|stretch"   "filter": "linear|nearest"
#        "overlay": "none|scanline|lcd|crt"   "overlay_alpha": 0-255
#        全局默认 /data/config/display.json，机种文件覆盖全局
#
# 退出码：透传模拟器自身退出码；配置错误返回 1

set -u

# 共享库路径：flycast 需要 libgomp.so.1（在 /apps/libs/sdl2extra），
# C++ 程序（mkxp-z 等）的 libstdc++/libgcc_s 由 P2 /usr/lib 提供（2026-12-16 起移除 /apps/libs/rocknix）
export LD_LIBRARY_PATH="/apps/libs/sdl2extra${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# 过渡画面：前端退出 DRM 后到模拟器接管之间，屏幕上会露出 fbcon 残留内容
# （开机文字/启动图，取决于 VT 历史）。先铺一帧统一画面：
#   有 /apps/emulators/splash.png 就按比例居中画它，否则退回纯色+紫线
#   想换图：直接替换 splash.png（1024x768 最佳，其他尺寸会等比缩放）
#   也可用环境变量 Z4OS_SPLASH=<png 路径> 指定别的图
# Sway 栈：过渡图已由前端/launch preamble 设为 Sway 背景层，不能再写 fb0（会多出黑帧/闪）；
# 仅 KMS 回退/非 sway 栈沿用旧 z4splash 直接铺帧。
if [ "${Z4OS_STACK:-}" != "sway" ] && [ -x /apps/emulators/z4splash ]; then
    /apps/emulators/z4splash "${Z4OS_SPLASH:-/apps/emulators/splash.png}" 0a0d14 >/dev/null 2>&1
fi

SYS=${1:-}
ROM=${2:-}
[ -n "$SYS" ] || { echo "launch: 缺少系统名" >&2; exit 1; }
[ -n "$ROM" ] || { echo "launch: 缺少 ROM 路径" >&2; exit 1; }

CONF="/apps/emulators/conf/$SYS.conf"
[ -f "$CONF" ] || { echo "launch: 缺配置 $CONF" >&2; exit 1; }

# shellcheck disable=SC1090
. "$CONF"

# 可选：conf 里写 ENV="K1=V1;K2=V2" 给游戏进程设环境变量（如 EasyRPG 的 RTP 路径）
if [ -n "${ENV:-}" ]; then
    _oldifs=$IFS; IFS=';'
    for _kv in $ENV; do
        [ -n "$_kv" ] && export "$_kv"
    done
    IFS=$_oldifs
fi

KIND=${KIND:-libretro}

EXTRACT=${EXTRACT:-zip}
STEM=$(basename "$ROM"); STEM=${STEM%.*}
TMPD=""
cleanup() { [ -n "$TMPD" ] && [ "${CLEAN_TMPD:-1}" = "1" ] && rm -rf "$TMPD"; TMPD=""; }
# 无论正常退出、Ctrl-C 还是被 z4watch SIGTERM，都清理临时目录
trap 'cleanup' EXIT INT TERM HUP

case "$ROM" in
  *.zip)
    case "$EXTRACT" in
      zip)
        # 解压到 /tmp（tmpfs，占内存）：只适合小 ROM
        TMPD=$(mktemp -d) || exit 1
        unzip -o -q "$ROM" -d "$TMPD" 2>/dev/null; true
        ;;
      zipcard)
        # 解压到卡上的缓存目录：适合 DC 这类大体积压缩包
        # （/tmp 是 tmpfs，只有 981MB，大游戏解压会吃掉内存）
        CACHE="${ROM%/*}/.z4cache"
        STEM=$(basename "$ROM"); STEM=${STEM%.*}
        TMPD="$CACHE/$STEM"
        mkdir -p "$TMPD" || { echo "launch: 无法创建缓存目录 $TMPD" >&2; exit 1; }
        if [ ! -f "$TMPD/.done" ]; then
            echo "launch: 首次解压到卡缓存 $TMPD（大文件会慢一些）" >&2
            unzip -o -q "$ROM" -d "$TMPD" 2>/dev/null; true
            : > "$TMPD/.done"
        fi
        CLEAN_TMPD=0      # 缓存目录不删
        ;;
      *)
        ;;
    esac
    if [ "$EXTRACT" != "none" ] && [ -n "$TMPD" ]; then
        F=$(find "$TMPD" -type f ! -name ".done" | head -1)
        [ -z "$F" ] && { cleanup; echo "launch: 解压后没有文件" >&2; exit 1; }
        EXT=${F##*.}
        # GDI/CUE 是多文件描述符，不能改名（改了会找不到 track 文件）
        case "$EXT" in
          gdi|cue|m3u|ccd)
            ROM="$F"
            ;;
          *)
            cp -f "$F" "$TMPD/game.$EXT" 2>/dev/null || { cleanup; exit 1; }
            ROM="$TMPD/game.$EXT"
            ;;
        esac
    fi
    ;;
esac

# ---------- 自定义命令型（PSP / NW.js / DraStic 等） ----------
# 放在解压之后：exec 型也可能需要 zip（如 DraStic 吃解压后的 .nds，直接喂 zip 会黑屏）
if [ "$KIND" = "exec" ]; then
    [ -n "${EXEC:-}" ] || { echo "launch: $SYS 配置了 KIND=exec 但没有 EXEC" >&2; exit 1; }
    [ -x "$EXEC" ] || { echo "launch: $EXEC 不可执行" >&2; exit 1; }
    "$EXEC" "$ROM" &
    CHILD=$!
    trap 'kill -TERM $CHILD 2>/dev/null; wait $CHILD 2>/dev/null; cleanup; exit 143' INT TERM HUP
    wait $CHILD
    RC=$?
    trap - INT TERM HUP
    cleanup
    exit $RC
fi

# 目录型游戏（mkxp-z 等）：核心要的是游戏目录里的 Game.ini / mkxp.json
if [ -d "$ROM" ]; then
    if [ -f "$ROM/Game.ini" ]; then ROM="$ROM/Game.ini"
    elif [ -f "$ROM/mkxp.json" ]; then ROM="$ROM/mkxp.json"
    fi
fi

# ---------- libretro 型（默认） ----------
[ -n "${CORE:-}" ] || { echo "launch: $SYS 缺 CORE" >&2; exit 1; }
CORE_SO="/apps/cores/${CORE}_libretro.so"
[ -f "$CORE_SO" ] || { echo "launch: 找不到核心 $CORE_SO" >&2; exit 1; }

# 用户设置：显示项（scale/filter/overlay/overlay_alpha），由前端「显示」页写入
#   全局默认：/data/config/display.json    机种覆盖：/data/config/emulators/<sys>.json
USET="/data/config/emulators/$SYS.json"
GDEF="/data/config/display.json"
ARGS=""
read_disp() {   # $1=文件  $2=键类型
    [ -f "$1" ] || return 0
    case "$2" in
    scale)   sed -n 's/.*"scale"[[:space:]]*:[[:space:]]*"\([a-z]*\)".*/\1/p; s/.*"scale"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    filter)  sed -n 's/.*"filter"[[:space:]]*:[[:space:]]*"\([a-z]*\)".*/\1/p' "$1" 2>/dev/null | head -1 ;;
    overlay) sed -n 's/.*"overlay"[[:space:]]*:[[:space:]]*"\([a-z]*\)".*/\1/p' "$1" 2>/dev/null | head -1 ;;
    alpha)   sed -n 's/.*"overlay_alpha"[[:space:]]*:[[:space:]]*"\([0-9][0-9]*\)".*/\1/p; s/.*"overlay_alpha"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    afill)   sed -n 's/.*"audio_fill_ms"[[:space:]]*:[[:space:]]*"\([0-9][0-9]*\)".*/\1/p; s/.*"audio_fill_ms"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    asamp)   sed -n 's/.*"audio_samples"[[:space:]]*:[[:space:]]*"\([0-9][0-9]*\)".*/\1/p; s/.*"audio_samples"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    asave)   sed -n 's/.*"sram_autosave"[[:space:]]*:[[:space:]]*"\([0-9][0-9]*\)".*/\1/p; s/.*"sram_autosave"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    statehk) sed -n 's/.*"state_hotkey"[[:space:]]*:[[:space:]]*"\([0-9]\)".*/\1/p; s/.*"state_hotkey"[[:space:]]*:[[:space:]]*\([0-9]\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    swapab)  sed -n 's/.*"swap_ab"[[:space:]]*:[[:space:]]*"\([0-9]\)".*/\1/p; s/.*"swap_ab"[[:space:]]*:[[:space:]]*\([0-9]\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    swapxy)  sed -n 's/.*"swap_xy"[[:space:]]*:[[:space:]]*"\([0-9]\)".*/\1/p; s/.*"swap_xy"[[:space:]]*:[[:space:]]*\([0-9]\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    stickpad) sed -n 's/.*"stick_as_dpad"[[:space:]]*:[[:space:]]*"\([0-9]\)".*/\1/p; s/.*"stick_as_dpad"[[:space:]]*:[[:space:]]*\([0-9]\).*/\1/p' "$1" 2>/dev/null | head -1 ;;
    esac
}
SCALE=$(read_disp "$USET" scale);   [ -n "${SCALE:-}" ]   || SCALE=$(read_disp "$GDEF" scale)
FILTER=$(read_disp "$USET" filter); [ -n "${FILTER:-}" ]  || FILTER=$(read_disp "$GDEF" filter)
OVERLAY=$(read_disp "$USET" overlay); [ -n "${OVERLAY:-}" ] || OVERLAY=$(read_disp "$GDEF" overlay)
OALPHA=$(read_disp "$USET" alpha);  [ -n "${OALPHA:-}" ]  || OALPHA=$(read_disp "$GDEF" alpha)
[ -n "${SCALE:-}" ]   && ARGS="$ARGS --scale $SCALE"
[ -n "${FILTER:-}" ]  && ARGS="$ARGS --filter $FILTER"
[ -n "${OVERLAY:-}" ] && ARGS="$ARGS --overlay $OVERLAY"
[ -n "${OALPHA:-}" ]  && ARGS="$ARGS --overlay-alpha $OALPHA"

# 音频/存档项直接走环境变量（z4run 读取）
AFILL=$(read_disp "$USET" afill); [ -n "${AFILL:-}" ] || AFILL=$(read_disp "$GDEF" afill)
ASAMP=$(read_disp "$USET" asamp); [ -n "${ASAMP:-}" ] || ASAMP=$(read_disp "$GDEF" asamp)
ASAVE=$(read_disp "$USET" asave); [ -n "${ASAVE:-}" ] || ASAVE=$(read_disp "$GDEF" asave)
[ -n "${AFILL:-}" ] && export Z4RUN_AUDIO_FILL_MS="$AFILL"
[ -n "${ASAMP:-}" ] && export Z4RUN_AUDIO_SAMPLES="$ASAMP"
[ -n "${ASAVE:-}" ] && export Z4RUN_SRAM_AUTOSAVE="$ASAVE"
STATEHK=$(read_disp "$USET" statehk); [ -n "${STATEHK:-}" ] || STATEHK=$(read_disp "$GDEF" statehk)
[ -n "${STATEHK:-}" ] && export Z4RUN_STATE_HOTKEY="$STATEHK"
SWAPAB=$(read_disp "$USET" swapab); [ -n "${SWAPAB:-}" ] || SWAPAB=$(read_disp "$GDEF" swapab)
SWAPXY=$(read_disp "$USET" swapxy); [ -n "${SWAPXY:-}" ] || SWAPXY=$(read_disp "$GDEF" swapxy)
[ -n "${SWAPAB:-}" ] && export Z4RUN_SWAP_AB="$SWAPAB"
[ -n "${SWAPXY:-}" ] && export Z4RUN_SWAP_XY="$SWAPXY"
STICKPAD=$(read_disp "$USET" stickpad); [ -n "${STICKPAD:-}" ] || STICKPAD=$(read_disp "$GDEF" stickpad)
# 默认：除 N64 外，左摇杆默认映射为十字键（与前端默认值一致）
if [ -z "${STICKPAD:-}" ] && [ "$SYS" != "n64" ]; then STICKPAD=1; fi
[ -n "${STICKPAD:-}" ] && export Z4RUN_STICK_AS_DPAD="$STICKPAD"

# 核心选项：/data/config/coreopts/<SYS>.conf → Z4RUN_OPT_<key>（非字母数字→_）环境变量。
# z4run 的 GET_VARIABLE 优先读 Z4RUN_OPT_*；之前只写 UI 配置、没传进 z4run，导致所有 libretro 核心选项无效
# （如 fbneo-vertical-mode 竖屏模式开关）。值原样传递（含空格/%=）。
COREOPT="/data/config/coreopts/$SYS.conf"
if [ -f "$COREOPT" ]; then
    while IFS= read -r _line || [ -n "$_line" ]; do
        case "$_line" in ''|'#'*) continue ;; esac
        case "$_line" in *=*) ;; *) continue ;; esac
        _k=${_line%%=*}
        _v=${_line#*=}
        [ -n "$_k" ] || continue
        _ks=$(printf '%s' "$_k" | sed 's/[^A-Za-z0-9]/_/g')
        export "Z4RUN_OPT_${_ks}=${_v}"
    done < "$COREOPT"
fi

# z4run 已支持 --scale/--filter/--overlay/--overlay-alpha（2026-12-10 加入）
# 目录约定：BIOS 在 /media/roms/BIOS，存档按机种分目录
# 日志轮转：supervisor 把游戏输出重定向到 /data/logs/game.log，
# 长局游戏 + 核心刷屏会把 /data（663M）写满，超过 8MB 就清空
# （PPSSPP 的 debug 日志极啰嗦，单局能写几百 MB）
if [ -f /data/logs/game.log ]; then
    _lsz=$(wc -c < /data/logs/game.log 2>/dev/null || echo 0)
    [ "${_lsz:-0}" -gt 8388608 ] && : > /data/logs/game.log
fi

export Z4RUN_SYS_DIR=/media/roms/BIOS
export Z4RUN_SAVE_DIR=/media/roms/SAVES/$SYS
mkdir -p "$Z4RUN_SAVE_DIR" 2>/dev/null

# 后台启动 + 记录 PID：收到 TERM/INT 时先杀子进程再清理临时目录
# （不能用 exec：exec 会替换 shell，trap 与退出码透传都会失效）
/apps/frontend/z4run $ARGS "$CORE_SO" "$ROM" "$STEM" &
CHILD=$!
trap 'kill -TERM $CHILD 2>/dev/null; wait $CHILD 2>/dev/null; cleanup; exit 143' INT TERM HUP
wait $CHILD
RC=$?
trap - INT TERM HUP
cleanup
exit $RC
