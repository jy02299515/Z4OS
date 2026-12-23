#!/bin/sh
# Host tests for tools/launchers/lib/z4os-stack.sh
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
LIB="$HERE/../lib/z4os-stack.sh"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/z4os-stack-test.XXXXXX") || exit 1
trap 'rm -rf "$TMP"' EXIT
PASS=0; FAIL=0
ok() { PASS=$((PASS+1)); printf 'ok %s\n' "$1"; }
bad() { FAIL=$((FAIL+1)); printf 'FAIL %s\n' "$1"; }

cat > "$TMP/platform-wayland.json" <<'EOF'
{ "screen": { "w": 1024, "h": 768 }, "video_mode": "wayland", "video_modes": ["kmsdrm","wayland","sway"] }
EOF
cat > "$TMP/platform-kms.json" <<'EOF'
{ "screen": { "w": 1024, "h": 768 }, "video_mode": "kmsdrm", "video_modes": ["kmsdrm","wayland"] }
EOF

# run in a subshell: source lib, apply, print driver
drv() { # stack platform [renpy_video] [mode]
  _sv=${3:-}; _mode=${4:-}
  Z4OS_STACK="$1" Z4OS_PLATFORM_JSON="$2" Z4OS_RENPY_VIDEO="$_sv" sh -c '. "$1"; if [ "${5:-}" = renpy ]; then if z4os_stack_is_wayland && [ -z "${Z4OS_RENPY_VIDEO:-}" ]; then export SDL_VIDEODRIVER=wayland; else export SDL_VIDEODRIVER="${Z4OS_RENPY_VIDEO:-kmsdrm}"; fi; else z4os_stack_sdl_video; fi; printf "%s\n" "${SDL_VIDEODRIVER:-}"' sh "$LIB" "$1" "$2" "$_sv" "$_mode"
}
check() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 ($2 != $3)"; fi; }

check "sway -> wayland" "$(drv sway "$TMP/platform-kms.json")" "wayland"
check "wayland -> wayland" "$(drv wayland "$TMP/platform-kms.json")" "wayland"
check "wayland-input -> wayland" "$(drv wayland-input "$TMP/platform-kms.json")" "wayland"
check "cage -> wayland" "$(drv cage "$TMP/platform-kms.json")" "wayland"
check "kms -> kmsdrm" "$(drv kms "$TMP/platform-wayland.json")" "kmsdrm"
check "kmsdrm -> kmsdrm" "$(drv kmsdrm "$TMP/platform-wayland.json")" "kmsdrm"
check "weston -> kmsdrm" "$(drv weston "$TMP/platform-wayland.json")" "kmsdrm"
check "unset + platform wayland fallback -> wayland" "$(drv '' "$TMP/platform-wayland.json")" "wayland"
check "unset + platform kmsdrm fallback -> kmsdrm" "$(drv '' "$TMP/platform-kms.json")" "kmsdrm"
check "unset + missing platform -> kmsdrm" "$(drv '' "$TMP/no-such.json")" "kmsdrm"
check "sway name" "$(Z4OS_STACK=sway sh -c '. "$1"; z4os_stack_name' sh "$LIB")" "sway"
check "fallback name from platform wayland" "$(Z4OS_PLATFORM_JSON="$TMP/platform-wayland.json" sh -c 'unset Z4OS_STACK; . "$1"; z4os_stack_name' sh "$LIB")" "wayland"
check "unset + missing platform name -> kmsdrm" "$(Z4OS_PLATFORM_JSON="$TMP/no-such.json" sh -c 'unset Z4OS_STACK; . "$1"; z4os_stack_name' sh "$LIB")" "kmsdrm"

# renpy override semantics
check "renpy sway no override -> wayland" "$(drv sway "$TMP/platform-kms.json" '' renpy)" "wayland"
check "renpy sway + Z4OS_RENPY_VIDEO=kmsdrm -> kmsdrm" "$(drv sway "$TMP/platform-kms.json" kmsdrm renpy)" "kmsdrm"
check "renpy kms + override wayland -> wayland" "$(drv kms "$TMP/platform-wayland.json" wayland renpy)" "wayland"
check "renpy unset stack + platform wayland -> wayland" "$(drv '' "$TMP/platform-wayland.json" '' renpy)" "wayland"

printf '\nSUMMARY pass=%d fail=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ] || exit 1
exit 0
