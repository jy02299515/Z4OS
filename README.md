# Z4OS

面向 **RK3562 掌机**（开发机：Xifan NGP45H，1024×768，Mali-G52，2GB）的完整开源系统：**镜像 + 前端 + libretro 宿主 + 设备脚本**。

- `frontend/z4os-ui`：C + SDL2，跑在 **KMSDRM** 上，不依赖 X11/Wayland/Electron
- `frontend/z4run`：极简 **libretro 宿主**（GLES/软件渲染、存档、即时存档、音频、调试开关）
- `system/`：buildroot 外部树、内核/uboot 补丁、板级 overlay、`z4os-romcard`、systemd 单元（**主线维护**）

> 状态：**早期公开版本**，先开源共建。接口与目录仍可能调整。

![首页](docs/images/home.png)
![游戏](docs/images/games.png)
![设置](docs/images/settings.png)
![关于](docs/images/about.png)

> 截图中的游戏为 `Z4OS_ROM_ROOT` 指向的演示空 ROM（`DEMO_*`），封面全部为项目原创占位图；仓库不包含任何商业游戏素材。

## 特性

- **五页 kiosk 前端**：首页 / 游戏 / 软件 / 模拟器 / 其他；纯手柄操作
- **大库**：`MAX_GAMES=8192`，5800+ ROM 的卡实测可扫（约 0.8s）
- **封面**：`media/`、`images/`、同目录查找；缺失按 ROM 路径哈希分配原创占位池
- **机种过滤**：24 机种，兼容 ROCKNIX / EmuELEC / Batocera 目录别名（`snes→sfc`、`megadrive→md`…）
- **ROM 卡自动挂载**：`Z4OS` / `ROCKNIX(STORAGE)` / `EmuELEC(EEROMS)` 三种布局，统一投影到 `/media/roms`
- **设置持久化**：`/data/config/settings.json`；最近/收藏/会话分离
- **PS2/Vulkan**：ARMSX2 + malisx2 参考实现（`system/device/launchers/run_ps2.sh`），DQ5 实测 59 fps
- **可验证**：截图矩阵 + 分级像素门禁（A 0 容差 / A2 OSK / B 0.05% / C 报告）

## 仓库结构

```
frontend/        z4os-ui（43 模块）+ z4run（5 文件）+ 素材 + 工具 + 测试
system/          buildroot-external / board / patches / overlay / device / scripts
docs/            架构、UI 规格、构建部署、ROM 卡兼容、z4run 加固、PS2 Vulkan、路线图
LICENSES/        GPL-3.0、GPL-2.0（内核补丁）、OFL-1.1（字体）
```

## 构建

### 前端（交叉 aarch64）

需要 buildroot sysroot（含 SDL2 / SDL2_ttf / libdrm / GLESv2）：

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output
# 产物 frontend/build-dev/z4os-ui

make z4run    Z4OS_BUILDROOT=/path/to/buildroot/output
# 产物 frontend/build-dev/z4run
```

### 系统镜像

```bash
make image Z4OS_BUILDROOT=/path/to/buildroot/output
# 调用 system/build.sh（由主线提供）
```

### 主机语法检查

```bash
cd frontend && make        # 需主机 SDL2 + SDL2_ttf
```

## 部署与刷机

```bash
export Z4OS_HOST=root@<device-ip>
export Z4OS_KEY=~/.ssh/id_ed25519
frontend/tools/deploy-ui.sh frontend/build-dev/z4os-ui
```

镜像刷机步骤见 `docs/build-and-deploy.md` 与 `system/README.md`（主线补充）。

设备目录约定：

| 路径 | 作用 |
|---|---|
| `/apps/frontend/z4os-ui` | 前端 |
| `/apps/frontend/z4run` | libretro 宿主 |
| `/data/config/` | 设置 / 会话 / 最近 / 收藏 |
| `/media/roms/ROM/<sys>/` | 游戏（卡挂载到 `/media/roms`） |
| `/media/roms/BIOS/` | BIOS |
| `/run/z4os/platform.json` | 系统侧能力文件 |

## 测试

```bash
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tests/smoke-test.sh
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tools/shots.sh baseline
sh frontend/tools/gate.sh baseline out
```

## 许可

- 项目自写代码与原创素材：**GPL-3.0**（[LICENSE](LICENSE)）
- 内核/uboot 补丁：GPL-2.0 / GPL-2.0+（见 `LICENSES/`）
- 第三方组件、字体、专有二进制说明：[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md)
- 仓库**不包含** ROM、BIOS/固件、商业游戏封面、官方 logo、厂商专有 blob

> PlayStation、Nintendo、SEGA 等为其各自所有者的商标；本项目与其无隶属关系，机种名称仅用于兼容性描述。

## 参与

- 提交前：`frontend/tests/smoke-test.sh` + `frontend/tools/gate.sh`；代码 `-Wall -Wextra` 0 警告
- 系统侧改动：`system/` 由主线 review；板级/驱动变更请附 dmesg 与测试记录
- 大改动请附截图（`Z4OS_SHOT=/tmp/x.png Z4OS_SHOT_EXIT=1` 可直接出图）

### 系统（镜像）

```sh
system/scripts/fetch-sources.sh              # 上游源码（浅克隆，按 sources.lock 固定 commit）
system/scripts/fetch-blobs.sh --from-device  # ATF/OP-TEE（专有，见 system/docs/blobs.md）
./system/build.sh                            # 全流程（自检 → 内核/UBoot → rootfs → 打包）
```

产物在 `system/output/z4os-baseline-*.img`；刷写见 `system/docs/flashing.md`。

### 发布前预检

```sh
system/scripts/preflight.sh     # 二进制/敏感信息/语法/文档/.gitignore 一次跑完
```