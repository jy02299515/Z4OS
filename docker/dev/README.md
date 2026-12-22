# Z4OS host developer container

This container is for local frontend builds and host unit tests. It needs only
Docker Engine, an x86_64 host, and this checkout. It does not need an RK3562
device, SSH, a buildroot sysroot, or vendor blobs. It **does not build the
kernel, rootfs, or a flashable image**.

## One command

From the repository root (Linux/macOS, or WSL where Docker Engine is installed):

```sh
./docker/dev/run.sh
```

It builds `z4os-ui`, `z4os-volkeyd`, `z4watch` via `make`, plus the explicitly
requested `z4os-osd` target (`make -C frontend osd`), then runs
`make -C frontend test` and `make -C frontend test SAN=1`. Build outputs land in
the git-ignored `frontend/build/` directory and are owned by the calling user.

The OSD target is intentionally not part of `all`. You can rebuild it alone with:

```sh
./docker/dev/run.sh make -C frontend osd
```

Run one step or an arbitrary command inside the prepared image:

```sh
./docker/dev/run.sh make -C frontend test SAN=1
./docker/dev/run.sh make -C frontend clean
./docker/dev/run.sh bash
```

Without the helper:

```sh
docker build -t z4os-dev:local -f docker/dev/Dockerfile docker/dev
docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp \
  -v "$PWD:/src" -w /src z4os-dev:local
```

## Scope and reproducibility

- Base image `ubuntu:24.04` is pinned to a digest in `Dockerfile`.
- Packages come from Ubuntu 24.04 (`build-essential`, `pkg-config`, SDL2,
  SDL2_ttf, libdrm, libwayland-dev, libcairo2-dev, libpango1.0-dev). The
  installed set mirrors the `frontend-build` CI job.
- Ubuntu apt repositories are not snapshot-pinned. For a fully archive-stable
  environment, publish a prebuilt SDK image built from this file.
- Cross-compilation (`make dev`, `make dev-z4run`, `make dev-z4watch`,
  `make dev-osd`) additionally requires an aarch64 buildroot sysroot via
  `Z4OS_BUILDROOT`; that is not bundled here. `dev-osd` also needs the sysroot
  pkg-config metadata for wayland-client and pangocairo.
- Full system images also require non-redistributable vendor blobs; see
  `system/docs/building.md` and `system/docs/blobs.md`.
