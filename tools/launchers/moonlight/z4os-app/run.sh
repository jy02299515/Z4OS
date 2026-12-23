#!/bin/sh
# Moonlight 软入口 stub（内置条目 / 旧 ROM 卡 APPS/Moonlight 共用；不再带栈/分辨率逻辑）
# 真正启动器、共享栈库与配置派生都在系统 /apps/emulators/moonlight/run.sh。
exec /apps/emulators/moonlight/run.sh "$@"
