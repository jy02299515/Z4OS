#!/bin/sh
# WOLF RPG Editor（Browser Woditor 网页导出）启动器
#
# 结构：
#   z4serve（独立进程，C 写的静态服务）→ 127.0.0.1:<port>
#   NW.js（只开窗口指向它）
#
# 为什么服务要独立进程：Browser Woditor 用同步 XHR 加载资源，同步 XHR 会阻塞
# 调用它的主线程；服务若跑在同一个 NW.js 主线程里就会死锁（永远停在"准备中"）。
#
# 游戏目录（两种都兼容）：
#   <游戏>/site/index.html ...   ← 技能包推荐布局
#   <游戏>/index.html ...        ← 导出内容直接放根
set -u
GAME="${1:-}"
[ -n "$GAME" ] && [ -d "$GAME" ] || { echo "wolf: 需要游戏目录参数" >&2; exit 1; }

BASE=/apps/emulators/wolf
PORT="${Z4OS_WOLF_PORT:-4177}"

if [ -f "$GAME/site/index.html" ]; then
    SITE="$GAME/site"
elif [ -f "$GAME/index.html" ]; then
    SITE="$GAME"
else
    echo "wolf: 在 $GAME 里找不到 index.html（需要 Browser Woditor 网页导出）" >&2
    exit 1
fi

# profile 必须在 ext4（Chromium 要软链 + IndexedDB 锁）
mkdir -p /data/nwjs
NAME=$(basename "$GAME" | tr -cd 'A-Za-z0-9._-')
PROFILE="/data/nwjs/wolf-$NAME"
mkdir -p "$PROFILE" "$PROFILE/.config" "$PROFILE/.cache"

export Z4OS_NWJS_HOME="$PROFILE"
export HOME="$PROFILE"
export XDG_CONFIG_HOME="$PROFILE/.config"
export XDG_CACHE_HOME="$PROFILE/.cache"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export LC_ALL=C.UTF-8 LANG=C.UTF-8
export FONTCONFIG_FILE=/apps/fonts/fonts.conf
export FONTCONFIG_PATH=/etc/fonts

# NW.js 包（只含宿主窗口脚本）
PKG="$BASE/pkg"
rm -rf "$PKG"; mkdir -p "$PKG"
cp -f "$BASE/wolf-host.js" "$PKG/host.js"
cat > "$PKG/package.json" <<EOF
{
  "name": "z4os-wolf",
  "main": "host.js",
  "window": { "fullscreen": true, "frame": false, "width": 1024, "height": 768 },
  "chromium-args": "${Z4OS_WOLF_CHROMIUM_ARGS:---force-color-profile=srgb --enable-gpu-rasterization --disable-dev-shm-usage --enable-logging=stderr}"
}
EOF

# 按键映射：游戏自带的 gptk 常带转义引号（\" ），清洗后再用
MAP=""
SRC_MAP=""
[ -f "$GAME/game.gptk" ] && SRC_MAP="$GAME/game.gptk"
[ -z "$SRC_MAP" ] && [ -f "$BASE/game.gptk" ] && SRC_MAP="$BASE/game.gptk"
if [ -n "$SRC_MAP" ] && [ -s "$SRC_MAP" ]; then
    MAP="/tmp/wolf-$$.gptk"
    sed 's/\\"/"/g' "$SRC_MAP" > "$MAP" 2>/dev/null || cp -f "$SRC_MAP" "$MAP"
fi

# 单实例：清掉遗留的 gptokeyb / z4serve
for p in $(ls /proc | grep -E '^[0-9]+$'); do
    c=$(cat /proc/$p/comm 2>/dev/null)
    case "$c" in gptokeyb|z4serve) kill -9 "$p" 2>/dev/null ;; esac
done

HTTPLOG="${Z4OS_WOLF_HTTPLOG:-/tmp/wolf-host.log}"
: > "$HTTPLOG" 2>/dev/null || true

cleanup() {
    [ -n "${SRV_PID:-}" ]  && kill -TERM "$SRV_PID"  2>/dev/null
    [ -n "${GPTO_PID:-}" ] && kill -TERM "$GPTO_PID" 2>/dev/null
    [ -n "$MAP" ] && rm -f "$MAP"
}
trap cleanup INT TERM HUP EXIT

# 独立进程的静态服务
"$BASE/z4serve" "$SITE" "$PORT" "$HTTPLOG" >/dev/null 2>&1 &
SRV_PID=$!
sleep 0.4
if ! kill -0 "$SRV_PID" 2>/dev/null; then
    echo "wolf: z4serve 启动失败（端口 $PORT 被占用？）" >&2
    exit 1
fi
echo "wolf: z4serve pid=$SRV_PID site=$SITE port=$PORT"
echo "wolf: profile=$PROFILE"

if [ -n "$MAP" ]; then
    /apps/emulators/flash/gptokeyb -k nw -c "$MAP" >/tmp/wolf-gptokeyb.log 2>&1 &
    GPTO_PID=$!
    sleep 0.5
    echo "wolf: gptokeyb pid=$GPTO_PID map=$MAP"
fi

export Z4OS_WOLF_PORT="$PORT"
export Z4OS_WOLF_HTTPLOG="$HTTPLOG"
/apps/frontend/z4watch /opt/nwjs/z4os-nw "$PKG"
RC=$?
kill -TERM "$GPTO_PID" 2>/dev/null
kill -TERM "$SRV_PID" 2>/dev/null
exit "$RC"
