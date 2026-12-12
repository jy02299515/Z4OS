#!/bin/sh
# z4wifi —— WiFi 统一接口（前端只调这个，不碰任何配置文件）
#
#   z4wifi status                    当前状态
#   z4wifi scan                      扫描：SSID|信号|wpa|open
#   echo 密码 | z4wifi connect <SSID>  连接（密码走 stdin）
#   z4wifi apply                     用已保存凭据重连（开机/自愈；已连上则不动）
#   z4wifi off | on
#
# 返回码：0=成功（已连上目标 SSID 且有 IP），非 0=失败
#
# 2026-12-06 修订（前端实测报的 3 个 BUG）：
#   1. 镜像里没有 pkill/pgrep → 改用 pidof + kill，并清控制 socket
#   2. is_connected 之前不校验 SSID → 会"假成功"，现在必须匹配目标 SSID
#   3. do_apply 没有解析 SSID/PSK 就调 gen_wpa → set -u 报错
set -u

DATA_CONF=/data/config/wpa.conf
BOOT_CONF=/boot/wpa.conf
BAK=$DATA_CONF.bak
IFACE=wlan0
VERIFY_SEC=${VERIFY_SEC:-15}
LOG=/data/logs/wifi.log
# 开关持久化：存在此文件表示用户主动关闭了 WiFi（重启后仍保持关闭）
DISABLED_FLAG=/data/config/wifi.disabled

log() {
    mkdir -p /data/logs 2>/dev/null
    echo "$(date '+%Y-%m-%dT%H:%M:%S%z') $*" >> "$LOG" 2>/dev/null
}

# wpa_cli 输出的 SSID 是 \xNN 转义（中文），解码成 UTF-8
unescape() { printf '%b' "$1"; }

conf_ssid() { sed -n 's/^SSID=//p' "$1" 2>/dev/null | head -1 | tr -d '\r'; }
conf_psk()  { sed -n 's/^PSK=//p'  "$1" 2>/dev/null | head -1 | tr -d '\r'; }

# 选凭据来源：/data 优先，其次 /boot
pick_conf() {
    for c in "$DATA_CONF" "$BOOT_CONF"; do
        [ -f "$c" ] || continue
        [ -n "$(conf_ssid "$c")" ] && { echo "$c"; return 0; }
    done
    return 1
}

write_conf() {   # $1=ssid $2=psk
    mkdir -p /data/config 2>/dev/null
    [ -f "$DATA_CONF" ] && cp -f "$DATA_CONF" "$BAK" 2>/dev/null
    (
        umask 077
        TMP=$DATA_CONF.tmp
        { echo "SSID=$1"; echo "PSK=$2"; } > "$TMP" || exit 1
        mv -f "$TMP" "$DATA_CONF" || exit 1
    )
}

gen_wpa() {   # 依赖全局 SSID / PSK
    {
        echo "ctrl_interface=/run/wpa_supplicant"
        echo "update_config=1"
        echo "network={"
        echo "    ssid=\"$SSID\""
        [ -n "${PSK:-}" ] && echo "    psk=\"$PSK\""
        echo "}"
    } > /tmp/wpa.conf
    chmod 600 /tmp/wpa.conf 2>/dev/null
}

# 停 supplicant：优先停独立单元；再兜底杀游离实例（镜像里没有 pkill/pgrep）
supplicant_stop() {
    systemctl stop z4os-wpa.service 2>/dev/null
    pids=$(pidof wpa_supplicant 2>/dev/null)
    [ -n "$pids" ] && kill -TERM $pids 2>/dev/null
    i=0
    while [ -n "$(pidof wpa_supplicant 2>/dev/null)" ] && [ "$i" -lt 6 ]; do
        sleep 1; i=$((i + 1))
    done
    pids=$(pidof wpa_supplicant 2>/dev/null)
    [ -n "$pids" ] && kill -KILL $pids 2>/dev/null
    rm -f "/run/wpa_supplicant/$IFACE" 2>/dev/null
    sleep 1
}

supplicant_up() {
    supplicant_stop
    ip link set "$IFACE" down 2>/dev/null
    sleep 1
    ip link set "$IFACE" up 2>/dev/null
    sleep 1
    iw dev "$IFACE" set power_save off 2>/dev/null
    mkdir -p /run/wpa_supplicant
    # 交给独立单元启动：它的 cgroup 不随前端重启/临时单元清理而消失
    systemctl reset-failed z4os-wpa.service 2>/dev/null
    if ! systemctl start z4os-wpa.service 2>/dev/null; then
        # 单元不可用（比如老镜像）时退回直接拉起
        wpa_supplicant -B -i "$IFACE" -c /tmp/wpa.conf -f /tmp/wpa.log >/dev/null 2>&1
    fi
    # 等控制接口就绪（最多 5 秒）
    i=0
    while [ "$i" -lt 5 ]; do
        wpa_cli -i "$IFACE" status >/dev/null 2>&1 && return 0
        sleep 1; i=$((i + 1))
    done
    log "supplicant control interface not ready"
    return 1
}

dhcp_try() {
    i=0
    while [ "$i" -lt 3 ]; do
        udhcpc -i "$IFACE" -b -q -t 6 -T 3 -s /usr/share/udhcpc/default.script >/dev/null 2>&1
        ip -4 addr show "$IFACE" 2>/dev/null | grep -q "inet " && return 0
        i=$((i + 1)); sleep 2
    done
    return 1
}

cur_ssid() {
    s=$(wpa_cli -i "$IFACE" status 2>/dev/null | sed -n 's/^ssid=//p' | head -1)
    unescape "$s"
}

# $1 = 期望 SSID（可省略）；必须"状态 COMPLETED + 有 IP + SSID 匹配"
is_connected() {
    st=$(wpa_cli -i "$IFACE" status 2>/dev/null | sed -n 's/^wpa_state=//p')
    [ "$st" = "COMPLETED" ] || return 1
    ip -4 addr show "$IFACE" 2>/dev/null | grep -q "inet " || return 1
    [ -n "${1:-}" ] || return 0
    [ "$(cur_ssid)" = "$1" ]
}

wait_connected() {   # $1=期望 SSID $2=秒
    i=0
    while [ "$i" -lt "$2" ]; do
        sleep 1
        is_connected "$1" && return 0
        i=$((i + 1))
    done
    return 1
}

wifi_is_disabled() { [ -f "$DISABLED_FLAG" ]; }

do_apply() {
    if wifi_is_disabled; then
        log "apply skipped (wifi disabled by user)"
        echo "WiFi 已被关闭（/data/config/wifi.disabled）" >&2
        return 1
    fi
    src=$(pick_conf) || { echo "错误：没有可用凭据（$DATA_CONF / $BOOT_CONF）" >&2; log "apply no-cred"; return 1; }
    SSID=$(conf_ssid "$src")
    PSK=$(conf_psk "$src")
    [ -n "$SSID" ] || { echo "错误：$src 里没有 SSID" >&2; return 1; }

    # 幂等：已经连着目标 SSID 且有 IP → 直接成功，不重启 supplicant。
    # 前端自愈若周期性调 apply，也不会再造成周期性断线（2026-12-06 实测问题）。
    if is_connected "$SSID"; then
        log "apply noop ssid=$SSID (already connected)"
        return 0
    fi

    gen_wpa
    supplicant_up || { log "apply supplicant-fail"; return 1; }
    if dhcp_try && wait_connected "$SSID" 25; then
        log "apply ok source=$src ssid=$SSID"
        return 0
    fi
    log "apply failed source=$src ssid=$SSID"
    return 1
}

do_connect() {
    ssid=$1
    psk=$(head -1)
    if [ -z "$ssid" ]; then
        echo "用法: echo 密码 | z4wifi connect <SSID>（开放网络: echo | z4wifi connect <SSID>）" >&2
        return 2
    fi
    if wifi_is_disabled; then
        log "connect refused (wifi disabled)"
        echo "WiFi 已关闭，请先打开开关（z4wifi on）" >&2
        return 1
    fi
    log "connect request ssid=$ssid psk_len=${#psk}"

    # 幂等：已连上同一 SSID 且密码没变 → 直接返回，不折腾 supplicant
    if [ -f "$DATA_CONF" ] && [ "$(conf_ssid "$DATA_CONF")" = "$ssid" ] \
       && [ "$(conf_psk "$DATA_CONF")" = "$psk" ] && is_connected "$ssid"; then
        echo "已连接: $ssid"
        log "connect noop ssid=$ssid"
        return 0
    fi

    write_conf "$ssid" "$psk" || { echo "错误：写配置失败" >&2; return 1; }
    SSID=$ssid; PSK=$psk
    gen_wpa
    supplicant_up || { echo "错误：wpa_supplicant 启动失败" >&2; }
    dhcp_try >/dev/null 2>&1

    if wait_connected "$ssid" "$VERIFY_SEC"; then
        log "connect ok ssid=$ssid"
        echo "已连接: $ssid"
        return 0
    fi

    # 失败：回滚到备份（若有），并尝试重连旧网络
    log "connect failed ssid=$ssid -> rollback"
    echo "连接失败：${VERIFY_SEC}s 内未连上 $ssid" >&2
    if [ -f "$BAK" ]; then
        mv -f "$BAK" "$DATA_CONF"
        if do_apply >/dev/null 2>&1; then
            echo "已回滚到: $(cur_ssid)" >&2
        fi
    fi
    return 1
}

do_status() {
    if [ ! -e "/sys/class/net/$IFACE" ]; then echo "状态: 无 $IFACE"; return 1; fi
    up=$(ip link show "$IFACE" 2>/dev/null | head -1 | grep -q "UP" && echo yes || echo no)
    ip4=$(ip -4 addr show "$IFACE" 2>/dev/null | sed -n 's/.*inet \([0-9.]*\)\/.*/\1/p' | head -1)
    st=$(wpa_cli -i "$IFACE" status 2>/dev/null | sed -n 's/^wpa_state=//p' | head -1)
    sig=$(iw dev "$IFACE" link 2>/dev/null | sed -n 's/.*signal: \(-\?[0-9]*\) dBm.*/\1/p' | head -1)
    echo "interface : $IFACE (up=$up)"
    echo "ssid      : $(cur_ssid)"
    echo "state     : ${st:-<未知>}"
    echo "ip        : ${ip4:-<无>}"
    echo "signal    : ${sig:-?} dBm"
    if wifi_is_disabled; then echo "开关      : 关（重启后保持）"; else echo "开关      : 开"; fi
    src=$(pick_conf 2>/dev/null) && echo "凭据来源  : $src"
}

do_scan() {
    ip link set "$IFACE" up 2>/dev/null
    # 注意：扫描是只读操作，**不能**顺手重连（早期版本会调 do_apply，
    # 造成"打开网络页就断网一次"，2026-12-06 修）
    wpa_cli -i "$IFACE" scan >/dev/null 2>&1
    sleep 4
    out=$(wpa_cli -i "$IFACE" scan_results 2>/dev/null | tail -n +2)
    if [ -n "$out" ]; then
        echo "$out" | awk -F'\t' '$5 != "" {printf "%s|%s|%s\n", $5, $3, ($4 ~ /WPA|RSN/ ? "wpa" : "open")}' | \
            while IFS="|" read -r a b c; do printf "%s|%s|%s\n" "$(unescape "$a")" "$b" "$c"; done
    else
        iw dev "$IFACE" scan 2>/dev/null | awk '
            /signal:/ {sig=$2}
            /RSN:|WPA:/ {enc="wpa"}
            /SSID:/ {sub(/^[ \t]*SSID:[ \t]*/, ""); if ($0 != "") printf "%s|%s|%s\n", $0, sig, enc; enc="open"}
        '
    fi
}

case "${1:-status}" in
    status)  do_status ;;
    scan)    do_scan ;;
    connect) do_connect "${2:-}" ;;
    apply)   do_apply ;;
    off)
        mkdir -p /data/config 2>/dev/null
        : > "$DISABLED_FLAG" 2>/dev/null
        supplicant_stop
        ip link set "$IFACE" down 2>/dev/null
        log "wifi off (persistent)"
        echo "WiFi 已关闭（重启后保持关闭；z4wifi on 恢复）"
        ;;
    on)
        rm -f "$DISABLED_FLAG" 2>/dev/null
        log "wifi on"
        do_apply
        ;;
    *) echo "用法: z4wifi status|scan|connect <SSID>|apply|off|on" >&2; exit 2 ;;
esac
