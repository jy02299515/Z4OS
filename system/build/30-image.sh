#!/usr/bin/env bash
# 组启动介质：GPT + 用「镜像文件 + dd」的方式填充各分区（默认路径不 mount，WSL 上更稳；APPS_PAYLOAD 路径需 loop 挂载）。
#
# 用法:
#   ./30-image.sh out/z4os-tf.img 4096    # 生成 4096MiB 镜像文件
#   sudo ./30-image.sh /dev/sdX           # 写实体卡（危险，会抹整盘）
#   sudo env APPS_PAYLOAD=/path/z4os-apps-<ver>.tar.zst ./30-image.sh out/z4os-full.img 4096
#                                           # 可选：预装 apps 到 p3（默认未设=原模板；必须 sudo env，勿用 sudo -E——本机 WSL 不传环境变量）
#
# 布局（方案 §5）:
#   64 扇区    idbloader
#   16384 扇区 u-boot.itb
#   p1 24576 起 boot   FAT32   Image / dtbs / initramfs / extlinux
#   p2 随后     system        rootfs.squashfs（可空）
#   p3 随后     data   ext4   overlay / 存档
set -euo pipefail
source "$(dirname "$0")/env.sh"

TARGET="${1:?用法: 30-image.sh <设备或镜像文件> [总大小MiB 仅文件模式]}"
TOTAL="${2:-$TOTAL_MB}"

# ── 1. 目标 ────────────────────────────────────────────────
if [ -b "$TARGET" ]; then
  DEV="$TARGET"
  TOTAL=$(( $(blockdev --getsize64 "$DEV") / 1048576 ))
  echo "!! 目标设备 $DEV（${TOTAL}MiB），即将抹除"
  lsblk "$DEV" || true
  read -r -p "确认继续？输入 YES: " ok
  [ "$ok" = "YES" ] || { echo "已取消"; exit 1; }
else
  [ "${TOTAL:-0}" = "0" ] && TOTAL=3776
  DEV="$TARGET"
  echo "==> 创建镜像 $DEV (${TOTAL}MiB)"
  rm -f "$DEV"
  truncate -s "${TOTAL}MiB" "$DEV"
fi

P1_OFF=$PART_START_SECT
P2_OFF=$(( P1_OFF + BOOT_MB * 2048 ))
P3_OFF=$(( P2_OFF + SYSTEM_MB * 2048 ))     # APPS
P4_OFF=$(( P3_OFF + APPS_MB * 2048 ))       # DATA
# data 精确到扇区：总扇区 - 备份 GPT(34) - 起点 + 1，避免越界覆盖备份 GPT
TOTAL_SEC=$(( TOTAL * 2048 ))
DATA_SEC=$(( TOTAL_SEC - 34 - P4_OFF + 1 ))
DATA_MB=$(( DATA_SEC / 2048 ))
[ "$DATA_MB" -ge 256 ] || { echo "data 分区太小（${DATA_MB}MiB），调小 BOOT_MB/SYSTEM_MB/APPS_MB" >&2; exit 1; }

echo "==> GPT（boot=${BOOT_MB}M system=${SYSTEM_MB}M apps=${APPS_MB}M data=${DATA_MB}M）"
sgdisk --zap-all "$DEV" >/dev/null
sgdisk -n 1:${P1_OFF}:+${BOOT_MB}M  -t 1:0c00 -c 1:boot   "$DEV" >/dev/null
sgdisk -n 2:0:+${SYSTEM_MB}M         -t 2:8300 -c 2:system "$DEV" >/dev/null
sgdisk -n 3:0:+${APPS_MB}M           -t 3:8300 -c 3:apps   "$DEV" >/dev/null
sgdisk -n 4:0:0                      -t 4:8300 -c 4:data   "$DEV" >/dev/null

# ── 2. boot 分区（FAT32 镜像 + mcopy）──────────────────────
echo "==> 构建 FAT32 boot 镜像"
WORK=$(mktemp -d); trap 'umount "$WORK/appsmnt" 2>/dev/null || true; rm -rf "$WORK"' EXIT
BOOTIMG="$WORK/boot.img"
truncate -s "${BOOT_MB}MiB" "$BOOTIMG"
mkfs.vfat -F 32 -n BOOT -i 5a4f5331 "$BOOTIMG" >/dev/null

TREE="$WORK/tree"
mkdir -p "$TREE/dtbs" "$TREE/extlinux"
cp "$OUT/kernel/Image" "$TREE/Image"
cp "$OUT"/kernel/*.dtb "$TREE/dtbs/" 2>/dev/null || true
cp "$OUT/initramfs.cpio.gz" "$TREE/" 2>/dev/null || true
cp "$BOARD/extlinux/extlinux.conf" "$TREE/extlinux/"
# 给用户看的说明与 Wi-Fi 模板
[ -d "$BOARD/boot-extras" ] && cp -f "$BOARD/boot-extras"/* "$TREE/" 2>/dev/null || true
# DTB 选择器：设备端 C 版放 boot 根（AURKNIX 同样放 /flash），Windows 端 ps1 来自 boot-extras
if [ -x "$OUT/tools/z4os-dtbselect" ]; then
  cp -f "$OUT/tools/z4os-dtbselect" "$TREE/dtbselect"
else
  echo "!! 缺 out/tools/z4os-dtbselect（先跑 build/89-dtbselect.sh）" >&2
  exit 1
fi

# ── 发布守卫：boot 分区不允许带真实 WiFi 凭据（2026-12-06）──
# 开发期我们习惯把家用 WiFi 写进 /boot/wpa.conf 做兜底，但发布镜像必须只带
# wpa.conf.example（模板）。误带时默认直接中止；确需带请显式 Z4OS_ALLOW_WPA=1。
if [ -f "$TREE/wpa.conf" ] && [ "${Z4OS_ALLOW_WPA:-0}" != "1" ]; then
    echo "!! 拒绝打包：boot 分区出现 wpa.conf（可能含个人 WiFi 凭据）" >&2
    echo "   发布镜像只允许 wpa.conf.example；确需包含请设 Z4OS_ALLOW_WPA=1" >&2
    exit 1
fi
if grep -rqE '^PSK=[^ ]' "$TREE" 2>/dev/null; then
    echo "  (提示) boot 分区里有非模板的 PSK 行，请确认不是个人凭据" >&2
fi
mcopy -s -i "$BOOTIMG" "$TREE"/* ::/
echo "   内容:"; mdir -i "$BOOTIMG" ::/ | head -12

# ── 3a. apps 分区（ext4 镜像，预建目录）──────────────────
echo "==> 构建 ext4 apps 镜像（${APPS_MB}MiB）"
APPSIMG="$WORK/apps.img"
truncate -s "${APPS_MB}MiB" "$APPSIMG"
ATREE="$WORK/apps-tree"
mkdir -p "$ATREE/frontend" "$ATREE/emulators" "$ATREE/cores" "$ATREE/assets"
cat > "$ATREE/README.txt" <<'EOT'
Z4OS /apps —— 可写应用区（ext4）
  frontend/    前端二进制与资源（真实前端放这里，P2 只有兜底 UI）
  emulators/   独立模拟器（PPSSPP / DuckStation / ARMSX2 ...）
  cores/       libretro 核心 .so
  assets/      模拟器自带的资源（bios 除外，bios 放 TF2）
EOT
# 自检工具（约 60KB）：刷完机可以立刻验证 GPU/Wayland/X11 是否正常
mkdir -p "$ATREE/selftest"
for t in sdlglstep sdlhello wlhello drmgamma drmgamma2 vk-wl-test x11-test; do
  [ -x "$OUT/tools/$t" ] && cp -f "$OUT/tools/$t" "$ATREE/selftest/" 2>/dev/null || true
done
cat > "$ATREE/selftest/README.txt" <<'EOT'
Z4OS 自检工具（刷机后 / 改完系统后跑一遍）
  sdlglstep   逐步测试 SDL + GLES；期望 RENDERER=Mali-G52
  sdlhello    SDL2 + GLES 渐变画面（15 秒）
  wlhello     纯 Wayland 客户端（验证合成器/wlroots）
  vk-wl-test  Vulkan + Wayland surface + swapchain（验证 WSI 层；需在合成器里跑）

kmsdrm（默认）：
  SDL_VIDEODRIVER=kmsdrm /apps/selftest/sdlglstep
wayland/weston：
  z4os-video-mode weston; sleep 8
  XDG_RUNTIME_DIR=/run/z4os WAYLAND_DISPLAY=wayland-0 SDL_VIDEODRIVER=wayland /apps/selftest/sdlglstep

Vulkan（需要合成器，期望最后一行 RESULT: OK）：
  systemctl stop z4os-frontend
  XDG_RUNTIME_DIR=/run/z4os cage -- /apps/selftest/vk-wl-test
  systemctl start z4os-frontend
EOT

# ── 3b. 可选：把 apps 载荷预装进 p3（APPS_PAYLOAD=/path/z4os-apps-<ver>.tar.zst）──
#   默认未设 → 与原行为一致（apps 分区只放模板树）。
#   设了 → 把 tar.zst 顶层 apps/ 剥掉解到 ATREE 根（覆盖同名 README/selftest 等）。
#   WSL 注意：对大树用 mke2fs -d 会触发 WSL 重启 → payload 路径改为「空 mkfs + loop 拷入」。
if [ -n "${APPS_PAYLOAD:-}" ]; then
  [ -f "$APPS_PAYLOAD" ] || { echo "!! APPS_PAYLOAD 不存在: $APPS_PAYLOAD" >&2; exit 1; }
  echo "==> 预装 apps payload: $APPS_PAYLOAD"
  zstd -dc "$APPS_PAYLOAD" | tar -x -C "$ATREE" --strip-components=1 --numeric-owner
  mke2fs -q -F -t ext4 -L Z4OS-APPS -m 1 "$APPSIMG"
  APPSMNT="$WORK/appsmnt"; mkdir -p "$APPSMNT"
  mount -o loop "$APPSIMG" "$APPSMNT"
  cp -a "$ATREE"/. "$APPSMNT"/
  sync
  umount "$APPSMNT"
  e2fsck -fn "$APPSIMG" >/dev/null 2>&1 || { echo "!! apps.img e2fsck 失败" >&2; exit 1; }
else
  mke2fs -q -t ext4 -L Z4OS-APPS -m 1 -d "$ATREE" "$APPSIMG"
fi

# ── 3. data 分区（ext4 镜像，不挂载）───────────────────────
echo "==> 构建 ext4 data 镜像（${DATA_MB}MiB / ${DATA_SEC} 扇区）"
DATAIMG="$WORK/data.img"
truncate -s "$(( DATA_SEC * 512 ))" "$DATAIMG"
EMPTY="$WORK/empty"; rm -rf "$EMPTY"; mkdir -p "$EMPTY/config"
# seed 默认前端命令：新卡 /data 是空的 → 没 frontend.cmd 只会起兜底 sleep UI
printf 'exec /apps/frontend/z4os-ui\n' > "$EMPTY/config/frontend.cmd"
printf 'sway\n' > "$EMPTY/config/frontend.mode"   # 2026-12-24: 新刷默认 sway（kmsdrm 为回退）
mke2fs -q -t ext4 -L Z4OS-DATA -m 1 -d "$EMPTY" "$DATAIMG"

# ── 4. 写入 ───────────────────────────────────────────────
echo "==> 写引导"
[ -f "$OUT/uboot/idbloader.img" ] && dd if="$OUT/uboot/idbloader.img" of="$DEV" bs=512 seek=$IDB_SEEK_SECT conv=notrunc,fsync status=none && echo "   idbloader @32KiB"
[ -f "$OUT/uboot/u-boot.itb" ]    && dd if="$OUT/uboot/u-boot.itb"    of="$DEV" bs=512 seek=$UBOOT_SEEK_SECT conv=notrunc,fsync status=none && echo "   u-boot.itb @8MiB"

echo "==> 写 boot"
dd if="$BOOTIMG" of="$DEV" bs=1M seek=$(( P1_OFF / 2048 )) conv=notrunc,fsync status=none

echo "==> 写 apps"
dd if="$APPSIMG" of="$DEV" bs=1M seek=$(( P3_OFF / 2048 )) conv=notrunc,fsync status=none

echo "==> 写 data"
dd if="$DATAIMG" of="$DEV" bs=512 seek="$P4_OFF" count="$DATA_SEC" conv=notrunc,fsync status=none

# 守卫：rootfs 必须能装进 p2，否则 dd 会静默截断（开机挂载失败）
if [ -f "$OUT/rootfs.squashfs" ]; then
    SZSZ=$(stat -c %s "$OUT/rootfs.squashfs")
    LIMIT=$(( SYSTEM_MB * 1024 * 1024 - 8 * 1024 * 1024 ))   # 留 8MiB 余量
    if [ "$SZSZ" -gt "$LIMIT" ]; then
        echo "!! rootfs 太大：${SZSZ} 字节 > p2 可用 ${LIMIT} 字节（SYSTEM_MB=${SYSTEM_MB}）" >&2
        echo "!! dd 进 p2 会被静默截断，开机挂载根分区会失败。请调大 SYSTEM_MB 或精简 rootfs。" >&2
        exit 1
    fi
    echo "    rootfs ${SZSZ} 字节 / p2 上限 ${LIMIT} 字节（OK）"
fi

if [ -f "$OUT/rootfs.squashfs" ]; then
  echo "==> 写 rootfs → system"
  dd if="$OUT/rootfs.squashfs" of="$DEV" bs=1M seek=$(( P2_OFF / 2048 )) conv=notrunc,fsync status=none
else
  echo "==> system 分区留空（暂无 out/rootfs.squashfs）"
fi

echo "==> 完成"
sgdisk -p "$DEV" | tail -8
# ── 镜像保留策略：只留最近 KEEP_IMAGES 个基线（默认 3）────────────────
# 镜像每个 3.7GB，四个就 15GB。WSL 的 out/ 和 G: 的 out/ 都按同一策略清。
KEEP="${KEEP_IMAGES:-3}"
prune() {
  dir="$1"
  [ -d "$dir" ] || return 0
  ls -1t "$dir"/z4os-baseline-*.img 2>/dev/null | tail -n +$((KEEP + 1)) | while read -r old; do
    base="${old%.img}"
    echo "==> 清理旧镜像: $(basename "$old")"
    rm -f "$old" "${base}.img.sha256" "${base}.manifest.txt" 2>/dev/null
  done
}
prune "$OUT"
# G: 只有在确实挂载时才清理（否则会静默失败）
if mountpoint -q /mnt/g 2>/dev/null && [ -d "/mnt/g/DSH工作区/Z4OS/out" ]; then
  prune "/mnt/g/DSH工作区/Z4OS/out"
else
  echo "==> 跳过 G: 清理（/mnt/g 未挂载，记得手动删旧镜像）"
fi
echo "==> 保留最近 ${KEEP} 个基线镜像"
