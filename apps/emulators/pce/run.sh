#!/bin/sh
# z4run + mednafen_pce_fast_libretro.so
ROM="$1"
STEM=$(basename "$ROM"); STEM=${STEM%.*}
TMPD=""
case "$ROM" in
  *.zip)
    TMPD=$(mktemp -d)
    unzip -o -q "$ROM" -d "$TMPD" 2>/dev/null; true
    F=$(find "$TMPD" -type f | head -1)
    [ -z "$F" ] && { rm -rf "$TMPD"; exit 1; }
    EXT=${F##*.}
    cp -f "$F" "$TMPD/game.$EXT"
    ROM="$TMPD/game.$EXT"
    ;;
esac
/apps/frontend/z4run /apps/cores/mednafen_pce_fast_libretro.so "$ROM" "$STEM"
RC=$?
[ -n "$TMPD" ] && rm -rf "$TMPD"
exit $RC
