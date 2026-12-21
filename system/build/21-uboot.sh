#!/usr/bin/env bash
# 编译 U-Boot（TPL + proper），产出 idbloader.img / u-boot.itb。
#
# 用法:
#   ./21-uboot.sh                      # 正常编译
#   ./21-uboot.sh --list               # 只看仓库里有哪些 rk3562 配置
#   ./21-uboot.sh --extract-bl31 FILE  # 从现机 u-boot.itb 提取 BL31（blob）
set -euo pipefail
source "$(dirname "$0")/env.sh"

U="$SRC/u-boot"
[ -d "$U" ] || { echo "缺少 u-boot 源码，先跑 10-fetch.sh" >&2; exit 1; }

# Rockchip U-Boot 的 RK3562 defconfig 名称未在文档中确认，先探测，不做猜测
mapfile -t CANDS < <(ls "$U"/configs/*rk3562*_defconfig 2>/dev/null | xargs -n1 basename 2>/dev/null || true)

case "${1:-}" in
  --list)
    echo "仓库中的 rk3562 配置："
    printf '  %s\n' "${CANDS[@]:-（无）}"
    echo
    echo "全部含 3562 的文件："
    ls "$U"/configs 2>/dev/null | grep -i 3562 || echo "  （无）"
    exit 0
    ;;
  --extract-bl31)
    ITB="${2:?需要指定现机 u-boot.itb 路径}"
    command -v dumpimage >/dev/null || { echo "需要 u-boot-tools 的 dumpimage" >&2; exit 1; }
    echo "==> FIT 子镜像列表"
    dumpimage -l "$ITB" | tee "$OUT/logs/fit-list.txt"
    N=$(dumpimage -l "$ITB" | grep -ci 'bl31' || true)
    [ "$N" -ge 1 ] || { echo "!! 未在 FIT 中找到 bl31，请人工看上面的列表" >&2; exit 1; }
    IDX=$(dumpimage -l "$ITB" | grep -i 'bl31' | head -1 | awk '{print $1}')
    dumpimage -T flat_dt -p "$IDX" -o "$OUT/blobs/bl31.elf" "$ITB"
    echo "==> 已提取到 $OUT/blobs/bl31.elf"
    file "$OUT/blobs/bl31.elf" || true
    exit 0
    ;;
esac

if [ "${#CANDS[@]}" -eq 0 ]; then
  echo "!! 该分支没有 rk3562 的 defconfig。" >&2
  echo "   跑 ./21-uboot.sh --list 看看实际命名，或换 UBOOT_BRANCH。" >&2
  exit 1
fi
DEFCONFIG="${CANDS[0]}"
echo "==> 使用 defconfig: $DEFCONFIG"

LOG="$OUT/logs/uboot-$(date +%Y%m%d-%H%M%S).log"
make -C "$U" ARCH=arm CROSS_COMPILE="$CROSS" "$DEFCONFIG" 2>&1 | tee "$LOG"

# BL31：有 blob 就一起打进 u-boot.itb（这是 RK3562 唯一无法源码自建的部分）
if [ -f "$OUT/blobs/bl31.elf" ]; then
  echo "==> 使用 $OUT/blobs/bl31.elf 打包 FIT"
  export BL31="$OUT/blobs/bl31.elf"
else
  echo "!! 没有 BL31 blob，u-boot.itb 可能打不出来。"
  echo "   先从现机取出 u-boot.itb，再跑: ./21-uboot.sh --extract-bl31 <u-boot.itb>"
fi

make -C "$U" ARCH=arm CROSS_COMPILE="$CROSS" -j"$JOBS" 2>&1 | tee -a "$LOG"

mkdir -p "$OUT/uboot"
# idbloader：优先用仓库自带目标，否则退回 mkimage 手工拼
if make -C "$U" ARCH=arm CROSS_COMPILE="$CROSS" idbloader.img 2>/dev/null; then
  cp -v "$U/idbloader.img" "$OUT/uboot/" 2>/dev/null || true
fi
if [ ! -f "$OUT/uboot/idbloader.img" ]; then
  echo "==> 手工拼 idbloader.img (TPL + SPL)"
  "$U/tools/mkimage" -n rk3562 -T rksd -d "$U/tpl/u-boot-tpl.bin" "$OUT/uboot/idbloader.img"
  cat "$U/spl/u-boot-spl.bin" >> "$OUT/uboot/idbloader.img"
fi
for f in u-boot.itb u-boot.bin; do
  [ -f "$U/$f" ] && cp -v "$U/$f" "$OUT/uboot/"
done

echo "==> 产物"
ls -lh "$OUT/uboot/" || true
echo
echo "注意：这是自建引导，第一次一定要在 TF 卡上验证，不要直接写 eMMC。"
