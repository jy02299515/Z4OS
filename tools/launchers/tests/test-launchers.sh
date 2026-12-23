#!/bin/sh
# Host static checks: 7 launchers source shared stack lib; no inline Z4OS_STACK if; z4os-app stub; renpy override.
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
T=$(CDPATH= cd -- "$HERE/.." && pwd)
PASS=0; FAIL=0
ok() { PASS=$((PASS+1)); printf 'ok %s\n' "$1"; }
bad() { FAIL=$((FAIL+1)); printf 'FAIL %s\n' "$1"; }
for f in ons/run.sh ons.sh krkr2/run.sh nds2/run.sh moonlight/run.sh renpy/run.sh; do
  if grep -qF '. /apps/emulators/lib/z4os-stack.sh' "$T/$f"; then ok "$f sources lib"; else bad "$f sources lib"; fi
  if grep -qE 'if .*Z4OS_STACK' "$T/$f"; then bad "$f still has inline Z4OS_STACK logic"; else ok "$f no inline Z4OS_STACK"; fi
  if sh -n "$T/$f" 2>/dev/null; then ok "$f sh -n"; else bad "$f sh -n"; fi
done
if grep -qF 'z4os_stack_sdl_video' "$T/ons/run.sh" && grep -qF 'z4os_stack_sdl_video' "$T/ons.sh" && grep -qF 'z4os_stack_sdl_video' "$T/krkr2/run.sh" && grep -qF 'z4os_stack_sdl_video' "$T/nds2/run.sh" && grep -qF 'z4os_stack_sdl_video' "$T/moonlight/run.sh"; then ok "5 launchers call z4os_stack_sdl_video"; else bad "5 launchers call z4os_stack_sdl_video"; fi
if grep -qF 'z4os_stack_is_wayland' "$T/renpy/run.sh" && grep -qF 'Z4OS_RENPY_VIDEO' "$T/renpy/run.sh"; then ok "renpy uses is_wayland + override"; else bad "renpy uses is_wayland + override"; fi
if [ "$(wc -l < "$T/moonlight/z4os-app/run.sh")" -le 8 ] && grep -qF 'exec /apps/emulators/moonlight/run.sh' "$T/moonlight/z4os-app/run.sh"; then ok "z4os-app run.sh is stub"; else bad "z4os-app run.sh is stub"; fi
if grep -qF 'moonlight-config.sh --ensure' "$T/moonlight/run.sh" && grep -qF '/run/z4os/moonlight.conf' "$T/moonlight/run.sh"; then ok "moonlight run.sh calls helper + uses /run config"; else bad "moonlight run.sh calls helper + uses /run config"; fi
if sh -n "$T/lib/z4os-stack.sh" 2>/dev/null && sh -n "$T/moonlight/moonlight-config.sh" 2>/dev/null; then ok "lib/helper sh -n"; else bad "lib/helper sh -n"; fi
printf '\nSUMMARY pass=%d fail=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ] || exit 1
exit 0
