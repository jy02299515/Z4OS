#!/bin/sh
# 分级门禁：A 级零容差，B 级 0.05%，C 级只报告
set -u
BASE=${1:-baseline}
OUT=${2:-out}
A="about dirs inputtest core_ztest coreview_ztest"
B="settings setlock_0 setlock_5 tab0 tab1"
OSK="osk osk_shift"
C="tab2 tab3 tab4 power sysinfo net focus3 toast wifi"
FAIL=0
check_img() {
  python3 -c "from PIL import Image; im = Image.open('$1'); im.load()" 2>/dev/null && echo ok || echo bad
}
echo "=== A 级（容差 0）==="
for n in $A; do
  [ -f "$BASE/$n.png" ] && [ -f "$OUT/$n.png" ] || { echo "  缺图: $n"; FAIL=1; continue; }
  [ "$(check_img "$BASE/$n.png")" = ok ] && [ "$(check_img "$OUT/$n.png")" = ok ] || { echo "  BADFILE: $n"; FAIL=1; continue; }
  r=$(python3 tools/diff.py "$BASE/$n.png" "$OUT/$n.png" 0 2>&1)
  printf "  %-16s %s\n" "$n" "$r"
  case "$r" in OK*) ;; *) FAIL=1;; esac
done
echo "=== A2 级（OSK，容差 0.01：输入光标闪烁）==="
for n in $OSK; do
  [ -f "$BASE/$n.png" ] && [ -f "$OUT/$n.png" ] || { echo "  缺图: $n"; FAIL=1; continue; }
  [ "$(check_img "$BASE/$n.png")" = ok ] && [ "$(check_img "$OUT/$n.png")" = ok ] || { echo "  BADFILE: $n"; FAIL=1; continue; }
  r=$(python3 tools/diff.py "$BASE/$n.png" "$OUT/$n.png" 0.01 2>&1)
  printf "  %-16s %s\n" "$n" "$r"
  case "$r" in OK*) ;; *) FAIL=1;; esac
done
echo "=== B 级（容差 0.05）==="
for n in $B; do
  [ -f "$BASE/$n.png" ] && [ -f "$OUT/$n.png" ] || { echo "  缺图: $n"; FAIL=1; continue; }
  [ "$(check_img "$BASE/$n.png")" = ok ] && [ "$(check_img "$OUT/$n.png")" = ok ] || { echo "  BADFILE: $n"; FAIL=1; continue; }
  r=$(python3 tools/diff.py "$BASE/$n.png" "$OUT/$n.png" 0.05 2>&1)
  printf "  %-16s %s\n" "$n" "$r"
  case "$r" in OK*) ;; *) FAIL=1;; esac
done
echo "=== C 级（仅报告，不判定）==="
for n in $C; do
  [ -f "$BASE/$n.png" ] && [ -f "$OUT/$n.png" ] || continue
  r=$(python3 tools/diff.py "$BASE/$n.png" "$OUT/$n.png" 100 2>&1)
  printf "  %-16s %s\n" "$n" "$r"
done
[ "$FAIL" = 0 ] && echo "门禁通过 ✅" || echo "门禁失败 ❌"
exit $FAIL
