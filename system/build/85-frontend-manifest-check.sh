#!/usr/bin/env bash
# 前端依赖清单校验（出正式镜像前必跑）
#
# 读取 ../其他工作区/Z4OS-前端依赖清单.json（或 -m 指定），在设备上逐条验证：
#   - 前端二进制存在且可执行
#   - 依赖的库能被 dlopen/ldd 找到
#   - 依赖的路径存在
#   - platform.json 里声明用到的契约字段都在
#   - 前端声明会写的目录可写
#
# 用法: bash build/85-frontend-manifest-check.sh [IP] [-m 清单路径]
set -uo pipefail
IP="${1:-192.168.31.156}"
MANIFEST="${2:-/mnt/g/DSH工作区/其他工作区/Z4OS-前端依赖清单.json}"
KEY="$HOME/z4os/out/ssh/z4os_key"
OPT="-i $KEY -o StrictHostKeyChecking=no -o UserKnownHostsFile=/dev/null -o ConnectTimeout=10"
run() { ssh $OPT root@"$IP" "$1" 2>/dev/null; }
pass=0; fail=0
ok()   { echo "  ✓ $*"; pass=$((pass+1)); }
bad()  { echo "  ✗ $*"; fail=$((fail+1)); }

echo "===== 0. 清单 ====="
if [ ! -f "$MANIFEST" ]; then
    echo "!! 找不到清单: $MANIFEST"
    echo "   前端需要按 docs/前端改动日志 的格式提供 Z4OS-前端依赖清单.json"
    exit 1
fi
echo "  清单: $MANIFEST"
cat "$MANIFEST" | head -30

jget() {  # 极简取字符串数组元素
    python3 - "$MANIFEST" "$1" <<'PY' 2>/dev/null
import json,sys
d=json.load(open(sys.argv[1]))
k=sys.argv[2]
cur=d
for p in k.split('.'):
    if isinstance(cur,dict) and p in cur: cur=cur[p]
    else: sys.exit(1)
if isinstance(cur,list):
    print("\n".join(str(x) for x in cur))
elif isinstance(cur,dict):
    print(json.dumps(cur))
else:
    print(cur)
PY
}

echo "===== 1. 前端二进制 ====="
FEPATH=$(jget "frontend.path")
if [ -n "$FEPATH" ]; then
    if run "test -x '$FEPATH'" ; then ok "$FEPATH 存在且可执行"; else bad "$FEPATH 不存在/不可执行"; fi
else
    bad "清单缺 frontend.path"
fi

echo "===== 2. 依赖库 ====="
for lib in $(jget "requires.libs"); do
    if run "ls /usr/lib/$lib /lib/$lib >/dev/null 2>&1"; then
        ok "$lib"
    else
        bad "$lib 缺失（需要系统侧加包）"
    fi
done

echo "===== 3. 依赖路径 ====="
for p in $(jget "requires.paths"); do
    if run "test -e '$p'"; then ok "$p"; else bad "$p 不存在"; fi
done

echo "===== 4. 契约字段 ====="
for f in $(jget "requires.contract_fields"); do
    if run "grep -q '\"$f\"' /run/z4os/platform.json 2>/dev/null"; then
        ok "platform.json.$f"
    else
        bad "platform.json 缺字段 $f"
    fi
done

echo "===== 5. 写入路径可写 ====="
for w in $(jget "writes"); do
    d=$(dirname "$w")
    if run "test -w '$d'"; then ok "$d 可写（$w）"; else bad "$d 不可写"; fi
done

echo "===== 6. 系统健康 ====="
ST=$(run "systemctl is-system-running")
echo "  systemctl is-system-running = $ST"
[ "$ST" = "running" ] && ok "系统 running" || bad "系统不是 running（$ST）"
run "systemctl list-units --failed --no-legend" | grep -q . && bad "有失败单元" || ok "零失败单元"

echo
echo "===== 结果：通过 $pass 项，失败 $fail 项 ====="
[ "$fail" -eq 0 ] && echo "✅ 清单校验通过，可以出正式镜像" || echo "❌ 有 $fail 项不满足，先处理再出镜像"
exit $([ "$fail" -eq 0 ] && echo 0 || echo 1)
