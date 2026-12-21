#!/usr/bin/env bash
# 备份设备上的 /apps 与 /data/config，防止重刷镜像时丢失
#
# 为什么需要：2026-11-26 为救 z砖整盘重刷镜像，p3(/apps)/p4(/data) 被格式化，
# 前端二进制、核心、模拟器全丢（ROM 在 TF2，未受影响）。
#
# 分层（2026-11-27 修订）：
#   默认 = **轻备份**：/apps/frontend、/apps/tools、/apps/assets、/data/config
#          （真正不可再生的东西，通常 < 2MB，几秒完成）
#   --full = 连 /apps/cores、/apps/emulators 一起（~130MB，WiFi 慢时会很久）
#
# 用法:
#   bash build/74-backup-apps.sh                 # 轻备份 → G:/out/backups/
#   bash build/74-backup-apps.sh --full          # 全量
#   bash build/74-backup-apps.sh --restore [文件] # 恢复（默认最新）
#   bash build/74-backup-apps.sh --push 包.tar.gz # 把本地包推到设备
#
# 注意：设备是 busybox —— tar 不支持 -z、没有 stat。所以远端裸 tar + 本地 gzip，
#       大小校验用 wc -c。
set -uo pipefail

IP="${1:-192.168.31.156}"
KEY="$HOME/z4os/out/ssh/z4os_key"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
SSH="ssh $OPT root@$IP"

# 备份落 PC（G:）——设备 /data 与系统同卡，卡坏就一起没
OUT="$HOME/z4os/out/backup"
PC_BACKUP="/mnt/g/DSH工作区/Z4OS/out/backups"
[ -d "$(dirname "$PC_BACKUP")" ] && OUT="$PC_BACKUP"
mkdir -p "$OUT"

LIGHT_PATHS="apps/frontend apps/tools apps/assets data/config"
FULL_PATHS="apps data/config"

usage() { sed -n '2,20p' "$0"; exit 1; }

$SSH 'echo ok' >/dev/null 2>&1 || { echo "!! 连不上 $IP" >&2; exit 1; }

case "${1:-}" in
  --help|-h) usage ;;
esac

if [ "${1:-}" = "--push" ]; then
    PKG="${2:-}"
    [ -f "$PKG" ] || { echo "用法: bash build/74-backup-apps.sh --push <tar.gz>" >&2; exit 1; }
    echo "==> 推 $PKG 到设备并解包到 /"
    gunzip -c "$PKG" | $SSH 'tar xf - -C /'
    $SSH 'systemctl restart z4os-frontend 2>/dev/null || true'
    echo "完成。"
    exit 0
fi

if [ "${1:-}" = "--restore" ]; then
    PKG="${2:-}"
    [ -n "$PKG" ] || PKG=$(ls -1t "$OUT"/apps-*.tar.gz 2>/dev/null | head -1)
    [ -n "$PKG" ] && [ -f "$PKG" ] || { echo "没有备份可恢复（$OUT/apps-*.tar.gz）" >&2; exit 1; }
    echo "==> 恢复 $PKG 到设备"
    gunzip -c "$PKG" | $SSH 'tar xf - -C /'
    $SSH 'systemctl restart z4os-frontend 2>/dev/null || true'
    echo "完成。"
    exit 0
fi

MODE="light"
PATHS="$LIGHT_PATHS"
if [ "${1:-}" = "--full" ]; then MODE="full"; PATHS="$FULL_PATHS"; fi

TS=$(date +%Y%m%d-%H%M)
FILE="$OUT/apps-${MODE}-$TS.tar.gz"

echo "==> 备份（$MODE）：$PATHS"
echo "    设备端先看大小："
$SSH "du -sh -c $PATHS 2>/dev/null | tail -1" | sed 's/^/      /'

# 远端裸 tar（busybox 无 -z）→ 本地 gzip
$SSH "tar cf - -C / $PATHS" 2>/dev/null | gzip -6 > "$FILE"

SZ=$(wc -c < "$FILE")
echo "    $FILE  ($((SZ/1024)) KB)"

if [ "$SZ" -lt 2000 ]; then
    echo "!! 备份异常小（$SZ 字节），可能失败" >&2
    exit 1
fi

echo "==> 内容预览"
tar tzf "$FILE" 2>/dev/null | head -10
echo "    共 $(tar tzf "$FILE" 2>/dev/null | wc -l) 个条目"
echo
echo "恢复： bash build/74-backup-apps.sh --restore"
