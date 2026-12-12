# Z4OS v0.1.0 — Release Notes

> 2026-12-13 · 首个公开版本 / First public release

## English

### Highlights

- **Frontend `z4os-ui`**: C + SDL2 on KMSDRM; 5-tab kiosk UI, gamepad-first, 43 modules, `-Wall -Wextra` 0 warnings
- **`z4run`**: minimal libretro host (GLES hw / software paths, SRAM, savestates, audio, debug switches)
- **Large libraries**: `MAX_GAMES=8192`; 5800+ ROM card scanned in ~0.8 s (was truncated at 512 before)
- **Covers**: lazy lookup + project-original placeholder pool fallback; no commercial art shipped
- **ROM card compatibility**: Z4OS / ROCKNIX (`STORAGE`) / EmuELEC (`EEROMS`) layouts auto-mounted to `/media/roms`
- **PS2 / Vulkan**: ARMSX2 3.0.3 + malisx2 0.7.0 + Vulkan loader 1.3.274; *Dragon Quest V* (SLPM-65555) ≈ 52–60 fps on Mali-G52
- **Verification**: smoke test (13 checks) + screenshot matrix + tiered pixel gate

### What's in the repo

`frontend/` (UI, z4run, assets, tools, tests), `system/` (buildroot external tree, board, patches, overlay, device scripts), `docs/`, `LICENSES/`.

`system/` is provided as **source/build scripts**; it contains no kernel/buildroot source trees, no firmware and no vendor blobs.

### Known limitations

- Early release: interfaces/paths may change
- No prebuilt image attached yet (build with `make image` after fetching sources/blobs)
- Mali libmali blobs and other proprietary binaries are **not** redistributed; see `system/docs/blobs.md`
- Some EmuELEC cards mix GBK/UTF-8 filenames; a few titles may show `?`

### Build & test

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output
make z4run    Z4OS_BUILDROOT=/path/to/buildroot/output
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tests/smoke-test.sh
```

## 中文

### 亮点

- **前端 `z4os-ui`**：C + SDL2 / KMSDRM，五页 kiosk、纯手柄、43 模块、`-Wall -Wextra` 0 警告
- **`z4run`**：极简 libretro 宿主（GLES 硬件/软件路径、SRAM、即时存档、音频、调试开关）
- **大库**：`MAX_GAMES=8192`，5800+ ROM 卡约 0.8s 扫描完成（此前 512 截断）
- **封面**：按需查找 + 原创占位池回退；不含商业封面
- **ROM 卡兼容**：Z4OS / ROCKNIX（`STORAGE`）/ EmuELEC（`EEROMS`）自动挂载并投影到 `/media/roms`
- **PS2/Vulkan**：ARMSX2 3.0.3 + malisx2 0.7.0 + Vulkan loader 1.3.274；《勇者斗恶龙Ⅴ》约 52–60 fps（Mali-G52）
- **可验证**：13 项冒烟 + 截图矩阵 + 分级像素门禁

### 仓库内容

`frontend/`（前端、z4run、素材、工具、测试）、`system/`（buildroot 外部树、board、补丁、overlay、设备脚本）、`docs/`、`LICENSES/`。

`system/` 只提供**源码/构建脚本**，不含内核与 buildroot 源码树、固件和厂商 blob。

### 已知限制

- 早期版本：接口与路径可能调整
- 暂未附预编译镜像（需拉取源码/blob 后 `make image`）
- Mali libmali blob 等专有二进制**不再分发**，见 `system/docs/blobs.md`
- 部分 EmuELEC 卡存在 GBK/UTF-8 混编文件名，个别标题显示 `?`

### 构建与测试

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output
make z4run    Z4OS_BUILDROOT=/path/to/buildroot/output
Z4OS_HOST=root@<ip> Z4OS_KEY=~/.ssh/id_ed25519 sh frontend/tests/smoke-test.sh
```
