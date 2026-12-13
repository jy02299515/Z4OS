#!/bin/sh
# z4os-format-romcard —— 把 TF2 卡格式化成 Z4OS 的 ROM 卡（exFAT + LABEL=Z4OS-ROM）
#
# 为什么需要它：
#   系统按 /etc/fstab 的 `LABEL=Z4OS-ROM /media/roms exfat` 挂载 ROM 卡。
#   标签不对（或没格式化）就不会挂上，前端看到 rom_mounted:false。
#
# 用法:
#   z4os-format-romcard                    # 列出候选卡（不动作）
#   z4os-format-romcard -y /dev/mmcblk2    # 真的格式化（会抹掉整张卡！）
#
# 安全（本机拓扑：mmcblk0=板载 eMMC，mmcblk1=TF 启动盘，mmcblk2=TF2 ROM 卡）：
#   - 拒绝系统运行盘 / boot 盘
#   - 拒绝 mmcblk0（板载 eMMC，永远不可格）
#   - 拒绝任何"有分区正挂着"的设备
#   - 必须显式给设备名 + -y

set -u

ROOTDEV=$(awk '$2 == "/" { print $1 }' /proc/mounts 2>/dev/null | head -1)
ROOTBASE=$(echo "$ROOTDEV" | sed 's/p\?[0-9]*$//')
BOOTDEV=$(awk '$2 == "/boot" { print $1 }' /proc/mounts 2>/dev/null | head -1)
BOOTBASE=$(echo "$BOOTDEV" | sed 's/p\?[0-9]*$//')

echo "系统运行盘: ${ROOTBASE:-?}   boot: ${BOOTBASE:-?}"
echo "本机约定: mmcblk0=板载 eMMC（不可格）  mmcblk1=TF 启动盘  mmcblk2/TF2=ROM 卡"

list_cards() {
    echo "候选存储设备："
    for d in /dev/mmcblk0 /dev/mmcblk1 /dev/mmcblk2 /dev/mmcblk3 /dev/sda /dev/sdb; do
        [ -b "$d" ] || continue
        sz=$(cat "/sys/block/$(basename "$d")/size" 2>/dev/null || echo 0)
        [ "$sz" -gt 0 ] 2>/dev/null || continue
        tag=""
        [ "$d" = "$ROOTBASE" ] && tag="  ← 系统运行盘（禁止）"
        [ "$d" = "$BOOTBASE" ] && tag="  ← 系统 boot（禁止）"
        [ "$d" = "/dev/mmcblk0" ] && tag="$tag  ← 板载 eMMC（禁止）"
        printf "  %-16s %6s MiB%s\n" "$d" "$((sz / 2048))" "$tag"
        for p in "${d}"p*; do
            [ -b "$p" ] || continue
            lbl=$(blkid -s LABEL -o value "$p" 2>/dev/null)
            fs=$(blkid -s TYPE -o value "$p" 2>/dev/null)
            printf "      %-14s %s %s\n" "$p" "${fs:-?}" "${lbl:-}"
        done
    done
}

if [ "${1:-}" != "-y" ]; then
    list_cards
    echo
    echo "格式化（会抹掉整张卡）："
    echo "  z4os-format-romcard -y /dev/mmcblk2"
    exit 0
fi

DEV="${2:-}"
[ -n "$DEV" ] || { echo "!! 用法: z4os-format-romcard -y /dev/mmcblkX"; exit 2; }
[ -b "$DEV" ] || { echo "!! 不是块设备: $DEV"; exit 2; }

BASE=$(echo "$DEV" | sed 's/p\?[0-9]*$//')

if [ "$BASE" = "$ROOTBASE" ] || [ "$BASE" = "$BOOTBASE" ]; then
    echo "!! $DEV 是系统所在设备，拒绝格式化" >&2
    exit 1
fi
if [ "$BASE" = "/dev/mmcblk0" ]; then
    echo "!! $DEV 是板载 eMMC，拒绝格式化" >&2
    exit 1
fi
if awk -v d="$BASE" '$1 ~ "^" d { found = 1 } END { exit !found }' /proc/mounts; then
    echo "!! $DEV 上有已挂载的分区，先卸载再格：" >&2
    awk -v d="$BASE" '$1 ~ "^" d { print "   " $1 " -> " $2 }' /proc/mounts >&2
    exit 1
fi

echo "即将格式化 $DEV 为 exFAT（LABEL=Z4OS-ROM），5 秒后开始，Ctrl-C 取消…"
sleep 5

command -v mkfs.exfat >/dev/null 2>&1 || { echo "!! 缺 mkfs.exfat（exfatprogs）"; exit 1; }
mkfs.exfat -n Z4OS-ROM "$DEV" || { echo "!! 格式化失败"; exit 1; }

mkdir -p /media/roms
mount -t exfat "$DEV" /media/roms 2>/dev/null || { echo "!! 挂载失败"; exit 1; }
mkdir -p /media/roms/ROM /media/roms/BIOS /media/roms/SAVES /media/roms/STATES /media/roms/MEDIA
cat > /media/roms/README.txt <<'EOF'
Z4OS ROM 卡（exFAT）
  ROM/     游戏，按系统分目录（fc/ sfc/ md/ gba/ psx/ psp/ n64/ dc/ nds/ …）
  BIOS/    模拟器固件（PS1/PSP/DC 需要）
  SAVES/   存档（跟卡走，换机器不丢）
  STATES/  即时存档
  MEDIA/   封面/截图原图
注意：卡请在开机前插好；系统不支持运行中热插拔。
EOF
sync
umount /media/roms 2>/dev/null

echo "✓ 完成：$DEV 已格式化为 exFAT（LABEL=Z4OS-ROM），目录已建好"
echo "  关机插卡再开机，系统会挂到 /media/roms"
