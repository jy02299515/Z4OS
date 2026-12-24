#!/bin/sh
# ps2-apply-fixed-settings.sh — 把 Z4OS 固定的 PS2 设置合并进 PCSX2.ini
#
# 用法: ps2-apply-fixed-settings.sh TARGET.ini [OVERLAY.ini]
#   OVERLAY 默认同目录 ps2-fixed-settings.ini；只覆盖 OVERLAY 里列出的键，
#   目标中的其他键/注释/空行/顺序全部保留；缺的键插入到对应 section 末尾；
#   目标没有的 section 追加到文件末尾。可重复执行（幂等）。
# 仅使用 POSIX sh + awk（BusyBox ash/awk 可用）。
set -u
INI=${1:-}
OV=${2:-}
[ -n "$INI" ] || { echo "usage: $0 TARGET.ini [OVERLAY.ini]" >&2; exit 2; }
if [ -z "$OV" ]; then
    OV=$(dirname "$0")/ps2-fixed-settings.ini
fi
[ -f "$INI" ] || { echo "ps2-fixed: target not found: $INI" >&2; exit 1; }
[ -f "$OV" ] || { echo "ps2-fixed: overlay not found: $OV" >&2; exit 1; }

TMP="${INI}.z4os-tmp.$$"
trap 'rm -f "$TMP" "$TMP.err"' EXIT HUP INT TERM

if ! awk '
function trim(s) { sub(/^[ \t\r]+/, "", s); sub(/[ \t\r]+$/, "", s); return s }
BEGIN { nsec = 0 }
FNR == NR {
    line = $0
    sub(/\r$/, "", line)
    s = trim(line)
    if (s == "" || s ~ /^[#;]/) next
    if (s ~ /^\[.*\]$/) {
        cur = substr(s, 2, length(s) - 2)
        if (!(cur in ov_seen)) { ov_seen[cur] = 1; nsec++; sec_order[nsec] = cur }
        next
    }
    eq = index(s, "=")
    if (eq > 0 && cur != "") {
        k = trim(substr(s, 1, eq - 1))
        v = trim(substr(s, eq + 1))
        if (k != "") {
            want[cur SUBSEP k] = v
            if (!((cur SUBSEP k) in ov_key_seen)) {
                ov_key_seen[cur SUBSEP k] = 1
                ovn[cur]++
                ovk[cur, ovn[cur]] = k
            }
        }
    }
    next
}
FNR == 1 { cur = "" }   # 目标文件第一行：清掉 overlay 残留下的 cur，避免把 overlay 段冲到文件头
function flush_sec(sec,   i, k) {
    if (sec == "") return
    for (i = 1; i <= ovn[sec]; i++) {
        k = ovk[sec, i]
        if (!((sec SUBSEP k) in seen)) {
            print k " = " want[sec SUBSEP k]
            seen[sec SUBSEP k] = 1
            added++
        }
    }
}
{
    line = $0
    cr = ""
    if (sub(/\r$/, "", line)) cr = "\r"
    s = trim(line)
    if (s ~ /^\[.*\]$/) {
        if (cur != "") flush_sec(cur)
        cur = substr(s, 2, length(s) - 2)
        tgt_seen[cur] = 1
        print line cr
        next
    }
    eq = index(line, "=")
    if (eq > 0 && cur != "" && line !~ /^[ \t]*[#;]/) {
        k = trim(substr(line, 1, eq - 1))
        if ((cur SUBSEP k) in want) {
            nv = k " = " want[cur SUBSEP k]
            if (nv != line) changed++
            print nv cr
            seen[cur SUBSEP k] = 1
            next
        }
    }
    print line cr
}
END {
    if (cur != "") flush_sec(cur)
    for (i = 1; i <= nsec; i++) {
        s = sec_order[i]
        if (!(s in tgt_seen)) {
            print ""
            print "[" s "]"
            for (j = 1; j <= ovn[s]; j++) {
                k = ovk[s, j]
                print k " = " want[s SUBSEP k]
                seen[s SUBSEP k] = 1
                added++
            }
        }
    }
    printf "ps2-fixed: changed=%d added=%d\n", changed + 0, added + 0 > "/dev/stderr"
}
' "$OV" "$INI" > "$TMP" 2>"$TMP.err"; then
    cat "$TMP.err" >&2 2>/dev/null || true
    echo "ps2-fixed: merge failed; target unchanged" >&2
    exit 1
fi
MSG=$(cat "$TMP.err" 2>/dev/null || true)
rm -f "$TMP.err"
if cmp -s "$TMP" "$INI"; then
    rm -f "$TMP"
    echo "ps2-fixed: already applied (大屏/全屏/手柄)${MSG:+ [$MSG]}"
else
    chmod 600 "$TMP" 2>/dev/null || true
    if mv -f "$TMP" "$INI"; then
        echo "ps2-fixed: applied (大屏/全屏/手柄)${MSG:+ [$MSG]}"
    else
        echo "ps2-fixed: failed to replace $INI" >&2
        exit 1
    fi
fi
exit 0
