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

## Full bootable image (`z4os-<date>-vNN-v<version>-full.img.zst`) — primary release asset

From the release after v0.4.5, the main release download is a **complete
4-partition image** (boot / system / apps / data). The apps partition is
preinstalled with the full `apps/` payload, so users flash one file and boot
straight to the frontend — no separate apps extraction or image+apps pairing.
The first such image is `z4os-20261231-v105-v0.4.5-full.img.zst` (728,987,413B,
SHA-256 `2b826d6db9a01850ab0d37104d4a6b50192b586c5bd2d5c106f301ec360b7734`),
validated on NGP45H (Rufus TF flash → dtbselect NGP45H → WiFi → Home/About 0.4.5).

Build outline (verified with v105 + apps v0.4.5):
- Start from the validated `z4os-<date>-vNN.img` system base and **do not
  re-run sgdisk**: the kernel cmdline pins `root=PARTUUID=614e0000-0000`; keep
  the base GPT/PARTUUID. p1/p2/p4 must stay byte-identical.
- Build the apps ext4 image (current geometry: 1,792 MiB, label `Z4OS-APPS`,
  4 KiB blocks, `-m 1`) from the 30-image.sh template tree plus the full
  payload extracted at the tree root (root:root, permissions/symlinks
  preserved; the template README/selftest may be replaced or merged).
- Write that filesystem over p3 of the base image (current geometry:
  `bs=1M seek=1292`; p3 ends before p4 at 3,084 MiB; total 3,959,422,976B).
- Verify: pre-p3 and post-p3 SHA-256 equal to the base; p3 md5 equals
  apps.img; `e2fsck -fn` clean; `dumpe2fs -h` label/blocks; `sgdisk -v` no
  problems and the same 4-partition table; debugfs md5 of key files
  (`/frontend/z4os-ui`, `z4run`, `z4os-osd`, catalog, wii/run.sh, wii
  configs, ngc.conf, …); `/apps` is mounted by follow-root from the same disk
  (no fs-UUID dependency).
- Compress with `dd if=<raw> iflag=direct bs=4M | zstd -T1 -12 -o <raw>.zst`
  (low memory, single thread; avoids WSL heavy-IO restarts) and verify the
  round-trip SHA-256. Generate `<raw>.zst.sha256` and
  `<raw>.zst.manifest.txt` (`kind=complete-4part-test-image`).
- Ship `*.img.zst`, `*.img.zst.sha256`, `*.img.zst.manifest.txt` and an
  ASCII-named flashing guide (`full-v<version>-flashing-guide.txt`; gh filters
  non-ASCII asset names) in the GitHub Release. The 2 GiB per-file
  limit applies to the compressed file (~0.7 GiB here). Guide template:
  `docs/full-image-flashing-guide.md` (update version/hashes each release).
- Make DTB selection prominent in the guide: the image default is
  `z4os-pocket-ais` (Pocket AIS boots directly); NGP45H/XF55H must pick their
  model with boot `dtbselect` before first boot. Current extlinux labels and
  menu order: `1) z4os-ngp45h` (NGP45H 1024x768), `2) z4os-pocket-ais`
  (Pocket AIS), `3) z4os-xf55h` (Xifan XF55H 720x1280). On-device:
  `/boot/dtbselect` or `z4os-dtbselect --set z4os-ngp45h`; on a PC:
  `dtbselect.exe` / `dtbselect.ps1` in the BOOT partition. XF55H is an
  engineering unit — full-card image is not release-validated on it. Also
  state that the image contains no ROM/BIOS/commercial covers.

The split assets (`z4os-apps-*.tar.zst` + `z4os-<date>-vNN.img.zst`) may
still be built for development/OTA and remain published on v0.4.5 and earlier
releases; they are no longer required for a release.

## Policy

`main` no longer tracks `apps/` (2026-12-23). Keep local build outputs in an
ignored `apps/` directory for packaging, but do not commit them back. From the release after v0.4.5, publish the complete 4-partition image
(system + apps preinstalled) as the primary release attachment; split
image+apps archives are optional. v0.4.5 keeps its 6 split assets and
additionally carries the validated full image. Publish
the verified archives as checksummed release attachments. Historical tags
through v0.3.4 remain full snapshots; history slimming is tracked separately
in `docs/repository-migration.md`.
