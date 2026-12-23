#!/bin/sh
# z4os-romcard.sh —— ROM 卡自动挂载（兼容 Z4OS / ROCKNIX / EmuELEC 布局）
#
# 用法:
#   z4os-romcard.sh mount [设备]   挂载（无参数=按标签自动找）
#   z4os-romcard.sh umount         卸载（含合成的 bind 挂载）
#   z4os-romcard.sh status         查看状态
#
# 设计：不往别人的卡里写别名目录。
#   1) 卡先挂到 /run/z4os/romcard（真实内容）
#   2) /media/roms 上放一层 tmpfs，再按布局把卡的对应目录 bind 进来：
#        ROM   <- 卡根（Z4OS/EE）  或  卡/roms（ROCKNIX）
#        BIOS  <- 卡/BIOS、卡/bios、卡/roms/bios
#        SAVES <- 卡/SAVES、卡/saves（都没有则尝试创建，失败回退 /data）
#        STATES<- 卡/STATES、卡/states（同上）
#        ports <- 卡/ports、卡/roms/ports（PortMaster 游戏目录；同样支持兜底）
#   3) 这样前端只认 /media/roms/ROM，三种卡都能直接用；EE 的根布局也不会
#      因为 "ROM 指向自己" 而递归（ROM 是 bind，不在卡根里出现同名目录）。
#
# 状态文件 /run/z4os/romcard.info：DEV / LABEL / LAYOUT / MODE
#   LAYOUT = z4os | rocknix | ee | empty
#   MODE   = overlay（本脚本合成） | premounted（沿用 fstab 的 Z4OS 卡挂载）
set -u

ROM_MNT=/media/roms
STAGE=/run/z4os/romcard
INFO=/run/z4os/romcard.info
LABELS="Z4OS-ROM STORAGE ROMSTORAGE EEROMS EASYROMS ROMS SHARE"

log() { echo "z4os-romcard: $*"; }

# 兼容两种用法：传设备（$1 列）或传挂载点（$2 列）
mounted() { awk -v d="$1" '$1==d || $2==d {f=1} END {exit !f}' /proc/mounts 2>/dev/null; }

# 取分区所属的整盘名：/dev/mmcblk1p2 -> mmcblk1，/dev/sda1 -> sda
disk_of() {
    n=$(basename "$1")
    readlink -f "/sys/class/block/$n" 2>/dev/null | awk -F/ '{print $(NF-1)}'
}

# 系统盘：/、/boot、/apps、/data 所在的整盘（它们的任何分区都不能当 ROM 卡）
SYS_DISKS=""
for _m in / /boot /apps /data; do
    _src=$(awk -v m="$_m" '$2==m {print $1}' /proc/mounts 2>/dev/null | head -1)
    [ -n "$_src" ] && SYS_DISKS="$SYS_DISKS $(disk_of "$_src")"
done

# 系统分区（绝不能当 ROM 卡）
is_system_dev() {
    dev=$1
    # ① 正被用作系统挂载点
    for m in / /boot /data /apps; do
        d=$(awk -v m="$m" '$2==m {print $1}' /proc/mounts 2>/dev/null | head -1)
        [ "$d" = "$dev" ] && return 0
    done
    # ② 与系统分区同一块盘（系统卡上的其它分区也不能当 ROM 卡）
    dk=$(disk_of "$dev")
    for sd in $SYS_DISKS; do
        [ "$dk" = "$sd" ] && return 0
    done
    # ③ eMMC 永远不是 ROM 卡（device/type = MMC；SD/USB 是 SD 或无 type）
    t=$(cat "/sys/block/$dk/device/type" 2>/dev/null)
    [ "$t" = "MMC" ] && return 0
    return 1
}

# busybox blkid 不支持 -t/-s/-o 的组合，统一解析 blkid 全量输出
blkinfo() { blkid 2>/dev/null | awk -v d="$1:" '$1==d'; }
fstype_of() { blkinfo "$1" | sed -n 's/.*TYPE="\([^"]*\)".*/\1/p'; }
label_of()  { blkinfo "$1" | sed -n 's/.*LABEL="\([^"]*\)".*/\1/p'; }
devs_by_label() { blkid 2>/dev/null | awk -v l="LABEL=\"$1\"" 'index($0,l){sub(":.*",""); print $1}'; }

# 系统目录计数（EE 布局判定用）。注意不要含 ports/port —— Z4OS 卡根也有 ports。
count_sys_dirs() {
    n=0
    for s in gba gb gbc gbah gbav gbch nes snes sfc n64 nds 3ds psx ps2 psp dc dreamcast \
             saturn ss wii md megadrive genesis mame fbneo fba arcade daphne atari2600 pce \
             ngp ws ons; do
        [ -d "$1/$s" ] && n=$((n + 1))
    done
    echo "$n"
}
has_sys_dirs() { [ "$(count_sys_dirs "$1")" -ge 2 ]; }

find_card() {
    # 1) 已知标签，按优先级
    for lbl in $LABELS; do
        for dev in $(devs_by_label "$lbl"); do
            is_system_dev "$dev" && continue
            mounted "$dev" && continue
            echo "$dev"; return 0
        done
    done
    # 2) 内容探测：临时只读挂载，看是否有 ROM/ roms/ 或系统目录
    for dev in /dev/mmcblk[0-9]p* /dev/sd[a-z][0-9]*; do
        [ -b "$dev" ] || continue
        is_system_dev "$dev" && continue
        mounted "$dev" && continue
        # 注意：busybox blkid 不输出 TYPE，不能靠它筛文件系统；
        # 直接按 auto → exfat → vfat → ext4 → ntfs 顺序尝试只读挂载
        mkdir -p /tmp/z4probe
        mounted_ok=0
        mount -o ro "$dev" /tmp/z4probe 2>/dev/null && mounted_ok=1
        if [ "$mounted_ok" != 1 ]; then
            for t in exfat vfat ext4 ntfs; do
                mount -t "$t" -o ro "$dev" /tmp/z4probe 2>/dev/null && { mounted_ok=1; break; }
            done
        fi
        if [ "$mounted_ok" = 1 ]; then
            ok=0
            [ -n "$(ls -A /tmp/z4probe/ROM 2>/dev/null)" ] && ok=1
            [ -n "$(ls -A /tmp/z4probe/roms 2>/dev/null)" ] && ok=1
            has_sys_dirs /tmp/z4probe && ok=1
            umount /tmp/z4probe 2>/dev/null
            [ "$ok" = 1 ] && { echo "$dev"; return 0; }
        fi
    done
    return 1
}

mount_opts() {
    fs=$1
    case "$fs" in
        vfat)   echo "rw,noatime,uid=0,gid=0,umask=000,utf8=1" ;;
        exfat)  echo "rw,noatime" ;;
        ntfs)   echo "rw,noatime" ;;
        *)      echo "rw,noatime" ;;
    esac
}

do_mount() {
    dev="${1:-}"
    if mounted "$ROM_MNT"; then
        d=$(awk '$2=="/media/roms" {print $1}' /proc/mounts | head -1)
        if [ -d "$ROM_MNT/ROM" ] && [ -n "$(ls -A "$ROM_MNT/ROM" 2>/dev/null)" ]; then
            # fstab 已经挂了我们的卡（LABEL=Z4OS-ROM），直接沿用
            log "/media/roms 已挂载且 ROM 就绪，沿用现有挂载"
            write_info "$d" "$(label_of "$d")" "z4os" "premounted"
            return 0
        fi
        # 已挂载但布局不是我们的（外卡被手动挂上）：先清理再用 tmpfs 重合成
        log "/media/roms 已挂载但缺少 ROM，清理后重合成"
        do_umount >/dev/null 2>&1
        dev=""
    fi
    if [ -z "$dev" ]; then
        dev=$(find_card) || {
            # 无卡是正常状态：写 empty 状态并成功返回（服务不应 failed）
            log "未找到 ROM 卡（标签/内容探测均失败），按无卡处理"
            write_info "" "" "empty" "none"
            return 0
        }
    fi
    log "选卡: $dev  fs=$(fstype_of "$dev")  label=$(label_of "$dev")"
    mkdir -p "$STAGE" "$ROM_MNT"
    mount -o "$(mount_opts "$(fstype_of "$dev")")" "$dev" "$STAGE" || {
        log "挂载 $dev 到 $STAGE 失败"; return 1; }

    # 合成层：/media/roms 放 tmpfs，再把卡里的目录 bind 进来
    mount -t tmpfs -o mode=0755,size=2m tmpfs "$ROM_MNT" || {
        log "tmpfs 挂载失败"; umount "$STAGE"; return 1; }
    mkdir -p "$ROM_MNT/ROM" "$ROM_MNT/BIOS" "$ROM_MNT/SAVES" "$ROM_MNT/STATES" "$ROM_MNT/ports"

    # 1) ROM 本体
    #    判定顺序（实测修正）：
    #      a) 卡根系统目录 ≥2 个 → EmuELEC/ROCKNIX 根布局（ROM 可能是残留目录，不能只看它）
    #      b) 卡/roms 非空        → ROCKNIX
    #      c) 卡/ROM 非空         → Z4OS（ROM 根 = 卡/ROM）
    nsys=$(count_sys_dirs "$STAGE")
    if [ "$nsys" -ge 2 ]; then
        layout="ee"
        bind_into "$STAGE" "$ROM_MNT/ROM"                # EE：<sys> 直接在卡根
    elif [ -d "$STAGE/roms" ] && [ -n "$(ls -A "$STAGE/roms" 2>/dev/null)" ]; then
        layout="rocknix"
        bind_into "$STAGE/roms" "$ROM_MNT/ROM"           # ROCKNIX：roms/<sys>
    elif [ -d "$STAGE/ROM" ] && [ -n "$(ls -A "$STAGE/ROM" 2>/dev/null)" ]; then
        layout="z4os"
        bind_into "$STAGE/ROM" "$ROM_MNT/ROM"            # Z4OS：ROM/<sys>（绑 ROM 目录本身）
    else
        layout="empty"
        bind_into "$STAGE" "$ROM_MNT/ROM"
    fi

    # 2) BIOS / SAVES / STATES
    for c in "$STAGE/BIOS" "$STAGE/bios" "$STAGE/roms/bios"; do
        [ -d "$c" ] && { bind_into "$c" "$ROM_MNT/BIOS"; break; }
    done
    # 存档/即时存档：优先卡原生目录；没有就尝试在卡上建；再不行回退 /data
    bind_rw_dir SAVES saves
    bind_rw_dir STATES states

    # 3) ports（PortMaster 游戏目录）—— 系统侧补充：不挂进来 PM 会看不到卡上的游戏
    bind_ports

    write_info "$dev" "$(label_of "$dev")" "$layout" "overlay"
    log "就绪: layout=$layout  ROM=$(ls "$ROM_MNT/ROM" 2>/dev/null | wc -l) 个目录"
    # 2026-12-24: 重挂后让 pmbind 再跑（幂等；oneshot 不会自动重跑）
    systemctl try-restart z4os-pmbind.service >/dev/null 2>&1 &
}

# 找一个可写的存档目录并 bind 到 /media/roms/<NAME>：
#   卡上已有（NAME 或小写）→ 用它
#   卡可写 → 在卡根建小写目录
#   都失败 → 回退 /data/roms-<name>/<label>（避免落在 tmpfs 重启丢档）
bind_rw_dir() {
    name=$1; lower=$2
    for c in "$STAGE/$name" "$STAGE/$lower"; do
        [ -d "$c" ] && { bind_into "$c" "$ROM_MNT/$name"; return; }
    done
    # 2026-12-24: 只有 z4os 卡才在卡上建目录；empty/ee/rocknix 等非 z4os 卡不写卡
    # （空卡等前端确认后创建；有内容的他系统卡什么都不动）→ 直接回退 /data
    if [ "$layout" = "z4os" ] && mkdir -p "$STAGE/$lower" 2>/dev/null; then
        bind_into "$STAGE/$lower" "$ROM_MNT/$name"; return
    fi
    fb="/data/roms-$(echo "$name" | tr 'A-Z' 'a-z')/$(label_of "$dev")"
    mkdir -p "$fb" 2>/dev/null && bind_into "$fb" "$ROM_MNT/$name"
}

# ports 目录：Z4OS/EE 在卡根，ROCKNIX 在 roms/ 下；都没有则按布局创建或回退 /data
bind_ports() {
    for c in "$STAGE/ports" "$STAGE/roms/ports"; do
        [ -d "$c" ] && { bind_into "$c" "$ROM_MNT/ports"; return; }
    done
    base="$STAGE"
    [ "$layout" = "rocknix" ] && base="$STAGE/roms"
    if [ "$layout" = "z4os" ] && mkdir -p "$base/ports" 2>/dev/null; then
        bind_into "$base/ports" "$ROM_MNT/ports"; return
    fi
    fb="/data/roms-ports/$(label_of "$dev")"
    mkdir -p "$fb" 2>/dev/null && bind_into "$fb" "$ROM_MNT/ports"
}

bind_into() {
    src=$1; dst=$2
    mkdir -p "$dst"
    mount --bind "$src" "$dst" || log "bind 失败: $src -> $dst"
}

write_info() {   # $1=dev $2=label $3=layout $4=mode
    mkdir -p /run/z4os
    cat > "$INFO" <<EOF
DEV=$1
LABEL=$2
LAYOUT=$3
MODE=$4
EOF
}

do_umount() {
    # 可能有多层叠加（重复 mount），循环清到干净为止；深的先解
    i=0
    while [ $i -lt 6 ]; do
        i=$((i+1))
        mnts=$(awk -v s="$STAGE" '($2 ~ "^/media/roms/") || $2=="/media/roms" || $2==s {print $2}' /proc/mounts | sort -r)
        [ -z "$mnts" ] && break
        for d in $mnts; do
            umount "$d" 2>/dev/null || umount -l "$d" 2>/dev/null
        done
    done
    rm -f "$INFO"
    log "已卸载"
}

do_status() {
    echo "== mounts =="
    grep -E " $STAGE | $ROM_MNT" /proc/mounts | sed 's/^/  /'
    echo "== info =="
    cat "$INFO" 2>/dev/null | sed 's/^/  /' || echo "  (无)"
    echo "== /media/roms =="
    ls "$ROM_MNT" 2>/dev/null | sed 's/^/  /'
    echo "== /media/roms/ROM =="
    ls "$ROM_MNT/ROM" 2>/dev/null | head -20 | sed 's/^/  /'
}

case "${1:-}" in
    mount)  shift; do_mount "${1:-}" ;;
    umount) do_umount ;;
    status) do_status ;;
    *) echo "用法: $0 {mount [dev]|umount|status}" >&2; exit 2 ;;
esac
