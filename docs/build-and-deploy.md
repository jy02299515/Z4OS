# 构建与部署

## 1. 依赖

### 主机（只做语法/主机构建）
- gcc、make、pkg-config
- SDL2、SDL2_ttf（`make` 主机目标需要；没装时只能用交叉编译）
- libwayland-dev、libcairo2-dev、libpango1.0-dev（`make osd` 主机目标需要）

### 设备交叉编译
一份 buildroot sysroot，需包含：
- SDL2（2.30+）、SDL2_ttf
- libdrm、GLESv2（Mali 用户态驱动由系统镜像提供）
- Wayland 开发元数据（`wayland-client`、`pangocairo` 的 pkg-config/头文件；`make dev-osd` 需要）以及目标 rootfs 的 Sway/wlroots/Wayland 运行环境；日常显示架构见 [display-stack.md](display-stack.md)，主机 Docker 环境已包含 osd 所需的 Ubuntu 开发包。

## 2. 环境变量

| 变量 | 默认 | 说明 |
|---|---|---|
| `Z4OS_BUILDROOT` | `/path/to/buildroot/output` | buildroot 输出目录（其下有 `host/bin/aarch64-*` 与 `host/aarch64-buildroot-linux-gnu/sysroot`） |
| `Z4OS_HOST` | `root@192.168.1.100` | 设备 SSH 目标 |
| `Z4OS_KEY` | `~/.ssh/id_ed25519` | SSH 私钥 |
| `Z4OS_ROM_ROOT` | 无 | 覆盖 ROM 根（测试用，如 `/tmp/demo-roms`） |

## 3. 构建

```bash
# 前端
make dev Z4OS_BUILDROOT=/path/to/buildroot/output
# 产物 build-dev/z4os-ui

# libretro 宿主
make dev-z4run Z4OS_BUILDROOT=/path/to/buildroot/output
# 产物 build-dev/z4run

# 看护进程与全局 OSD（Wayland/Cairo/Pango dev 依赖）
make dev-z4watch Z4OS_BUILDROOT=/path/to/buildroot/output
make dev-osd Z4OS_BUILDROOT=/path/to/buildroot/output
```

`make dev` 用 `frontend/src/*.c` 全量编译；`-ffile-prefix-map` 只影响调试 `__FILE__`，便于与旧单文件版对照。

## 3.5 显示栈与运行模式（v0.3.6 起）

Z4OS 的显示栈是多支持的：**KMSDRM 直连、Wayland、XWayland 均可用**；当前 v0.3.6 三机型（XF55H / Pocket AIS / NGP45H）的日常配置是 **Sway 1.10 / wlroots 0.18.2 + Wayland 客户端（含 XWayland）**：`z4os-ui`、`z4run`、独立模拟器与 `z4os-osd` 都在同一个 Sway 会话内。supervisor 读 `/data/config/frontend.mode`；`sway` 是当前日常，`kmsdrm` 是可选直连（仍支持），源码也保留 `wayland`（cage）/`weston` 等模式分支。Sway 下 `Z4OS_STACK=sway`、`SDL_VIDEODRIVER=wayland`；`z4os-sway` 按所选 DTB rotation 配置输出 transform（XF55H rotation=90 → 1280×720；AIS/NGP45H normal → 1024×768）。

**v90 起新刷/空数据的 `/data` seed 和 supervisor 等缺省均为 `frontend.mode=sway`，全新用户不再需要手工 echo sway**；旧 v0.3.5/v0.3.6 镜像 seed 仍是 kmsdrm，已有设备保留原设置。v90 supervisor 的自动安全阀：sway 连续 3 次快速异常退出（稳定≥60s清零；rc0/200及部署信号不计）后持久写回 `kmsdrm`、落 `/data/logs/frontend-fallback.json`+日志并立即 KMS 重试；用户可把 mode 写回 `sway` 重试。KMSDRM 直连仍是受支持的可选路径，走 UI/z4run 旧内嵌 OSD；但 PPSSPP 2.0.2 是 SDL3 Wayland-only，且 XF55H 旋转依赖 Sway；回退KMS仅作安全阀。完整说明见 [display-stack.md](display-stack.md)。

## 4. 部署

```bash
export Z4OS_HOST=root@<device-ip>
export Z4OS_KEY=~/.ssh/id_ed25519
./tools/deploy-ui.sh build-dev/z4os-ui
```

**部署脚本会先停前端**：不要在前端运行时直接覆盖 `/apps/frontend/z4os-ui`，否则会触发 `Text file busy` 与 supervisor 重启循环。

## 5. 设备侧布局

```
/apps/frontend/z4os-ui       前端
/apps/frontend/z4run         libretro 宿主
/data/config/                设置/会话/最近/收藏
/media/roms/ROM/<sys>/       游戏（卡可挂到 /media/roms）
/media/roms/BIOS/            BIOS
/run/z4os/platform.json      系统侧能力文件
```

ROM 卡挂载（Z4OS / ROCKNIX / EmuELEC 三布局）由系统侧 `z4os-romcard` 负责，前端只读 `/media/roms/ROM`；参考 `docs/rom-card-compat.md` 与 `system/device/`。

## 6. 测试

```bash
# 冒烟（13 项：服务/库扫描/封面兜底/设置写盘/存档/残留进程）
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh tests/smoke-test.sh

# 截图矩阵 + 像素门禁
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh tools/shots.sh baseline
sh tools/gate.sh baseline out
```

截图前建议用 `frontend/tools/profile/` 的固定配置覆盖 `/data/config`（`shots.sh` 已内置备份/还原），否则最近/收藏/设置会影响截图结果。

## 7. PS2 / Vulkan（可选）

`system/device/launchers/run_ps2.sh` 是 ARMSX2 启动器参考实现：
- 需要 malisx2（Mali Vulkan 驱动）+ **libvulkan ≥ 1.3.274**（1.3.262 会在 GS 初始化崩溃）
- 用 `run-with-malisx2.sh` 生成 ICD，`VK_ICD_FILENAMES` 指向它
- 大屏模式原生手柄，不要再叠加 gptokeyb（会冲突）

## 8. 常见问题

| 现象 | 原因 / 处理 |
|---|---|
| 部署后前端反复重启、`Text file busy` | 二进制被运行中进程占用；先停服务再替换（deploy-ui.sh 已处理） |
| 游戏页空白 / 机种缺失 | 检查 `/run/z4os/platform.json` 的 `rom_mounted`、`rom_layout`；或 `Z4OS_ROM_ROOT` 是否指对 |
| 截图是旧画面 | 上次前端未正常退出；确认 `systemctl stop` 后再截 |
| 字体不是思源黑体 / 中文显示成方块 | 确认 `/apps/assets/fonts/NotoSansSC-Medium.ttf` 已随 apps 载荷部署（tracked 源 `frontend/assets/fonts/NotoSansSC-Medium.ttf`，白名单 `tools/release/apps-payload.txt`）；缺失时回退系统 `wqy-zenhei.ttc`，再缺才方块 |

### 8.1 主 UI 字体（Noto Sans SC Medium 500）

- tracked 源：`frontend/assets/fonts/NotoSansSC-Medium.ttf`（SIL OFL 1.1，许可 `LICENSE-NotoSansSC.txt`；由 PS2 随附的 Noto Sans SC 可变字体在 wght=500 实例化并重命名，cmap 30890、未子集化）。
- 运行时：`/apps/assets/fonts/NotoSansSC-Medium.ttf`（从 `frontend/assets/fonts/` 复制进 `apps/assets/fonts/`，并加入 `tools/release/apps-payload.txt`）。
- 加载优先级（`frontend/src/text.c`）：`/data/fonts/ui.ttf|ui.ttc`（开发覆盖）→ `/apps/assets/fonts/NotoSansSC-Medium.ttf` → `platform.json` 的 `font_ui`（旧系统 wqy-zenhei 回退）→ DejaVu。启动日志打印 `z4os-shell: ui font: <路径>`。
- OSD（`z4os-osd`）通过 fontconfig app font 注册同一文件；eMMC 工具用同一路径；两者缺失时均回退 wqy-zenhei。
- Noto 的行框比文泉驿高（20px：ascent 24/H 29 对 20/26），`text_cy`/`text_cy_b`/`text_ccy_b` 会按字体度量做光学垂直补偿（墨迹中心对准 cy）；固定顶锚点 `text()`/`text_b()` 的墨迹会低约 3–7px，相关图标/圆点/徽标需按截图微调（如首页“收藏”分页点）。
- 字体变化影响全部页面宽度/基线：需重编 UI/OSD/eMMC 并做页面截图回归（含英文），同时更新 About 文案、`THIRD-PARTY-NOTICES.md`、`legal/`、`docs/licensing.md`。

---

## 9. 完整镜像（Release 主推）

自 v0.4.5 之后的版本，Release 主推 **4 分区完整镜像**（boot/system/apps/data，apps 预装进 p3），用户刷一个文件即可，不再需要分开刷系统镜像与解压 apps。首个完整镜像 `z4os-20261231-v105-v0.4.5-full.img.zst`（728,987,413B，SHA-256 `2b826d6d…`）已随 v0.4.5 Release 附加（同时保留原 6 个分包资产）。

要点：
- 以已验证的系统基础镜像为底，**不要重跑 sgdisk**（`root=PARTUUID=614e0000-0000`；GPT/PARTUUID 保持不变），p1/p2/p4 逐字节保持。
- 仅替换 p3（当前几何 1,792MiB、label `Z4OS-APPS`、`seek=1292`）：30-image.sh 模板树 + apps 载荷解到树根（root:root、权限/符号链接保留）。
- 校验：pre-p3/post-p3 SHA 对基础镜像、p3 md5 == apps.img、`e2fsck -fn`、`dumpe2fs -h`、`sgdisk -v/-p`、debugfs 关键文件 md5（UI/z4run/z4os-osd/catalog/wii run.sh/三配置/ngc.conf…）、zst round-trip SHA。
- 打包：`dd if=<raw> iflag=direct bs=4M | zstd -T1 -12 -o <raw>.zst`（低内存单线程，规避 WSL 重 IO 重启）；产出 `.zst` + `.sha256` + `.manifest.txt` + 刷写说明一并上传 Release（说明的 Release 资产名用 ASCII：`full-v<ver>-flashing-guide.txt`，gh 会把中文文件名滤成 `-.txt`；<2GiB 单文件限制；完整镜像约 0.7GiB）。
- 注意 WSL 重 IO 会重启：`mke2fs -d` 大树、loop 写大文件、`cp` 3.7G、`zstd -T0` 整文件都可能触发；用空 mkfs + loop 拷入 apps.img、现有 raw 上 `dd seek=1292` 注入、流式压缩/校验。细节见 `tools/release/README.md`。
- 机型 DTB：镜像默认 `z4os-pocket-ais`；NGP45H/XF55H 刷完、开机前必须选型——boot 分区 `dtbselect.exe`/`dtbselect.ps1`（菜单顺序 1) NGP45H 2) Pocket AIS 3) XF55H），或掌机 `/boot/dtbselect`、`z4os-dtbselect --set z4os-ngp45h`。刷写说明模板与完整步骤见 `docs/full-image-flashing-guide.md`；当前采用“单镜像 + dtbselect”，当前决定（2027-01-01，系统侧建议、仓库侧记录）：保持单镜像 + dtbselect，不默认制作机型变体；若确需变体只改 p1 `extlinux.conf` 的 `DEFAULT`（p1 将不再与基础镜像逐字节一致，须在 manifest 说明）。

### 9.1 可复现：`APPS_PAYLOAD`（30-image.sh 可选，默认未设）

- `system/build/30-image.sh` 支持环境变量 **`APPS_PAYLOAD=<z4os-apps-*.tar.zst>`**（默认未设 → apps 分区仍只有 30-image 模板树，行为同旧）。
- 设了后：`zstd -dc "$APPS_PAYLOAD" | tar -x -C "$ATREE" --strip-components=1 --numeric-owner`（载荷顶层 `apps/` 剥层，覆盖同名模板文件）→ `mke2fs -F -t ext4 -L Z4OS-APPS -m 1 apps.img`（**空 fs**）→ `mount -o loop` → `cp -a ATREE/. mnt/` → sync → umount → `e2fsck -fn`。**不再对大 ATREE 跑 `mke2fs -d`**（WSL 会重启）。需 root（sudo）运行。
- 例：`sudo env APPS_PAYLOAD=out/artifacts/z4os-apps-v0.4.5.tar.zst bash system/build/30-image.sh out/z4os-full.img 4096`（⚠ 本机 WSL 的 `sudo -E` 不传环境，会静默跑成默认未设路径；必须 `sudo env APPS_PAYLOAD=… bash …`）
- v0.4.5 首个完整镜像仍是用「已验证 v105 raw 为底 + dd 注入 p3（seek=1292）」合成（不动 GPT/PARTUUID）；`APPS_PAYLOAD` 是下次从零构建全镜像的可复现入口。构建后仍走 §9 校验清单。
- ✅ 验证状态（2027-01-01）：已用真实 `z4os-apps-v0.4.5.tar.zst` **端到端干跑通过**（17s，WSL 无重启）——`sudo env APPS_PAYLOAD=… bash 30-image.sh <img> 3776` → 日志「==> 预装 apps payload」→ p3 md5 a01fd0e6…、`e2fsck -fn` 干净（Z4OS-APPS，4520 inodes/263311 blocks/458752）、debugfs 关键 md5 同正式（UI e4f82980/z4run 19c21fca/osd 43f533ef/catalog 790080ca/wii run.sh 2a5c321e）、owner root:root mode 0755、30 个 symlink 正确、p2 前缀 md5=rootfs ab7e8b53…、总大小 3,959,422,976、`sgdisk -v` no problems。对照（未设 APPS_PAYLOAD）=原模板路径（/frontend 空）能跑。⚠ WSL `sudo -E` 不传环境 → 必用 `sudo env APPS_PAYLOAD=… bash …`。钩子无需调整，可作为正式构建入口。
