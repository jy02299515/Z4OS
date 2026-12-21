#!/usr/bin/env bash
# 上机验收：把 wlhello 送到设备 /data，配置成前端，重启合成器，抓日志
# 用法: bash build/71-cage-test.sh [设备IP]
set -uo pipefail

IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
WL="$HOME/z4os/out/tools/wlhello"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=8"

[ -f "$WL" ] || { echo "缺 $WL，先跑 build/70-wlhello.sh" >&2; exit 1; }

echo "==> 1. 传 wlhello 到 /data（用 cat 管道，dropbear 无 sftp-server）"
cat "$WL" | ssh $OPT root@$IP 'cat > /data/wlhello && chmod +x /data/wlhello && ls -l /data/wlhello' || exit 1

echo "==> 2. 配置前端命令"
ssh $OPT root@$IP 'mkdir -p /data/config && echo "/data/wlhello" > /data/config/frontend.cmd && cat /data/config/frontend.cmd'

echo "==> 3. 前置检查"
ssh $OPT root@$IP '
echo -n "xkb 数据: ";  [ -d /usr/share/X11/xkb ] && echo OK || echo MISSING
echo -n "cage:      "; [ -x /usr/bin/cage ] && echo OK || echo MISSING
echo -n "libmali:   "; [ -f /usr/lib/libmali.so.1 ] && echo OK || echo MISSING
echo -n "drm 节点:  "; ls /dev/dri/ 2>/dev/null | tr "\n" " "; echo
echo -n "mali 节点: "; ls /dev/mali0 2>/dev/null || echo MISSING
'

echo "==> 4. 重启合成器并抓日志"
ssh $OPT root@$IP '
systemctl reset-failed z4os-compositor 2>/dev/null
systemctl restart z4os-compositor
sleep 8
echo "--- 服务状态"
systemctl status z4os-compositor --no-pager -n 30 2>&1 | tail -32
echo "--- 进程"
ps | grep -E "cage|wlhello" | grep -v grep
'

echo "==> 5. 完成。请观察屏幕是否出现彩色渐变窗口。"
