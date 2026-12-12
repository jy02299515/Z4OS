# 专有二进制（blobs）说明

Z4OS 的可启动镜像需要几个**闭源**组件，它们**不随本仓库分发**，需要使用者从自己的设备或厂商固件中取得。

| 组件 | 用途 | 来源 | 可再分发 |
|---|---|---|---|
| `bl31.elf`（ATF） | 安全监控固件，负责 CPU/GPU/DDR 调频 | 设备 `uboot` 分区内的 FIT | ❌ 不可 |
| `optee.bin`（OP-TEE / bl32） | 安全世界 | 同上 | ❌ 不可 |
| `uboot.itb` | 自编译 U-Boot 与上述 blobs 打包成 FIT | 自行打包（`build/21-uboot.sh`） | U-Boot 本体 GPL-2.0+；blobs 部分不可 |
| DDR init / rkbin 片段 | DRAM 初始化 | 厂商固件 | ❌ 不可 |
| `libmali-*.so` | Mali-G52 用户态 GLES/Vulkan 驱动 | 设备 `/usr/lib/` 或厂商 rootfs | ❌ 不可（ARM 专有） |

## 获取方式

### 1. ATF / OP-TEE / U-Boot（FIT）

```sh
# 方式 A：设备进 loader 模式，直接从 uboot 分区读
system/scripts/fetch-blobs.sh --from-device

# 方式 B：已有 uboot.img / u-boot.itb 文件
system/scripts/fetch-blobs.sh --from-fit uboot.img
```

需要 Rockchip 工具（`upgrade_tool` / `rkdeveloptool`）或 `u-boot-tools`（`dumpimage`）。

> `uboot` 分区位置：LBA `0x4000`，长度 `0x2000` 扇区（本板 GPT 布局）。
> 不同厂商固件的分区表可能不同，可用 `upgrade_tool pl` 查看。

### 2. Mali 用户态驱动（libmali）

```sh
# 从运行中的 Z4OS 设备拷贝
scp root@<设备IP>:/usr/lib/libmali-*.so system/buildroot-external/package/z4os-libmali/files/

# 或从厂商 rootfs 镜像里提取（squashfs / ext4）
```

> 该目录下的 `.so` 已被 `.gitignore` 排除，不会进仓库。

## 校验

`fetch-blobs.sh` 会生成 `system/blobs/blobs.lock`，记录来源与文件清单，便于复现与排查。

## 为什么不能自带

- ATF / OP-TEE：「Allwinner/Rockchip 授权 + 未公开源码」，无再分发许可
- Mali：ARM Mali 驱动为专有二进制，仅允许随设备分发
- DDR init：Rockchip rkbin 中的二进制片段，许可不明

如果将来确认了再分发许可，可以把它们放进 `system/blobs/` 并更新本文与 `THIRD-PARTY-NOTICES.md`。
