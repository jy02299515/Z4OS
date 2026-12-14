# system/ —— 系统侧（Z4OS System）

> 由系统侧维护。前端（`frontend/`）只依赖这里产出的镜像、设备脚本与 `platform.json`。

## 目录

```
system/
├── sources.lock          # 上游源码固定版本（kernel / uboot / buildroot 的 commit）
├── build.sh              # 一键构建（拉源码 → 打补丁 → buildroot → 打包镜像）
├── build/                # 构建流水线（10~90 编号脚本，build.sh 依次调用）
├── board/                # 板级文件：DTS 修正脚本、defconfig、分区表、logo 资源
├── patches/
│   └── kernel/           # 内核补丁（0001 起）
├── overlay/              # 直接进镜像的 /etc、/usr 文件（systemd 单元、默认配置）
├── buildroot-external/   # BR2_EXTERNAL 树（external.desc / configs / package）
├── kmod/                 # 内核模块源码（ocvol / clktest）
├── tools/                # 调试与测试工具（cpufreq-probe / sd-speed-check 等）
├── scripts/
│   ├── fetch-sources.sh  # 按 sources.lock 浅克隆上游源码 + 应用补丁
│   ├── fetch-blobs.sh    # 从设备/固件提取专有 blobs（ATF/OP-TEE）
│   └── check-private.sh  # 敏感信息扫描（CI 用 --strict）
├── docs/
│   └── blobs.md          # 专有二进制说明与获取方式
├── device/               # 设备侧脚本（romcard / launchers）
└── sources/  blobs/      # 拉取/生成，已被 .gitignore 排除
```

## 构建流程

```sh
# 0) 依赖：buildroot 需要的宿主机包 + u-boot-tools（dumpimage）+ python3
system/scripts/fetch-sources.sh      # 拉 kernel/uboot/buildroot（浅克隆，按 commit）
system/scripts/fetch-blobs.sh --from-device   # 取得 ATF/OP-TEE（见 docs/blobs.md）
#    Mali 用户态驱动需自行放入 buildroot-external/package/z4os-libmali/files/

system/build.sh                      # 依次执行 build/1x~9x，产出 out/z4os-baseline-*.img
```

产物：`out/z4os-baseline-<日期>-v<N>.img` + `.sha256` + `.manifest.txt`
刷写：`scripts/flash-*.ps1`（B 部分待补）或按 `docs/flashing.md` 手工写入。

## 三个源码树

| 名称 | 仓库 | 固定 commit（见 `sources.lock`） |
|---|---|---|
| linux | rockchip-linux/kernel | `77168c8d…`（develop-6.1） |
| uboot | rockchip-linux/u-boot | `1c535d65…`（2017.09 vendor） |
| buildroot | buildroot | `2f9129e7…`（2025.02.20） |

我们的改动以 patch 形式放在 `patches/`，不直接改上游工作树。

## 专有件（不入库）

ATF / OP-TEE / DDR init / Mali libmali 均为闭源或再分发受限，**仓库不含二进制**。
获取方式见 `docs/blobs.md` 与 `scripts/fetch-blobs.sh`。

## 许可证

- 本目录下的构建脚本、overlay、板级脚本、文档：**GPL-3.0**（与 frontend 一致）
- kernel / u-boot / buildroot：保持各自 GPL-2.0(+) 许可
- 第三方包：见根目录 `THIRD-PARTY-NOTICES.md`

## 当前状态（2026-12-13）

- [x] `sources.lock` + `fetch-sources.sh`（浅克隆，最轻）
- [x] `check-private.sh`（7 类扫描，**当前仓库 0 命中**，`--strict` 可供 CI）
- [x] `fetch-blobs.sh`（设备 Loader / FIT 提取）
- [x] `patches/kernel/0001-clk-scmi-snap-discrete-rate.patch`
- [x] `docs/blobs.md`
- [x] **`build.sh` 串联**（all / kernel / rootfs / image / check）
- [x] **板级文件已迁入**：`board/`（119 文件）、`build/`（42）、`buildroot-external/`（28）、`kmod/`、`tools/`
- [x] **文档**：`docs/{building,flashing,hardware,known-issues}.md`
- [x] `docs/ps2-vulkan.md`、`docs/roadmap.md`
- [x] `.github/workflows/ci.yml`（语法 + check-private + 专有二进制检查）
- [x] `SOURCE.txt`（GPL 组件源码清单）
- [x] `scripts/preflight.sh`（发布前一键预检，当前全过）
- [ ] P3：`overlay/` 物理拆分到 `system/overlay`（现引用 `board/z4os/overlay`）

## 敏感信息清理（2026-12-13 完成）

| 项 | 处理 |
|---|---|
| initramfs 里写死的家用网段 `192.168.31.x` | 改为 `/boot/static-net.conf` 可选配置 |
| `tools/test-mali-blob.sh` 写死设备 IP | 改环境变量 `Z4OS_IP` |
| `board/scripts/usb-gadget.sh` 固定 MAC | 改为每次开机随机生成（02: 本地管理） |
| `frontend/Makefile` 的 `/home/<user>` 路径 | 改 `$(HOME)` / `BR_HOST`（前端侧文件，已代为修正） |