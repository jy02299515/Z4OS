#!/bin/sh
# moonlight-config.sh — Z4OS Moonlight per-model 配置派生（tracked: tools/launchers/moonlight/）
#
# 目标：
#   - 打包只是“无 width/height 的模板”（etc/moonlight.conf.in），不再打包某机型默认分辨率。
#   - /data/moonlight/moonlight.conf 是用户配置（持久、用户可改；seed/migrate 后不再自动改写）。
#   - 每次启动把“用户键 + 托管 width/height（来自 /run/z4os/platform.json screen.w/h）”
#     生成到 /run/z4os/moonlight.conf（/run 临时；换机型/换卡自动重派生；原子、幂等）。
#   - platform.json 缺失/非法：打印明确警告并回退到用户配置本身（不静默写 1024×768）。
#
# 子命令：
#   --ensure（默认）  seed/migrate 用户配置（如缺）+ 派生 /run 生效配置
#   --seed            只做用户配置 seed/migrate（不读 platform；可供安装流程提前调用）
#   --help
#
# 调试/测试可覆盖环境变量（默认即设备路径）：
#   Z4OS_MOONLIGHT_USER_CONF  /data/moonlight/moonlight.conf
#   Z4OS_MOONLIGHT_CONF       /run/z4os/moonlight.conf
#   Z4OS_PLATFORM_JSON        /run/z4os/platform.json
#   Z4OS_MOONLIGHT_LEGACY     /apps/emulators/moonlight/etc/moonlight.conf  （旧设备配置，仅首次迁移）
#   Z4OS_MOONLIGHT_TEMPLATE   /apps/emulators/moonlight/etc/moonlight.conf.in
#
# 迁移顺序保证：首次运行时只要旧 /apps/.../etc/moonlight.conf 还在，就先复制到 /data 并留
# /data/moonlight/moonlight.conf.legacy.bak（含旧 width/height 原样），再从 /data 去掉
# width/height（分辨率一律由 platform.json 派生）；不依赖部署顺序/是否先删除旧文件。

set -u

USER_CONF=${Z4OS_MOONLIGHT_USER_CONF:-/data/moonlight/moonlight.conf}
OUT=${Z4OS_MOONLIGHT_CONF:-/run/z4os/moonlight.conf}
PLAT=${Z4OS_PLATFORM_JSON:-/run/z4os/platform.json}
LEGACY=${Z4OS_MOONLIGHT_LEGACY:-/apps/emulators/moonlight/etc/moonlight.conf}
LEGACY_BAK="${USER_CONF}.legacy.bak"
TEMPLATE=${Z4OS_MOONLIGHT_TEMPLATE:-/apps/emulators/moonlight/etc/moonlight.conf.in}
MODE=${1:---ensure}

log() { printf 'moonlight-config: %s\n' "$*"; }
warn() { printf 'moonlight-config: WARNING: %s\n' "$*" >&2; }
die() { printf 'moonlight-config: ERROR: %s\n' "$*" >&2; exit 1; }

# 去掉 width/height 键（保留其它键/注释/未知键；大小写不敏感；只认行首键）
strip_display() {
    sed -e '/^[[:space:]]*[Ww][Ii][Dd][Tt][Hh][[:space:]]*=/d' \
        -e '/^[[:space:]]*[Hh][Ee][Ii][Gg][Hh][Tt][[:space:]]*=/d' "$1"
}

# 首次 seed/migrate（幂等：用户配置已存在时什么都不做、绝不改写）
seed_user() {
    [ -f "$USER_CONF" ] && return 0
    mkdir -p "$(dirname "$USER_CONF")" 2>/dev/null || die "无法创建 $(dirname "$USER_CONF")"
    _tmp="$USER_CONF.tmp.$$"
    if [ -f "$LEGACY" ]; then
        cp -p "$LEGACY" "$_tmp" 2>/dev/null || die "读取旧配置失败: $LEGACY"
        if [ ! -f "$LEGACY_BAK" ]; then
            cp -p "$LEGACY" "$LEGACY_BAK" 2>/dev/null || { rm -f "$_tmp"; die "备份旧配置失败: $LEGACY_BAK"; }
        fi
        strip_display "$_tmp" > "$_tmp.s" 2>/dev/null || { rm -f "$_tmp" "$_tmp.s"; die "处理旧配置失败"; }
        mv -f "$_tmp.s" "$_tmp" || { rm -f "$_tmp" "$_tmp.s"; die "写入迁移配置失败"; }
        mv -f "$_tmp" "$USER_CONF" || { rm -f "$_tmp"; die "保存迁移配置失败: $USER_CONF"; }
        log "migrated legacy $LEGACY -> $USER_CONF (backup $LEGACY_BAK; width/height removed, will derive from platform.json)"
        return 0
    fi
    if [ -f "$TEMPLATE" ]; then
        cp -p "$TEMPLATE" "$_tmp" 2>/dev/null || { rm -f "$_tmp"; die "读取模板失败: $TEMPLATE"; }
        mv -f "$_tmp" "$USER_CONF" || { rm -f "$_tmp"; die "保存用户配置失败: $USER_CONF"; }
        log "seeded user config from template $TEMPLATE -> $USER_CONF"
        return 0
    fi
    rm -f "$_tmp"
    die "用户配置不存在，且没有可迁移的旧配置或模板可 seed（$USER_CONF）"
}

# 读 /run/z4os/platform.json 的 screen.w/h（逻辑屏）；成功则设置 SCREEN_W/SCREEN_H 返回 0
read_screen() {
    SCREEN_W=""; SCREEN_H=""
    [ -r "$PLAT" ] || return 1
    _sc=$(sed -n 's/.*"screen"[[:space:]]*:[[:space:]]*{[^}]*"w"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\)[^}]*"h"[[:space:]]*:[[:space:]]*\([0-9][0-9]*\).*/\1 \2/p' "$PLAT" 2>/dev/null | head -n 1)
    [ -n "$_sc" ] || return 1
    set -- $_sc
    _w=${1:-}; _h=${2:-}
    case "$_w:$_h" in *[!0-9:]*) return 1 ;; esac
    [ -n "$_w" ] && [ -n "$_h" ] || return 1
    [ "$_w" -ge 320 ] && [ "$_h" -ge 240 ] || return 1
    [ "$_w" -le 8192 ] && [ "$_h" -le 8192 ] || return 1
    SCREEN_W=$_w; SCREEN_H=$_h
    return 0
}

# 回退：platform 缺失/非法时，把用户配置原样复制为生效配置（不注入任何默认分辨率），并明确警告
fallback_user() {
    [ -f "$USER_CONF" ] || die "platform.json 不可用（$PLAT）且用户配置不存在"
    mkdir -p "$(dirname "$OUT")" 2>/dev/null || die "无法创建 $(dirname "$OUT")"
    _tmp="$OUT.tmp.$$"
    cp -p "$USER_CONF" "$_tmp" 2>/dev/null || die "复制用户配置到生效路径失败"
    if [ -f "$OUT" ] && cmp -s "$_tmp" "$OUT"; then
        rm -f "$_tmp"
    else
        mv -f "$_tmp" "$OUT" || { rm -f "$_tmp"; die "写入生效配置失败: $OUT"; }
    fi
    warn "platform.json 缺失或 screen.w/h 非法（$PLAT）；未派生 width/height，回退使用用户配置原样（$USER_CONF -> $OUT）"
    return 0
}

render_from_platform() {
    mkdir -p "$(dirname "$OUT")" 2>/dev/null || die "无法创建 $(dirname "$OUT")"
    _tmp="$OUT.tmp.$$"
    strip_display "$USER_CONF" > "$_tmp" 2>/dev/null || { rm -f "$_tmp"; die "读取用户配置失败: $USER_CONF"; }
    {
        printf '\n# --- Z4OS managed display (derived from %s screen.w/h; do not edit here) ---\n' "$PLAT"
        printf 'width = %s\n' "$SCREEN_W"
        printf 'height = %s\n' "$SCREEN_H"
    } >> "$_tmp" || { rm -f "$_tmp"; die "生成生效配置失败"; }
    if [ -f "$OUT" ] && cmp -s "$_tmp" "$OUT"; then
        rm -f "$_tmp"
        log "unchanged $OUT (${SCREEN_W}x${SCREEN_H})"
        return 0
    fi
    mv -f "$_tmp" "$OUT" || { rm -f "$_tmp"; die "写入生效配置失败: $OUT"; }
    log "rendered $OUT width=$SCREEN_W height=$SCREEN_H (platform screen.w/h; user=$USER_CONF)"
    return 0
}

case "$MODE" in
    --help|-h)
        sed -n '2,30p' "$0" | sed 's/^# \{0,1\}//'
        exit 0
        ;;
    --seed)
        seed_user
        exit 0
        ;;
    --ensure|"")
        seed_user
        if read_screen; then
            render_from_platform
        else
            fallback_user
        fi
        exit 0
        ;;
    *)
        die "未知参数: $MODE（支持 --ensure | --seed | --help）"
        ;;
esac
