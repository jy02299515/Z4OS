#!/bin/sh
# check-private.sh —— 开源前/CI 用的敏感信息扫描
#
# 用法:
#   scripts/check-private.sh            # 扫描仓库（默认排除 .git/sources/out/vendor）
#   scripts/check-private.sh --strict   # 发现任何命中即返回非 0（CI 用）
#
# 扫描项:
#   1. 私钥头（OPENSSH / RSA / EC / PGP）
#   2. 具体内网 IP（192.168.x.x / 10.x.x.x，白名单放行文档示例地址）
#   3. 硬编码用户主目录 /home/<user>、/Users/<user>
#   4. 明文口令（password/secret/token 后用引号包裹的字面量）
#   5. MAC 地址
#   6. 证书/密钥文件
#   7. ROM/BIOS 类大二进制
set -u

HERE=$(cd "$(dirname "$0")" && pwd)
ROOT=$(cd "$HERE/../.." && pwd)
STRICT=0
[ "${1:-}" = "--strict" ] && STRICT=1

cd "$ROOT"

EXCL="--exclude-dir=.git --exclude-dir=apps --exclude-dir=sources --exclude-dir=out --exclude-dir=node_modules --exclude-dir=build --exclude-dir=vendor"
HITS=0

hit() {
    HITS=$((HITS + 1))
    echo "  ✗ $1"
    [ -n "${2:-}" ] && echo "$2" | head -5 | sed 's/^/      /'
}

echo "== 1. 私钥头 =="
r=$(grep -rIn $EXCL -E "BEGIN (OPENSSH|RSA|EC|DSA|PGP) PRIVATE KEY" . 2>/dev/null || true)
[ -n "$r" ] && hit "发现私钥" "$r" || echo "  ✓ 无"

echo "== 2. 具体内网 IP =="
# 白名单：192.168.42.x（RNDIS 固定地址）、192.168.1.100（前端默认示例）等文档地址
r=$(grep -rIn $EXCL -E "(192\.168\.[0-9]{1,3}\.[0-9]{1,3}|10\.[0-9]{1,3}\.[0-9]{1,3}\.[0-9]{1,3})" . 2>/dev/null \
    | grep -vE "192\.168\.42\.|192\.168\.1\.100|192\.168\.0\.0|192\.168\.1\.1([^0-9]|$)|10\.0\.0\.0|例如|示例|example" || true)
[ -n "$r" ] && hit "发现内网 IP（非白名单网段）" "$r" || echo "  ✓ 无"

echo "== 3. 硬编码主目录 =="
r=$(grep -rIn $EXCL -E "/(home|Users)/[A-Za-z0-9._-]+/" . 2>/dev/null \
    | grep -vE "/(home|Users)/(user|username|yourname|name|me|you)([^A-Za-z0-9]|$)|\$HOME|/home/user" || true)
[ -n "$r" ] && hit "发现硬编码路径" "$r" || echo "  ✓ 无"

echo "== 4. 明文口令 =="
# 只认"引号包裹的字面量"，避免把 token=xxx 这种变量名误报
r=$(grep -rIn $EXCL -iE "(password|passwd|secret|token|api[_-]?key)[[:space:]]*[=:][[:space:]]*\"[^\"]{6,}\"" . 2>/dev/null \
    | grep -viE "example|placeholder|your_|change_me|xxx" || true)
r2=$(grep -rIn $EXCL -iE "(password|passwd|secret|token|api[_-]?key)[[:space:]]*[=:][[:space:]]*'[^']{6,}'" . 2>/dev/null \
    | grep -viE "example|placeholder|your_|change_me|xxx" || true)
r=$(printf '%s\n%s\n' "$r" "$r2" | sed '/^$/d')
[ -n "$r" ] && hit "发现疑似明文凭据" "$r" || echo "  ✓ 无"

echo "== 5. MAC 地址 =="
r=$(grep -rIn $EXCL -E "([0-9A-Fa-f]{2}:){5}[0-9A-Fa-f]{2}" . 2>/dev/null \
    | grep -viE "00:00:00:00:00:00|ff:ff:ff:ff:ff:ff|example|^[^:]*:[^:]*: *02:([0-9A-Fa-f]{2}:){4}[0-9A-Fa-f]{2}" || true)
[ -n "$r" ] && hit "发现 MAC 地址" "$r" || echo "  ✓ 无"

echo "== 6. 密钥/证书文件 =="
r=$(find . -path ./.git -prune -o -path ./apps -prune -o -path ./sources -prune -o -path ./out -prune -o -type f \
    \( -name "*.pem" -o -name "*.key" -o -name "*.p12" -o -name "id_rsa*" -o -name "id_ed25519*" \
       -o -name "authorized_keys" \) -print 2>/dev/null || true)
[ -n "$r" ] && hit "发现密钥/证书文件" "$r" || echo "  ✓ 无"

echo "== 7. ROM/BIOS 类大二进制 =="
r=$(find . -path ./.git -prune -o -path ./apps -prune -o -path ./sources -prune -o -path ./out -prune -o \
    -type f -size +1M \( -name "*.iso" -o -name "*.gba" -o -name "*.nes" -o -name "*.sfc" \
    -o -name "*.cue" -o -name "*.chd" -o -name "*.3ds" -o -name "*.nsp" \) -print 2>/dev/null || true)
[ -n "$r" ] && hit "发现疑似 ROM" "$r" || echo "  ✓ 无"

echo
if [ "$HITS" -gt 0 ]; then
    echo "== 共 $HITS 类问题，公开前必须处理 =="
    [ "$STRICT" = "1" ] && exit 1
    exit 0
fi
echo "== 未发现敏感信息 =="
