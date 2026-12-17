#!/bin/sh
# PortMaster 总入口（从前端调用）：退出后自动回到前端
T=/apps/emulators/portmaster
systemctl stop z4os-frontend 2>/dev/null
sleep 1
rm -rf /tmp/cg-pm && mkdir -p /tmp/cg-pm && chmod 700 /tmp/cg-pm
XKB_CONFIG_ROOT=/usr/share/X11/xkb WLR_LIBINPUT_NO_DEVICES=1 XDG_RUNTIME_DIR=/tmp/cg-pm \
  cage -- "$T/run.sh" 2>/dev/null
sleep 1
systemctl start z4os-frontend 2>/dev/null
