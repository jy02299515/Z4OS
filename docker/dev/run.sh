#!/bin/sh
# Host-only Z4OS build/test helper. Requires Docker Engine; no device needed.
set -eu
repo_root=$(CDPATH= cd -- "$(dirname -- "$0")/../.." && pwd)
image=${Z4OS_DEV_IMAGE:-z4os-dev:local}
docker build -t "$image" -f "$repo_root/docker/dev/Dockerfile" "$repo_root/docker/dev"
if [ "$#" -eq 0 ]; then
  set -- bash -lc "set -e; make -C frontend clean; make -C frontend; make -C frontend osd; make -C frontend test; make -C frontend test SAN=1"
fi
exec docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp -v "$repo_root:/src" -w /src "$image" "$@"
