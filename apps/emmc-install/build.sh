#!/usr/bin/env bash
# Cross-build z4os-emmc-install for the device (Buildroot aarch64 toolchain).
# Usage: bash apps/emmc-install/build.sh   (from anywhere)
set -euo pipefail
HERE=$(cd "$(dirname "$0")" && pwd)
BR=${BR:-/home/jy022/z4os/src/buildroot/output/host}
CC=${CC:-$BR/bin/aarch64-buildroot-linux-gnu-gcc}
SYS=${SYS:-$BR/aarch64-buildroot-linux-gnu/sysroot}
FLAGS="-O2 -Wall -Wextra -Werror -Wno-unused-parameter -Wno-sign-compare -Wmissing-prototypes -Wstrict-prototypes"
"$CC" $FLAGS -I"$HERE/src" -I"$SYS/usr/include" -I"$SYS/usr/include/SDL2" \
    -o "$HERE/z4os-emmc-install" "$HERE/src/emmc_gpt.c" "$HERE/src/emmc_sha256.c" "$HERE/src/z4os_emmc_install.c" \
    -L"$SYS/usr/lib" -lSDL2 -lSDL2_ttf -lm
ls -l "$HERE/z4os-emmc-install"
