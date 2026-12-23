#!/bin/sh
# Moonlight 串流（moonlight-embedded 2.7.1 官方源码 + ROCKNIX rkmpp 补丁）
# PC 端：Sunshine（Web UI 端口 47990；address 在 /data/moonlight/moonlight.conf）；配对密钥在 /data/moonlight/.cache/moonlight
export HOME=/data/moonlight
export XDG_CACHE_HOME=/data/moonlight/.cache
export XDG_CONFIG_HOME=/data/moonlight/.config
export XDG_DATA_HOME=/data/moonlight/.local/share
export XDG_RUNTIME_DIR=/run/z4os
export LD_LIBRARY_PATH=/apps/emulators/moonlight/lib:/usr/lib/mali/g29p1
# 显示栈 → SDL 视频驱动：7 个 launcher 共用 /apps/emulators/lib/z4os-stack.sh
# （Z4OS_STACK=sway|wayland|wayland-input → wayland；kms/kmsdrm/空 → kmsdrm，空时按 platform.video_mode 兜底）
. /apps/emulators/lib/z4os-stack.sh
z4os_stack_sdl_video
export SDL_AUDIODRIVER=alsa
# Z4OS：默认软件 H.264 解码——rkmpp 遇到 errinfo 帧会返回 AVERROR_UNKNOWN 且不再出帧（冻屏）；
# 软解 1024x768@30 对 A53 足够；想试硬解可注释掉下面这行（内存/功耗换稳定性）。
export MOONLIGHT_FORCE_SW=1
LOG=/data/logs/game.log
[ -f "$LOG" ] && [ "$(wc -c < "$LOG" 2>/dev/null || echo 0)" -gt 8388608 ] && : > "$LOG"
# 配置派生（不覆盖用户 /data/moonlight/moonlight.conf；只生成 /run/z4os/moonlight.conf）：
#   - 首次运行：旧 /apps/.../etc/moonlight.conf 尚存 → 迁移到 /data 并备份 .legacy.bak；否则模板 seed
#   - 每次启动：用户键 + 托管 width/height（来自 platform.json screen.w/h）→ /run（原子/幂等）
#   - platform 缺失/非法：helper 打印警告并回退用户配置（不静默写 1024×768）
/bin/sh /apps/emulators/moonlight/moonlight-config.sh --ensure || {
    echo "moonlight: 配置派生失败，未启动（见上）" >&2
    exit 1
}
exec /apps/frontend/z4watch /apps/emulators/moonlight/bin/moonlight -verbose stream -config "${Z4OS_MOONLIGHT_CONF:-/run/z4os/moonlight.conf}"
