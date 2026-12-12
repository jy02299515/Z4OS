#!/bin/bash
# 部署前端到设备：先停服务 → 上传 → 校验 md5 → 替换 → 启动
# 用法：Z4OS_HOST=root@192.168.1.100 Z4OS_KEY=~/.ssh/id_ed25519 ./tools/deploy-ui.sh [二进制]
set -u
HOST=${Z4OS_HOST:?请设置 Z4OS_HOST=root@<设备IP>}
KEY=${Z4OS_KEY:-$HOME/.ssh/id_ed25519}
BIN=${1:-build-dev/z4os-ui}
SSH="ssh -i $KEY -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"

[ -f "$BIN" ] || { echo "找不到二进制: $BIN（先 make dev）"; exit 1; }
$SSH "$HOST" 'systemctl stop z4os-frontend 2>/dev/null; sleep 1; killall z4os-ui 2>/dev/null' >/dev/null 2>&1
L=$(md5sum "$BIN" | cut -d' ' -f1)
cat "$BIN" | $SSH "$HOST" 'cat > /apps/frontend/z4os-ui.new'
R=$($SSH "$HOST" 'md5sum /apps/frontend/z4os-ui.new | cut -d" " -f1')
echo "  md5 $L vs $R"
if [ "$L" = "$R" ]; then
  $SSH "$HOST" 'chmod +x /apps/frontend/z4os-ui.new && mv -f /apps/frontend/z4os-ui.new /apps/frontend/z4os-ui && sync && systemctl start z4os-frontend'
  echo "  已切换"
else
  echo "  传输校验失败"; exit 1
fi
