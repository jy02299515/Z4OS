# system/ —— 系统侧（Z4OS System）

> 本目录由**主线**维护。前端（`frontend/`）只依赖这里产出的镜像、设备脚本与 `platform.json`。

## 期望结构

```
system/
├── buildroot-external/       # buildroot 外部树（BR2_EXTERNAL）
│   ├── external.desc
│   ├── external.mk
│   ├── configs/              # z4os_rk3562_defconfig 等
│   └── package/              # 板级包（z4os-scripts、z4os-romcard …）
├── board/
│   └── rockchip/rk3562/      # DTS/DTB、panel、分区表、genimage 配置
├── patches/
│   ├── linux/                # 内核补丁（GPL-2.0）
│   ├── uboot/                # u-boot 补丁（GPL-2.0+）
│   └── buildroot/            # 外部包补丁
├── overlay/                  # 进镜像的 /etc、/usr 文件
├── device/                   # 设备侧脚本与 systemd 单元（romcard / launchers）
├── scripts/                  # 构建、打包、刷机辅助
└── build.sh                  # 一键构建镜像
```

## 必须遵守

- **不提交** ROM / BIOS / 固件 dump、`/data` 用户数据、私钥/密码、内网 IP
- **不提交** 厂商专有二进制（Mali libmali blob、Rockchip DDR init 等）；用获取脚本 + 文档说明
- 内核 / u-boot / buildroot 源码**不 vendor**：固定版本 + 补丁，由 buildroot 下载
- 许可证：本目录自写部分 **GPL-3.0**；`patches/linux` 派生自 GPL-2.0 内核，保持 GPL-2.0

## 与前端接口

- `platform.json`：`rom_root` / `rom_mounted` / `rom_layout` / `rom_label` / `w` / `h` / `video_mode` / `battery` / `cpu` / `gpu`
- `launch.json` + `launch.sh`：`{id, system, needs(kms|wayland|x11), rom}`
- ROM 卡：`z4os-romcard` 统一投影到 `/media/roms/{ROM,BIOS,SAVES,STATES}`

详见 `docs/contracts.md`、`docs/rom-card-compat.md`。
