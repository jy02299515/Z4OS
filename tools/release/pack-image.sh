#!/usr/bin/env bash
# Compact a built raw image for release. Sparse/zero extents compress well;
# output is a normal reproducible .img.zst artifact (never commit images).
# Usage: tools/release/pack-image.sh RAW_IMAGE [OUTPUT.img.zst]
set -euo pipefail

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
    echo "usage: $0 RAW_IMAGE [OUTPUT.img.zst]" >&2
    exit 2
fi

src=$1
out=${2:-$src.zst}
[ -f "$src" ] || { echo "raw image not found: $src" >&2; exit 1; }
command -v zstd >/dev/null || { echo "zstd is required" >&2; exit 1; }
[ ! -e "$out" ] || { echo "refusing to overwrite existing output: $out" >&2; exit 1; }
mkdir -p "$(dirname -- "$out")"

level=${Z4OS_ZSTD_LEVEL:-12}
zstd -T0 -"$level" --no-progress -f -o "$out" "$src"
chmod 0644 "$out"
# Verify archive integrity, and that decompressed content equals the input.
orig_sha=$(sha256sum "$src" | awk '{print $1}')
roundtrip_sha=$(zstd -dc "$out" | sha256sum | awk '{print $1}')
[ "$orig_sha" = "$roundtrip_sha" ] || { echo "round-trip SHA-256 mismatch" >&2; exit 1; }
manifest=$out.manifest.txt
[ ! -e "$manifest" ] || { echo "refusing to overwrite existing manifest: $manifest" >&2; exit 1; }
sha=$(sha256sum "$out" | awk '{print $1}')
( cd "$(dirname -- "$out")" && sha256sum "$(basename -- "$out")" > "$(basename -- "$out").sha256" )
orig_bytes=$(stat -c %s "$src")
bytes=$(stat -c %s "$out")
built_at=$(date -u +%Y-%m-%dT%H:%M:%SZ)
cat > "$manifest" <<EOF
artifact=$(basename -- "$out")
kind=compact-boot-image
bytes=$bytes
sha256=$sha
raw_image=$(basename -- "$src")
raw_bytes=$orig_bytes
raw_sha256=$orig_sha
roundtrip_sha256_verified=yes
created_utc=$built_at
zstd_level=$level
zstd=$((zstd --version) 2>/dev/null || echo unknown)
EOF
echo "input=$src ($orig_bytes bytes, sha256 $orig_sha)"
echo "artifact=$out ($bytes bytes, sha256 $sha)"
echo "sha256_file=$out.sha256"
echo "manifest=$manifest"
echo "ratio=$(awk -v a="$bytes" -v b="$orig_bytes" 'BEGIN {printf "%.1f", (a/b)*100}')%"
if [ "$bytes" -lt 2147483648 ]; then echo "github-release-single-file-limit=OK (<2 GiB)"; else echo "github-release-single-file-limit=TOO_LARGE (split or use external storage)"; fi
