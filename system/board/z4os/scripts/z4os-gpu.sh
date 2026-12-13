#!/bin/sh
# z4os-gpu —— Mali 用户态驱动（libmali blob）多版本选择
#
# 系统里并存多套 DDK（/usr/lib/mali/<ver>/），运行时按需选择：
#   · 全局默认：/data/config/gpu.default（一行版本名；缺省 g29p1）
#   · 单个应用：launch.json 里加 "gpu": "g24p0"（supervisor 自动应用）
#   · 手工：z4os-gpu run g24p0 -- <命令...>
#
# 原理：每个版本目录里有 libmali.so.1 以及 libEGL/libGLESv2/libgbm 等软链。
# 设置 LD_LIBRARY_PATH 指到该目录即可同时切换 EGL/GLES/GBM；
# Vulkan 的 ICD 壳（libMaliVulkan.so.1）按名字 dlopen("libmali.so.1")，
# 所以也会跟着 LD_LIBRARY_PATH 走，无需改 ICD json。
set -u

MALI_DIR=/usr/lib/mali
CFG=/data/config/gpu.default

usage() {
    cat <<EOF
用法：
  z4os-gpu list              列出可用驱动版本（含 Vulkan 能力）
  z4os-gpu current           当前全局默认
  z4os-gpu default <ver>     设置全局默认（写 $CFG）
  z4os-gpu run <ver> -- cmd  用指定版本运行命令
  z4os-gpu env <ver>         打印可 source 的环境变量
EOF
}

avail() {
    for d in "$MALI_DIR"/*/; do
        [ -d "$d" ] || continue
        v=$(basename "$d")
        [ "$v" = "current" ] && continue
        echo "$v"
    done
}

# 系统默认：/usr/lib/mali/current 指向的版本（前端/UI 用的就是它）
cur_sys() {
    v=$(basename "$(readlink "$MALI_DIR/current" 2>/dev/null)" 2>/dev/null)
    [ -n "$v" ] && [ "$v" != "current" ] || v="?"
    echo "$v"
}

# 应用默认：/data/config/gpu.default，缺省跟随系统默认
cur_ver() {
    if [ -f "$CFG" ]; then
        v=$(head -1 "$CFG" 2>/dev/null | tr -d ' \r\n')
        [ -n "$v" ] && { echo "$v"; return; }
    fi
    cur_sys
}

is_valid() {
    [ -n "${1:-}" ] && [ -f "$MALI_DIR/$1/libmali.so.1" ]
}

do_env() {
    ver="$1"
    is_valid "$ver" || { echo "z4os-gpu: 没有这个版本: ${ver:-<空>}" >&2; exit 1; }
    # 放在最前，保证优先于 /usr/lib 里的默认软链
    echo "export LD_LIBRARY_PATH=$MALI_DIR/$ver\${LD_LIBRARY_PATH:+:\$LD_LIBRARY_PATH}"
    echo "export Z4OS_GPU_BLOB=$ver"
}

case "${1:-}" in
    list)
        echo "内核驱动: $(dmesg 2>/dev/null | sed -n 's/.*Kernel DDK version /kernel DDK /p' | head -1)"
        echo "系统默认: $(cur_sys)   （前端/UI 使用）"
        echo "应用默认: $(cur_ver)   （游戏启动时使用，来自 /data/config/gpu.default）"
        echo
        for v in $(avail); do
            mark=""
            [ "$v" = "$(cur_sys)" ] && mark="$mark  [系统]"
            [ "$v" = "$(cur_ver)" ] && mark="$mark  [应用]"
            echo "== $v$mark"
            if [ -x /usr/bin/z4os-vkcheck ]; then
                if [ -f "$MALI_DIR/$v/icd.json" ]; then
                    out=$(VK_ICD_FILENAMES="$MALI_DIR/$v/icd.json" LD_LIBRARY_PATH="$MALI_DIR/$v" \
                          /usr/bin/z4os-vkcheck --json 2>/dev/null)
                else
                    out=$(LD_LIBRARY_PATH="$MALI_DIR/$v" /usr/bin/z4os-vkcheck --json 2>/dev/null)
                fi
                if [ -z "$out" ] || echo "$out" | grep -q '"error"'; then
                    echo "   vulkan: 无（GLES-only 构建）"
                else
                    echo "   vulkan: $out"
                fi
            fi
        done
        ;;
    current)
        echo "系统默认: $(cur_sys)"
        echo "应用默认: $(cur_ver)"
        ;;
    default)
        ver="${2:-}"
        is_valid "$ver" || { echo "z4os-gpu: 没有这个版本: ${ver:-<空>}（可用: $(avail | tr '\n' ' ')）" >&2; exit 1; }
        mkdir -p /data/config
        echo "$ver" > "$CFG" && echo "应用默认已设为 $ver（下次启动游戏生效）"
        ;;
    run)
        ver="${2:-}"; shift 2 2>/dev/null || { usage; exit 2; }
        [ "${1:-}" = "--" ] && shift
        is_valid "$ver" || { echo "z4os-gpu: 没有这个版本: ${ver:-<空>}" >&2; exit 1; }
        [ $# -gt 0 ] || { usage; exit 2; }
        if [ -f "$MALI_DIR/$ver/icd.json" ]; then
            export VK_ICD_FILENAMES="$MALI_DIR/$ver/icd.json"
        fi
        LD_LIBRARY_PATH="$MALI_DIR/$ver${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}" \
        Z4OS_GPU_BLOB="$ver" \
            exec "$@"
        ;;
    env)
        do_env "${2:-$(cur_ver)}"
        ;;
    ""|-h|--help|help)
        usage
        ;;
    *)
        echo "z4os-gpu: 未知子命令: $1" >&2
        usage
        exit 2
        ;;
esac
