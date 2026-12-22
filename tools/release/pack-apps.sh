#!/usr/bin/env bash
# Package the device /apps payload as a release artifact (not committed to Git).
# Usage: tools/release/pack-apps.sh OUTPUT.tar.zst [APPS_DIR]
set -euo pipefail

if [ "$#" -lt 1 ] || [ "$#" -gt 2 ]; then
    echo "usage: $0 OUTPUT.tar.zst [APPS_DIR]" >&2
    exit 2
fi

script_dir=$(CDPATH= cd -- "$(dirname -- "$0")" && pwd)
repo_root=$(git -C "$script_dir" rev-parse --show-toplevel 2>/dev/null || { cd "$script_dir/../.." && pwd; })
[ -d "$repo_root/apps" ] || { echo "apps directory not found: $repo_root/apps" >&2; exit 1; }
command -v zstd >/dev/null || { echo "zstd is required" >&2; exit 1; }

case "$1" in
    /*) out=$1 ;;
    *) out=$PWD/$1 ;;
esac
[ ! -e "$out" ] || { echo "refusing to overwrite existing output: $out" >&2; exit 1; }
manifest=$out.manifest.txt
[ ! -e "$manifest" ] || { echo "refusing to overwrite existing manifest: $manifest" >&2; exit 1; }
mkdir -p "$(dirname -- "$out")"

# Use the index as the payload allowlist; take bytes from the working tree so
# freshly built tracked outputs are included, but ignored/untracked local files
# (and regenerable Python caches) are never silently swept into the artifact.
file_list=$(mktemp)
trap 'rm -f "$file_list"' EXIT
git -C "$repo_root" ls-files -z -- apps > "$file_list"
[ -s "$file_list" ] || { echo "no tracked files under apps/ (unexpected before migration)" >&2; exit 1; }
tar --sort=name --format=posix \
    --pax-option=delete=atime,delete=ctime \
    --mtime='UTC 1970-01-01' --owner=0 --group=0 --numeric-owner \
    -C "$repo_root" --null --files-from="$file_list" -cf - \
  | zstd -T0 -10 -q -f -o "$out"

bytes=$(stat -c %s "$out")
sha=$(sha256sum "$out" | awk '{print $1}')
( cd "$(dirname -- "$out")" && sha256sum "$(basename -- "$out")" > "$(basename -- "$out").sha256" )
files=$(tr -cd '\0' < "$file_list" | wc -c)
head=$(git -C "$repo_root" rev-parse HEAD 2>/dev/null || echo unknown)
built_at=$(date -u +%Y-%m-%dT%H:%M:%SZ)
cat > "$manifest" <<EOF
artifact=$(basename -- "$out")
kind=device-apps-payload
bytes=$bytes
sha256=$sha
files=$files
git_head=$head
created_utc=$built_at
contents=apps/ (index-tracked paths; working-tree bytes)
tar=$((tar --version | head -1) 2>/dev/null || echo unknown)
zstd=$((zstd --version) 2>/dev/null || echo unknown)
EOF
echo "artifact=$out"
echo "sha256_file=$out.sha256"
echo "manifest=$manifest"
echo "bytes=$bytes"
echo "files=$files"
echo "sha256=$sha"
