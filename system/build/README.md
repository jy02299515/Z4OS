# Phase 0 构建脚手架

> 目标：把「拿到 Linux 主机 → 编出可启动镜像」这条链路脚本化，别人拉仓库也能复现。
> **状态：尚未在任何构建主机上验证过**，第一次跑请逐段看输出，别直接 `./build-all.sh`。

## 0. 前置条件

| 项 | 要求 |
|---|---|
| 主机 | Linux x86_64，Ubuntu 22.04+ / Debian 12+（WSL2 亦可，但**源码必须放 ext4**，不能放 `/mnt/c`） |
| 磁盘 | ≥120GB 空闲（内核 ~30GB、Buildroot ~40GB、产物 ~10GB） |
| 内存 | ≥8GB（内核 `make -j` 建议 4 线程起） |
| 网络 | 能访问 github.com；国内建议配代理或用镜像 |
| 串口 | USB-TTL 接掌机 ttyS2（3.3V，115200→实际用 1500000）——**刷机前置，没有就别动 eMMC** |

## 1. 目录结构

```
Z4OS/
├─ build/                 # 本目录：脚本
│  ├─ 00-host-deps.sh     # 装依赖
│  ├─ 10-fetch.sh         # 拉源码（内核/u-boot/Buildroot/驱动）
│  ├─ 20-kernel.sh        # 编内核 + DTB
│  ├─ 21-uboot.sh         # 编 U-Boot（TPL + proper）
│  ├─ 30-image.sh         # 分区 + 组 TF/eMMC 镜像
│  └─ env.sh              # 所有路径与参数的单一来源
├─ board/z4os/            # 板级配置（Buildroot 外部树从这里长出来）
│  ├─ extlinux/extlinux.conf
│  └─ dts/                # 板级 DTS 存放处（从官方仓库取）
└─ out/                   # 全部产物（镜像、内核、日志），不进 git
```

## 2. 参数

所有可调参数集中在 `build/env.sh`：

| 变量 | 默认 | 说明 |
|---|---|---|
| `BOOT_MB` | 96 | boot 分区（FAT32） |
| `SYSTEM_MB` | 1280 | system 分区（squashfs） |
| `TOTAL_MB` | 3776 | 镜像总大小；设 0 = 填满目标设备 |
| `KERNEL_BRANCH` | develop-6.1 | Rockchip BSP 分支 |
| `UBOOT_BRANCH` | next-dev | Rockchip U-Boot 分支（含 RK3562） |
| `CROSS` | aarch64-linux-gnu- | 交叉工具链前缀 |

## 3. 典型流程

```bash
cd Z4OS
source build/env.sh

build/00-host-deps.sh        # 首次
build/10-fetch.sh            # 首次（约 3-5GB）
build/20-kernel.sh           # 产出 Image + dtb + modules
build/21-uboot.sh            # 产出 idbloader.img + u-boot.itb

# 有 rootfs 之后再组镜像
sudo build/30-image.sh /dev/sdX
```

## 4. 已知坑

1. **源码不能放 NTFS**：`/mnt/c`、`/mnt/g` 会丢权限位与大小写，编译必炸。
2. **U-Boot 的 defconfig 名字未确认**：`21-uboot.sh` 会先列出仓库里所有 `*rk3562*` 配置再选，若一个都没有就停下来报错，不做猜测。
3. **BL31 是 blob**：从现机 `u-boot.itb` 提取，放到 `out/blobs/`，不要提交进 GPL 源目录。
4. **GCC 版本**：Rockchip BSP 6.1 对 GCC ≥14 可能报错，`20-kernel.sh` 里留了降级说明。
5. **不要用 Windows 侧的工具写卡**：分区、格式化、dd 全在 Linux 做，避免 4K 对齐与权限问题。
