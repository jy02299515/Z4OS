#!/bin/sh
# Flash (SWF) 游戏启动器 —— Ruffle v0.8.0（官方 aarch64 构建，wgpu 渲染）
#
# 显示栈由 supervisor 提供（needs=wayland → cage，cage 把窗口铺满全屏）
# 后端：默认 Vulkan；若 Vulkan 秒退（驱动/WSI 不兼容）自动回退 GL(GLES3)
#
# 旋钮：
#   Z4OS_FLASH_BACKEND=vulkan|gl   强制后端（默认自动：先 vulkan，失败回 gl）
#   Z4OS_FLASH_QUALITY=low|medium|high|best   画质（矢量多的游戏用 low 明显提速）
#
# 手柄：Flash 游戏基本是鼠标/键盘操作，用 gptokeyb 做「手柄→键鼠」桥接；
#       游戏目录里有 *.gptk 映射时优先使用。

set -u
GAME="$1"
DIR=/apps/emulators/flash
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export HOME=/media/roms/SAVES/flash
export XDG_CONFIG_HOME="$HOME/.config"
export XDG_CACHE_HOME="$HOME/.cache"
export XDG_DATA_HOME="$HOME/.local/share"
mkdir -p "$XDG_CONFIG_HOME" "$XDG_CACHE_HOME" "$XDG_DATA_HOME"

# Vulkan：与 PSP 一致（Mali blob ICD + 隐式层路径）
export VK_ICD_FILENAMES="${VK_ICD_FILENAMES:-/usr/share/vulkan/icd.d/mali.json}"
export VK_ADD_IMPLICIT_LAYER_PATH="${VK_ADD_IMPLICIT_LAYER_PATH:-/usr/share/vulkan/implicit_layer.d}"

# Ruffle 需要 OpenSSL 3（系统里只有 libssl3.so，缺 libssl.so.3）
# 只追加自己的额外库；/usr/lib 必须留在 supervisor 给的驱动目录之后
export LD_LIBRARY_PATH="/apps/libs/openssl${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"

# 字体：系统有 DejaVu + 文泉驿正黑；显式指定 fontconfig 配置与可写缓存目录
# 用我们自己的 fonts.conf（含常见家族名别名，修 Ruffle/Chromium 找不到 Noto CJK 的告警）
if [ -f /apps/fonts/fonts.conf ]; then
    export FONTCONFIG_FILE=/apps/fonts/fonts.conf
else
    export FONTCONFIG_FILE=/etc/fonts/fonts.conf
fi
export FONTCONFIG_PATH=/etc/fonts

# ---- 找主 SWF ----
SWF=""
if [ -d "$GAME" ]; then
    for pat in shell start main game index; do
        for f in "$GAME"/*"$pat"*.swf "$GAME"/*"$pat"*.SWF; do
            [ -f "$f" ] && { SWF="$f"; break 2; }
        done
    done
    if [ -z "$SWF" ]; then
        for f in "$GAME"/*.swf "$GAME"/*.SWF; do
            [ -f "$f" ] && { SWF="$f"; break; }
        done
    fi
else
    SWF="$GAME"
fi
[ -n "$SWF" ] || { echo "flash: 没找到 .swf 文件（$GAME）" >&2; exit 1; }
echo "flash: 播放 $SWF"

# ---- 可选：手柄→键鼠桥接 ----
GPTOKEYB="$DIR/gptokeyb"
[ -x "$GPTOKEYB" ] || GPTOKEYB=/usr/bin/gptokeyb
BRIDGE_PID=""
if [ -x "$GPTOKEYB" ]; then
    MAP=""
    if [ -d "$GAME" ]; then
        for f in "$GAME"/*.gptk; do [ -f "$f" ] && { MAP="$f"; break; }; done
    fi
    if [ -n "$MAP" ]; then
        echo "flash: gptokeyb 用映射 $MAP"
        # 注意：配置必须用 -c 传！位置参数会被忽略 → 不创建虚拟设备 → 鼠标无效
        "$GPTOKEYB" -k ruffle -c "$MAP" >/dev/null 2>&1 &
    else
        "$GPTOKEYB" -k ruffle >/dev/null 2>&1 &
    fi
    BRIDGE_PID=$!
    trap '[ -n "$BRIDGE_PID" ] && kill -TERM $BRIDGE_PID 2>/dev/null' EXIT INT TERM HUP
fi

cd "$DIR" || exit 1

# ---- 画质（性能旋钮）----
if [ -n "${Z4OS_FLASH_QUALITY:-}" ]; then
    mkdir -p "$XDG_CONFIG_HOME/ruffle"
    printf 'quality = "%s"\n' "$Z4OS_FLASH_QUALITY" > "$XDG_CONFIG_HOME/ruffle/preferences.toml"
    echo "flash: 画质设为 $Z4OS_FLASH_QUALITY"
fi

try_backend() {   # $1=backend；返回 ruffle 的退出码；<5 秒退出视为失败
    _t0=$(date +%s)
    # --no-gui：kiosk 场景不需要 Ruffle 自己的菜单/工具栏，少一层 UI 绘制
    /apps/frontend/z4watch ./ruffle -g "$1" --no-gui "$SWF"
    _rc=$?
    _dur=$(( $(date +%s) - _t0 ))
    echo "flash: 后端 $1 退出 rc=$_rc 用时 ${_dur}s"
    if [ "$_rc" -ne 0 ] && [ "$_dur" -lt 5 ]; then
        return 1
    fi
    return 0
}

case "${Z4OS_FLASH_BACKEND:-auto}" in
    gl)
        try_backend gl
        exit $?
        ;;
    vulkan)
        try_backend vulkan
        exit $?
        ;;
    *)
        if try_backend vulkan; then
            exit 0
        fi
        echo "flash: Vulkan 不可用，回退 GL（GLES3）"
        try_backend gl
        exit $?
        ;;
esac
