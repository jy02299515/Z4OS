#!/bin/sh
# 在设备上安装/卸载 ROM 卡自动挂载服务
# 用法（设备上）: sh install.sh [install|remove]
set -u

BIN=/usr/bin/z4os-romcard.sh
UNIT=/etc/systemd/system/z4os-romcard.service
BAK=/data/backups/romcard-$(date +%Y%m%d-%H%M)

action=${1:-install}

case "$action" in
install)
    mkdir -p "$BAK"
    [ -f "$UNIT" ] && cp -a "$UNIT" "$BAK/" 2>/dev/null
    cp -a /etc/fstab "$BAK/fstab" 2>/dev/null

    cp -f ./z4os-romcard.sh "$BIN" || { echo "!! 拷贝脚本失败"; exit 1; }
    chmod 755 "$BIN"
    cp -f ./z4os-romcard.service "$UNIT" || { echo "!! 拷贝 unit 失败"; exit 1; }

    systemctl daemon-reload
    systemctl enable z4os-romcard.service >/dev/null 2>&1
    systemctl restart z4os-romcard.service
    sleep 1
    systemctl is-active z4os-romcard.service
    echo "  备份: $BAK"
    ;;
remove)
    systemctl disable z4os-romcard.service >/dev/null 2>&1
    systemctl stop z4os-romcard.service >/dev/null 2>&1
    rm -f "$UNIT" "$BIN"
    systemctl daemon-reload
    echo "  已移除（fstab 未改动）"
    ;;
*)
    echo "用法: $0 [install|remove]" >&2; exit 2 ;;
esac
