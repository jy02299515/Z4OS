# 构建指南

## 环境要求

- Linux（推荐 Ubuntu 22.04+，WSL2 亦可）或 WSL2 + Windows 宿主机
- 磁盘 ≥ 60GB（kernel 3.2G + buildroot 22G + output）
- 工具：`git make gcc g++ bc bison flex python3 rsync cpio unzip rsync file wget`
  以及 `u-boot-tools`（提供 `dumpimage`，用于提取 blobs）
- 建议 16GB 内存；`JOBS` 默认取 `nproc`

## 步骤

```sh
# 1) 源码（浅克隆，按 sources.lock 的 commit；约 2G）
system/scripts/fetch-sources.sh

# 2) 专有 blobs（ATF/OP-TEE；必须有，否则镜像无法启动）
system/scripts/fetch-blobs.sh --from-device      # 或 --from-fit uboot.img
#    详见 system/docs/blobs.md

# 3) Mali 用户态驱动（不可再分发，自行放入）
cp libmali-*.so system/buildroot-external/package/z4os-libmali/files/

# 4) 构建
./system/build.sh              # 全流程：自检 → 内核/UBoot → buildroot/rootfs → 打包
./system/build.sh kernel       # 只编内核 + DTB
./system/build.sh rootfs       # 只做 rootfs 注入
./system/build.sh image        # 只重打镜像
./system/build.sh check        # 只跑自检（31 段）
```

## 分区参数

在 `system/build/env.sh` 中集中定义（单位 MiB）：

| 变量 | 默认 | 说明 |
|---|---|---|
| `BOOT_MB` | 128 | p1 FAT32，放 Image / DTB / initramfs |
| `SYSTEM_MB` | 1152 | p2 squashfs（只读根） |
| `APPS_MB` | 1792 | p3 ext4（模拟器/前端，可写） |
| `TOTAL_MB` | 3776 | 整卡镜像大小（4GB eMMC） |

## 产物

```
system/output/z4os-baseline-<日期>-v<N>.img      # 整卡镜像
system/output/z4os-baseline-<日期>-v<N>.img.sha256
system/output/z4os-baseline-<日期>-v<N>.manifest.txt   # 版本说明（含各件 md5）
```

## 常见问题

| 现象 | 原因/处理 |
|---|---|
| `kernel/.watchdog.o.cmd: Permission denied` | 之前用 root 编过；`sudo make` 或 `chown -R $USER src/` |
| 内核编到一半 `No space left` | buildroot output 需要 ≥20G；清理 `system/output/` 或扩盘 |
| `dumpimage: command not found` | `apt install u-boot-tools` |
| 自检报 "缺 blobs" | 跑 `fetch-blobs.sh`（镜像不打包 blobs 时需手工放置） |
| 在 Windows 盘（DrvFs）上构建失败 | 必须在 Linux 原生文件系统上构建（`~/` 或 `/tmp`），WSL 的 `/mnt/c` 太慢且不支持部分元数据 |
