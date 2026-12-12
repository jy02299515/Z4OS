#!/bin/sh
# z4os-video-mode kmsdrm | wayland | weston
#
# 切前端运行模式：写 /data/config/frontend.mode → 重启 z4os-frontend。
# 同一时刻只有一个 DRM 持有者（重启会先停掉旧的前端/合成器/游戏）。

set -u
CFG=/data/config/frontend.mode
mkdir -p /data/config /data/logs 2>/dev/null

MODE=${1:-}
case "$MODE" in
    kms|kmsdrm) MODE=kmsdrm ;;
    wayland|cage) MODE=wayland ;;
    weston|x11) MODE=weston ;;
    *)
        echo "用法: z4os-video-mode kmsdrm|wayland|weston" >&2
        echo "当前: $(cat "$CFG" 2>/dev/null || echo kmsdrm)" >&2
        exit 2
        ;;
esac

echo "$MODE" > "$CFG"
echo "$(date -Iseconds 2>/dev/null) video-mode -> $MODE" >> /data/logs/video-mode.log 2>/dev/null

# 重启前端服务（不是 z4os-compositor：那是历史单元，重启它会把老的 cage 路线拉起来抢 DRM）
systemctl restart --no-block z4os-frontend
echo "$MODE"
