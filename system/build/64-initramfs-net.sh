#!/usr/bin/env bash
# 把网络 + SSH 做进 initramfs（最小依赖版：只拷真正需要的库，控制体积）
set -euo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

T="$SRC/buildroot/output/target"
R="$OUT/initramfs-build/root"
[ -d "$T" ] || { echo "缺 buildroot target" >&2; exit 1; }
[ -d "$R" ] || { echo "先跑 05-initramfs.sh" >&2; exit 1; }

BINS="
usr/sbin/wpa_supplicant
usr/sbin/wpa_cli
usr/sbin/iw
usr/sbin/dropbear
usr/bin/dropbearkey
"

echo "==> 拷贝二进制"
for b in $BINS; do
    [ -f "$T/$b" ] || { echo "  缺 $b"; continue; }
    mkdir -p "$R/$(dirname "$b")"
    cp -f "$T/$b" "$R/$b"; chmod +x "$R/$b"
done

echo "==> 解析依赖（readelf 递归）"
mapfile -t LIBS < <(python3 "$(dirname "$0")/resolve-libs.py" "$T" \
    "$T/usr/sbin/wpa_supplicant" "$T/usr/sbin/wpa_cli" "$T/usr/sbin/iw" \
    "$T/usr/sbin/dropbear" "$T/usr/bin/dropbearkey")

echo "==> 拷贝库（解引用符号链接，落到 /lib）"
mkdir -p "$R/lib"
for l in "${LIBS[@]}"; do
    src="$T$l"
    name=$(basename "$l")
    cp -Lf "$src" "$R/lib/$name" 2>/dev/null || true
    echo "  $name"
done
# 动态链接器
cp -Lf "$T/lib/ld-linux-aarch64.so.1" "$R/lib/" 2>/dev/null || true

mkdir -p "$R/etc/wpa_supplicant" "$R/run" "$R/var/run" "$R/etc/dropbear"
# udhcpc 的默认脚本：没有它 DHCP 拿到租约也不会去配置网卡
mkdir -p "$R/usr/share/udhcpc"
cp -f "$T/usr/share/udhcpc/default.script" "$R/usr/share/udhcpc/" 2>/dev/null && \
    chmod +x "$R/usr/share/udhcpc/default.script" && echo "==> 已带 udhcpc 脚本"
mkdir -p "$R/root/.ssh"
if [ -f "$OUT/ssh/z4os_key.pub" ]; then
    cp -f "$OUT/ssh/z4os_key.pub" "$R/root/.ssh/authorized_keys"
    chmod 700 "$R/root/.ssh"; chmod 600 "$R/root/.ssh/authorized_keys"
    echo "==> 已内置 SSH 公钥"
fi

# 密码认证兜底：把 root 的密码哈希直接写进 /etc/passwd（dropbear 会用 crypt 校验）
ROOT_HASH=$(openssl passwd -6 "z4os" 2>/dev/null || true)
if [ -n "$ROOT_HASH" ]; then
    printf 'root:%s:0:0:root:/root:/bin/sh\n' "$ROOT_HASH" > "$R/etc/passwd"
    chmod 644 "$R/etc/passwd"
    echo "==> root 密码已设为 z4os（sha512crypt）"
else
    echo "!! 无法生成密码哈希（缺 openssl）"
fi

echo "==> 重新打包"
cd "$R"
find . -print0 | cpio --null -o --format=newc 2>/dev/null | gzip -9 > "$OUT/initramfs.cpio.gz"
ls -lh "$OUT/initramfs.cpio.gz"
du -sh "$R" | sed 's/^/  解压后: /'
