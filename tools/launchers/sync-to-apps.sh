#!/bin/sh
# sync-to-apps.sh — tracked tools/launchers/ (canonical) -> apps/emulators/ (runtime payload)
# Usage:
#   sh tools/launchers/sync-to-apps.sh           # copy canonical -> apps (mkdir/chmod)
#   sh tools/launchers/sync-to-apps.sh --check   # byte-compare canonical vs apps; non-zero if drift
#   sh tools/launchers/sync-to-apps.sh --list
# 说明：apps/ 被 .gitignore 忽略，仅作为发布载荷；源一律改 tools/launchers/，再同步。
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../.." && pwd)
DEST="$ROOT/apps/emulators"
# canonical relative path == apps/emulators relative path
FILES="lib/z4os-stack.sh lib/z4os-saves.sh ons/run.sh ons.sh krkr2/run.sh nds2/run.sh moonlight/run.sh moonlight/z4os-app/run.sh moonlight/moonlight-config.sh moonlight/etc/moonlight.conf.in renpy/run.sh"
RETIRED="moonlight/etc/moonlight.conf"   # 旧固定 1024x768 全局默认：不再打包（设备首次运行会迁移到 /data + .legacy.bak）
MODE=${1:-}
rc=0
case "$MODE" in
  --list)
    for f in $FILES; do printf '%s\n' "$f"; done
    exit 0
    ;;
  --check|"")
    missing=0; drift=0; n=0
    for f in $FILES; do
      n=$((n+1))
      if [ ! -f "$HERE/$f" ]; then printf 'sync-to-apps: MISSING canonical %s\n' "$f"; missing=$((missing+1)); continue; fi
      if [ ! -f "$DEST/$f" ]; then printf 'sync-to-apps: MISSING apps %s\n' "$f"; drift=$((drift+1)); continue; fi
      if cmp -s "$HERE/$f" "$DEST/$f"; then :; else printf 'sync-to-apps: DRIFT %s\n' "$f"; drift=$((drift+1)); fi
    done
    if [ -f "$DEST/$RETIRED" ]; then printf 'sync-to-apps: RETIRED file still present in apps payload: %s\n' "$RETIRED"; drift=$((drift+1)); fi
    if [ "$MODE" = "--check" ]; then
      if [ "$missing" -eq 0 ] && [ "$drift" -eq 0 ]; then
        printf 'sync-to-apps: OK (%d files identical; retired %s absent)\n' "$n" "$RETIRED"
        exit 0
      fi
      printf 'sync-to-apps: FAIL missing=%d drift=%d\n' "$missing" "$drift"
      exit 1
    fi
    # default = copy
    for f in $FILES; do
      if [ ! -f "$HERE/$f" ]; then printf 'sync-to-apps: MISSING canonical %s\n' "$f"; rc=1; continue; fi
      mkdir -p "$DEST/$(dirname "$f")" || { rc=1; continue; }
      cp -f "$HERE/$f" "$DEST/$f" || { printf 'sync-to-apps: COPY FAIL %s\n' "$f"; rc=1; continue; }
      case "$f" in *.sh) chmod 755 "$DEST/$f" ;; *) chmod 644 "$DEST/$f" ;; esac
      printf 'sync-to-apps: copied %s\n' "$f"
    done
    exit "$rc"
    ;;
  *)
    printf 'usage: %s [--check|--list]\n' "$0" >&2
    exit 2
    ;;
esac
