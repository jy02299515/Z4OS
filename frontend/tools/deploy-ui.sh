#!/bin/bash
set -u
KEY=${Z4OS_KEY:-$HOME/.ssh/id_ed25519}
HOST=${Z4OS_HOST:?请设置 Z4OS_HOST=root@<设备IP>}
SSH="ssh -i $KEY -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
BIN="/mnt/g/DSH工作区/其他工作区/frontend/build-out/z4os-ui"
$SSH "$HOST" 'systemctl stop z4os-frontend 2>/dev/null; sleep 1; pkill -9 z4os-ui 2>/dev/null' >/dev/null 2>&1
L=$(md5sum "$BIN" | cut -d' ' -f1)
timeout 120 bash -c "cat '$BIN' | $SSH "$HOST" 'cat > /apps/frontend/z4os-ui.new'"
R=$(timeout 30 $SSH "$HOST" 'md5sum /apps/frontend/z4os-ui.new | cut -d" " -f1')
echo "  md5 $L vs $R"
if [ "$L" = "$R" ]; then
  timeout 60 $SSH "$HOST" 'chmod +x /apps/frontend/z4os-ui.new && mv -f /apps/frontend/z4os-ui.new /apps/frontend/z4os-ui && sync && systemctl start z4os-frontend'
  echo "  已切换"
fi
