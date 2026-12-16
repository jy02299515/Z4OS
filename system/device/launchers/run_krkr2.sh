#!/bin/sh
# KRKR —— KiriKiri2（吉里吉里2）游戏启动器
#
# 游戏目录约定：目录里要有 data.xp3 / *.xp3 或 startup.tjs
# 运行时：eMMC 里的 KrKr2-Next（krkr2_sdl2, aarch64），依赖库自包含在 lib/
set -u
GAME="${1:-}"
[ -n "$GAME" ] && [ -d "$GAME" ] || { echo "krkr: 需要游戏目录参数" >&2; exit 1; }

BASE=/apps/emulators/krkr2

# 自包含依赖库优先；再补 SDL 相关扩展库和较新的 libstdc++
export LD_LIBRARY_PATH="$BASE/lib:/apps/libs/openssl:/apps/libs/sdl2extra${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=kmsdrm
export FONTCONFIG_FILE=/apps/fonts/fonts.conf
export FONTCONFIG_PATH=/etc/fonts
export LC_ALL=C.UTF-8 LANG=C.UTF-8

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

echo "krkr: game=$GAME"
/apps/frontend/z4watch "$BASE/krkr2_sdl2" "$GAME"
RC=$?
kill -TERM "$GPTO_PID" 2>/dev/null
exit "$RC"
