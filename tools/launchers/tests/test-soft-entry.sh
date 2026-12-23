#!/bin/sh
# Host integration test: frontend built-in Moonlight soft entry + EXACT-label legacy skip.
#
# Verifies (2026-12-24 repo review regression):
#   - card /media/roms/APPS/Moonlight (old script, any age) is skipped when builtin Moonlight exists
#   - old card PortMaster (same label as another builtin) is NOT suppressed (original coexist behavior)
#   - other card APPS (Foo) unaffected
#   - only built-in Moonlight script is used (legacy Moonlight script path never appears as an entry)
#
# Requirements:
#   - host frontend built: (cd frontend && make) -> frontend/app
#   - writable /apps and /media/roms/APPS (root or passwordless sudo; fixtures are created & cleaned up)
#     If prerequisites aren't met, prints SKIP and exits 0 (so CI without root/build doesn't fail).
#
# Run: sh tools/launchers/tests/test-soft-entry.sh
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
ROOT=$(CDPATH= cd -- "$HERE/../../.." && pwd)
APP="$ROOT/frontend/app"
[ -x "$APP" ] || { echo "SKIP: host frontend not built ($APP); run: make -C frontend"; exit 0; }
SUDO=""
if [ "$(id -u)" != "0" ]; then SUDO="sudo -n"; fi
$SUDO true 2>/dev/null || { echo "SKIP: need root or passwordless sudo to create /apps and /media/roms fixtures"; exit 0; }
if [ -e /apps/emulators/moonlight ] || [ -e /apps/emulators/portmaster ] || [ -e /media/roms/APPS ]; then
  echo "SKIP: /apps/emulators/{moonlight,portmaster} or /media/roms/APPS already exists; refusing to overwrite"; exit 0
fi
TMP=$(mktemp -d "${TMPDIR:-/tmp}/z4os-soft-entry-test.XXXXXX") || exit 1
cleanup() {
  $SUDO rm -rf /apps/emulators/moonlight /apps/emulators/portmaster /media/roms/APPS/Moonlight /media/roms/APPS/PortMaster /media/roms/APPS/Foo
  $SUDO rmdir /apps/emulators /apps /media/roms/APPS /media/roms 2>/dev/null || true
  rm -rf "$TMP"
}
trap cleanup EXIT INT TERM HUP

$SUDO mkdir -p /apps/emulators/moonlight/z4os-app /apps/emulators/portmaster /media/roms/APPS/Moonlight /media/roms/APPS/PortMaster /media/roms/APPS/Foo || exit 1
printf '#!/bin/sh\necho BUILTIN-MOONLIGHT\n' | $SUDO tee /apps/emulators/moonlight/run.sh >/dev/null
printf '#!/bin/sh\necho BUILTIN-PORTMASTER\n' | $SUDO tee /apps/emulators/portmaster/run.sh >/dev/null
$SUDO chmod +x /apps/emulators/moonlight/run.sh /apps/emulators/portmaster/run.sh
$SUDO cp "$ROOT/apps/emulators/moonlight/z4os-app/icon.jpg" /apps/emulators/moonlight/z4os-app/icon.jpg 2>/dev/null || true
printf '#!/bin/sh\necho OLD-CARD-MOONLIGHT-MUST-NOT-RUN\n' | $SUDO tee /media/roms/APPS/Moonlight/run.sh >/dev/null
printf '{"label":"Moonlight","launch":"run.sh","needs":"kms"}\n' | $SUDO tee /media/roms/APPS/Moonlight/config.json >/dev/null
printf '#!/bin/sh\necho OLD-CARD-PORTMASTER\n' | $SUDO tee /media/roms/APPS/PortMaster/run.sh >/dev/null
printf '{"label":"PortMaster","launch":"run.sh","needs":"wayland"}\n' | $SUDO tee /media/roms/APPS/PortMaster/config.json >/dev/null
printf '#!/bin/sh\necho CARD-FOO\n' | $SUDO tee /media/roms/APPS/Foo/run.sh >/dev/null
printf '{"label":"Foo","launch":"run.sh","needs":"kms"}\n' | $SUDO tee /media/roms/APPS/Foo/config.json >/dev/null
$SUDO chmod +x /media/roms/APPS/Moonlight/run.sh /media/roms/APPS/PortMaster/run.sh /media/roms/APPS/Foo/run.sh

SDL_VIDEODRIVER=offscreen Z4OS_RES=1024x768 Z4OS_TAB=2 Z4OS_SHOT="$TMP/soft.png" Z4OS_SHOT_EXIT=1 timeout 25 "$APP" >"$TMP/log" 2>&1
LOG="$TMP/log"
PASS=0; FAIL=0
ok() { PASS=$((PASS+1)); printf 'ok %s\n' "$1"; }
bad() { FAIL=$((FAIL+1)); printf 'FAIL %s\n' "$1"; }
has() { if grep -qF -- "$2" "$LOG"; then ok "$1"; else bad "$1 (missing: $2)"; fi; }
lacks() { if grep -qF -- "$2" "$LOG"; then bad "$1 (unexpected: $2)"; else ok "$1"; fi; }

has "legacy Moonlight skip log" "skip legacy APPS soft label=[Moonlight]"
lacks "old card PortMaster NOT skipped" "skip legacy APPS soft label=[PortMaster]"
has "builtin Moonlight present" "label=[Moonlight] exec=1 script=/apps/emulators/moonlight/run.sh"
has "builtin PortMaster present" "label=[PortMaster] exec=1 script=/apps/emulators/portmaster/run.sh"
has "old card PortMaster retained (original coexist behavior)" "label=[PortMaster] exec=1 script=/media/roms/APPS/PortMaster/run.sh"
has "Foo card entry retained" "label=[Foo] exec=1 script=/media/roms/APPS/Foo/run.sh"
lacks "legacy Moonlight script never registered" "script=/media/roms/APPS/Moonlight/run.sh"
# per scan (2 scans: initial + prewarm/final): builtin Moonlight exactly once per scan -> 2 lines total, legacy skipped 2 times
NM=$(grep -cF 'label=[Moonlight] exec=1 script=/apps/emulators/moonlight/run.sh' "$LOG" 2>/dev/null || true)
SK=$(grep -cF 'skip legacy APPS soft label=[Moonlight]' "$LOG" 2>/dev/null || true)
if [ "$NM" -ge 1 ] && [ "$NM" = "$SK" ]; then ok "one builtin Moonlight per scan (lines=$NM skip=$SK)"; else bad "one builtin Moonlight per scan (builtin=$NM skip=$SK)"; fi
if [ -s "$TMP/soft.png" ]; then ok "screenshot captured"; else bad "screenshot captured"; fi
printf '\nSUMMARY pass=%d fail=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ] || exit 1
exit 0
