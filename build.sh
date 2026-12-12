#!/bin/bash
# Z4OS 一键构建：前端 + （可选）系统镜像
set -eu
HERE="$(cd "$(dirname "$0")" && pwd)"
Z4OS_BUILDROOT="${Z4OS_BUILDROOT:-/path/to/buildroot/output}"

make -C "$HERE" frontend Z4OS_BUILDROOT="$Z4OS_BUILDROOT"
make -C "$HERE" z4run     Z4OS_BUILDROOT="$Z4OS_BUILDROOT"

if [ "${1:-}" = "--with-image" ]; then
    make -C "$HERE" image Z4OS_BUILDROOT="$Z4OS_BUILDROOT"
fi
