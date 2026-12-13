#!/bin/sh
# z4os-bt —— 蓝牙总开关（给前端调用）
#
# 语义：
#   on    = 适配器上电 + 可发现 + 可配对（"我要连新设备"）
#   off   = 适配器断电（彻底关闭）
#   state = 开机状态（持久化到 /data/config/bluetooth）
#   无参数/status = 查看
#
# 设计：蓝牙是 BLE-only 芯片（经典蓝牙不支持），配对 UI 由前端自带 agent。
# 这个脚本只负责"开关 + 可发现/可配对"，不做配对。
set -u

FLAG=/data/config/bluetooth
HCI=hci0
SYS=/sys/class/bluetooth/$HCI

show_field() { bluetoothctl show 2>/dev/null | awk -F': ' "/$1/{print \$2; exit}"; }
powered() { show_field "Powered"; }
disc()    { show_field "Discoverable:"; }
pair_()   { show_field "Pairable:"; }

present() { [ -e "$SYS" ]; }

do_status() {
    if ! present; then
        echo "状态: 未检测到蓝牙适配器"
        return 1
    fi
    echo "适配器: $HCI"
    echo "  供电    : $(powered)"
    echo "  可发现  : $(disc)"
    echo "  可配对  : $(pair_)"
    echo "  已连接  : $(bluetoothctl devices Connected 2>/dev/null | wc -l) 个设备"
    if [ -f "$FLAG" ]; then
        echo "  开机状态: $(cat "$FLAG" 2>/dev/null)"
    else
        echo "  开机状态: 默认（上电、不可发现）"
    fi
}

do_on() {
    mkdir -p /data/config 2>/dev/null
    echo on > "$FLAG" 2>/dev/null
    rfkill unblock bluetooth 2>/dev/null || true
    bluetoothctl power on >/dev/null 2>&1
    bluetoothctl discoverable on >/dev/null 2>&1
    bluetoothctl pairable on >/dev/null 2>&1
    echo "蓝牙已开启：供电=$(powered) 可发现=$(disc) 可配对=$(pair_)"
}

do_off() {
    mkdir -p /data/config 2>/dev/null
    echo off > "$FLAG" 2>/dev/null
    bluetoothctl discoverable off >/dev/null 2>&1
    bluetoothctl pairable off >/dev/null 2>&1
    bluetoothctl power off >/dev/null 2>&1
    echo "蓝牙已关闭（适配器断电）"
}

do_boot() {
    if ! present; then
        echo "z4os-bt: 没有蓝牙适配器，跳过"
        return 0
    fi
    case "$(cat "$FLAG" 2>/dev/null)" in
        on)  do_on ;;
        off) do_off ;;
        *)
            # 默认：上电，但不开可发现/可配对（已配对设备仍可重连）
            rfkill unblock bluetooth 2>/dev/null || true
            bluetoothctl power on >/dev/null 2>&1
            ;;
    esac
}

case "${1:-status}" in
    on)     do_on ;;
    off)    do_off ;;
    status) do_status ;;
    boot)   do_boot ;;
    *) echo "用法: z4os-bt [status|on|off]" >&2; exit 2 ;;
esac
