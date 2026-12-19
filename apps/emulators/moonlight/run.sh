#!/bin/sh
# Moonlight 串流（moonlight-embedded 2.7.1 官方源码 + ROCKNIX rkmpp 补丁）
# PC 端：Sunshine（192.168.31.148:47990 Web UI，用户 sunshine）；配对密钥在 /data/moonlight/.cache/moonlight
export HOME=/data/moonlight
export XDG_CACHE_HOME=/data/moonlight/.cache
export XDG_CONFIG_HOME=/data/moonlight/.config
export XDG_DATA_HOME=/data/moonlight/.local/share
export XDG_RUNTIME_DIR=/run/z4os
export LD_LIBRARY_PATH=/apps/emulators/moonlight/lib:/usr/lib/mali/g29p1
export SDL_VIDEODRIVER=kmsdrm
export SDL_AUDIODRIVER=alsa
# Z4OS：默认软件 H.264 解码——rkmpp 遇到 errinfo 帧会返回 AVERROR_UNKNOWN 且不再出帧（冻屏）；
# 软解 1024x768@30 对 A53 足够；想试硬解可注释掉下面这行（内存/功耗换稳定性）。
export MOONLIGHT_FORCE_SW=1
LOG=/data/logs/game.log
[ -f "$LOG" ] && [ "$(wc -c < "$LOG" 2>/dev/null || echo 0)" -gt 8388608 ] && : > "$LOG"
exec /apps/frontend/z4watch /apps/emulators/moonlight/bin/moonlight -verbose stream -config /apps/emulators/moonlight/etc/moonlight.conf
