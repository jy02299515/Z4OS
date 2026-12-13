#!/bin/bash
# smoke-test.sh —— 前端冒烟测试（在开发机跑，通过 SSH 操作设备）
# 用法：bash tests/smoke-test.sh
# 覆盖：服务/库扫描/封面兜底/设置页两态/设置写盘/即时存档/残留清理
set -u
K="${Z4OS_KEY:-$HOME/.ssh/id_ed25519}"
H="${Z4OS_HOST:?请设置 Z4OS_HOST=root@<设备IP>}"
SSH="ssh -i $K -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
PASS=0; FAIL=0
ok()   { echo "  [PASS] $1"; PASS=$((PASS+1)); }
bad()  { echo "  [FAIL] $1"; FAIL=$((FAIL+1)); }
run()  { $SSH $H "sh -s" 2>/dev/null; }

echo "=== 0) 连接 ==="
IP=${H#*@}
if ping -c1 -W2 "$IP" >/dev/null 2>&1; then ok "设备在线"; else bad "设备不在线"; echo "中止"; exit 1; fi

echo "=== 1) 服务与二进制 ==="
S=$(run <<'EOF'
echo "$(systemctl is-active z4os-frontend) $(wc -c < /apps/frontend/z4os-ui) $(wc -c < /apps/frontend/z4run)"
EOF
)
set -- $S
[ "${1:-}" = "active" ] && ok "前端 active" || bad "前端未运行（$1）"
[ "${2:-0}" -gt 100000 ] && ok "z4os-ui $2 字节" || bad "z4os-ui 大小异常（$2）"
[ "${3:-0}" -gt 100000 ] && ok "z4run $3 字节" || bad "z4run 大小异常（$3）"

echo "=== 2) 库扫描 ==="
N=$(run <<'EOF'
journalctl -u z4os-frontend -n 3000 --no-pager 2>/dev/null | grep -a "library" | tail -1 | sed 's/.*library \([0-9]*\) games.*/\1/'
EOF
)
[ "${N:-0}" -ge 30 ] && ok "扫描到 $N 个游戏" || bad "游戏数量异常（$N）"

echo "=== 3) 封面兜底（无封面 → pool）==="
C=$(run <<'EOF'
export XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/g29p1
systemctl stop z4os-frontend >/dev/null 2>&1; sleep 2
Z4OS_TAB=1 Z4OS_COVDBG=1 Z4OS_SHOT=/tmp/smoke_cov.png /apps/frontend/z4os-ui > /tmp/smoke_cov.log 2>&1 &
sleep 7; p=$(pidof z4os-ui 2>/dev/null); [ -n "$p" ] && kill -9 $p; sleep 1
systemctl start z4os-frontend >/dev/null 2>&1
grep -ac "\[cov\].*pool/" /tmp/smoke_cov.log
EOF
)
[ "${C:-0}" -ge 1 ] && ok "封面兜底走 pool（$C 条）" || bad "封面没有走 pool"

echo "=== 4) 设置页两态 ==="
R=$(run <<'EOF'
export XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/g29p1
systemctl stop z4os-frontend >/dev/null 2>&1; sleep 2
for v in 0 1; do
  rm -f /tmp/smoke_v$v.png
  Z4OS_CORE=gba Z4OS_COREVIEW=$v Z4OS_SHOT=/tmp/smoke_v$v.png /apps/frontend/z4os-ui > /tmp/smoke_v$v.log 2>&1 &
  sleep 6; p=$(pidof z4os-ui 2>/dev/null); [ -n "$p" ] && kill -9 $p; sleep 1
done
systemctl start z4os-frontend >/dev/null 2>&1
echo "$(wc -c < /tmp/smoke_v0.png 2>/dev/null) $(wc -c < /tmp/smoke_v1.png 2>/dev/null)"
EOF
)
set -- $R
[ "${1:-0}" -gt 50000 ] && ok "通用设置截图（$1 字节）" || bad "通用设置截图失败"
[ "${2:-0}" -gt 50000 ] && ok "核心设置截图（$2 字节）" || bad "核心设置截图失败"

echo "=== 5) 设置写盘（用假机种 ztest，不碰用户配置）==="
J=$(run <<'EOF'
export XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/g29p1
rm -f /data/config/emulators/ztest.json
systemctl stop z4os-frontend >/dev/null 2>&1; sleep 2
Z4OS_CORE=ztest Z4OS_SAVE_TEST=1 /apps/frontend/z4os-ui >/dev/null 2>&1 &
sleep 4; p=$(pidof z4os-ui 2>/dev/null); [ -n "$p" ] && kill -9 $p; sleep 1
systemctl start z4os-frontend >/dev/null 2>&1
grep -ac '"swap_ab"' /data/config/emulators/ztest.json; grep -ac '"stick_as_dpad"' /data/config/emulators/ztest.json
rm -f /data/config/emulators/ztest.json
EOF
)
set -- $J
[ "${1:-0}" -ge 1 ] && ok "设置写盘含 swap_ab" || bad "设置写盘丢字段（swap_ab）"
[ "${2:-0}" -ge 1 ] && ok "设置写盘含 stick_as_dpad" || bad "设置写盘丢字段（stick_as_dpad）"

echo "=== 6) 即时存档 ==="
T=$(run <<'EOF'
export XDG_RUNTIME_DIR=/run/z4os
F=$(find /media/roms/ROM/gba -maxdepth 1 -iname "*公主同盟*" | head -1)
systemctl stop z4os-frontend >/dev/null 2>&1; sleep 2
Z4RUN_TEST_STATE=save Z4RUN_TEST_STATE_FRAME=120 /apps/emulators/launch.sh gba "$F" > /tmp/smoke_state.log 2>&1 &
sleep 10
for p in $(ls /proc | grep -E '^[0-9]+$'); do cl=$(tr '\0' ' ' < /proc/$p/cmdline 2>/dev/null); case "$cl" in *z4run*) kill -9 "$p" 2>/dev/null;; esac; done
systemctl start z4os-frontend >/dev/null 2>&1
grep -ac "即时存档 ->" /tmp/smoke_state.log; grep -ac "stick_as_dpad=1" /tmp/smoke_state.log
EOF
)
set -- $T
[ "${1:-0}" -ge 1 ] && ok "即时存档写入成功" || bad "即时存档失败"
[ "${2:-0}" -ge 1 ] && ok "左摇杆默认映射生效（stick_as_dpad=1）" || bad "左摇杆默认映射未生效"

echo "=== 7) 残留进程 ==="
L=$(run <<'EOF'
n=0
for p in $(ls /proc | grep -E '^[0-9]+$'); do cl=$(tr '\0' ' ' < /proc/$p/cmdline 2>/dev/null); case "$cl" in *z4run*|*cage*|*z4vmouse*) n=$((n+1));; esac; done
echo $n
EOF
)
[ "${L:-1}" -eq 0 ] && ok "无残留模拟器进程" || bad "残留 $L 个进程"

echo
echo "=== 结果：PASS=$PASS FAIL=$FAIL ==="
[ "$FAIL" -eq 0 ] && { echo "全部通过 ✅"; exit 0; } || { echo "有失败项 ❌"; exit 1; }
