# GPU / Vulkan 说明

## 硬件与驱动

| 项 | 值 |
|---|---|
| GPU | Mali-G52（Bifrost，MP1） |
| 内核驱动 | 厂商 kbase（`drivers/gpu/arm/bifrost`，随 BSP 内核） |
| 用户态 | **libmali**（ARM 专有 blob，多版本共存） |
| 支持的 API | GLES 3.2 / Vulkan 1.1（Vulkan 需带 ICD 的 blob） |

## 多版本 blob 布局

镜像里同时保留多个 libmali 版本，便于按应用切换（不同版本对 Vulkan/GLES 的
bug 与性能差异很大）：

```
/apps/emulators/...          # 应用侧通过环境变量选择
/usr/lib/libmali-*.so        # 各版本 blob
```

选择方式（按优先级）：

1. 应用自带 `LD_LIBRARY_PATH` 指定某个 blob
2. 环境变量 `Z4OS_MALI=<版本标签>`（由启动脚本注入）
3. 默认版本（`platform.json` 的 `gpu.default`）

`platform.json` 里同时给出可用清单：

```json
"gpu": { "gles": "3.2", "vulkan": "1.1",
         "blobs": ["g29p1", "..."], "default": "g29p1" }
```

## Vulkan 注意事项

- **Loader 版本**：建议 ≥ 1.3.274（更早版本对 `VK_EXT_*` 支持不全）
- **ICD json**：`/usr/share/vulkan/icd.d/mali.json`，指向具体 blob
- **push descriptor / descriptor indexing**：部分 blob 声明支持但实际异常，
  我们在 `tools/vk-icd-clamp.c` 里做了能力钳制（避免模拟器崩溃）
- 测试工具：`tools/vk-wl-test.c`（Wayland 下创建 Vulkan surface）、
  `z4os-vkcheck`（打印设备能力）

## 常见问题

| 现象 | 处理 |
|---|---|
| 模拟器启动即崩 | 降级 Vulkan 到 GLES 路径（前端 `needs` 改为 gles） |
| `vkCreateInstance` 失败 | 检查 ICD json 路径与 blob 是否存在 |
| 画面撕裂/黑屏 | 切换 `video_mode`（kms ↔ wayland），见 `docs/architecture.md` |
| GPU 频率上不去 | 见 `known-issues.md` 第 2、4 条（900 档电压余量 / 温度墙） |

## 为什么 blob 不在仓库

libmali 是 ARM 专有二进制，不可再分发。获取方式见 `docs/blobs.md`。
