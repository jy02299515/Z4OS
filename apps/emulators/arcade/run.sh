#!/bin/sh
STEM=$(basename "$1"); STEM=${STEM%.*}
/apps/frontend/z4run /apps/cores/fbneo_libretro.so "$1" "$STEM"
