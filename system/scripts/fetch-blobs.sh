#!/bin/sh
# fetch-blobs.sh —— 取得启动所需的专有二进制（不入仓库）
#
# 为什么需要：
#   RK3562 的 ATF(bl31) / OP-TEE(bl32) / DDR init / Mali 用户态驱动是**闭源**的，
#   不能再分发。仓库只提供本脚本，二进制由使用者从**自己的设备或厂商固件**提取。
#
# 三种来源（任选其一）：
#
#   1) 从设备 Loader 模式读取 uboot 分区（推荐，最常见）
#      $ scripts/fetch-blobs.sh --from-device
#      需要已安装 Rockchip 工具：upgrade_tool 或 rkdeveloptool
#      （设备进入 loader/maskrom 模式，USB 连接 PC）
#
#   2) 从已有的 FIT 镜像提取（uboot.img / u-boot.itb）
#      $ scripts/fetch-blobs.sh --from-fit uboot.img
#      需要 u-boot-tools（提供 dumpimage）
#
#   3) 从厂商 update.img 里手工提取出 uboot 分区后再用 (2)
#      （update.img 的 RKAF 布局随厂商版本变化，脚本不自动解析）
#
# 产出目录：system/blobs/（已被 .gitignore 排除）
#   bl31.elf  optee.bin  uboot.itb  blobs.lock
set -eu

HERE=$(cd "$(dirname "$0")" && pwd)
SYS=$(cd "$HERE/.." && pwd)
OUT="$SYS/blobs"
MODE=""
ARG=""

while [ $# -gt 0 ]; do
    case "$1" in
        --from-device) MODE=device ;;
        --from-fit)    MODE=fit; shift; ARG="${1:-}" ;;
        -h|--help)     sed -n '2,30p' "$0"; exit 0 ;;
        *) echo "未知参数: $1" >&2; exit 2 ;;
    esac
    shift
done

[ -n "$MODE" ] || { sed -n '2,30p' "$0"; exit 2; }
mkdir -p "$OUT"

need() { command -v "$1" >/dev/null 2>&1 || { echo "缺少命令: $1（$2）" >&2; exit 1; }; }

extract_fit() {
    fit=$1
    need dumpimage "apt install u-boot-tools"
    echo "==> 解析 FIT: $fit"
    dumpimage -T flat_dt -l "$fit" | sed 's/^/    /'
    # 子镜像按顺序：1=bl31(ATF) 2=optee 3=u-boot（不同版本可能不同）
    i=0
    for part in $(dumpimage -T flat_dt -l "$fit" | awk '/^ Image [0-9]+ /{print $2}'); do
        i=$((i + 1))
        name=$(dumpimage -T flat_dt -l "$fit" | awk -v n="$part" '$0 ~ "^ Image "n" " {print $4}')
        case "$name" in
            *bl31*|*atf*)  dst="$OUT/bl31.elf" ;;
            *bl32*|*optee*) dst="$OUT/optee.bin" ;;
            *uboot*|*u-boot*) dst="$OUT/u-boot.bin" ;;
            *)             dst="$OUT/part$i.bin" ;;
        esac
        dumpimage -T flat_dt -p "$i" -o "$dst" "$fit" >/dev/null
        echo "    提取 part$i ($name) -> $dst"
    done
    cp -f "$fit" "$OUT/uboot.itb"
}

case "$MODE" in
    fit)
        [ -n "$ARG" ] || { echo "--from-fit 需要 FIT 文件路径" >&2; exit 2; }
        [ -f "$ARG" ] || { echo "文件不存在: $ARG" >&2; exit 1; }
        extract_fit "$ARG"
        ;;
    device)
        echo "==> 从设备读取 uboot 分区（loader 模式）"
        TMP=$(mktemp -d)
        if command -v upgrade_tool >/dev/null 2>&1; then
            # uboot 分区：LBA 0x4000，长度 0x2000 扇区（8MB 区域中的前 4MB）
            upgrade_tool rl 0x4000 0x2000 "$TMP/uboot.img" >/dev/null
        elif command -v rkdeveloptool >/dev/null 2>&1; then
            rkdeveloptool rl 0x4000 0x2000 "$TMP/uboot.img" >/dev/null
        else
            echo "需要 upgrade_tool 或 rkdeveloptool" >&2
            exit 1
        fi
        extract_fit "$TMP/uboot.img"
        rm -rf "$TMP"
        ;;
esac

# 记录来源，便于复现与排查
{
    echo "generated: $(date '+%Y-%m-%d %H:%M:%S')"
    echo "mode: $MODE"
    echo "notes: blobs 来源于使用者自有设备/固件，不随仓库分发"
    ls -l "$OUT" 2>/dev/null | sed 's/^/file: /'
} > "$OUT/blobs.lock"

echo
echo "完成，输出在: $OUT"
echo
echo "还需要 Mali 用户态驱动（libmali），来源二选一："
echo "  a) 从设备拷贝: ssh root@<设备IP> 'ls /usr/lib/libmali*' 后 scp 回来"
echo "  b) 从厂商 rootfs 镜像提取（squashfs/ext4）"
echo "  放到 system/buildroot-external/package/z4os-libmali/files/ 下（该目录已被 .gitignore 排除）"
