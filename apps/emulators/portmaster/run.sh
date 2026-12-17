#!/bin/sh
# PortMaster 启动器（Z4OS 适配）
T=/apps/emulators/portmaster
export PATH="$T/runtime/bin:$PATH"
export LD_LIBRARY_PATH="$T/runtime/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
export SDL_VIDEODRIVER=wayland
export HOME=/data/portmaster
export XDG_DATA_HOME=/data/portmaster/share
export PM_LAUNCH_ENV_ONLY=Y
export controlfolder="$T/PortMaster"
mkdir -p "$HOME" "$XDG_DATA_HOME"
ln -sfn "$T/PortMaster" "$XDG_DATA_HOME/PortMaster"
cd "$T/PortMaster" || exit 1
exec /apps/frontend/z4watch "$T/runtime/bin/bash" -c '
  . ./utils/pm_launch.txt
  export PYSDL2_DLL_PATH="/apps/emulators/portmaster/runtime/lib:/usr/lib"
  exec ./pugwash "$@"
' -- "$@"
