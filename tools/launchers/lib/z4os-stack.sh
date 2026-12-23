#!/bin/sh
# z4os-stack.sh — Z4OS 显示栈 → SDL 视频驱动的公共判断（7 个 KMS 组 launcher 共用）
#
# 用法（launcher 内）：
#   . /apps/emulators/lib/z4os-stack.sh
#   z4os_stack_sdl_video          # 导出 SDL_VIDEODRIVER
#
# 契约：
#   - 权威是 supervisor 传给进程的 Z4OS_STACK：
#       sway | wayland | wayland-input | cage  → SDL wayland
#       kms | kmsdrm | weston | 其它/空        → kmsdrm（weston 保持旧行为）
#   - 只有 Z4OS_STACK 未设置时，才兜底读 /run/z4os/platform.json 的 video_mode：
#       video_mode 是归一化值（sway/cage/wayland 都写成 "wayland"），
#       所以它只能区分 wayland / kmsdrm，不能当活跃栈名。
#   - 本文件由 tracked tools/launchers/lib/z4os-stack.sh 同步到
#     /apps/emulators/lib/z4os-stack.sh；不要只手改 apps 副本。

z4os_stack_name() {
    if [ -n "${Z4OS_STACK:-}" ]; then
        printf '%s\n' "$Z4OS_STACK"
        return 0
    fi
    _z4os_v=""
    _z4os_p=${Z4OS_PLATFORM_JSON:-/run/z4os/platform.json}
    if [ -r "$_z4os_p" ]; then
        _z4os_v=$(sed -n 's/.*"video_mode"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$_z4os_p" 2>/dev/null | head -n 1)
    fi
    case "$_z4os_v" in
        sway|wayland|wayland-input|cage) printf 'wayland\n' ;;
        "") printf 'kmsdrm\n' ;;
        *) printf '%s\n' "$_z4os_v" ;;
    esac
}

z4os_stack_is_wayland() {
    case "$(z4os_stack_name)" in
        sway|wayland|wayland-input|cage) return 0 ;;
    esac
    return 1
}

# 导出 SDL_VIDEODRIVER；不返回非 0（kms 兜底）
z4os_stack_sdl_video() {
    if z4os_stack_is_wayland; then
        export SDL_VIDEODRIVER=wayland
    else
        export SDL_VIDEODRIVER=kmsdrm
    fi
}
