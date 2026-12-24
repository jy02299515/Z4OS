#!/bin/sh
# tools/i18n/sync-to-apps.sh — 同步 UI 语言包：frontend/assets/i18n/ui.*.txt -> apps/assets/i18n/
# 只改 tracked 源 frontend/assets/i18n/；apps/ 是运行时/发布载荷（gitignore），由本脚本生成。
# 用法：sh tools/i18n/sync-to-apps.sh [--check|--list]
set -eu
ROOT=$(CDPATH= cd -- "$(dirname "$0")/../.." && pwd)
SRC="$ROOT/frontend/assets/i18n"
DST="$ROOT/apps/assets/i18n"
MODE=${1:-sync}

case "$MODE" in
  sync|--check|--list) ;;
  -h|--help) echo "usage: $0 [--check|--list]"; exit 0 ;;
  *) echo "usage: $0 [--check|--list]" >&2; exit 2 ;;
esac

rc=0
n=0
for f in "$SRC"/*.txt; do
  [ -f "$f" ] || continue
  b=$(basename "$f")
  n=$((n + 1))
  case "$MODE" in
    --list) echo "$b" ;;
    --check)
      if [ ! -f "$DST/$b" ]; then echo "MISSING $DST/$b (run sync-to-apps.sh)"; rc=1
      elif ! cmp -s "$f" "$DST/$b"; then echo "DRIFT $b"; rc=1
      else echo "OK $b"; fi ;;
    sync)
      mkdir -p "$DST"
      if ! cmp -s "$f" "$DST/$b"; then cp -f "$f" "$DST/$b"; echo "synced $b"; else echo "unchanged $b"; fi ;;
  esac
done
OSDSRC="$ROOT/frontend/assets/osd-en"; OSDDST="$ROOT/apps/frontend/ui/en"
for f in "$OSDSRC"/*.png; do
  [ -f "$f" ] || continue
  b=$(basename "$f")
  n=$((n + 1))
  case "$MODE" in
    --list) echo "osd-en/$b" ;;
    --check)
      if [ ! -f "$OSDDST/$b" ]; then echo "MISSING $OSDDST/$b (run sync-to-apps.sh)"; rc=1
      elif ! cmp -s "$f" "$OSDDST/$b"; then echo "DRIFT osd-en/$b"; rc=1
      fi ;;
    sync)
      mkdir -p "$OSDDST"
      if ! cmp -s "$f" "$OSDDST/$b"; then cp -f "$f" "$OSDDST/$b"; echo "synced osd-en/$b"; fi ;;
  esac
done
if [ "$n" -eq 0 ]; then echo "no i18n assets in $SRC" >&2; exit 1; fi
if [ "$MODE" = "--check" ]; then
  if [ "$rc" -eq 0 ]; then echo "i18n sync check OK ($n files)"; else echo "i18n sync check FAILED" >&2; fi
fi
exit "$rc"
