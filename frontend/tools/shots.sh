#!/bin/sh
# 设备截图矩阵（纯 POSIX；用 cat 拉图，不依赖 scp/rsync/timeout）
# 用法: HOST=root@IP KEY=/path/key sh tools/shots.sh baseline
set -u
HOST=${Z4OS_HOST:-${HOST:?请设置 Z4OS_HOST=root@<设备IP>}}
KEY=${Z4OS_KEY:-${KEY:-$HOME/.ssh/id_ed25519}}
BINDIR=${BINDIR:-/apps/frontend}
BIN=${BIN:-z4os-ui}
OUT=${1:-baseline}
SSH="ssh -i $KEY -o BatchMode=yes -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10 -o ServerAliveInterval=5"

mkdir -p "$OUT"

# ---- 1. 停前端 + 备份 /data/config ----
$SSH "$HOST" 'systemctl stop z4os-frontend 2>/dev/null; sleep 2; rm -rf /data/config.shotbak; cp -a /data/config /data/config.shotbak' || exit 1
restore() {
  $SSH "$HOST" 'rm -rf /data/config; mv /data/config.shotbak /data/config; systemctl start z4os-frontend 2>/dev/null'
}
trap 'restore' EXIT INT TERM

# ---- 2. 固定 profile（消除 /data 污染）----
for f in settings.json recent.txt favorites.txt session.json; do
  [ -f "tools/profile/$f" ] || continue
  $SSH "$HOST" "cat > /data/config/$f" < "tools/profile/$f"
done
# 清掉可能存在的 ztest 配置，保证默认值
$SSH "$HOST" 'rm -f /data/config/emulators/ztest.json'

# ---- 3. 热一次封面缓存（首解慢，避免超时）----
$SSH "$HOST" "cd $BINDIR && env XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/g29p1 Z4OS_WARM_COVERS=1 ./$BIN >/tmp/warm.log 2>&1 & WP=\$!; sleep 25; kill \$WP 2>/dev/null" >/dev/null 2>&1 || true

# ---- 4. 拍照 ----
ssh_alive() {
    $SSH "$HOST" "true" >/dev/null 2>&1
}

shot() {
  n=$1; shift
  try=0
  while [ $try -lt 4 ]; do
    try=$((try+1))
    if ! ssh_alive; then sleep 3; continue; fi
    $SSH "$HOST" "cd $BINDIR && env XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/g29p1 $* Z4OS_SHOT=/tmp/$n.png Z4OS_SHOT_EXIT=1 ./$BIN >/tmp/$n.log 2>&1"
    $SSH "$HOST" "cat /tmp/$n.png" > "$OUT/$n.png" 2>/dev/null
    if [ -s "$OUT/$n.png" ] && python3 -c "from PIL import Image; im = Image.open('$OUT/$n.png'); im.load()" 2>/dev/null; then
      break
    fi
    echo "    重拉 ${n}.png（第 $try 次）..."
  done
  $SSH "$HOST" "cat /tmp/$n.log" > "$OUT/$n.log" 2>/dev/null
  printf "  %-14s %8s 字节\n" "$n" "$(wc -c < "$OUT/$n.png" 2>/dev/null || echo 0)"
}

# A 级（静态，像素门禁 0）
shot about        Z4OS_TAB=4 Z4OS_ABOUT=1
shot dirs         Z4OS_TAB=4 Z4OS_DIRS=1
shot osk          Z4OS_TAB=4 Z4OS_OSK=1
shot osk_shift    Z4OS_TAB=4 Z4OS_OSK_SHIFT=1
shot inputtest    Z4OS_TAB=4 Z4OS_INPUTTEST=1
shot core_ztest   Z4OS_TAB=3 Z4OS_CORE=ztest
shot coreview_ztest Z4OS_TAB=3 Z4OS_CORE=ztest Z4OS_COREVIEW=1

# B 级（用固定 profile 后确定，容差 0.05%）
shot settings     Z4OS_TAB=0 Z4OS_OVERLAY=1
shot setlock_0    Z4OS_TAB=0 Z4OS_SETLOCK=0
shot setlock_5    Z4OS_TAB=0 Z4OS_SETLOCK=5
shot tab0         Z4OS_TAB=0
shot tab1         Z4OS_TAB=1

# C 级（存档不判定）
shot tab2         Z4OS_TAB=2
shot tab3         Z4OS_TAB=3
shot tab4         Z4OS_TAB=4
shot power        Z4OS_TAB=0 Z4OS_POWER=1
shot sysinfo      Z4OS_TAB=0 Z4OS_SYSINFO=1
shot net          Z4OS_TAB=0 Z4OS_NET=1
shot toast        Z4OS_TAB=0 Z4OS_TOAST=hello
shot wifi         Z4OS_TAB=0 Z4OS_WIFI=1

echo "  完成 → $OUT/"
