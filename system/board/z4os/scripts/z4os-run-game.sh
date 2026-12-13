#!/bin/sh
# z4os-run-game [launch.json]
#
# 契约 v3（launch.sh 模型，替代 JSON 数组解析）：
#   /data/config/launch.json  元数据：{"id":"psp-0001","system":"psp","rom":"/media/roms/..."}
#                             只给日志 / 前端回读，系统不解析成命令
#   /data/config/launch.sh    前端生成、系统执行：引号、空格、逗号、env、管道全按 shell 语义
#
# 兼容：没有 launch.sh 时，若 launch.json 里有字符串 "cmd"，按 sh -c 执行。
# 不支持：JSON 数组形态的 "cmd": ["a","b"] —— shell 里无法可靠解析（逗号/引号）。
#
# 返回码：透传 launch.sh / 游戏自身退出码；本脚本自身失败返回 1。
# 副作用：写 /data/logs/last-game.json；把两个输入文件改名为 .done（一次性投递）。

set -u
JSON=${1:-/data/config/launch.json}
DIR=$(dirname "$JSON")
SH="$DIR/launch.sh"
LOG=/data/logs/game.log
LAST=/data/logs/last-game.json

mkdir -p /data/logs 2>/dev/null

[ -f "$JSON" ] || { echo "z4os-run-game: 找不到 $JSON" >&2; exit 1; }

json_str() {  # $1 = 键名
    sed -n 's/.*"'"$1"'"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' "$JSON" 2>/dev/null | head -1
}

write_atomic() { printf '%s\n' "$2" > "$1.tmp.$$" && mv -f "$1.tmp.$$" "$1"; }

ID=$(json_str id)
[ -n "$ID" ] || ID=unknown
STARTED=$(date -Iseconds 2>/dev/null || date)
T0=$(date +%s 2>/dev/null || echo 0)

if [ -f "$SH" ]; then
    echo "$STARTED 启动(launch.sh): $SH" >> "$LOG"
    /bin/sh "$SH" >> "$LOG" 2>&1
else
    CMD=$(json_str cmd)
    if [ -z "$CMD" ]; then
        echo "z4os-run-game: 既没有 launch.sh 也没有 cmd: $JSON" >&2
        echo "$STARTED 配置无效: $JSON" >> "$LOG"
        mv -f "$JSON" "$JSON.error" 2>/dev/null   # 消费掉，避免 200 循环
        exit 1
    fi
    echo "$STARTED 启动(sh -c): $CMD" >> "$LOG"
    sh -c "$CMD" >> "$LOG" 2>&1
fi
RC=$?

T1=$(date +%s 2>/dev/null || echo 0)
echo "$(date -Iseconds 2>/dev/null) 退出: rc=$RC" >> "$LOG"
write_atomic "$LAST" "{\"id\":\"$ID\",\"rc\":$RC,\"started\":\"$STARTED\",\"duration_s\":$((T1 - T0))}"

mv -f "$JSON" "$JSON.done" 2>/dev/null
[ -f "$SH" ] && mv -f "$SH" "$SH.done" 2>/dev/null
exit $RC
