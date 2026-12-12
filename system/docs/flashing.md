# 刷写指南

## 目标机

RK3562 掌机（NGP45H / NGP45HT），4GB eMMC + 双 TF 槽。

## 分区布局（整卡镜像）

| 分区 | 起止（LBA，512B 扇区） | 大小 | 文件系统 | 用途 |
|---|---|---|---|---|
| idbloader | 64 起 | 512B 起 | 裸数据 | BootROM 第一阶段 |
| u-boot.itb | 16384 起 | 4 MiB | FIT | U-Boot + ATF + OP-TEE |
| p1 boot | 24576 起 | 128 MiB | FAT32 | `Image` / `dtbs/` / `extlinux/` |
| p2 system | — | 1152 MiB | squashfs | 只读根 |
| p3 apps | — | 1792 MiB | ext4 | 模拟器 / 前端 |
| p4 data | — | 剩余 | ext4 | 用户数据（存档、配置） |

> 精确偏移由 `system/build/env.sh` 的 `IDB_SEEK_SECT` / `UBOOT_SEEK_SECT` / `PART_START_SECT` 决定。
> p2 在整卡镜像中的字节偏移为 **146,800,640**。

## 整卡刷写（会清空 p3/p4）

```sh
# Linux/macOS
sudo dd if=system/output/z4os-baseline-*.img of=/dev/sdX bs=4M conv=fsync status=progress

# Windows
# 用 balenaEtcher / Rufus（DD 模式）写入，或 Rockchip 的 SDDiskTool
```

## 只更新系统分区（保留 apps/data）

```sh
# Linux：p2 起始字节 146800640，长度按实际 rootfs 大小
sudo dd if=rootfs.squashfs of=/dev/sdX bs=1M seek=$((146800640/1048576)) conv=fsync

# Windows（管理员 PowerShell）
$fs = [IO.File]::Open('\\.\PhysicalDriveN','Open','ReadWrite','ReadWrite')
$fs.Seek(146800640,'Begin') | Out-Null
$bytes = [IO.File]::ReadAllBytes('rootfs.squashfs')
$fs.Write($bytes,0,$bytes.Length); $fs.Flush($true); $fs.Close()
```

## 只更新内核 / DTB（p1 内文件）

```sh
# 支持直接覆盖，无需重刷分区
scp Image root@<设备IP>:/boot/Image
scp rk3562-ngp45h.dtb root@<设备IP>:/boot/dtbs/rk3562-ngp45h.dtb
# 重启生效
```

## 救砖 / Loader 模式

设备无 UART，救砖靠 Rockchip Loader：

```sh
# 设备按住 recovery/短接进入 loader 模式（USB 连接 PC）
upgrade_tool ld                           # 确认设备在线（Mode=Loader）
upgrade_tool wl 0x4000 u-boot.itb         # 重写 U-Boot（LBA 0x4000）
upgrade_tool rd                           # 复位
```

> 也可以从运行中的系统内直接修复引导区：
> `dd if=u-boot.itb of=/dev/mmcblk1 bs=1M seek=8 count=4 conv=fsync`

## 注意事项

- **不要写 eMMC**（`/dev/mmcblk0`）的系统分区，除非明确知道在覆盖什么（厂商兜底系统在其中）
- 刷写前拔掉 ROM 卡（TF2），避免误写
- 首次开机约 20~30 秒（initramfs 探测 → switch_root）
