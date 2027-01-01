#!/bin/sh
# KRKR —— KiriKiri2（吉里吉里2）游戏启动器
#
# 游戏目录约定：目录里要有 data.xp3 / *.xp3 或 startup.tjs
# 运行时：eMMC 里的 KrKr2-Next（krkr2_sdl2, aarch64），依赖库自包含在 lib/
set -u
GAME="${1:-}"
[ -n "$GAME" ] && [ -d "$GAME" ] || { echo "krkr: 需要游戏目录参数" >&2; exit 1; }
case "$GAME" in /*) ;; *) GAME="$(pwd)/$GAME" ;; esac

BASE=/apps/emulators/krkr2

# 自包含依赖库优先；再补 SDL 相关扩展库和较新的 libstdc++
export LD_LIBRARY_PATH="$BASE/lib:/apps/libs/openssl:/apps/libs/sdl2extra${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
# 显示栈 → SDL 视频驱动：7 个 launcher 共用 /apps/emulators/lib/z4os-stack.sh
# （Z4OS_STACK=sway|wayland|wayland-input → wayland；kms/kmsdrm/空 → kmsdrm，空时按 platform.video_mode 兜底）
. /apps/emulators/lib/z4os-stack.sh
z4os_stack_sdl_video
export FONTCONFIG_FILE=/apps/fonts/fonts.conf
export FONTCONFIG_PATH=/etc/fonts
export LC_ALL=C.UTF-8 LANG=C.UTF-8
export HOME=/data/krkr2
mkdir -p "$HOME" 2>/dev/null
mkdir -p "$HOME/fonts" 2>/dev/null
# KrKr2-Next(Linux) 只找固定 /usr/share/fonts/... 或 CWD 的 fonts/NotoSansCJK-Regular.ttc；用系统 wqy 字体做种子
[ -f "$HOME/fonts/NotoSansCJK-Regular.ttc" ] || cp -f /usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc "$HOME/fonts/NotoSansCJK-Regular.ttc" 2>/dev/null
# glibc iconv 的 cp932/SHIFT_JIS 模块（系统 /usr/lib/gconv 为空；来自 Debian glibc 2.41 arm64 的 gconv）
export GCONV_PATH="$BASE/lib/gconv"

for p in $(ls /proc | grep -E '^[0-9]+$'); do
    [ "$(cat /proc/$p/comm 2>/dev/null)" = "gptokeyb" ] && kill -9 "$p" 2>/dev/null
done

cleanup() { [ -n "${GPTO_PID:-}" ] && kill -TERM "$GPTO_PID" 2>/dev/null; }
trap cleanup INT TERM HUP EXIT

if [ -f "$BASE/krkr2.gptk" ]; then
    /apps/emulators/flash/gptokeyb -k krkr2_sdl2 -c "$BASE/krkr2.gptk" >/tmp/krkr-gptokeyb.log 2>&1 &
    GPTO_PID=$!
    sleep 0.4
fi

# 有 data.xp3 就直接把 xp3 当参数传（实测传目录会找不到 startup.tjs；传 data.xp3 能加载）
GAMEARG="$GAME"
if [ -f "$GAME/data.xp3" ]; then GAMEARG="$GAME/data.xp3"; fi
# 字体相对路径 fonts/NotoSansCJK-Regular.ttc 相对 CWD；切到 $HOME 再启动（GAMEARG 已绝对化）
cd "$HOME" 2>/dev/null || cd /
echo "krkr: game=$GAME arg=$GAMEARG"
/apps/frontend/z4watch "$BASE/krkr2_sdl2" "$GAMEARG"
RC=$?
kill -TERM "$GPTO_PID" 2>/dev/null
exit "$RC"
