# Release artifact helpers

These helpers prepare **binary release artifacts outside Git history**. They do
not publish or upload anything and never modify a tagged release.

## Apps payload (`z4os-apps-*.tar.zst`)

```sh
tools/release/pack-apps.sh ../artifacts/z4os-apps-$(date +%Y%m%d).tar.zst
```

- Packages the `apps/` working tree with normalized ownership, mtime, and
  deterministic member ordering; writes sibling `.sha256` and `.manifest.txt`.
- Requires GNU tar and zstd.
- Excludes only regenerable `__pycache__/` and `*.pyo`. Intentional sourceless
  Python runtime `.pyc` files are retained.
- Use after builds/tests complete and before publishing a release. Store the
  archive as a GitHub Release asset or external object-storage artifact, not
  as a commit on `main`.

## Bootable image (`*.img.zst`)

```sh
tools/release/pack-image.sh /path/to/z4os-YYYYMMDD-vNN.img
```

- Compresses with zstd (default level 12; `Z4OS_ZSTD_LEVEL` overrides), verifies
  zstd integrity and the round-trip SHA-256, and writes `.img.zst.sha256` plus
  `.manifest.txt`.
- Reports whether the compressed file is below GitHub Releases' 2 GiB per-file
  limit. A raw logical image size is not the transfer size: sparse zero extents
  compress away. Final gate is the compressed artifact size.
- Public distribution of images containing vendor blobs still requires a
  redistribution-rights check; see `system/docs/blobs.md`.

## Policy

Do not add new compiled binaries to Git. The current `apps/` tree is retained
while the repository migration is being prepared; its future updates belong in
release artifacts. See `docs/repository-migration.md` for the migration plan.
