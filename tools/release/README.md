# Release artifact helpers

These helpers prepare **binary release artifacts outside Git history**. They do
not publish or upload anything and never modify a tagged release.

## Apps payload (`z4os-apps-*.tar.zst`)

```sh
tools/release/pack-apps.sh ../artifacts/z4os-apps-$(date +%Y%m%d).tar.zst
```

- Packages the working-tree bytes of the paths frozen in
  `tools/release/apps-payload.txt`, with normalized ownership, mtime, and
  deterministic member ordering; writes sibling `.sha256` and `.manifest.txt`.
- Requires GNU tar and zstd.
- Unlisted or ignored/untracked local files are never included. After
  `apps/` is retired from Git tracking, update the allowlist explicitly if a
  release intentionally adds or removes payload paths.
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

`main` no longer tracks `apps/` (2026-12-23). Keep local build outputs in an
ignored `apps/` directory for packaging, but do not commit them back. Publish
the verified archives as checksummed release attachments. Historical tags
through v0.3.4 remain full snapshots; history slimming is tracked separately
in `docs/repository-migration.md`.
