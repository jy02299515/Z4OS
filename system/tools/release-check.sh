#!/bin/bash
# release-check.sh —— 发布前镜像卫生检查（只读，不修改镜像）
#
# 用法: sudo bash tools/release-check.sh out/z4os-baseline-20261206-v14.img
#
# 检查项：
#   p1 必须无 wpa.conf（个人 WiFi 凭据）、无真实 PSK；必须有 Image/initramfs/extlinux
#   p2 必须无个人数据（/data 挂载点除外）；关键命令必须存在
#   p4 必须为空（只有 lost+found）
set -u

IMG="${1:-}"
[ -n "$IMG" ] && [ -f "$IMG" ] || { echo "用法: $0 <img>" >&2; exit 2; }

L=$(losetup -f --show -P "$IMG" 2>/dev/null) || { echo "loop 挂载失败（需要 root）" >&2; exit 1; }
M1=/mnt/.rc-p1; M2=/mnt/.rc-p2; M4=/mnt/.rc-p4
cleanup() {
    umount "$M1" 2>/dev/null; umount "$M2" 2>/dev/null; umount "$M4" 2>/dev/null
    losetup -d "$L" 2>/dev/null
}
trap cleanup EXIT

fail=0
ok()  { echo "  ✓ $*"; }
bad() { echo "  ✗ $*"; fail=1; }
warn(){ echo "  ! $*"; }

echo "=== 检查 $IMG ==="

# ── p1 ──
mkdir -p "$M1"; mount -o ro "${L}p1" "$M1" 2>/dev/null || { bad "p1 挂载失败"; exit 1; }
[ -f "$M1/Image" ] && ok "p1: Image 存在" || bad "p1: 缺 Image"
[ -f "$M1/initramfs.cpio.gz" ] && ok "p1: initramfs 存在" || bad "p1: 缺 initramfs"
[ -f "$M1/extlinux/extlinux.conf" ] && ok "p1: extlinux 存在" || bad "p1: 缺 extlinux"
[ -f "$M1/wpa.conf" ] && bad "p1: 含 wpa.conf（个人 WiFi 凭据！）" || ok "p1: 无 wpa.conf"
[ -f "$M1/wpa.conf.example" ] && ok "p1: 有 wpa.conf.example（模板）" || warn "p1: 无 wpa.conf.example"
# 真实 PSK（排除模板里的中文占位）
if grep -rqE '^PSK=[A-Za-z0-9!@#$%^&*_+=.-]{6,}' "$M1" 2>/dev/null; then
    bad "p1: 发现疑似真实 PSK"
else
    ok "p1: 无真实 PSK"
fi
# 个人日志不该进镜像
for f in z4os-stage.log z4os-boot.log z4os-net.log z4os-wifi.log; do
    [ -f "$M1/$f" ] && warn "p1: 含运行日志 $f（建议清掉）"
done
umount "$M1" 2>/dev/null

# ── p2 ──
mkdir -p "$M2"; mount -o ro "${L}p2" "$M2" 2>/dev/null || { bad "p2 挂载失败"; exit 1; }
for c in z4wifi z4os-cpu-oc z4os-perfw z4os-degraded-check memlat cpuclk; do
    [ -e "$M2/usr/bin/$c" ] && ok "p2: /usr/bin/$c 存在" || bad "p2: 缺 /usr/bin/$c"
done
[ -f "$M2/data/config/wpa.conf" ] && bad "p2: rootfs 里含 /data/config/wpa.conf" || ok "p2: 无 /data/config/wpa.conf"
if find "$M2" -maxdepth 3 -name "*.log" 2>/dev/null | grep -q .; then
    warn "p2: 存在 *.log 文件（确认不是个人日志）"
fi
grep -q "CONTRACT_VERSION" "$M2/etc/z4os/contract.version" 2>/dev/null \
    || [ -f "$M2/etc/z4os/contract.version" ] && ok "p2: contract.version 存在" || warn "p2: 无 contract.version"
umount "$M2" 2>/dev/null

# ── p4 ──
mkdir -p "$M4"; mount -o ro "${L}p4" "$M4" 2>/dev/null || { bad "p4 挂载失败"; exit 1; }
n=$(ls -A "$M4" 2>/dev/null | grep -v '^lost+found$' | wc -l)
[ "$n" -eq 0 ] && ok "p4: 为空（无个人数据）" || bad "p4: 有 $n 个条目（可能含个人数据）"
umount "$M4" 2>/dev/null

echo
if [ "$fail" -eq 0 ]; then
    echo "===== 发布检查通过 ====="
else
    echo "===== 发布检查未通过：先修上面 ✗ 项 ====="
fi
exit "$fail"
