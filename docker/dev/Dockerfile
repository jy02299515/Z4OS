# syntax=docker/dockerfile:1
# Z4OS host developer environment.
# Builds the host frontend and runs unit tests; it does NOT build a device
# sysroot or a flashable RK3562 image. Base image is pinned by digest.
FROM ubuntu:24.04@sha256:541f4bc68ba6724c7bbf055e3f8e9fd1be134f690a5521a22e7904249ed82f09

ENV DEBIAN_FRONTEND=noninteractive

RUN apt-get update \
 && apt-get install -y --no-install-recommends \
      build-essential \
      ca-certificates \
      pkg-config \
      libsdl2-dev \
      libsdl2-ttf-dev \
      libdrm-dev \
      libwayland-dev \
      libcairo2-dev \
      libpango1.0-dev \
 && rm -rf /var/lib/apt/lists/*

WORKDIR /src

# Override the command for a single step, e.g.:
#   docker run --rm --user "$(id -u):$(id -g)" -e HOME=/tmp \
#     -v "$PWD:/src" -w /src z4os-dev:local make -C frontend test SAN=1
CMD ["bash", "-lc", "set -e; make -C frontend clean; make -C frontend; make -C frontend osd; make -C frontend test; make -C frontend test SAN=1"]
