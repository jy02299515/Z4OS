#!/usr/bin/env bash
# 清理 out/ 里的旧镜像，只保留最新一份基线（以及可选的厂商备份）
#
# 用法:
#   bash tools/cleanup-out.sh          # 演练：列出会删什么
#   bash tools/cleanup-out.sh --yes    # 真删
#
# 保留规则:
#   * 最新的 z4os-baseline-YYYYMMDD.img（+ .manifest.txt）
#   * aurknix-emmc.img（原厂 eMMC 备份，唯一副本，除非明确 --drop-vendor）
#   * 构建输入：kernel/ dts/ modules-ext/ firmware/ initramfs.cpio.gz rootfs.squashfs tools/ ssh/
#   * 其余 z4os-*.img / test*.img / out/boot 旧暂存一律删除（initramfs-build 是缓存，保留）
set -uo pipefail
OUT="$(cd "$(dirname "$0")/.." && pwd)/out"
cd "$OUT" || exit 1

DO=0
DROP_VENDOR=0
for a in "$@"; do
    case "$a" in
        --yes|-y) DO=1 ;;
        --drop-vendor) DROP_VENDOR=1 ;;
    esac
done

LATEST=$(ls -1 z4os-baseline-*.img 2>/dev/null | sort | tail -1)
echo "最新基线: ${LATEST:-（无）}"
[ $DO -eq 1 ] || echo "（演练模式，加 --yes 才真删）"
echo

total=0
for f in *.img; do
    [ -f "$f" ] || continue
    keep=0
    [ "$f" = "$LATEST" ] && keep=1
    [ "$f" = "aurknix-emmc.img" ] && [ $DROP_VENDOR -eq 0 ] && keep=1
    [ $keep -eq 1 ] && { echo "  保留 $f"; continue; }
    sz=$(stat -c %s "$f")
    total=$((total + sz))
    printf "  删除 %-32s %6.2f GB\n" "$f" "$(echo "scale=2; $sz/1073741824" | bc)"
    [ $DO -eq 1 ] && rm -f "$f"
done

# 与已删镜像配套的 manifest / sha256
for f in *.manifest.txt *.img.sha256; do
    [ -f "$f" ] || continue
    base="${f%.manifest.txt}"; base="${base%.img.sha256}.img"
    if [ -n "$LATEST" ] && [ "$base" = "$LATEST" ]; then
        echo "  保留 $f"; continue
    fi
    [ -f "$base" ] && continue      # 对应镜像还在（比如厂商备份）就留着
    printf "  删除 %s\n" "$f"
    [ $DO -eq 1 ] && rm -f "$f"
done

# 中间产物
for d in boot; do
    [ -d "$d" ] || continue
    sz=$(du -sm "$d" | cut -f1)
    printf "  删除目录 %-28s %6s MB\n" "$d/" "$sz"
    total=$((total + sz * 1024 * 1024))
    [ $DO -eq 1 ] && rm -rf "$d"
done
for f in rootfs.squashfs.tmp dts/plain.dts.bak *.hex *.bin; do
    [ -f "$f" ] || continue
    printf "  删除 %s\n" "$f"
    [ $DO -eq 1 ] && rm -f "$f"
done

echo
if [ $DO -eq 1 ]; then
    echo "已清理，释放约 $(echo "scale=2; $total/1073741824" | bc) GB"
else
    echo "预计可释放约 $(echo "scale=2; $total/1073741824" | bc) GB"
fi
echo "当前 out/ 大小: $(du -sh . | cut -f1)"
