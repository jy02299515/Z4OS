#!/bin/sh
# PS2 —— ARMSX2 启动器
#   界面模式（无参数）：打开 ARMSX2 自己的界面，gptokeyb 提供鼠标键盘映射
#   游戏模式（带一个参数）：直接启动该游戏，不启动 gptokeyb（避免与 PCSX2 的 SDL 手柄重复）
#
# 实测（合金弹头5，RK3562 / Mali-G52）：
#   Renderer = 12（OpenGL / GLES 3.2） → 55.9 fps，EE 74% GS 58%
#   Renderer = 14（Vulkan）           → 0.7.0 之前的 malisx2 必崩；0.7.0 起重新评估
#
# Vulkan 驱动：malisx2（bmdhacks）0.7.0，支持 Mali-G52（v7，Vulkan 1.1 + 4x MSAA）。
# 用法参考 dArkOS：VK_ICD_FILENAMES 指向 malisx2 的 ICD，Renderer=14。
#   Z4OS_PS2_VK=malisx2（默认）→ 用 malisx2；Z4OS_PS2_VK=system → 系统 Mali Vulkan
set -u
GAME="${1:-}"
BASE=/apps/emulators/ps2          # malisx2 等附属资源
ROOT=/apps/emulators/ps2-303/squashfs-root  # ARMSX2 3.0.3（2026-12-12 起，Vulkan 崩溃修复）
# 回退：旧 3.0（仅在 3.0.3 缺失时）
[ -x "$ROOT/usr/bin/armsx2-qt" ] || ROOT=/apps/emulators/ps2-30/squashfs-root
HOME_DIR=/data/ps2-home
MALISX2=$BASE/malisx2/0.7.0

[ -x "$ROOT/usr/bin/armsx2-qt" ] || { echo "ps2: 缺少 $ROOT/usr/bin/armsx2-qt" >&2; exit 1; }

mkdir -p "$HOME_DIR/.config" "$HOME_DIR/.cache" "$HOME_DIR/.local/share"
export HOME="$HOME_DIR"
export XDG_CONFIG_HOME="$HOME_DIR/.config"
export XDG_CACHE_HOME="$HOME_DIR/.cache"
export XDG_DATA_HOME="$HOME_DIR/.local/share"
export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
export LC_ALL=C.UTF-8 LANG=C.UTF-8
# 3.0 的 Qt 需要 libGLX/libOpenGL/libgmp 等（放在 wii/lib，见文档）
# Vulkan loader：系统自带 1.3.262 与 malisx2/ARMSX2 3.0.3 组合会在 GS 初始化崩
# （libvulkan.so.1+0x4542c，寄存器垃圾值）。用 dArkOS BSP 同款 1.3.274 覆盖。
VKLOADER=/apps/emulators/ps2/vulkan
if [ -f "$VKLOADER/libvulkan.so.1.3.274" ]; then
    export LD_LIBRARY_PATH="$VKLOADER:$ROOT/usr/lib:/apps/emulators/wii/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
else
    export LD_LIBRARY_PATH="$ROOT/usr/lib:/apps/emulators/wii/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
fi
export QT_QPA_PLATFORM="${Z4OS_QT_PLATFORM:-wayland}"
# 1024x768 屏上 PCSX2 默认 UI 偏大，映射对话框底部会被截掉 → 整体缩小
export QT_SCALE_FACTOR="${Z4OS_QT_SCALE:-0.8}"
export QT_AUTO_SCREEN_SCALE_FACTOR=0
export SDL_AUDIODRIVER="${SDL_AUDIODRIVER:-alsa}"

# Vulkan ICD：malisx2 包里的 json 写死了 /storage/... 路径，不能直接用；
# 用官方 run-with-malisx2.sh 生成指向本机路径的临时 ICD（同时设 VK_DRIVER_FILES /
# VK_ICD_FILENAMES），然后 exec 目标程序。
VK_MODE="${Z4OS_PS2_VK:-malisx2}"
RUN=""
if [ "$VK_MODE" = "malisx2" ] && [ -x "$MALISX2/run-with-malisx2.sh" ]; then
    RUN="$MALISX2/run-with-malisx2.sh --"
    echo "ps2: Vulkan=malisx2 0.7.0 (ICD 由 run-with-malisx2.sh 生成)"
elif [ "$VK_MODE" = "malisx2" ]; then
    echo "ps2: 找不到 $MALISX2/run-with-malisx2.sh，回退系统 Vulkan" >&2
fi

# 图形后端：**不强制写 ini**，尊重用户在 ARMSX2 设置里的选择（自动/Vulkan/GLES）。
# 只有显式设置 Z4OS_PS2_RENDERER=14|12 时才覆盖（调试/救急用）。
INI="$HOME_DIR/.config/ARMSX2/inis/PCSX2.ini"
if [ -f "$INI" ] && [ -n "${Z4OS_PS2_RENDERER:-}" ]; then
    sed -i -E "s/^Renderer[[:space:]]*=.*/Renderer = ${Z4OS_PS2_RENDERER}/" "$INI"
    echo "ps2: Renderer 被 Z4OS_PS2_RENDERER 覆盖为 ${Z4OS_PS2_RENDERER}"
fi

# 清掉残留的 ARMSX2（上一个实例没退干净时，新实例会在 GS 初始化崩）
for p in $(ls /proc | grep -E '^[0-9]+$'); do
    [ "$(cat /proc/$p/comm 2>/dev/null)" = "armsx2-qt" ] && kill -9 "$p" 2>/dev/null
done

# 大屏模式（Big Picture）原生支持手柄导航，不再启动 gptokeyb 虚拟鼠标/键盘
# （虚拟输入会与 PCSX2 的 SDL 手柄输入冲突）；只清理可能残留的旧进程。
for p in $(ls /proc | grep -E '^[0-9]+$'); do
    [ "$(cat /proc/$p/comm 2>/dev/null)" = "gptokeyb" ] && kill -9 "$p" 2>/dev/null
done

# Z4OS_SAVES_SWITCH：有卡 → 存档放卡；无卡 → 回落 /data（相对路径）
if grep -q '"rom_mounted": *true' /run/z4os/platform.json 2>/dev/null && [ -d /media/roms/SAVES ]; then
    mkdir -p /media/roms/SAVES/ps2/memcards /media/roms/SAVES/ps2/sstates 2>/dev/null
    sed -i 's|^MemoryCards = .*|MemoryCards = /media/roms/SAVES/ps2/memcards|' "$INI" 2>/dev/null
    sed -i 's|^Savestates = .*|Savestates = /media/roms/SAVES/ps2/sstates|' "$INI" 2>/dev/null
else
    sed -i 's|^MemoryCards = .*|MemoryCards = memcards|' "$INI" 2>/dev/null
    sed -i 's|^Savestates = .*|Savestates = sstates|' "$INI" 2>/dev/null
fi
echo "ps2: game=${GAME:-<界面>} qt=${QT_QPA_PLATFORM} vk=${VK_MODE}"
if [ -n "$GAME" ]; then
    $RUN /apps/frontend/z4watch "$ROOT/AppRun" -batch -fastboot "$GAME"
else
    $RUN /apps/frontend/z4watch "$ROOT/AppRun"
fi
exit $?
