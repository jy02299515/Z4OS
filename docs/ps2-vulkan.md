# ARMSX2（PS2）Vulkan 跑不起来 —— 问题整合与待查清单

> [!NOTE]
> **历史问题归档（2026-12-02 起）**：下面的 cage/KMS/纯 ALSA/旧版 ARMSX2 记录是当时实验环境与排障证据，并非 v0.3.6 当前日常配置。Z4OS 显示栈多支持（KMSDRM 直连、Wayland、XWayland 均可用）；v0.3.6 三台当前日常是 **Sway/Wayland**，ARMSX2 启动适配以 apps 内 `run_ps2.sh` / `run-with-malisx2.sh` 和 [display-stack.md](display-stack.md) 为准；新版 PS2 状态见 `docs/release-notes-v0.3.6-short.md` 与系统侧文档。

> 2026-12-02 01:30 ｜ 供分析侧定位"我们漏了什么"
> 结论状态：**原结论（"ARMSX2 自身 bug，无法绕过"）需要更正** ——
> 新证据：硬件几乎一致、内存频率更低的 **AISLCP Pocket AIS** 上有成功运行 ARMSX2 的实例。
> 所以**一定是我们环境里缺了/错了什么**，本文把所有已知事实、崩溃证据、已排除项列出来。

---

## 一、设备与软件栈（事实）

| 项 | 值 |
|---|---|
| 设备 | Xifan NGP45H（RK3562） |
| SoC / GPU | 4×Cortex-A53 @2.0GHz / Mali-G52 |
| 内存 | 2GB（LPDDR4） |
| 屏幕 | 1024×768 DSI |
| 内核 | **6.1.172**（自定义 buildroot，2026-11-29 构建） |
| 页面大小 | **4K**（`CONFIG_ARM64_4K_PAGES=y`）✓ 与 ARMSX2 的 4K-page 构建匹配 |
| 发行版 | 自建 Buildroot（无 systemd 依赖的第三方组件，纯 ALSA，无 Pulse/PipeWire） |

### Vulkan 现状

| 项 | 值 |
|---|---|
| Loader | **libvulkan.so.1.3.262**（`/usr/lib`） |
| ICD（默认） | `/usr/share/vulkan/icd.d/mali.json` → `/usr/lib/libMaliVulkan.so.1`，`api_version: 1.3.0` |
| 隐式层 | `VkLayer_window_system_integration.json`（ARM WSI） |
| **驱动 A：g29p1**（系统默认） | `arm_release_ver g29p1-12eac0`；**声明 apiVersion 1.3.303**；有 `sync2`、`dynamic_rendering`；**缺 `VK_EXT_descriptor_indexing`、缺 `VK_KHR_push_descriptor`** |
| **驱动 B：malisx2 0.6.1** | Mesa 27 系独立实现（走 kbase `/dev/mali0`）；`driverInfo v1.r44p1-malisx2.0.6.1`；**device apiVersion 1.1.368**；**有 `VK_KHR_push_descriptor` (rev2)**、`VK_KHR_dynamic_rendering`、`dynamic_rendering_local_read`、`VK_KHR_wayland_surface`（rev6）、xcb、xlib、headless |
| GPU 档位管理 | `z4os-gpu list|run`：现有 g29p1（默认）+ g29p1-11（Vulkan 1.1 视图）；g24p0 已被系统侧移除 |

### ARMSX2 相关

| 项 | 值 |
|---|---|
| 版本 | **ARMSX2 2.9.7**（Qt AppImage，`/apps/emulators/ps2/squashfs-root`，二进制 `armsx2-qt`） |
| SDL 版（试过） | `ARMSX2-nightly-20261129-...-Linux-arm64-SDL-handheld.tar.zst`（无 Qt，静态 SDL，KMSDRM） |
| 配置 | `/data/ps2-home/.config/ARMSX2/inis/PCSX2.ini`：`Renderer = 12`（当前=GLES，可用）、`Adapter = Mali-G52`、BIOS 指向 `/media/roms/BIOS/ps2` |
| 启动方式 | `run.sh`：`QT_QPA_PLATFORM=wayland`、`QT_SCALE_FACTOR=0.8`、cage 合成器、`AppRun -batch -fastboot <game>` |

---

## 二、尝试矩阵（全部实测）

| # | 前端 | Vulkan 驱动 | 结果 |
|---|---|---|---|
| 1 | Qt AppImage | 系统 g29p1 blob | ❌ `Host fault: SIGSEGV at 0x0` |
| 2 | Qt AppImage | malisx2 0.6.1 | ❌ `SEGV_ACCERR` 在 `libvulkan_malisx2.so+0x3334d4` |
| 3 | Qt AppImage | malisx2 0.6.0 | ❌ 同上，偏移 `+0x335084` |
| 4 | SDL-handheld | malisx2 0.6.1 | ❌ 同 #2 |
| 5 | SDL-handheld | GLES | ❌ `VMManager::Initialize failed (result 1)`（SD 版缺键盘输入源，**另一个问题**） |
| 6 | Qt AppImage | GLES（Renderer=12） | ✅ **可用，合金弹头5 56fps** |

**当前生产配置 = #6（GLES）**；Vulkan 是我们想打通但没成功的路径。

---

## 三、崩溃证据（两次不同崩溃，性质不同）

### 崩溃 A：系统 blob（g29p1）+ Vulkan

```
Opening GS...
Using Vulkan GPU 'Mali-G52' for automatic renderer check.
Allowing Vulkan as default renderer.
VK: Using non-push-descriptor texture binding fallback     ← 关键：走了 fallback 路径
Host fault: SIGSEGV (SEGV_MAPERR) at 0x0000000000000000
  pc 0x0000000000000000: not in recompiled code
  lr armsx2-qt+0x9420dc
```

- 崩溃在 **pc = 0x0**（调用空函数指针），返回地址 `armsx2-qt+0x9420dc`
- 反汇编该函数：`GSDeviceVK::ProcessDeviceExtensions` 中有 `blr x25`，而 **x25 来自一个全局函数指针表，值为 0**
- 早前一次同路径崩溃的地址是 `0x00747265706f7250`，按 ASCII 解 = **`"Propert"`**（字符串常量地址被当成指针用）

**解读**：ARMSX2 在"没有 push_descriptor"时走 fallback，该 fallback 依赖的某个扩展函数指针未被解析（为 0）→ 调用即崩。

### 崩溃 B：malisx2 + Vulkan

```
MESA: info: malisx2 build 9fbc7da29009, driverInfo v1.r44p1-malisx2.0.6.1...
Host fault: SIGSEGV (SEGV_ACCERR) at 0x0000007e84655dd0
  thread 7104 "GS", signal 11, si_code 2
  pc 0x0000007e8469b4d4: libvulkan_malisx2.so+0x3334d4
```

反汇编该点：

```
3334c0:  ldr   w26, [x1]     ← 读 x1 指向的内存（成功）
3334d4:  str   wzr, [x1]     ← 把 0 写回 x1 指向的内存 → SEGV_ACCERR（**目标页只读**）
```

- `si_code = 2` = `SEGV_ACCERR`：**页面存在但不可写**
- 说明 x1 指向的是**只读映射**（很可能是 ARMSX2 的 `.rodata`/字符串常量/SDL 内部 const 缓冲）
- 同一现象在 0.6.0（`+0x335084`）与 SDL 版上**完全重现**，排除"单一版本回归"

**解读**：ARMSX2 把一个**只读指针**当成了"输出参数"传给驱动；malisx2 老实往里写 → 撞只读页。

---

## 四、已排除的假设（附依据）

| 假设 | 排除依据 |
|---|---|
| 页面大小不匹配（ARMSX2 要 4K） | 我们是 **4K pages** ✓ |
| malisx2 版本回归 | 0.6.0 与 0.6.1 崩在几乎相同位置（+0x335084 / +0x3334d4） |
| ICD json 里 `api_version` 声明过高 | 把 1.3.0 改成 1.1.0 后崩溃**完全不变**，已还原 |
| Vulkan loader 不认 `VK_ICD_FILENAMES` | wrapper 同时设 `VK_DRIVER_FILES` + `VK_ICD_FILENAMES`，`--check` 确认驱动被加载 |
| 隐式 WSI 层干扰 | 设 `VK_LOADER_LAYERS_DISABLE=VkLayer_window_system_integration` 后仍崩 |
| 前端形态（Qt vs SDL）导致 | 两种前端崩法一致（SDL 版同样崩在 malisx2 内部） |
| GPU 档位/驱动切换问题 | 已用 `z4os-gpu run g29p1` 与 malisx2 wrapper 显式指定，不依赖默认 |
| 内存不足 | 崩溃发生在 GS 初始化阶段（RSS < 600MB，2GB 机器充足） |
| Wayland vs KMSDRM | 两种显示路径都试过（cage/Wayland、SDL_VIDEODRIVER=kmsdrm），崩点相同 |

---

## 五、尚未排除的假设（**重点**，供分析侧）

### 5.1 最可疑：驱动能力差异（AIS 那边到底用什么驱动？）

我们两个驱动都**缺 `VK_EXT_descriptor_indexing`**（blob 与 malisx2 都没有）：

```
{"api":"1.3.303","descriptor_indexing":false,"push_descriptor":false, ...}
```

- PCSX2/ARMSX2 的 Vulkan 后端**重度依赖 descriptor indexing**（bindless 纹理）
- 若 AIS 上的驱动**有**该扩展（不同 DDK / 不同 malisx2 / PanVK / 更完整的 blob），
  它就会走完全不同的代码路径，**不会进我们的 fallback** → 自然不崩
- **待查**：AIS 上 `vulkaninfo --summary` 的 `apiVersion`、`driverVersion`、扩展列表
  （尤其 `VK_EXT_descriptor_indexing`、`VK_KHR_push_descriptor`）

### 5.2 ARMSX2 版本差异

- 用户看到的 AIS 实例用的是哪个版本/构建？（stable 2.9.7 / nightly / SDL-handheld / 更老？）
- 我们的 Qt 版 = 2.9.7；SDL 版 = nightly-20261129
- 若 AIS 用的是**更早版本**（descriptor indexing 是后加的），可能根本不需要那组特性

### 5.3 后端选择（AIS 可能也用 GLES！）

- 我们结论里"Vulkan 跑不起来"，但**从未验证 AIS 用的是 Vulkan 还是 OpenGL**
- PCSX2/ARMSX2 默认 `Renderer = Automatic`，在无 Vulkan 能力时会落到 GLES
- **若 AIS 实际是 GLES，那根本不构成"能跑 Vulkan"的证据**，我们就不用再折腾了

### 5.4 loader / ICD 组合差异

- 他们的 loader 版本？是否静态链接了 loader？
- 是否有 `VK_LOADER_DEBUG=all` 能看到 ARMSX2 实际选中的驱动与扩展协商结果

### 5.5 我们的 blob 是"半成品"（声明 1.3，实现不全）

- `g29p1` 声称 1.3.303，但缺 descriptor indexing / push_descriptor
- ARMSX2 按 apiVersion 1.3 走**核心 1.3 路径**（`vkCmdPipelineBarrier2` 等确实存在），
  然后碰上缺失的扩展函数 → 空指针
- **待查**：AIS 的 blob 是否也是 `g29p1-12eac0`？若不是，其 DDK 版本号是多少

### 5.6 环境变量/启动参数

- AIS 是否设置了 `VK_ICD_FILENAMES`/`VK_DRIVER_FILES`/`MESA_*`/`PCSX2_*` 等
- 是否用了 `-gpu` / `GSDevice` 之类的非标准参数

---

## 六、给分析侧的问题清单（可直接发给 AIS 用户）

1. ARMSX2 的**版本号**（设置界面或 `--version`）
2. `PCSX2.ini` 里 `Renderer = ?`、`Adapter = ?`、`Vsync`、`InternalResolution`
3. `vulkaninfo --summary` 全文（或至少 apiVersion / driverVersion / deviceName / 扩展列表）
4. 输出：`ls /usr/share/vulkan/icd.d/` + 对应 json 内容
5. 内核版本 `uname -r`
6. GPU 驱动来源（官方 blob / Mesa PanVK / malisx2？版本号？）
7. 是否**真的用 Vulkan**（OSD 或日志里有 `Using Vulkan GPU` 吗？）
8. 是否有用 `VK_ICD_FILENAMES` 等环境变量包装启动

---

## 七、我们能自己做的实验（按性价比排序）

| 优先级 | 实验 | 目的 |
|---|---|---|
| ⭐⭐⭐ | 装 **PanVK**（Mesa 的 Mali Vulkan 驱动，支持 descriptor indexing） | 若 ARMSX2 需要 descriptor indexing，这可能是唯一出路 |
| ⭐⭐⭐ | 试 **更早的 ARMSX2 版本**（如 2.9.x 早期 / 2025 年构建） | 判断是否"新版本才开始强依赖某扩展" |
| ⭐⭐ | 用 `VK_LOADER_DEBUG=all` 抓 ARMSX2 启动全程 | 看它枚举/启用哪些扩展、选了哪个 ICD |
| ⭐⭐ | 试 `VK_LAYER_KHRONOS_validation`（若我们有） | 能直接指出"传错指针"的调用 |
| ⭐ | 抓 Vulkan API trace（需 apitrace/vulkan layer） | 定位崩前最后一个调用 |
| ⭐ | 用 SDK 里的 `pcsx2-gsrunner`（SDL 版附带）单独测 GS | 缩小到 GS 初始化路径 |

---

## 八、我们已有的素材位置（设备上）

| 内容 | 路径 |
|---|---|
| ARMSX2 Qt 版 | `/apps/emulators/ps2/squashfs-root/`（`armsx2-qt`、`resources/`） |
| ARMSX2 SDL 版 | 已删除（可重新下载 nightly-20261129） |
| malisx2 0.6.1 | `/apps/emulators/ps2/malisx2/0.6.1/`（含 `run-with-malisx2.sh`、`--check`） |
| 配置 | `/data/ps2-home/.config/ARMSX2/inis/PCSX2.ini` |
| GPU 档位工具 | `z4os-gpu list|current|run` |
| 相关文档 | `Z4OS-前端-接续点.md`（ARMSX2 章节）、`Vulkan-ICD降级包装层-实现要点.md`、`Mali-G24-Vulkan-驱动查找.md` |

---

## 九、结论现状

- **原结论作废**：不能说"ARMSX2 本身有 bug 无法绕过"——同类硬件能跑，说明我们环境缺东西。
- **最可能的三条**：
  1. **驱动缺 `VK_EXT_descriptor_indexing`**（AIS 的驱动可能有，我们两个都没有）
  2. **AIS 实际用的是 GLES 而非 Vulkan**（若是，则无需继续）
  3. **ARMSX2 版本差异**（旧版不强依赖该扩展）
- 建议：**先拿到 AIS 的 `vulkaninfo --summary` + `PCSX2.ini` 的 Renderer 值**，这两个信息能立刻把范围缩到 1 条。

---

## 十、★ ARMSX2 3.0 实测（2026-12-02 02:00，最新）

> 上游 issue #1096 指出 **2.9.7 对 Mali 有性能/兼容回归**，3.0（2026-12-01 发布）已修。
> 我们升级到 **3.0** 后重新测试。

### 10.1 部署与修复

| 项 | 结果 |
|---|---|
| 下载 | `ARMSX2-3.0-Linux-arm64.AppImage`（61MB），sha256 `5e9bb77e…9eb12f6` **校验一致** |
| 资源 | 3.0 的 `usr/bin/resources/fonts` **为空** → 需从 2.9.7 复制整套（30.2MB） |
| 额外库 | 3.0 的 Qt 需要 `libGLX.so.0`（从 `/apps/emulators/wii/lib` 补） |
| 字体弹窗 | ✅ 解决（字体必须放 `usr/bin/resources/fonts/`，不是 `squashfs-root/resources/`） |

### 10.2 测试结果（**都在崩溃**，但位置变了）

| 驱动 | 崩溃 | 关键证据 |
|---|---|---|
| **系统 blob（g29p1）** | `SEGV_ACCERR at 0x7fbbc7d000` | `pc = 0x7fbbc7d000`（ld-linux 数据区）、**x16 = 0x7fbbc7d000**、`lr = armsx2-qt+0x947b24` |
| **malisx2 0.6.1** | `SEGV_MAPERR at 0x0` | `pc = 0x0`、**x16 = 0**、`lr = armsx2-qt+0x947b24`（**同一调用点**） |

blob 路径的日志与 2.9.7 相同：`VK: Using non-push-descriptor texture binding fallback.`
malisx2 路径新增一条：`Mali r44p1: disabling attachment-feedback-loop blend path (DEVICE_LOST workaround).`

### 10.3 关键推断（**这是新结论，指向性很强**）

1. **两次崩溃的 `lr` 完全相同**：`armsx2-qt+0x947b24` → 说明崩在**同一处代码**
2. `x16` 是 ARM64 的**间接调用目标寄存器（IP0）**：
   - blob：`x16 = 0x7fbbc7d000`（垃圾值，落在 ld-linux 数据区）
   - malisx2：`x16 = 0x0`（空指针）
3. → **ARMSX2 在 `+0x947b24` 处通过函数指针调用某个 Vulkan 入口，而该指针在两个驱动上都没被正确填充**

**这解释了为什么 2.9.7→3.0 的崩溃"形状"变了但依然崩**：
3.0 修的是别的路径（Mali 性能回归），这条"函数指针未解析"路径没变。

### 10.4 下一步（定位到具体 Vulkan 函数）

- 已把 `armsx2-qt`(3.0) 二进制拉回 PC，**反汇编 `+0x947b24` 附近**，看 `blr x16` 前 `x16` 是从哪张表/哪个 `vkGetDeviceProcAddr` 结果加载的
- 一旦确定函数名（候选：`vkCmdSetAttachmentFeedbackLoopEnableEXT`、`vkCmdPipelineBarrier2`、descriptor indexing 相关），就能判断是**驱动缺扩展**还是 **loader 未导出**
- 同时：可向 AIS 用户确认他们的驱动**是否有 `VK_EXT_descriptor_indexing`**（我们的 blob 与 malisx2 都没有）

### 10.5 ★ 反汇编证据（ARMSX2 3.0，崩点定位）

崩点函数：`GSDeviceVK::ProcessDeviceExtensions()`（符号来自 objdump），偏移 `+0x947b20`。

```asm
947af8:  ldr   x25, [x10]          ; x10 = 0x4683000 + 0x940  → 落在 .bss（未初始化段）
947afc:  ldr   x9,  [x11]
947b00:  str   x9,  [x19, #1416]   ; 存进 GSDeviceVK 对象成员
947b04:  tbz   w8, #2, 947f20
947b08:  cbz   x25, 947c00         ; 有非空检查（正常应有值）
947b0c:  cbz   x9,  947c00
947b10:  ldr   x0,  [x19, #680]
947b14:  add   x1,  sp, #0x540     ; 指向栈上结构（首字段是计数）
947b18:  mov   x2,  xzr            ; NULL
947b1c:  str   wzr, [sp, #1344]    ; 计数清零
947b20:  blr   x25                 ; ★ 崩溃：调用一个非法函数指针
947b24:  ldr   w8,  [sp, #1344]    ; 取回计数（= lr 指向处）
947b30:  bl    operator new[]      ; 分配 count*4 字节
947b40:  bl    memset
947b50:  blr   x25                 ; 第二次调用，传入 buffer
```

**关键事实**：

1. 崩溃点 `blr x25` 的 `lr` 在两次测试中**完全相同**（`armsx2-qt+0x947b24`），确认同一代码路径；
2. `x25` 来自 **`.bss`**（`0x4683940`）——即一个**运行时应被初始化、但从未被填充的全局函数指针**；
3. 调用模式是典型的**"先传 NULL 查数量 → 分配 count*4 → 再传 buffer 取列表"**
   （签名形如 `func(handle, struct*, out)`，两次调用同一指针）；
4. 崩溃时寄存器：
   - blob：`pc=0x7fbbc7d000`（ld-linux 数据区）、`x16=0x7fbbc7d000`
   - malisx2：`pc=0x0`、`x16=0x0`
5. blob 路径崩前日志：`VK: Using non-push-descriptor texture binding fallback.`
   malisx2 路径崩前日志：`Mali r44p1: disabling attachment-feedback-loop blend path (DEVICE_LOST workaround).`

**给分析侧的问题**：这个 `.bss` 表项（`0x4683940`）在 PCSX2/ARMSX2 源码里对应哪个结构？
候选方向：
- `vulkan_loader`/`VulkanContext` 里的 `vkGetDeviceProcAddr` 缓存表（未初始化 → 未被解析）
- 与 `VK_EXT_descriptor_indexing` / `VK_KHR_push_descriptor` 缺失相关的"降级函数表"
- 该表应由某个 `LoadVulkanFunction` 步骤填充；若该步骤因**扩展/特性检查失败而跳过**，
  后续代码却仍无条件使用 → 正是我们看到的空指针调用

### 10.6 ★★ 关键新证据：扩展其实存在，崩的是"查表"

**两个驱动都提供 `VK_EXT_calibrated_timestamps`（设备级，revision 2）**：

```
blob(g29p1) : VK_EXT_calibrated_timestamps : extension revision 2
malisx2     : VK_EXT_calibrated_timestamps : extension revision 2
```

**但 ARMSX2 仍然崩溃，且崩溃地址解码出字符串**：

| 测试 | pc 值 | 解码 |
|---|---|---|
| 3.0 + malisx2（本次） | `0x006d6f44656d6954` | 小端 = `54 69 6d 65 44 6f 6d 00` = **`"TimeDom\0"`** |
| 3.0 + blob | `0x7fbbc7d000` | 落在 ld-linux 数据区 |
| 3.0 + malisx2（上次） | `0x0` | 空指针 |

全部崩在同一条指令：`GSDeviceVK::ProcessDeviceExtensions()+0x947b20` 的 `blr x25`。

#### 推断（供分析侧验证）

ARMSX2 内部应有一张"函数名 → 函数指针"的表，形如：

```c
struct Entry { const char *name; PFN_vkVoidFunction fn; };
static Entry table[] = {
    { "vkGetPhysicalDeviceCalibrateableTimeDomainsEXT", pfn },
    ...
};
```

`blr x25` 前是 `ldr x25, [x10]`（x10 指向 `.bss` 全局）。

**若结构体布局/偏移与构建时的头文件不一致**，读 `fn` 字段会读到相邻的 `name` 字段
→ x25 指向 `"TimeDomainEXT"` 字符串 → 跳去执行 → **SEGV_ACCERR/执行数据**。

**这个解释同时满足**：
1. 两个驱动崩在**同一指令**（与驱动无关 ✓）
2. 扩展明明存在却仍崩（不是缺扩展 ✓）
3. pc 落在**字符串常量**上（`"TimeDom…"` ✓）

#### 与 AIS 能跑的关系

若 AIS 用的是**不同 ARMSX2 版本**（该表布局正常的版本），就不会触发这个读取错位。
→ **最高性价比验证**：找一版**更早/更晚的 ARMSX2** 试 Vulkan。

**已排除**：`VK_EXT_calibrated_timestamps` 缺失（两个驱动都有 rev 2）。

### 10.7 3.0 + GLES 可用

同一份 3.0 用 **GLES（Renderer=12）** 能正常跑（pid 存活、RSS 555MB、CPU 167%）。
→ 说明 3.0 本体没问题，**只有 Vulkan 这条路崩**。

### 10.8 MSAA 假设排除（2026-12-02 02:15）

分析侧提示：malisx2 release note 写明 **"MSAA is not implemented. An app that assumes 4x multisampling exists may not start."**
→ 假设：ARMSX2 按 4x MSAA 建 framebuffer 导致崩。

**UI 实测核对（3.0）**：
- ARMSX2 3.0 的 Graphics 设置里**没有 MSAA 选项**，抗锯齿只有 **FXAA（默认关闭）**
- 配置文件 `[EmuCore/GS]` 段为空（全默认）

**结论：MSAA 假设在 3.0 上不成立**（该版本已不暴露 MSAA；2.9.7 时代可能存在）。
崩溃仍是 §10.6 描述的 `ProcessDeviceExtensions+0x947b20` 查表错位（pc 指向 `"TimeDom…"` 字符串）。

### 10.9 ★★★ 重大更正：`Renderer = 3` 不是 Vulkan！正确的是 **14**

**从 UI 里选 Vulkan 后，ARMSX2 3.0 写入的是 `Renderer = 14`**（不是 3）。

这意味着：**我们之前所有"Vulkan 测试"（Renderer=3）其实都没真正跑 Vulkan 后端**
（日志里反复出现的 `for automatic renderer check` 就是"自动选择"的表现）。
→ 本文件 §2/§3/§10.2 里"Renderer=3 = Vulkan"的标注**全部作废**，应以 14 为准。

| 枚举值 | 含义（ARMSX2 3.0） |
|---|---|
| `12` | OpenGL / GLES（可用 ✓） |
| `14` | **Vulkan** |
| `3` | 其它后端（非 Vulkan） |

### 10.10 Renderer=14 的实测（真 Vulkan）

| 驱动 | 结果 | 证据 |
|---|---|---|
| 系统 blob（g29p1） | ❌ 崩 | `VK: Using non-push-descriptor texture binding fallback` → `lr=armsx2-qt+0x947b24`、x16=0 |
| **malisx2 0.6.1**（有 push_descriptor） | ❌ 崩，**同一位置** | **没有 fallback 日志**（说明走了 push_descriptor 路径）→ `pc=0x7e6c008590`、`lr=+0x947b24` |

**关键结论**：**与 push_descriptor 无关**（有它、没它都崩在同一指令）。
崩溃仍是 `GSDeviceVK::ProcessDeviceExtensions()+0x947b20` 的 `blr x25`，
x25 来自 `.bss`（`0x4683940`）—— 一个"应当是函数指针、实际是垃圾/字符串地址"的表项。

调用模式（两次）：`(handle, &count, NULL)` → 分配 `count*4` → `(handle, &count, buffer)`，
其中 `count*4` 与 `VkTimeDomainEXT`(4 字节) 吻合 → 高度疑似
`vkGetPhysicalDeviceCalibrateableTimeDomainsEXT`。

### 10.11 现存最可信的假设

> **ARMSX2 3.0 的 "Vulkan 函数名→指针" 表读取错位**（读到了相邻的 name 字段），
> 与我们驱动无关。证据：两个驱动、有无 push_descriptor、有无 fallback，全部崩在同一指令，
> 且 pc 有一次正好指向字符串 `"TimeDom…"`。

**验证路径**：换一版 ARMSX2（nightly 或更早版本）。若上游修了该表，Vulkan 应该直接可用。


---

## 2026-12-05 补充：新证据 + 策略调整

### 反证：同一台机器的 Vulkan 是好的

**DSperate（NDS 模拟器）在完全相同的 Mali-G52 / Vulkan 环境下正常工作**：

```
gpu3d: on (Vulkan)
gpu lean: 1x (no MSAA), D32S8 depth/stencil, one-pass translucency (DS blend)
pipelines 1495 ms → 10 ms（磁盘 shader 缓存）
```

→ 说明驱动能提供可用的 Vulkan 1.3（渲染 + 管线缓存 + dma-buf present），
**ARMSX2 的崩溃在应用侧**（`GSDeviceVK::ProcessDeviceExtensions` 那条 `blr x25`
跳到 `.bss` 表，更像初始化顺序/扩展探测的 bug）。

### 策略：等上游，不主动适配

- ARMSX2 **迭代极快**（v3.0 之后持续更新），现在做兼容性改造很可能白费
- 我们保持 **GLES（Renderer=12）** 可用状态，定期（比如每周）拉一次新版重测 `Renderer=14`
- 一旦某个版本能起 UI → 立刻抓日志对比，作为给上游的有效反馈

### 重测时的最小步骤

```sh
# 1. 换新 ARMSX2 到 /apps/emulators/ps2-XX/
# 2. 改 /data/config 或 conf 里的 Renderer = 14
# 3. 启动 PS2 游戏，抓日志
journalctl -u z4os-frontend -b | tail -50
# 或 /data/logs/game.log
# 4. 崩在同一个函数 → 继续等；崩在别处 → 新线索，值得报上游
```


---

## 2026-12-12 22:35 结论：Vulkan 打通（loader 是关键）

| 项 | 修复 |
|---|---|
| ARMSX2 | 3.0 → **3.0.3** |
| Vulkan 驱动 | malisx2 **0.7.0**（G52/v7，1.1 + 4x MSAA），ICD 用官方 wrapper 生成 |
| **Vulkan loader** | 系统 1.3.262 组合下 GS 初始化崩在 `libvulkan.so.1+0x4542c` → **改用 dArkOS BSP 的 1.3.274** |
| 字体 | 3.0.3 缺 `NotoSansSC-Regular.ttf`（`OsdFontPath`）→ 从 2.9.7/3.0 包补齐 |
| 残留进程 | 启动前清 `armsx2-qt`（双实例抢 DRM 表现为"进去又退出"） |
| Renderer | 14（Vulkan） |

实测：单实例存活、无 SIGSEGV、malisx2 driverInfo 正确。待游戏实测。


### 实机验证（2026-12-12 22:55）

游戏：**勇者斗恶龙Ⅴ 天空的新娘**（SLPM-65555，此前无法运行）
- PCSX2 3.0.3 + Auto（实际 Vulkan）+ malisx2 0.7.0（Vulkan 1.1.368）
- PerfLog：**52.5 / 59.9 / 59.0 fps**；EE 46~63%，GS 14~30%，GPU 33~34%
- 中文翻译文件（zh-CN）正常加载

结论：**Vulkan 路径从"必崩"变为"可玩且接近满帧"**，关键修复是 **Vulkan loader 1.3.274** + ARMSX2 3.0.3 + malisx2 0.7.0。
