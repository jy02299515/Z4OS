#!/bin/sh
# Host tests for tools/launchers/lib/z4os-saves.sh (fake platform.json + temp saves root)
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
LIB="$HERE/../lib/z4os-saves.sh"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/z4os-saves-test.XXXXXX") || exit 1
cleanup() { rm -rf "$TMP"; }
trap cleanup EXIT INT TERM HUP

export Z4OS_PLATFORM_JSON="$TMP/platform.json"
export Z4OS_SAVES_ROOT="$TMP/card/SAVES"
CARD="$Z4OS_SAVES_ROOT/app/data"
INT="$TMP/data/emulator/data"
mkdir -p "$Z4OS_SAVES_ROOT" "$(dirname "$INT")"
# shellcheck disable=SC1090
. "$LIB" || { echo "FAIL: source $LIB"; exit 1; }

PASS=0; FAIL=0
ok()  { echo "  [PASS] $1"; PASS=$((PASS+1)); }
bad() { echo "  [FAIL] $1"; FAIL=$((FAIL+1)); }

printf '{"rom_mounted": false}\n' > "$Z4OS_PLATFORM_JSON"
z4os_save_link "$INT" "$CARD" test >/dev/null 2>&1
if [ -d "$INT" ] && [ ! -L "$INT" ] && [ ! -e "$CARD" ]; then ok "no card: real internal dir, no card write"; else bad "no card: expected real internal dir"; fi

echo hello > "$INT/save.bin"
printf '{"rom_mounted": true}\n' > "$Z4OS_PLATFORM_JSON"
z4os_save_link "$INT" "$CARD" test >/dev/null 2>&1
if [ -L "$INT" ] && [ "$(readlink "$INT")" = "$CARD" ] && [ "$(cat "$CARD/save.bin" 2>/dev/null)" = "hello" ]; then ok "card first switch: migrated + symlinked"; else bad "card first switch"; fi

z4os_save_link "$INT" "$CARD" test >/dev/null 2>&1
if [ -L "$INT" ] && [ "$(readlink "$INT")" = "$CARD" ]; then ok "idempotent second call"; else bad "idempotent second call"; fi

printf '{"rom_mounted": false}\n' > "$Z4OS_PLATFORM_JSON"
z4os_save_link "$INT" "$CARD" test >/dev/null 2>&1
if [ -d "$INT" ] && [ ! -L "$INT" ] && [ -f "$CARD/save.bin" ]; then ok "no card again: symlink removed, card data untouched"; else bad "no card again"; fi

echo world > "$INT/new.bin"
printf '{"rom_mounted": true}\n' > "$Z4OS_PLATFORM_JSON"
z4os_save_link "$INT" "$CARD" test >/dev/null 2>&1
if [ -L "$INT" ] && [ -f "$CARD/new.bin" ] && [ -f "$CARD/save.bin" ] && [ "$(cat "$CARD/new.bin")" = "world" ]; then ok "card reinsert: new internal save migrated + old card save kept"; else bad "card reinsert migration"; fi

# dangling internal symlink to missing card dir gets repaired when card exists
printf '{"rom_mounted": true}\n' > "$Z4OS_PLATFORM_JSON"
rm -rf "$CARD"
ln -sfn "$CARD" "$INT"
z4os_save_link "$INT" "$CARD" test >/dev/null 2>&1
if [ -L "$INT" ] && [ -d "$CARD" ] && [ "$(readlink "$INT")" = "$CARD" ]; then ok "dangling symlink repaired"; else bad "dangling symlink repair"; fi

echo "SAVES TESTS: pass=$PASS fail=$FAIL"
[ "$FAIL" -eq 0 ] && echo "ALL SAVES TESTS PASSED"
[ "$FAIL" -eq 0 ]
