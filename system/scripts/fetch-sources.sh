#!/bin/sh
# fetch-sources.sh —— 按 sources.lock 的 commit 拉取上游源码（浅克隆，最轻）
#
# 用法:
#   scripts/fetch-sources.sh            # 拉取缺失的源码树（已存在则跳过）
#   scripts/fetch-sources.sh --force    # 删除后重拉
#   scripts/fetch-sources.sh linux      # 只拉某一个
#
# 特点:
#   - 只取指定 commit 的单个快照（git init + fetch --depth 1 <sha>），不下载完整历史
#   - 拉完自动 apply patches/<name>/*.patch
#   - 体积参考：kernel ~1.2G(工作树) / uboot ~150M / buildroot ~400M
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SYS=$(cd "$HERE/.." && pwd)
ROOT=$(cd "$SYS/.." && pwd)
SRC="$SYS/sources"
PATCHES="$SYS/patches"

FORCE=0
ONLY=""
for a in "$@"; do
    case "$a" in
        --force) FORCE=1 ;;
        -*) echo "未知参数: $a" >&2; exit 2 ;;
        *) ONLY="$a" ;;
    esac
done

[ -f "$SYS/sources.lock" ] || { echo "缺少 system/sources.lock" >&2; exit 1; }
mkdir -p "$SRC"

apply_patches() {
    name=$1; dir=$2
    pdir="$PATCHES/$name"
    [ -d "$pdir" ] || return 0
    for p in "$pdir"/*.patch; do
        [ -f "$p" ] || continue
        echo "    应用 $(basename "$p")"
        ( cd "$dir" && git apply --check "$p" 2>/dev/null && git apply "$p" ) || {
            echo "    !! 补丁失败: $p" >&2
            return 1
        }
    done
}

fetch_one() {
    name=$1; url=$2; commit=$3
    dir="$SRC/$name"

    if [ -d "$dir/.git" ]; then
        if [ "$FORCE" = "1" ]; then
            echo "==> $name: 删除旧树重拉"
            rm -rf "$dir"
        else
            cur=$(git -C "$dir" rev-parse HEAD 2>/dev/null || echo none)
            if [ "$cur" = "$commit" ]; then
                echo "==> $name: 已是最新 ($commit)，跳过"
                return 0
            fi
            echo "==> $name: 当前 $cur，需要 $commit → 重拉"
            rm -rf "$dir"
        fi
    fi

    echo "==> $name: 浅克隆 $commit"
    mkdir -p "$dir"
    git -C "$dir" init -q
    git -C "$dir" remote add origin "$url"
    # 只抓需要的那个 commit（大部分服务端支持按 sha fetch）
    if ! git -C "$dir" fetch -q --depth 1 origin "$commit" 2>/dev/null; then
        echo "    （服务端不支持按 sha 取，退回浅克隆默认分支后再切）"
        git -C "$dir" fetch -q --depth 50 origin
    fi
    git -C "$dir" checkout -q "$commit" 2>/dev/null || {
        echo "!! $name: 无法检出 $commit" >&2
        return 1
    }
    echo "    HEAD=$(git -C "$dir" rev-parse --short HEAD)"

    apply_patches "$name" "$dir"
}

while read -r name url commit _rest; do
    case "$name" in ''|\#*) continue ;; esac
    [ -n "${commit:-}" ] || continue
    if [ -n "$ONLY" ] && [ "$name" != "$ONLY" ]; then
        continue
    fi
    fetch_one "$name" "$url" "$commit" || exit 1
done < "$SYS/sources.lock"

echo
echo "完成。源码在: $SRC"
echo "提示：sources/ 已被 .gitignore 排除，不会进仓库。"
