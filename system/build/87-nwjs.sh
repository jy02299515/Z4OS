#!/usr/bin/env bash
# 把 NW.js（Chromium+Node）运行时装进 $OUT/nwjs，供 61-rootfs-inject 打进 P2 的 /opt/nwjs
#
# 为什么在 P2：NW.js 350~500MB，属于"系统级运行时"，随镜像锁定版本（前端建议）。
# 数据/存档仍然在 /data 与 TF2，运行时可写目录由前端指定。
#
# 用法: bash build/87-nwjs.sh [版本]
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

VER="${1:-v0.120.0}"
TB="$Z4OS_ROOT/dl/nwjs/nwjs-${VER}-linux-arm64.tar.gz"
STAGE="$OUT/nwjs"

[ -f "$TB" ] || { echo "缺 tarball: $TB" >&2; echo "下载：wget -O $TB https://dl.nwjs.io/${VER}/nwjs-${VER}-linux-arm64.tar.gz" >&2; exit 1; }

echo "==> 解包 $VER"
rm -rf "$STAGE" "$OUT/.nwjs-extract"
mkdir -p "$OUT/.nwjs-extract"
tar xzf "$TB" -C "$OUT/.nwjs-extract"
SRC="$OUT/.nwjs-extract/nwjs-${VER}-linux-arm64"
[ -d "$SRC" ] || { echo "解包后没找到 $SRC" >&2; exit 1; }

echo "==> 拷贝到 $STAGE（先全量）"
mkdir -p "$STAGE"
cp -a "$SRC/." "$STAGE/"

# 精简：只留 en-US / zh-CN 的 locale（每个 ~500KB，几十个语言能省 20MB+）
if [ -d "$STAGE/locales" ]; then
    before=$(du -sm "$STAGE" | cut -f1)
    find "$STAGE/locales" -type f ! -name 'en-US.pak' ! -name 'zh-CN.pak' ! -name 'zh-TW.pak' -delete
    after=$(du -sm "$STAGE" | cut -f1)
    echo "    locales 精简: ${before}MB -> ${after}MB"
fi

# 启动器：统一处理 --no-sandbox（设备上以 root 跑）、库路径、可选 ozone 平台
cat > "$STAGE/z4os-nw" <<'EOT'
#!/bin/sh
# Z4OS NW.js 启动器
#
# 为什么在这里设 HOME：rootfs 是只读 squashfs，Chromium 的 crashpad / user-data-dir
# 要往 $HOME 写东西，默认 /root 不存在会直接 FATAL。
#
# 可选环境变量：
#   Z4OS_NWJS_OZONE=wayland       强制 Wayland（weston/cage 模式推荐）
#   Z4OS_NWJS_GPU=egl|sw|none     GPU 策略，默认 sw（软件，最稳）
#   Z4OS_NWJS_HOME=/data/xxx      改数据目录（默认 /data/nwhome）
DIR=/opt/nwjs
HOME_DIR="${Z4OS_NWJS_HOME:-/data/nwhome}"
export HOME="$HOME_DIR"
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_CACHE_HOME="$HOME/.cache"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export LD_LIBRARY_PATH="$DIR/lib:${LD_LIBRARY_PATH:-}"
export FONTCONFIG_PATH=/etc/fonts
export NO_AT_BRIDGE=1
mkdir -p "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" 2>/dev/null

ARGS="--no-sandbox --disable-dev-shm-usage --user-data-dir=$HOME/.config/nwjs"
# GPU 策略（2026-11-26 实测）：
#   --use-gl=egl 在 Chromium 157 里会被映射成 gl=egl-gles2,angle=none（不在允许列表）
#   → GPU 进程初始化失败。正确写法是 --use-gl=angle + --use-angle=gles|vulkan。
#   实测 angle=gles 与 angle=vulkan 都能让 GPU 进程正常起来（RSS ~222MB）。
#   sw 为纯软件（SwiftShader/软件光栅），最稳但慢。
case "${Z4OS_NWJS_GPU:-gles}" in
    sw)     ARGS="$ARGS --disable-gpu --enable-unsafe-swiftshader" ;;
    none)   ARGS="$ARGS --disable-gpu --disable-software-rasterizer" ;;
    vulkan) ARGS="$ARGS --use-gl=angle --use-angle=vulkan" ;;
    egl|gles|*) ARGS="$ARGS --use-gl=angle --use-angle=gles" ;;
esac
# 显示栈选择：有 Wayland 合成器就优先走它（X11 路径缺 libGL → 软件渲染，帧率差很多）
if [ -n "${Z4OS_NWJS_OZONE:-}" ]; then
    [ "$Z4OS_NWJS_OZONE" = "wayland" ] && ARGS="$ARGS --ozone-platform=wayland"
elif [ -n "${WAYLAND_DISPLAY:-}" ] && [ -S "${XDG_RUNTIME_DIR:-/run/z4os}/${WAYLAND_DISPLAY}" ]; then
    ARGS="$ARGS --ozone-platform=wayland"
fi
exec "$DIR/nw" $ARGS "$@"
EOT
chmod +x "$STAGE/z4os-nw"
# 版本标记：z4os-platform.sh 读它填 platform.json.nwjs
echo "${VER#v}" > "$STAGE/z4os-nwjs-version"
# ??????????/??????
chmod -R a+rX "$STAGE"

# 清掉解包临时目录
rm -rf "$OUT/.nwjs-extract"

echo "==> 结果"
du -sh "$STAGE"
ls "$STAGE" | head -12
echo "    （61-rootfs-inject.sh 会把它装到镜像的 /opt/nwjs，并在 /usr/bin/nwjs 建软链）"
