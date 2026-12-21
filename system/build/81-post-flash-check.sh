#!/usr/bin/env bash
# 刷标准 4 分区镜像后的验收（在设备上跑，主机侧触发）
# 用法: bash build/81-post-flash-check.sh [IP]
set -uo pipefail
IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
run() { ssh $OPT root@"$IP" "$1" 2>/dev/null; }
pass=0; fail=0
ok()  { echo "  ✓ $*"; pass=$((pass+1)); }
bad() { echo "  ✗ $*"; fail=$((fail+1)); }

echo "===== 1. 分区布局 ====="
run 'lsblk -o NAME,SIZE,LABEL,MOUNTPOINT 2>/dev/null | head -10'
run 'echo "--- 标签"; for p in 1 2 3 4; do printf "p%s: %s\n" $p "$(blkid -s LABEL -o value /dev/mmcblk1p$p 2>/dev/null || echo -)"; done'

echo "===== 2. 挂载状态 ====="
run 'mount | grep -E " /boot | /data | /apps | / " | head -5'

echo "===== 3. 空间 ====="
run 'df -h /boot /data /apps / 2>/dev/null | tail -5'
run 'echo "--- /apps 可写测试"; touch /apps/.wtest && echo "可写 OK" && rm -f /apps/.wtest'

echo "===== 4. /apps 目录约定 ====="
run 'ls -l /apps | head -8'

echo "===== 5. 兜底 UI ====="
run 'ls -l /usr/bin/z4os-fallback-ui'
run 'ls /data/logs/frontend.log >/dev/null 2>&1 && tail -3 /data/logs/frontend.log || echo "(还没有日志)"'

echo "===== 6. platform.json ====="
run '/usr/bin/z4os-platform.sh; grep -E "apps_root|video_mode|rom_mounted|screen" /run/z4os/platform.json'

echo "===== 7. 契约命令 ====="
run '/usr/bin/z4os-status'
run 'echo "volume: $(/usr/bin/z4os-volume get)"'
run 'echo "brightness: $(/usr/bin/z4os-brightness get)"'

echo "===== 8. 系统健康 ====="
run 'systemctl is-system-running; systemctl list-units --failed --no-legend | head -5; echo "frontend=$(systemctl is-active z4os-frontend)"'
run 'dmesg | grep -m1 "Kernel DDK version"; ls /dev/dri/ 2>/dev/null | head -3'

echo "===== 9. exFAT / ROM 挂载项 ====="
run 'grep -c exfat /proc/filesystems; grep roms /etc/fstab'

echo "===== 10. weston 模式 + 兜底 UI 回归（不许 rc=139 循环） ====="
run 'echo weston > /data/config/frontend.mode; rm -f /data/config/frontend.cmd; systemctl restart z4os-frontend; sleep 9'
run 'ps | grep "[z]4os-fallback-ui" | head -1'
N=$(run 'journalctl -u z4os-frontend -n 40 --no-pager 2>/dev/null | grep -c "rc=139"')
echo "  最近 40 行里 rc=139 次数: ${N:-0}（期望 0）"
[ "${N:-0}" = "0" ] && ok "兜底 UI 在 weston 模式下稳定（走 kmsdrm）" || bad "兜底 UI 仍在崩溃（rc=139）"
run 'echo kmsdrm > /data/config/frontend.mode; systemctl restart z4os-frontend'

echo
echo "===== 汇总：自动判定 通过 $pass / 失败 $fail（1–9 节请人工判读输出）====="
[ "$fail" -eq 0 ] && echo "✅ 验收通过" || echo "❌ 有 $fail 项不满足"
exit $([ "$fail" -eq 0 ] && echo 0 || echo 1)
