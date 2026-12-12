#!/usr/bin/env bash
# 两棵树同步（WSL 构建树 ↔ G: 交付树）
#
# 规则（2026-11-27 修订）：
#   1. **WSL 是代码权威**：push 时 WSL 覆盖 G:（内容不同就覆盖，不看 mtime）
#   2. G: 独有的文件（只存在于 Windows 侧）会 pull 到 WSL，已存在的不覆盖
#   3. 不再用 mtime 判断"谁更新" —— Windows 的 Copy-Item 会把 mtime 刷成当前时间，
#      导致旧内容被当成新内容反向覆盖（2026-11-26/27 连续三次踩坑：
#      73 的 wc -c、87 的启动器、74 的 tar czf 都被这样回滚过）
#
# 用法: bash tools/tree-sync.sh check|sync|push|pull
set -uo pipefail

W="$HOME/z4os"
G="${Z4OS_SRC:-$HOME/z4os}"
DIRS="build board tools"
MODE="${1:-check}"

push_wsl_to_g() {
    for d in $DIRS; do
        [ -d "$W/$d" ] || continue
        rsync -rlt --no-perms --no-owner --no-group --omit-dir-times "$W/$d/" "$G/$d/"
    done
}

pull_g_only_missing() {
    for d in $DIRS; do
        [ -d "$G/$d" ] || continue
        rsync -rlt --ignore-existing "$G/$d/" "$W/$d/"
    done
}

case "$MODE" in
  sync)
    push_wsl_to_g
    pull_g_only_missing
    echo "同步完成（WSL 为权威，G: 独有文件已并入）"
    ;;
  push)
    push_wsl_to_g
    echo "已推送 WSL → G:"
    ;;
  pull)
    pull_g_only_missing
    echo "已拉取 G: 独有文件 → WSL"
    ;;
  check)
    diffs=0
    for d in $DIRS; do
        [ -d "$W/$d" ] || continue
        out=$(rsync -rltn --checksum --no-perms --no-owner --no-group --omit-dir-times --itemize-changes "$W/$d/" "$G/$d/" 2>/dev/null | grep -E '^[<>]' | head -5)
        if [ -n "$out" ]; then
            echo "--- $d/ 有差异（WSL→G:）"
            echo "$out"
            diffs=1
        fi
    done
    if [ "$diffs" = 0 ]; then
        echo "✓ 两棵树一致（build/ board/ tools/）"
    else
        echo "✗ 有差异，跑 tools/tree-sync.sh sync 对齐（WSL 为准）"
        exit 1
    fi
    ;;
  *)
    echo "用法: bash tools/tree-sync.sh check|sync|push|pull" >&2
    exit 1
    ;;
esac
