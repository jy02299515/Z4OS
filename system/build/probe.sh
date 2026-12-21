#!/usr/bin/env bash
set +e
echo "== identity =="
id; echo "LANG=$LANG"; locale 2>/dev/null | head -2
echo "== sudo =="
sudo -n true 2>/dev/null && echo "SUDO_NOPASS" || echo "SUDO_NEEDS_PASS"
echo "== tools =="
for t in git gcc make dtc mkimage sgdisk mkfs.vfat mksquashfs curl rsync python3; do
  printf '%s: ' "$t"; command -v "$t" || echo MISSING
done
echo "== cross gcc =="
command -v aarch64-linux-gnu-gcc || echo "cross-gcc MISSING"
echo "== network =="
timeout 15 curl -sS -o /dev/null -w 'github:%{http_code}\n' https://github.com 2>&1
timeout 15 curl -sS -o /dev/null -w 'gitlab:%{http_code}\n' https://gitlab.com 2>&1
echo "== mounts =="
df -h / /mnt/c 2>/dev/null | tail -2
echo "== done =="
