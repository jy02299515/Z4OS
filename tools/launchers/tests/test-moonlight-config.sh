#!/bin/sh
# Host tests for tools/launchers/moonlight/moonlight-config.sh
# Run: sh tools/launchers/tests/test-moonlight-config.sh
set -u
HERE=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
HELPER="$HERE/../moonlight/moonlight-config.sh"
TMP=$(mktemp -d "${TMPDIR:-/tmp}/z4os-moonlight-test.XXXXXX") || exit 1
trap 'rm -rf "$TMP"' EXIT
PASS=0; FAIL=0
ok() { PASS=$((PASS+1)); printf 'ok %s\n' "$1"; }
bad() { FAIL=$((FAIL+1)); printf 'FAIL %s\n' "$1"; }
check_has() { if grep -qF -- "$2" "$3"; then ok "$1"; else bad "$1 (missing: $2 in $3)"; fi; }
check_lacks() { if grep -qF -- "$2" "$3"; then bad "$1 (unexpected: $2 in $3)"; else ok "$1"; fi; }
check_eq() { if [ "$2" = "$3" ]; then ok "$1"; else bad "$1 ($2 != $3)"; fi; }

# fixtures
mkdir -p "$TMP/a"
cat > "$TMP/platform-1024.json" <<'EOF'
{
  "contract": 21,
  "screen":  { "w": 1024, "h": 768, "hz": 60, "native_w": 1024, "native_h": 768, "rotation": 0 },
  "video_modes": [ "kmsdrm", "wayland", "weston", "sway" ],
  "video_mode":  "wayland"
}
EOF
cat > "$TMP/platform-1280.json" <<'EOF'
{
  "contract": 21,
  "screen":  { "w": 1280, "h": 720, "hz": 60, "native_w": 720, "native_h": 1280, "rotation": 90 },
  "video_modes": [ "kmsdrm", "wayland", "weston", "sway" ],
  "video_mode":  "wayland"
}
EOF
cat > "$TMP/platform-bad.json" <<'EOF'
{ "screen": { "w": 0, "h": 0 }, "video_mode": "wayland" }
EOF
cat > "$TMP/template.conf" <<'EOF'
# template no width/height
address = 192.0.2.148
fps = 30
bitrate = 2500
EOF
cat > "$TMP/legacy.conf" <<'EOF'
# legacy custom config (NGP-like)
address = 203.0.113.20
width = 1024
height = 768
fps = 45
bitrate = 4321
codec = h264
platform = sdl
app = MyDesktop
custom_key = keepme
EOF

run_helper() { # mode platform user out legacy template
  Z4OS_MOONLIGHT_USER_CONF="$3" Z4OS_MOONLIGHT_CONF="$4" Z4OS_PLATFORM_JSON="$2" \
  Z4OS_MOONLIGHT_LEGACY="$5" Z4OS_MOONLIGHT_TEMPLATE="$6" \
  sh "$HELPER" "$1"
}

# ---- 1) first run: migrate legacy -> /data (strip width/height), backup, derive /run ----
USER="$TMP/a/user.conf"; OUT="$TMP/a/run.conf"; BAK="$USER.legacy.bak"
run_helper --ensure "$TMP/platform-1024.json" "$USER" "$OUT" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log1" 2>&1
[ $? -eq 0 ] && ok "ensure-1024 exit0" || bad "ensure-1024 exit0"
[ -f "$BAK" ] && ok "legacy backup exists" || bad "legacy backup exists"
cmp -s "$TMP/legacy.conf" "$BAK" && ok "legacy backup bytes preserved" || bad "legacy backup bytes preserved"
check_eq "user config seeded from legacy" "$(cat "$USER")" "$(cat "$TMP/legacy.conf" | sed -e '/^[[:space:]]*[Ww][Ii][Dd][Tt][Hh][[:space:]]*=/d' -e '/^[[:space:]]*[Hh][Ee][Ii][Gg][Hh][Tt][[:space:]]*=/d')"
check_has "effective width 1024" "width = 1024" "$OUT"
check_has "effective height 768" "height = 768" "$OUT"
check_has "user bitrate preserved" "bitrate = 4321" "$OUT"
check_has "user custom_key preserved" "custom_key = keepme" "$OUT"
check_has "user app preserved" "app = MyDesktop" "$OUT"
check_lacks "user file has no width (migrated strips)" "width =" "$USER"
check_lacks "user file has no height (migrated strips)" "height =" "$USER"
check_eq "effective has exactly one width" "$(grep -c '^width[[:space:]]*=' "$OUT")" "1"
check_eq "effective has exactly one height" "$(grep -c '^height[[:space:]]*=' "$OUT")" "1"

# ---- 2) idempotent: second run same bytes & mtime, user file untouched ----
SUM1=$(md5sum "$OUT" | awk '{print $1}'); UM1=$(md5sum "$USER" | awk '{print $1}')
MT1=$(stat -c %Y "$OUT"); UMT1=$(stat -c %Y "$USER"); sleep 1
run_helper --ensure "$TMP/platform-1024.json" "$USER" "$OUT" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log2" 2>&1
SUM2=$(md5sum "$OUT" | awk '{print $1}'); UM2=$(md5sum "$USER" | awk '{print $1}')
MT2=$(stat -c %Y "$OUT"); UMT2=$(stat -c %Y "$USER")
check_eq "idempotent effective md5" "$SUM1" "$SUM2"
check_eq "idempotent effective mtime (no rewrite)" "$MT1" "$MT2"
check_eq "user md5 unchanged on second run" "$UM1" "$UM2"
check_eq "user mtime unchanged on second run" "$UMT1" "$UMT2"

# ---- 3) change platform 1024 -> 1280x720: re-derive /run, user unchanged ----
run_helper --ensure "$TMP/platform-1280.json" "$USER" "$OUT" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log3" 2>&1
check_has "switch: width 1280" "width = 1280" "$OUT"
check_has "switch: height 720" "height = 720" "$OUT"
check_lacks "switch: no stale width 1024" "width = 1024" "$OUT"
check_has "switch: custom bitrate still kept" "bitrate = 4321" "$OUT"
check_eq "switch: user md5 unchanged" "$UM1" "$(md5sum "$USER" | awk '{print $1}')"
check_lacks "switch: no width/height in user" "width =" "$USER"

# ---- 4) user manually sets width/height; effective must override, user file untouched ----
printf '\nwidth = 999\nheight = 111\n' >> "$USER"
UM3=$(md5sum "$USER" | awk '{print $1}')
run_helper --ensure "$TMP/platform-1280.json" "$USER" "$OUT" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log4" 2>&1
check_has "user manual width ignored: effective 1280" "width = 1280" "$OUT"
check_lacks "user manual width ignored: no 999" "width = 999" "$OUT"
check_eq "user file still has manual width" "$(grep -c '^width[[:space:]]*=' "$USER")" "1"
check_eq "user file untouched by ensure" "$UM3" "$(md5sum "$USER" | awk '{print $1}')"
# restore user without manual width for following tests
sed -e '/^[[:space:]]*[Ww][Ii][Dd][Tt][Hh][[:space:]]*=/d' -e '/^[[:space:]]*[Hh][Ee][Ii][Gg][Hh][Tt][[:space:]]*=/d' "$USER" > "$USER.clean"; mv "$USER.clean" "$USER"

# ---- 5) platform missing: explicit warning + fallback user config as-is, no injected 1024 ----
OUTM="$TMP/a/run-missing.conf"
run_helper --ensure "$TMP/platform-does-not-exist.json" "$USER" "$OUTM" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log5" 2>&1
RC=$?
check_eq "missing platform exit0 (fallback)" "$RC" "0"
check_has "missing platform warning" "platform.json 缺失或 screen.w/h 非法" "$TMP/a/log5"
check_lacks "missing platform does not inject 1024" "width = 1024" "$OUTM"
cmp -s "$USER" "$OUTM" && ok "missing platform fallback == user config bytes" || bad "missing platform fallback == user config bytes"
# invalid w/h (0x0) same warning/fallback
OUTB="$TMP/a/run-bad.conf"
run_helper --ensure "$TMP/platform-bad.json" "$USER" "$OUTB" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log5b" 2>&1
check_has "bad platform warning" "platform.json 缺失或 screen.w/h 非法" "$TMP/a/log5b"
check_lacks "bad platform does not inject 1024" "width = 1024" "$OUTB"

# ---- 6) fresh install: no legacy, seeds from template (no width/height), derives platform ----
U2="$TMP/a/user-fresh.conf"; O2="$TMP/a/run-fresh.conf"
run_helper --ensure "$TMP/platform-1024.json" "$U2" "$O2" "$TMP/no-such-legacy.conf" "$TMP/template.conf" >"$TMP/a/log6" 2>&1
[ -f "$U2" ] && ok "fresh user seeded from template" || bad "fresh user seeded from template"
[ ! -f "$U2.legacy.bak" ] && ok "fresh: no legacy backup" || bad "fresh: no legacy backup"
check_lacks "fresh user no width" "width =" "$U2"
check_has "fresh effective width 1024" "width = 1024" "$O2"
check_has "fresh effective height 768" "height = 768" "$O2"
check_has "fresh template bitrate" "bitrate = 2500" "$O2"

# ---- 7) fresh + missing platform: seeds template then warns/fallback; no 1024 injected ----
U3="$TMP/a/user-fresh-miss.conf"; O3="$TMP/a/run-fresh-miss.conf"
run_helper --ensure "$TMP/platform-does-not-exist.json" "$U3" "$O3" "$TMP/no-such-legacy.conf" "$TMP/template.conf" >"$TMP/a/log7" 2>&1
check_eq "fresh+missing exit0" "$?" "0"
check_has "fresh+missing warning" "platform.json 缺失或 screen.w/h 非法" "$TMP/a/log7"
check_lacks "fresh+missing no injected 1024" "width = 1024" "$O3"
[ -f "$U3" ] && ok "fresh+missing seeded user" || bad "fresh+missing seeded user"

# ---- 8) --seed does not need platform and never overwrites existing user ----
U4="$TMP/a/user-seed.conf"; O4="$TMP/a/run-seed.conf"
Z4OS_MOONLIGHT_USER_CONF="$U4" Z4OS_MOONLIGHT_CONF="$O4" Z4OS_PLATFORM_JSON="$TMP/nope.json" \
Z4OS_MOONLIGHT_LEGACY="$TMP/legacy.conf" Z4OS_MOONLIGHT_TEMPLATE="$TMP/template.conf" sh "$HELPER" --seed >"$TMP/a/log8" 2>&1
check_eq "--seed exit0" "$?" "0"
[ -f "$U4" ] && ok "--seed created user" || bad "--seed created user"
[ ! -f "$O4" ] && ok "--seed does not render /run" || bad "--seed does not render /run"
printf 'bitrate = 9999\n' >> "$U4"; US=$(md5sum "$U4" | awk '{print $1}')
Z4OS_MOONLIGHT_USER_CONF="$U4" Z4OS_MOONLIGHT_CONF="$O4" Z4OS_PLATFORM_JSON="$TMP/nope.json" \
Z4OS_MOONLIGHT_LEGACY="$TMP/legacy.conf" Z4OS_MOONLIGHT_TEMPLATE="$TMP/template.conf" sh "$HELPER" --seed >"$TMP/a/log8b" 2>&1
check_eq "--seed does not rewrite existing user" "$US" "$(md5sum "$U4" | awk '{print $1}')"

# ---- 9) legacy backup not overwritten by a later different legacy file ----
printf 'address = 1.1.1.1\nwidth = 640\nheight = 480\n' > "$TMP/legacy2.conf"
U5="$TMP/a/user-bak.conf"; O5="$TMP/a/run-bak.conf"
run_helper --ensure "$TMP/platform-1024.json" "$U5" "$O5" "$TMP/legacy.conf" "$TMP/template.conf" >"$TMP/a/log9" 2>&1
cp "$TMP/legacy2.conf" "$TMP/legacy-replace.conf"
# simulate another legacy file only if user missing: remove user, existing .legacy.bak must remain first
rm -f "$U5"
run_helper --ensure "$TMP/platform-1024.json" "$U5" "$O5" "$TMP/legacy2.conf" "$TMP/template.conf" >"$TMP/a/log9b" 2>&1
cmp -s "$TMP/legacy.conf" "$U5.legacy.bak" && ok "legacy backup preserves first legacy" || bad "legacy backup preserves first legacy"
check_has "second migration keeps 640x480? derived overrides to 1024x768" "width = 1024" "$O5"
check_lacks "second migration strips legacy 640" "width = 640" "$O5"

printf '\nSUMMARY pass=%d fail=%d\n' "$PASS" "$FAIL"
[ "$FAIL" -eq 0 ] || exit 1
exit 0
