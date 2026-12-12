# Z4OS v0.1.0（短版 Release Notes）

## 中文

首个公开版本：RK3562 掌机的完整开源系统（前端 + 系统构建内容）。

- **前端**：C + SDL2 / KMSDRM，五页 kiosk、纯手柄、43 模块、0 警告
- **大库**：8192 上限，5800+ ROM 卡约 0.8s 扫描
- **ROM 卡**：Z4OS / ROCKNIX（STORAGE）/ EmuELEC（EEROMS）自动挂载
- **PS2/Vulkan**：ARMSX2 3.0.3 + malisx2 0.7.0 + libvulkan 1.3.274，DQ5 约 52–60 fps
- **可验证**：13 项冒烟 + 截图矩阵 + 分级像素门禁

只提供源码与构建脚本，不含内核/buildroot 源码树、固件、厂商 blob、ROM/BIOS。

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output
make image    Z4OS_BUILDROOT=/path/to/buildroot/output
```

早期版本，接口可能调整；详细说明见 `README.md` 与 `docs/`。

## English

First public release: a complete open-source system for RK3562 handhelds (frontend + system build content).

- **Frontend**: C + SDL2 on KMSDRM, 5-tab kiosk, gamepad-first, 43 modules, zero warnings
- **Large libraries**: 8192 cap, 5800+ ROM card scanned in ~0.8 s
- **ROM cards**: Z4OS / ROCKNIX (`STORAGE`) / EmuELEC (`EEROMS`) auto-mount
- **PS2/Vulkan**: ARMSX2 3.0.3 + malisx2 0.7.0 + libvulkan 1.3.274; DQ5 ≈52–60 fps
- **Verification**: 13-check smoke test, screenshot matrix, tiered pixel gate

Source/build scripts only — no kernel/buildroot source trees, firmware, vendor blobs or ROM/BIOS.

```bash
make frontend Z4OS_BUILDROOT=/path/to/buildroot/output
make image    Z4OS_BUILDROOT=/path/to/buildroot/output
```

Early release; interfaces may change. See `README.md` and `docs/`.
