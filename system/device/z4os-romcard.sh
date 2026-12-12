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
#        SAVES <- 卡/SAVES、卡/saves（都没有则尝试创建，失败就留空）
#        STATES<- 卡/STATES、卡/states（同上）
#   3) 这样前端只认 /media/roms/ROM，三种卡都能直接用；EE 的根布局也不会
#      因为 "ROM 指向自己" 而递归（ROM 是 bind，不在卡根里出现同名目录）。
set -u

ROM_MNT=/media/roms
STAGE=/run/z4os/romcard
INFO=/run/z4os/romcard.info
LABELS="Z4OS-ROM STORAGE ROMSTORAGE EEROMS EASYROMS ROMS SHARE"

log() { echo "z4os-romcard: $*"; }

mounted() { awk -v d="$1" '$1==d {f=1} END {exit !f}' /proc/mounts 2>/dev/null; }

# 系统分区（绝不能当 ROM 卡）
is_system_dev() {
    for m in / /boot /data /apps; do
        d=$(awk -v m="$m" '$2==m {print $1}' /proc/mounts 2>/dev/null | head -1)
        [ "$d" = "$1" ] && return 0
    done
    return 1
}

# busybox blkid 不支持 -t/-s/-o 的组合，统一解析 blkid 全量输出
blkinfo() { blkid 2>/dev/null | awk -v d="$1:" '$1==d'; }
fstype_of() { blkinfo "$1" | sed -n 's/.*TYPE="\([^"]*\)".*/\1/p'; }
label_of()  { blkinfo "$1" | sed -n 's/.*LABEL="\([^"]*\)".*/\1/p'; }
devs_by_label() { blkid 2>/dev/null | awk -v l="LABEL=\"$1\"" 'index($0,l){sub(":.*",""); print $1}'; }

# 有系统目录的根（EE 布局判定）
has_sys_dirs() {
    for s in gba gb gbc nes snes sfc n64 nds 3ds psx ps2 psp dc dreamcast saturn ss wii \
             md megadrive genesis mame fbneo fba arcade ports port atari2600 pce ngp ws; do
        [ -d "$1/$s" ] && return 0
    done
    return 1
}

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
        fs=$(fstype_of "$dev"); [ -n "$fs" ] || continue
        case "$fs" in ext2|ext3|ext4|exfat|vfat|ntfs|btrfs) ;; *) continue ;; esac
        mkdir -p /tmp/z4probe
        if mount -o ro "$dev" /tmp/z4probe 2>/dev/null; then
            ok=0
            [ -d /tmp/z4probe/ROM ] && ok=1
            [ -d /tmp/z4probe/roms ] && ok=1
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
            write_info "$d" "$(label_of "$d")" "premounted"
            return 0
        fi
        # 已挂载但布局不是我们的（外卡被手动挂上）：先 bind 到 STAGE，再用 tmpfs 重合成
        log "/media/roms 已挂载但缺少 ROM，清理后重合成"
        do_umount >/dev/null 2>&1
        dev=""
    fi
    if [ "${dev:-}" != "premounted" ]; then
        [ -n "$dev" ] || dev=$(find_card) || { log "未找到 ROM 卡（标签/内容探测均失败）"; return 1; }
        log "选卡: $dev  fs=$(fstype_of "$dev")  label=$(label_of "$dev")"
        mkdir -p "$STAGE" "$ROM_MNT"
        mount -t auto -o "$(mount_opts "$(fstype_of "$dev")")" "$dev" "$STAGE" || {
            log "挂载 $dev 到 $STAGE 失败"; return 1; }
    fi

    # 合成层：/media/roms 放 tmpfs，再把卡里的目录 bind 进来
    mount -t tmpfs -o mode=0755,size=2m tmpfs "$ROM_MNT" || {
        log "tmpfs 挂载失败"; umount "$STAGE"; return 1; }
    mkdir -p "$ROM_MNT/ROM" "$ROM_MNT/BIOS" "$ROM_MNT/SAVES" "$ROM_MNT/STATES"

    # 1) ROM 本体
    layout="z4os"
    if [ -d "$STAGE/ROM" ] && [ -n "$(ls -A "$STAGE/ROM" 2>/dev/null)" ]; then
        bind_into "$STAGE" "$ROM_MNT/ROM"                # 我们的卡
    elif [ -d "$STAGE/roms" ] && [ -n "$(ls -A "$STAGE/roms" 2>/dev/null)" ]; then
        layout="rocknix"
        bind_into "$STAGE/roms" "$ROM_MNT/ROM"           # ROCKNIX：roms/<sys>
    elif has_sys_dirs "$STAGE"; then
        layout="ee"
        bind_into "$STAGE" "$ROM_MNT/ROM"                # EmuELEC：<sys> 直接在根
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

    write_info "$dev" "$(label_of "$dev")" "$layout"
    log "就绪: layout=$layout  ROM=$(ls "$ROM_MNT/ROM" 2>/dev/null | wc -l) 个目录"
}

# 找一个可写的存档目录并 bind 到 /media/roms/<NAME>：
#   卡上已有（SAVES 或 saves）→ 用它
#   卡可写 → 在卡根建 saves/states
#   都失败 → 回退 /data/roms-saves/<label>（避免落在 tmpfs 重启丢档）
bind_rw_dir() {
    name=$1; lower=$2
    for c in "$STAGE/$name" "$STAGE/$lower"; do
        [ -d "$c" ] && { bind_into "$c" "$ROM_MNT/$name"; return; }
    done
    if mkdir -p "$STAGE/$lower" 2>/dev/null; then
        bind_into "$STAGE/$lower" "$ROM_MNT/$name"; return
    fi
    fb="/data/roms-$(echo "$name" | tr 'A-Z' 'a-z')/$(label_of "$dev")"
    mkdir -p "$fb" 2>/dev/null && bind_into "$fb" "$ROM_MNT/$name"
}

bind_into() {
    src=$1; dst=$2
    mkdir -p "$dst"
    mount --bind "$src" "$dst" || log "bind 失败: $src -> $dst"
}

write_info() {
    mkdir -p /run/z4os
    cat > "$INFO" <<EOF
DEV=$1
LABEL=$2
LAYOUT=$3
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
