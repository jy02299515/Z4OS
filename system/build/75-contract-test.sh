#!/usr/bin/env bash
# 契约验收：在设备上逐条跑前端运行时契约，输出可判读的结果
# 用法: bash build/75-contract-test.sh [IP]
set -uo pipefail
IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"

run() { ssh $OPT root@"$IP" "$1" 2>&1; }

echo "===== P0-2 中文字体 ====="
run 'ls -l /usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc 2>&1 | head -2'

echo "===== P1-1 platform.json ====="
run '/usr/bin/z4os-platform.sh; cat /run/z4os/platform.json'

echo "===== P1-2 z4os-status ====="
run '/usr/bin/z4os-status'

echo "===== P1-2 音量 get/set ====="
run 'echo "get: $(/usr/bin/z4os-volume get)"; echo "set 35: $(/usr/bin/z4os-volume set 35)"; echo "get: $(/usr/bin/z4os-volume get)"; amixer -c 0 cget name="DAC Playback Volume" | tail -2'

echo "===== P1-2 亮度 get/set ====="
run 'echo "get: $(/usr/bin/z4os-brightness get)"; echo "set 70: $(/usr/bin/z4os-brightness set 70)"; echo "get: $(/usr/bin/z4os-brightness get)"'

echo "===== P1-2 电源（只测参数校验，不真的关机） ====="
run '/usr/bin/z4os-power 2>&1 | head -2'

echo "===== P0-1 显示栈模式 ====="
run 'cat /data/config/frontend.mode 2>/dev/null || echo "(默认 kmsdrm)"; /usr/bin/z4os-video-mode 2>&1 | head -2'

echo "===== P0-3 前端日志 ====="
run 'ls -l /data/logs/ 2>&1 | head -6; echo "--- frontend.log 尾部"; tail -5 /data/logs/frontend.log 2>/dev/null'

echo "===== P0-4 supervisor 与服务 ====="
run 'systemctl is-active z4os-frontend; systemctl show z4os-frontend -p NRestarts -p ExecMainStatus; journalctl -u z4os-frontend -n 8 --no-pager 2>&1 | tail -9'

echo "===== 退出码 200 语义（用假前端验证） ====="
run 'mkdir -p /data/config; cp -f /data/config/frontend.cmd /tmp/fc.bak 2>/dev/null;
     echo "sh -c \"echo 前端主动让出测试; exit 200\"" > /data/config/frontend.cmd;
     systemctl restart z4os-frontend; sleep 6;
     journalctl -u z4os-frontend -n 12 --no-pager 2>&1 | grep -E "让出|rc=200|启动游戏|正常退出" | tail -5;
     cp -f /tmp/fc.bak /data/config/frontend.cmd 2>/dev/null; systemctl restart z4os-frontend'

echo "===== P1-3 /media/roms 挂载契约 ====="
run 'grep media/roms /etc/fstab; mount | grep roms || echo "  未挂载（nofail 生效，卡不在就正常）"; ls /sys/module/exfat 2>/dev/null && echo "  exfat 模块已加载" || echo "  exfat 未加载（无卡时不加载）"; grep -c exfat /proc/filesystems'
