#!/bin/sh
# preflight.sh —— 发布/推送前的统一预检（本地跑，CI 也跑同样项）
#
# 用法:
#   system/scripts/preflight.sh          # 全部检查
#   system/scripts/preflight.sh --fix-hint   # 失败时打印修复建议
#
# 检查项:
#   1. 仓库不含专有二进制（*.so / *.ko / blobs）
#      v0.3.0 起 apps/ 为完整版应用区（第三方二进制按各自许可随附），检查时排除
#   2. 仓库不含源码树与镜像（sources/ blobs/ *.img）
#   3. 敏感信息扫描（check-private --strict）
#   4. 全部 shell 脚本语法
#   5. 必需文档与许可文件存在
#   6. .gitignore 覆盖关键目录
set -u

HERE=$(cd "$(dirname "$0")" && pwd)
SYS=$(cd "$HERE/.." && pwd)
ROOT=$(cd "$SYS/.." && pwd)
cd "$ROOT"

FAIL=0
ok()   { echo "  ✓ $*"; }
bad()  { echo "  ✗ $*"; FAIL=$((FAIL + 1)); }

echo "== 1. 专有二进制 =="
r=$(find . -path ./.git -prune -o -path ./apps -prune -o -path ./system/sources -prune -o \
    -type f \( -name "*.so" -o -name "*.so.*" -o -name "*.ko" \) -print 2>/dev/null || true)
[ -n "$r" ] && bad "发现二进制:"$'\n'"$r" || ok "无 .so/.ko"

echo "== 2. 源码树 / 镜像 / blobs =="
for d in system/sources system/blobs system/output; do
    [ -d "$d" ] && bad "存在 $d（应被 .gitignore 排除，勿提交）" || ok "无 $d"
done
r=$(find . -path ./.git -prune -o -path ./apps -prune -o -type f -name "*.img" -size +100M -print 2>/dev/null || true)
[ -n "$r" ] && bad "发现大镜像:"$'\n'"$r" || ok "无大镜像"

echo "== 3. 敏感信息 =="
if bash "$SYS/scripts/check-private.sh" --strict > /tmp/.preflight_priv.log 2>&1; then
    ok "check-private 通过"
else
    bad "check-private 有命中:"$'\n'"$(tail -20 /tmp/.preflight_priv.log)"
fi

echo "== 4. shell 语法 =="
sfail=0
for f in $(find system -type f \( -name "*.sh" -o -name "build.sh" -o -name "env.sh" -o -name "init" \) 2>/dev/null); do
    bash -n "$f" 2>/dev/null || { echo "      语法错误: $f"; sfail=1; }
done
[ "$sfail" = 0 ] && ok "全部通过" || bad "有脚本语法错误"

echo "== 5. 必需文件 =="
for f in LICENSE THIRD-PARTY-NOTICES.md README.md CONTRIBUTING.md \
         system/README.md system/SOURCE.txt system/sources.lock \
         system/docs/building.md system/docs/flashing.md \
         system/docs/hardware.md system/docs/known-issues.md \
         system/docs/blobs.md system/build.sh; do
    [ -f "$f" ] || { bad "缺少 $f"; }
done
[ "$FAIL" = 0 ] && ok "文档/许可齐全"

echo "== 6. .gitignore 覆盖 =="
for pat in 'system/sources' 'system/blobs' '*.img' '*.so' '*.pem'; do
    grep -q "$pat" .gitignore 2>/dev/null || bad ".gitignore 未覆盖 $pat"
done
[ "$FAIL" = 0 ] && ok ".gitignore 覆盖关键项"

echo
if [ "$FAIL" -gt 0 ]; then
    echo "== 预检失败：$FAIL 项，先修再推 =="
    [ "${1:-}" = "--fix-hint" ] && cat <<'HINT'

修复提示:
  - .so/.ko：从仓库删除，改用 system/scripts/fetch-blobs.sh 获取
  - 敏感信息：按 check-private 输出逐条处理（或加入白名单并说明原因）
  - 缺失文档：从 system/docs/ 模板补
HINT
    exit 1
fi
echo "== 预检全部通过，可以推送 =="
