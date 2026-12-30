# Z4OS 前端改动日志

> **规则**：每次改动追加一行，**不要删历史**。
> 系统侧在出正式镜像 / 写 eMMC 之前，会通读本文件 + 跑 `build/85-frontend-manifest-check.sh`。
> 目的：防止"前端改了东西、系统侧不知道、最后镜像清理时把依赖删了"。

---

## 一、边界表（谁拥有什么）

| 路径 / 文件 | 归属 | 前端可以怎么动 |
|---|---|---|
| `/apps/frontend/**` | **前端** | ✅ 随便改（这是你的地盘） |
| `/apps/emulators/**`、`/apps/cores/**` | 前端/模拟器 | ✅ 增删模拟器、核心 |
| `/data/config/**` | **前端** | ✅ 前端配置、`frontend.cmd`、`frontend.mode`、`session.json`、`launch.*` |
| `/data/logs/**` | 系统 | ⚠️ 只写不收（`last-game.json`、`frontend.exit.json` 由系统写） |
| `/data/**` 其它 | 共享 | ⚠️ 先在本日志登记 |
| `/usr/**`、`/etc/**`、`/boot/**` | **系统**（只读 squashfs） | ❌ 改不了；确需改动 → 提**需求**行 |
| `board/`、`build/`、`docs/平台接口约定.md` | **系统** | ❌ 不要直接改 → 提**需求**行 |
| `/media/roms/**`（TF2） | 用户数据 | ⚠️ 只读为主，写入要登记 |

> **判断标准**：如果这个改动会改变"最终镜像里必须包含什么"，它就是**需求**，不是普通改动。

---

## 二、日志表（每次改动追加一行）

| 时间 | 类型 | 对象 | 改动内容 | 目的 | 影响面 | 回滚方式 |
|---|---|---|---|---|---|---|
| 2026-11-23 00:30 | 前端 | `/apps/frontend/z4os-ui` | 新增封面网格 + 过渡动画 | 首页体验 | 无（只改二进制） | 保留上一版 `z4os-ui.bak` |
| 2026-11-23 00:45 | 配置 | `/data/config/session.json` | 增加 `theme` 字段 | 主题持久化 | 无 | 删字段即可 |
| 2026-11-23 01:10 | **需求** | SDL2_image（PNG 解码） | 需要系统侧加 `BR2_PACKAGE_SDL2_IMAGE` | 封面加载 | **要改系统侧构建 + 重出镜像** | 无图时用纯色占位 |
| 2026-11-23 01:20 | 问题 | `/dev/input/event3` | 手柄事件偶尔丢 | 输入排查 | 需系统侧看内核/驱动 | — |

### 类型定义

| 类型 | 含义 | 系统侧要做什么 |
|---|---|---|
| `前端` | 只动 `/apps/frontend/**` 的二进制/资源 | 无需动作，但会记录到最终镜像说明 |
| `配置` | 只动 `/data/config/**` | 无需动作 |
| `依赖` | 用到新的库/字体/工具（系统已提供，只是登记） | 确认最终镜像里有 |
| **`需求`** | 需要系统侧**增加/修改**东西（新库、内核特性、契约字段、新分区、新服务） | **必须在出镜像前处理**，并在本表回填"已完成" |
| `问题` | 发现的 bug（不一定是前端的） | 系统侧排查 |

---

## 三、写"需求"行的格式（关键）

需求行必须写清 **5 件事**，少了系统侧没法处理：

```
| 时间 | 需求 | <组件名> | <要什么> | <为什么需要> | <影响面：内核/包/契约/分区/启动> | <没有它前端怎么办（降级方案）> |
```

示例：

```
| 2026-11-23 01:10 | 需求 | SDL2_image | 需要 PNG/SDL_image 解码 | 封面 jpg/png 加载 | 包：+SDL2_image（约 200KB），镜像 +1MB | 降级：只显示纯色占位 + 文字 |
```

---

## 四、机器可读清单（配套文件）

`Z4OS-前端依赖清单.json` —— 前端维护，系统侧用它做自动校验：

```json
{
  "contract": 2,
  "frontend": { "path": "/apps/frontend/z4os-ui", "cmd": "/apps/frontend/z4os-ui", "mode": "kmsdrm" },
  "requires": {
    "libs": ["libSDL2-2.0.so.0", "libSDL2_ttf-2.0.so.0"],
    "paths": ["/apps/frontend/assets", "/data/config", "/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc"],
    "features": ["gles", "kmsdrm"],
    "contract_fields": ["screen", "input", "font_ui", "apps_root", "rom_mounted", "video_mode"]
  },
  "writes": ["/data/config/session.json", "/data/config/frontend.cmd"],
  "reads":  ["/data/logs/last-game.json", "/run/z4os/platform.json"]
}
```

系统侧出镜像前跑：

```sh
bash build/85-frontend-manifest-check.sh        # 逐条校验，缺什么直接列出
```

---

## 五、系统侧承诺

1. 每次出正式镜像前，通读本日志的 **`需求`** 行，全部处理完并在表里回填 `已完成`
2. 若某条需求**来不及做**，会在本文件"系统侧回复"区写清降级方案
3. 系统侧改动（新增契约字段、改分区、加包）也会写进 `z4os-handoff/from-main/`，
   并在本日志"系统侧回复"区留一行，前端据此调整

---

## 六、系统侧回复区

| 时间 | 对应需求 | 回复 |
|---|---|---|
| 2026-11-23 00:20 | 建立本日志 | 约定生效；`build/85-frontend-manifest-check.sh` 已提供 |
| 2026-11-23 21:30 | 前端 | `/apps/frontend/z4os-ui` | 真库扫描：遍历 `rom_root`、ES `gamelist.xml` 解析、`stb_image` 解码封面、按机种+名称排序 | 从占位网格改成真实游戏库 | 只改二进制；新增读取 `ROM/**/gamelist.xml` | 换回上一版二进制 |
| 2026-11-23 21:30 | 依赖 | `stb_image.h` / `stb_image_write.h` | 头文件编译进二进制（vendored，PNG/JPG 解码 + 截图） | 镜像里没有 SDL2_image，用它替代 | 无运行时依赖；仅编译期 | — |
| 2026-11-23 21:55 | 前端 | `/apps/frontend/z4os-ui` | 输入改为直接读 `/dev/input/event3`（evdev，只处理 EV_KEY），不再走 SDL joystick 层 | 摇杆轴噪声导致空闲 CPU 6.6% | 仍读写同一设备节点；AB/XY 映射在代码内 | 换回上一版二进制 |
| 2026-11-23 21:57 | 前端 | `/apps/frontend/z4os-ui` | 事件循环改 `poll()` 等待（原 `SDL_WaitEventTimeout` 在该后端是 1ms 轮询） | 空闲 CPU 6.6% → 0.1% | 无 | 换回上一版二进制 |
| 2026-11-23 22:00 | 配置 | `/data/config/favorites.txt` | 新增文件：收藏游戏路径列表（每行一个 ROM 绝对路径） | 收藏功能持久化 | 新增一个 `/data/config` 下的文本文件 | 删除该文件 |
| 2026-11-23 22:10 | 前端 | `/apps/frontend/z4os-ui` | OGUI 风格重构：悬浮圆角面板、5/4 列封面、20px 圆角、SDF 阴影、渐变遮罩、底栏按键徽标 | 视觉对齐参考图 | 只改二进制 | 换回上一版二进制 |
| 2026-11-23 23:00 | 前端 | `/apps/frontend/z4os-ui` | 支持 `.PBP/.M3U`、系统目录内两层递归扫描、扫描跳过 media/images/videos 等目录 | EE 4.7 扁平卡结构 | 只改二进制 | — |
| 2026-11-23 23:31 | 配置 | `/data/config/frontend.cmd` | 测试期临时改为 `exec /apps/frontend/z4os-ui`（去掉测试用 `Z4OS_ROM_ROOT`） | 切真卡扫描 | 系统侧启动脚本读的这一行；**出镜像前应恢复为系统默认内容** | 改回原行 |
| 2026-11-24 20:30 | 前端 | `/apps/frontend/z4os-ui` | 性能修复：文本缓存键改三段（原 96 字节拼接截断）、`text_w` 改 `TTF_SizeUTF8`、卡片纹理缓存 LRU 256、整页缓存 `page_tex`、阴影单张 SDF 纹理 | 交互帧 99ms → 29ms | 只改二进制 | 换回上一版二进制 |
| 2026-11-24 21:20 | 前端 | `/apps/frontend/z4os-ui` | 游戏页改成左侧机种卡（12 机种、可滚动）+ 右侧 4×2 大封面 + 右侧细滚动条；导航语义重写、最小滚动窗口 | 机种切换不必回到顶部 | 只改二进制 | 换回上一版二进制 |
| 2026-11-24 21:45 | 配置 | `/data/fonts/ui.ttc` | 换成 `wqy-zenhei.ttc`（原微软雅黑改名 `ui_msyh.ttc` 备份） | 微软雅黑不可分发，先验证文泉驿观感 | 前端默认读 `/data/fonts/ui.ttf|ttc`；**正式镜像应使用 `/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc` 或 Noto，不应依赖 `/data` 下的拷贝** | 改回 `ui_msyh.ttc` |
| 2026-11-24 22:00 | 依赖 | 系统字体 `wqy-zenhei` | 最终镜像需保留 `/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc` | 前端正式字体来源 | 包：`wqy-zenhei`（约 17MB），镜像大小 +17MB | 降级：DejaVu（无中文） |
| 2026-11-24 22:00 | 依赖 | GLES 运行库 | 需要 `libEGL.so.1`、`libGLESv2.so.2`（SDL2 opengles2 渲染器） | 前端走 GLES 渲染 | 系统已提供（libmali），仅登记 | 降级：`SDL_RENDERER_SOFTWARE`（CPU 占用高） |
| 2026-11-24 22:10 | 前端 | `/apps/frontend/z4os-ui` | 设置浮层修复（双焦点框、文字居中、删关闭按钮）；其他页图标只画首字；首页标题 20dp | 视觉细节 | 只改二进制 | — |
| 2026-11-25 22:32 | 依赖 | `libdrm`（`-ldrm` + `xf86drm`/`xf86drmMode`） | 前端链接 libdrm，用 SDL 的 `drm_fd` 做 GAMMA_LUT 原子提交 | 硬件伽马/色温 | 系统已提供 libdrm.so.2；镜像无需改动 | 降级：软件 LUT（已实现，自动回退） |
| 2026-11-25 22:32 | **问题** | DRM `GAMMA_LUT` 原子提交失败 | 前端（fd=3, crtc=75, prop=28, size=1024）提交返回 `EINVAL(22)`；**停掉前端、用系统侧自带的 `/apps/selftest/drmgamma -s warm` 同样失败**，说明不是前端用法问题 | 硬件伽马/色温无法生效，只能用软件 LUT 近似 | 内核/VOP2 侧：请确认 GAMMA_LUT 是否真正启用（是否需要 DT/驱动补丁，或 VOP2 版本限制） | 前端已自动降级到软件伽马（不改系统也能用） |
| 2026-11-25 22:32 | 配置 | `/data/config/settings.json` | 新增：brightness / volume / standby / gamma_r / gamma_g / gamma_b | 设置页持久化 | 新增一个 `/data/config` 下的 JSON 文件 | 删除该文件 |

---

---

## 七、系统侧回复（系统侧维护）

| 时间 | 对应条目 | 结论 / 动作 |
|---|---|---|
| 2026-11-25 22:40 | **问题**：GAMMA_LUT 提交返回 EINVAL(22) | **不是硬件不支持**。两个前提缺一不可：① 调用 drmSetClientCap(fd, DRM_CLIENT_CAP_ATOMIC, 1)（SDL 的 KMSDRM 不会替你开）；② CRTC 必须已激活（有 mode/fb）。补上后实测 atomic commit 返回 OK，屏幕反相/暖色肉眼可见。契约 §8 已给出完整代码与注意点。 |
| 2026-11-25 22:40 | 验证工具 | 新增 `/apps/selftest/drmgamma2`（自带 atomic cap + 自己 modeset 点屏，可独立验证）；源码 `Z4OS/tools/drmgamma2.c`。用法：`systemctl stop z4os-frontend && /apps/selftest/drmgamma2 -t invert` |
| 2026-11-25 22:40 | 依赖：libdrm | 已确认镜像内 libdrm.so.2 存在，链接 -ldrm 可用；无需镜像改动。 |
| 2026-11-25 22:40 | 依赖：系统字体 wqy-zenhei | 镜像已内置 `/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc`，platform.json 的 font_ui 直接指向它。正式版请不要依赖 /data/fonts 下的副本（/data 是可写分区，不算镜像内容）。 |
| 2026-11-25 22:40 | 配置：/data/config/frontend.cmd | 出正式镜像前会恢复默认：镜像里不带这个文件，首次开机显示兜底 UI，直到前端写入。 |
| 2026-11-25 22:40 | 配置：/data/config/settings.json | 没问题，属于前端自有配置；/data 不进镜像，登记字段即可。 |
| 2026-11-25 22:40 | 补充能力 | platform.json 已加 brightness{controllable,max_raw} 与 color{gamma_lut_size,per_channel}；features 含 brightness-hw / gamma-lut。亮度是真调光（z4os-brightness set 立即改背光，开机自动恢复保存值）。 || 2026-11-25 22:39 | 前端 | `/apps/frontend/z4os-ui` | 伽马改走硬件：`drmSetClientCap(DRM_CLIENT_CAP_ATOMIC)` + `drmModeAtomicCommit(..., DRM_MODE_ATOMIC_ALLOW_MODESET)`；失败自动回退软件 LUT | 修复之前的 EINVAL（原因：SDL 未替客户端开 atomic cap） | 链接 `libdrm`；提交成功 | 换回上一版二进制 |
| 2026-11-25 22:55 | 前端 | `/apps/frontend/z4os-ui` | 亮度改为调用 `z4os-brightness set N`（硬件 PWM，读 `platform.json.brightness.controllable`）；不可用时回退软件调光 | 亮度真实生效 | 每次改值 fork 一次命令（约 10ms） | 换回上一版二进制 |
| 2026-11-25 23:00 | 前端 | `/apps/frontend/z4os-ui` | 设置页接线：分类切换（A）、亮度/音量/伽马 R/G/B/待机时间可调；交互为「A 锁定 → ←→ 调整 → A 解锁」，B 分层返回（锁定→解锁→回分类→关浮层） | 设置页从纯展示变成可用 | 只改二进制；设置存 `/data/config/settings.json` | 换回上一版二进制 |
| 2026-11-25 23:00 | 前端 | `/apps/frontend/z4os-ui` | 设置页焦点改为「浅色高亮块」（去紫边），命中区按控件行高调整 | 视觉统一、不压文字 | 只改二进制 | — |
| 2026-11-25 23:24 | **需求** | 伽马在「让出 DRM」后失效 | 屏幕硬件蓝通道溢出，前端已用 VOP2 `GAMMA_LUT`（CRTC 级）做校正；但前端 `exit(200)` 让出、模拟器 `drmSetMaster` 重新 modeset 后，内核会恢复 CRTC 默认状态，**伽马丢失** | 游戏内也要保持色温校正，否则「UI 调好、进游戏又偏蓝」 | 契约/服务：建议提供 `z4os-gamma get|set R G B`（内部还是 atomic commit），由 supervisor 在游戏启动后重放一次、游戏退出后还原 | 降级：只有 UI 有校正，游戏内不校正 |
| 2026-11-25 23:24 | 前端 | `/apps/frontend/z4os-ui` | 关机/电源菜单：长按电源 2 秒（按住即弹）→ 菜单（关机/重启/待机/取消），默认焦点「取消」，关机/重启/待机需按两次 A 确认；菜单打开时屏蔽其他按键 | 替代长按断电，防误触 | 只改二进制；新增读 `/dev/input/event0`（电源键 code 116） | 换回上一版二进制 |
| 2026-11-25 23:26 | 前端 | `/apps/frontend/z4os-ui` | 修复设置持久化：`settings_save()` 之前漏写 `gamma_r/g/b`（只写 brightness/volume/standby），导致伽马每次开机重置；补全字段 + 加载时 50~150 夹取 + 开机恢复音量 | 设置重启后保持 | 只改二进制 | 换回上一版二进制 |
| 2026-11-25 23:30 | 前端 | `/apps/frontend/z4os-ui` | 音量键接入：读 `/dev/input/event2`（KEY_VOLUMEUP=115 / KEY_VOLUMEDOWN=114），±5 后调 `z4os-volume set`、写 settings.json，屏幕底部弹 1.5s 音量条 | 实体音量键可用且有反馈 | 新增读 event2；与电源键一起进 poll 循环 | 换回上一版二进制 |
| 2026-11-25 23:35 | 前端 | `/apps/frontend/z4os-ui` | 修复机种栏焦点：渲染末尾的「焦点还原」会覆盖 `page_games()` 主动设置的新机种焦点；新增 `focus_locked_by_page` 标记，页面显式设过焦点时跳过还原 | 左侧机种栏 ↑↓/←→ 行为正常 | 只改二进制 | 换回上一版二进制 |
| 2026-11-26 20:05 | **需求** | 镜像缺 Vulkan（loader + Mali ICD） | 我们镜像有 SDL2-wayland、weston、libmali GLES，但 `/usr/lib/libvulkan*` 与 `/usr/share/vulkan` 都不存在；兜底 JELOS 系统里有 `libmali.so.1.10.0`(Vulkan 通道)、`libvulkan.so.1.4.347`、`mali.json`，实测 Vulkan 1.3.303 / Mali-G52 可用 | PPSSPP 只能用 GLES，拿不到 Vulkan 的 30~40fps；N64/DC/PS2(ARMSX2)/Dolphin 也都要 Vulkan | 系统/镜像：加入 `vulkan-loader` + Mali Vulkan ICD（BSP 自带 `libmali-bifrost-g52-g29p1`），并在 `platform.json.features` 标注 | 前端/模拟器继续走 GLES，性能受限 |
| 2026-11-26 20:05 | **需求** | 镜像缺 C++ 运行库 | 无 `libstdc++.so.6` / `libgcc_s.so.1`（buildroot 未开 C++），独立模拟器（PPSSPP/ARMSX2/Dolphin 等）无法运行 | 第三方 aarch64 二进制全部依赖它 | 系统/镜像：`BR2_INSTALL_LIBSTDCPP=y`（只补运行库即可，不必给我们 g++） | 从兜底系统拷了一份临时用（在 /apps/emulators/psp/lib） |
| 2026-11-26 20:05 | 前端 | `/apps/frontend/z4run`、`/apps/frontend/z4watch`、`/apps/cores/*`、`/apps/emulators/*/run.sh` | 新增 libretro 宿主 `frontend/z4run`（软件渲染核心）与退出守护 `z4watch`；装入 mgba/gambatte/snes9x/genesis_plus_gx/fceumm/mednafen_pce_fast/handy/pcsx_rearmed/desmume2015/melonds 核心；GBA/GB/GBC/SFC/MD/NES 已实测可进游戏（GBA 公主同盟 60.3fps） | 独立于 RetroArch 的轻量模拟器方案 | 全部在 `/apps`（eMMC p3），不动系统分区；ROM 与存档都在 TF2 | 删除 `/apps/cores`、`/apps/emulators`、`frontend/z4run`、`z4watch` |

| 2026-11-26 20:30 | **需求**：伽马在让出 DRM 后失效 | **已解决**。新增 `z4os-gamma get|set R G B|apply|reset`（存 `/data/config/gamma`）；supervisor 在 `launch.sh` 启动后 3s/8s 各重放一次。实测非 master 也能提交 GAMMA_LUT，所以不需要抢 master、也不需要游戏配合。**前端约定**：用户改伽马调 `z4os-gamma set R G B`（唯一真源），不要只写 settings.json |
| 2026-11-26 20:30 | **需求**：镜像缺 C++ 运行库 | **镜像本来就有**：`/lib/libstdc++.so.6`（6.0.33）+ `/lib/libgcc_s.so.1`，由 libmali 包自带。本次另外打开 `BR2_TOOLCHAIN_BUILDROOT_CXX=y`，构建链也能编 C++（Vulkan loader 需要）。请用 `ldd` 复核你们那个报错 |
| 2026-11-26 20:30 | **需求**：镜像缺 Vulkan | **已补并实测通过**：`libvulkan.so.1`（1.3.262）+ `/usr/share/vulkan/icd.d/mali.json`（Mali ICD）+ `vulkaninfo`。实测 `apiVersion 1.3.303`、`deviceName Mali-G52`、`DRIVER_ID_ARM_PROPRIETARY`。`platform.json.gpu.vulkan="1.3"`、`features` 含 `"vulkan"` |
| 2026-11-26 20:30 | 验证方式 | Vulkan 先用 `/data/test/vk` 免重启验证（`VK_ICD_FILENAMES` + `LD_LIBRARY_PATH`）；新 rootfs 已在构建产物里，**下次部署/重启后** `/usr/bin/vulkaninfo` 可直接跑 || 2026-11-26 20:52 | **需求** | 需要 NW.js 运行时（RPG Maker MV/MZ、部分独立/VN 游戏） | NW.js = Chromium + Node，体积 400MB+，依赖 gtk3/nss/nspr/alsa/at-spi2-core/atk/cairo/cups/libcap/fontconfig/gdk-pixbuf/libxcb 等系统库 | 这类游戏目前完全无法运行 | 镜像/系统（主体）：提供 NW.js arm64 运行时（建议 `/apps/engines/nwjs` 或 `/opt/nwjs`，版本锁定）+ 依赖库，并在 `platform.json.features` 标注 `nwjs` | 前端只做集成（扫描/启动器/退出键/存档目录） |
| 2026-11-26 21:18 | 已确认 | Xwayland 已具备 | 系统侧确认：`/usr/bin/Xwayland`（2MB）+ weston 的 `xwayland.so`，`platform.json` 也带 `xwayland` feature；之前前端查不到是因为检查发生在部署前 | NW.js / X11 老程序的显示前置条件满足 | 无需改动 | — |

| 2026-11-26 21:05 | **更正**（对应上面 20:30 那条"伽马已解决"） | 我 20:30 建议的 `z4os-gamma set R G B` **作废**：实测 gamma 是**持久**的（跨 modeset 不丢，见下），且你们自己的实现已经可用可调，系统侧已**移除** gamma 工具与"游戏后重放"。gamma 完全归前端，只用 `settings.json` + 自己的 atomic 提交即可 |
| 2026-11-26 21:05 | 证据（`GAMMA_LUT` blob 值） | 你们设好后 `val=143` → 再提交 `142` → **模拟 `drmSetMaster`+`drmModeSetCrtc` 后仍 `142`（没丢）** → 重启前端后 `val=143`。结论：前端早先需求里"让出 DRM 后伽马丢失"不成立，不需要重放 || 2026-11-26 21:15 | 决策 | NW.js 运行时归属 | 经与系统侧确认：**NW.js 放入 p2 rootfs**（空间充足），不进 `/apps`(p3) | p3 只剩 1.3GB，NW.js 若进 p3 会立刻吃紧 | 镜像：系统侧负责 NW.js 运行时+依赖库；前端只读调用 | — |
| 2026-11-26 22:20 | **需求** | Wi-Fi 运行时可配置 | 现状：`z4os-wifi.sh` 只从 `/boot/wpa.conf` 读单条 SSID/PSK，运行时无管理接口，换环境必须改 boot 分区文件 | 无法在 UI 里选网/输密码，只能靠出厂配置 | 系统侧二选一：① 配置改到 `/data/config/wpa_supplicant.conf`（`update_config=1`）并支持多网络；② 提供 `z4wifi scan|connect|status|forget` 命令（内部 wpa_cli + save_config） | 前端「设置→网络」页面依赖此接口 |
| 2026-11-26 22:20 | 前端 | 屏幕键盘（OSK） | 设备无触屏，Wi-Fi 密码等文本输入必须有虚拟键盘；计划做成前端通用组件（十字移动、A 输入、B 退格、X 切层、Y 完成） | 支撑 Wi-Fi 配置，后续可复用于搜索/存档命名 | 纯前端实现（渲染+输入都在 z4os-ui 内），不依赖系统侧 | 不需要时删除组件代码 |
| 2026-11-26 22:30 | 已交付 | Vulkan + C++ 运行库 + Xwayland（系统侧） | 镜像现有 `libvulkan.so.1.3.262` + `/usr/share/vulkan/icd.d/mali.json`（指向 `/usr/lib/libMaliVulkan.so.1`）、`libstdc++.so.6.0.33`、`libgcc_s.so.1`、`/usr/bin/Xwayland`；`platform.json` 带 `gpu.vulkan=1.3` 与 `features: vulkan/xwayland` | 独立模拟器（PPSSPP/DuckStation 等）与 NW.js 的前置条件满足 | 无（镜像能力） | — |
| 2026-11-26 22:30 | 前端 | `/apps/frontend/z4vktest`（工具） | 自写纯 C Vulkan 探针（dlopen loader，无需头文件/C++），实测 **loader 1.3.262 / 1 device / Mali-G52 / api 1.3.303** | 以后排查 Vulkan 问题不用再拉 Ubuntu 的 vulkaninfo（它要求 CXXABI_1.3.15） | 仅新增工具二进制 | 删除该文件 |
| 2026-11-26 22:12 | 前端 | `/apps/tools/gptokeyb` + `/apps/tools/gptk/*.gptk` | 引入 gptokeyb（v1，来自兜底系统），实测创建虚拟设备 `Fake Keyboard`（`EV=7` KEY+REL、`REL=3` X/Y/WHEEL）→ **虚拟键盘+鼠标可用** | 补上「设备无触屏、无虚拟键鼠」的缺口；KRKR2/NW.js/PM 游戏都依赖 | 运行时保持 evdev grab 独占手柄，只能游戏期间启动 | 删除 `/apps/tools` |
| 2026-11-26 22:05 | 发现 | 兜底系统内含 KrKr2-Next arm64 构建 | eMMC p1 的 SYSTEM squashfs 里：`/usr/config/krkr2/krkr2_sdl2`（12.8MB，aarch64，vcpkg 构建 `arm64-rocknix`）+ `start_krkr2.sh` + `krkr2.gptk`；依赖 SDL2/GLES/ANGLE/OpenAL/ffmpeg 等 20 个库，镜像里全有 | krkr2 不再需要「等上游 Linux 版」或自己交叉编译 | 需拷贝到 `/apps/emulators/krkr2/`（约 80~120MB），并存档到 TF2 | 删除该目录 |
| 2026-11-26 22:30 | 前端 | `z4os-shell.c` | 新增 OSK（屏幕键盘）原型：Windows 风格 QWERTY 五排、去小键盘、输入框+光标、十字导航、A 输入/B 退格/X 切大小写/Y 完成 | Wi-Fi 密码等文本输入的基础能力 | 纯前端组件，本地编译通过（219KB），待设备验证外观 | 回退代码 |

| 2026-11-26 22:40 | **需求**：NW.js 运行时 | **已完成**：NW.js 0.120.0 内置在 P2 的 `/opt/nwjs`（395MB，`/usr/bin/nwjs` 启动器）。依赖已补齐（atk/atspi/pango/nss/nspr/cups/Xcomposite/Xdamage），`ldd libnw.so` 0 个 not found。实测：进程正常起、0 FATAL。`platform.json` 有 `"nwjs":"0.120.0"` 与 `features` 里的 `nwjs` |
| 2026-11-26 22:40 | **待确认**：Xwayland | **存在**：`/usr/bin/Xwayland`（2MB）+ weston 的 `xwayland.so` 模块，`platform.json` 也有 `xwayland`。你那次检查应该是在部署前 |
| 2026-11-26 22:40 | NW.js 用法要点 | ① 必须在 **weston/cage 模式**（kmsdrm 无 X/Wayland）；② 启动器已设 `HOME=/data/nwhome`（rootfs 只读，写 /root 会 FATAL）；③ 默认软件渲染，要硬件 GL 用 `Z4OS_NWJS_GPU=egl`；④ 强制 Wayland：`Z4OS_NWJS_OZONE=wayland`；⑤ 多游戏隔离：`Z4OS_NWJS_HOME=/data/xxx` |
| 2026-11-26 22:40 | 镜像影响 | p2 squashfs 从 79MB → **273MB**（NW.js 395MB 压缩后），p2 总 1152MB，仍有余量。下次出基线镜像会包含 || 2026-11-26 23:15 | 恢复 | `/apps` 全量重建 | 基线镜像重刷导致 `/apps` 清空；用本地源码重编 5 个二进制、重下 11 个核心（118MB）、重建 13 个 `run.sh`、从 eMMC 取回 gptokeyb；TF2 的 ROM/存档未受影响 | 前端功能完全恢复（UI/封面/伽马/扫描正常） | 无（全部在 /apps 与 /data） | — |
| 2026-11-26 23:32 | 检查 | NW.js 交付验收（只读） | `/opt/nwjs`（394MB，p2）版本 0.120.0，`platform.json` 含 `nwjs`；但 `/opt/nwjs/z4os-nw` **语法错误**（两份脚本拼接 + 多余字面量 `EOT'`，`sh -n` 报 line 42 unterminated quoted string），`nwjs` 无法启动；另缺 `libgtk-3.so.0`；默认 `Z4OS_NWJS_GPU=sw`（软件渲染，慢） | NW.js 目前不可用 | **由系统侧性修**（脚本截断 + 补 GTK3 + GPU 默认改 egl）；前端不做绕过 | — |
| 2026-11-26 23:52 | 已确认 | NW.js 不需要 GTK3 | 系统侧论证 + 复核：`libnw.so` 的 DT_NEEDED 无 GTK（GTK 仅在字符串中出现一次，Chromium 用 `dlopen` 按需加载）；渲染栈为 Ozone：X11/xcb + cairo + pango + atk + atspi，镜像均已有；GTK3 只影响原生文件对话框与主题跟随 | 不影响 NW.js 渲染/输入/音频，RM 类游戏不受影响；仅 `<input type=file>` 类对话框可能不可用 | 无需改动；若日后需要原生文件对话框，再让系统侧加 GTK3（仅 Wayland 后端） | — |
| 2026-11-26 23:52 | 已确认 | NW.js 启动器损坏已修（系统侧） | 系统侧性确认根因：`87-nwjs.sh` 的 heredoc 被多次插入结束符，生成拼接脚本；已重写为单一 heredoc（1234 字节，`sh -n` 通过，结尾 `exec "$DIR/nw" $ARGS "$@"`） | — | 设备上那份待下次部署随卡更新 | — |

| 2026-11-27 00:05 | 更正 | **GPU 参数写法**（重要） | 实测 Chromium 157 里 `--use-gl=egl` **无效**：被映射成 `gl=egl-gles2,angle=none`，不在允许列表 → GPU 进程初始化失败退出。正确写法是 `--use-gl=angle --use-angle=gles`（或 `--use-angle=vulkan`）。实测两种都能让 **GPU 进程不再退出**（RSS 222MB）；纯软件 `--disable-gpu` 是 195MB | 启动器**默认已改为 `angle=gles`**；`Z4OS_NWJS_GPU=sw` 回退软件、`=vulkan` 走 Vulkan | 设备上的启动器已是新版（`sh -n` 通过、含 `use-angle=gles`） | — |
| 2026-11-27 00:05 | 注意 | `platform.json.nwjs` 现在返回 `"present"` | 版本文件 `z4os-nwjs-version` 打包时漏了（我的 bug），`platform.sh` 回退成 `present`。源码已修，**下次镜像刷新**会变成 `0.120.0` | 判断「NW.js 可用」请优先看 `features` 里的 `"nwjs"`，不要依赖版本号字符串 | 下次刷新后自动更正 | — |
| 2026-11-27 00:05 | 请求 | 实机验证 NW.js | 设备上启动器已可用（`nwjs --version` → `nwjs 157.0.8103.39`）。请用真实 RM MV/MZ 游戏跑一次，反馈：① 能否出画面 ② 帧率 ③ 若黑屏，用 `Z4OS_NWJS_GPU=sw nwjs ...` 对比 | — | 结果回执到这里，我据此决定是否继续调 GPU 参数 | — |
| 2026-11-27 00:20 | **需求（高）** | Vulkan 缺 surface 扩展（wayland/xcb） | 实测 Mali ICD 只暴露 `VK_KHR_display` / `VK_KHR_surface` / `VK_EXT_headless_surface`，**无 `VK_KHR_wayland_surface` 与 `VK_KHR_xcb_surface`**（带不带 libwayland 都一样）→ ANGLE Vulkan 在 X11 下报 `VK_KHR_xcb_surface not supported` | **所有 Vulkan 模拟器（PPSSPP/DuckStation/Dolphin/Flycast/YabaSanshiro）都需要窗口 surface，目前一律无法使用 Vulkan 后端** | 系统/镜像：提供 **Mali wayland 变体 blob**（带 `VK_KHR_wayland_surface`），如 `libmali-bifrost-g52-*-wayland.so` | 暂用 GLES（PPSSPP 可跑但拿不到 Vulkan 性能） |
| 2026-11-27 00:20 | 决策 | X11 缺 `libGL.so.1` **不补** | ANGLE-GL 在 X11 路径需要 libGL/GLX；但 NW.js 实测在 **ozone wayland + ANGLE GLES** 下 GPU 正常（48~59fps），X11 路径本就只回退软件渲染 | 补 libGL 会引入 Mesa 桌面 GL 栈，与 Mali blob 形成两个 GL 提供者，冲突风险与体积都不划算 | 不做；X11 下 GPU 相关应用一律改走 wayland | — |
| 2026-11-27 00:20 | 验证 | NW.js 实测（EclipseKnight, MV 1.6.1, 671MB） | 三种后端对比：X11+ANGLE GLES **19fps**（缺 libGL→软件）、X11+Vulkan **18fps**（缺 xcb surface→软件）、**ozone wayland+GLES 48~59fps**（GPU 正常，upd 7.6ms/draw 3.3ms）；RSS 273MB；手柄被 Chromium 原生识别（`retrogame_joypad`），移植版自带映射，**不需要 gptokeyb** | NW.js 在 wayland 下可用，性能达标 | NW.js 启动参数固定 `Z4OS_NWJS_OZONE=wayland`；X11 路径不用 | — |
| 2026-11-27 00:28 | 回执 | NW.js 实机验证结果（回应 00:05 请求） | ① 能出画面 ② 帧率：X11 路径 19fps、Vulkan 路径 18fps（均因缺 libGL/xcb surface 回退软件）、**ozone wayland + ANGLE GLES 48~59fps**（upd 7.6ms / draw 3.3ms）③ 不黑屏；RSS 273MB；手柄被 Chromium 原生识别，移植版自带 padmap，无需 gptokeyb | GPU 参数写法已确认正确；**wayland 是唯一可用 GPU 路径** | 建议启动器默认带 `Z4OS_NWJS_OZONE=wayland`（或由 z4os 启动环境注入） | — |

| 2026-11-27 00:55 | **已补** | NW.js 启动器自动优先 Wayland | 实测数据支持你的建议（wayland+ANGLE GLES 48~59fps vs X11 19fps）。启动器改为：**有 `WAYLAND_DISPLAY` 就自动加 `--ozone-platform=wayland`**，`Z4OS_NWJS_OZONE=x11` 可强制覆盖；`Z4OS_NWJS_GPU` 默认 `gles` | 设备已更新，`platform.json.nwjs` 现在是 **0.120.0**（版本文件已修） | 你启动 NW.js 不再需要手动设 `Z4OS_NWJS_OZONE=wayland`（除非要强制） | — |
| 2026-11-27 00:55 | **新能力** | `launch.json.needs`（会话级显示栈切换） | supervisor 已实现：`needs: kms|wayland|x11`（缺省沿用 `frontend.mode`）。起游戏时按 `needs` **重建对应栈**（`kms` 直接跑 / `wayland` = `cage -- <游戏>` / `x11` = weston+XWayland），退出后回前端栈。环境变量保证：`Z4OS_STACK`、`XDG_RUNTIME_DIR`，wayland/x11 有 `WAYLAND_DISPLAY=wayland-0`，x11 有 `DISPLAY=:0` | NW.js/RPG 类游戏请在 `launch.json` 里写 `"needs":"wayland"`；老 ports 写 `"needs":"x11"` | 目标栈起不来 → **不启动游戏**，写 `/data/config/stack-error.json`，**不会静默回落**。请按此做 UI 提示 | — |
| 2026-11-27 00:55 | **确认** | Vulkan WSI 不可用（不可修） | 复核：`libmali.so.1`（59MB）与**厂商镜像里的同版本 blob** 都没有 `VK_KHR_wayland_surface` / `VK_KHR_xcb_surface` 字符串，只有 `VK_KHR_surface` + `VK_KHR_display`。`libMaliVulkan.so.1` 只是 133KB shim | 契约 §9.1 已写明：Vulkan 只适合 headless/display，**模拟器请用 GLES 后端** | 不再把 "Vulkan 1.3" 当"可用 Vulkan 后端"；PPSSPP 用 GLES | — |
| 2026-11-27 00:55 | 说明 | 显示栈语义（契约 §7.6 已重写） | 「同一时刻只有一个 DRM 持有者」是**瞬时不变量**，不是"整机只能用一种栈"；`frontend.mode` 只描述前端自己，不影响单次游戏的 `needs` | 契约已按此改写，`z4os-video-mode` 语义收窄为"切前端自己的栈" | 切换窗口允许 0.5~1.5s 黑屏，前端不要假设无闪烁 | — |
| 2026-11-27 00:50 | **已解决** | Vulkan **可以出窗口了**（推翻我 00:55 的"不可修"结论） | 找到解法：**Khronos Vulkan WSI 层**（`libVkLayer_window_system_integration.so`，MIT，Arm 2019），作为**隐式层**自动生效，补出 `VK_KHR_wayland_surface` / `xcb_surface` / `xlib_surface` / `headless_surface`。已打进镜像（`/usr/lib/` + `/usr/share/vulkan/implicit_layer.d/`） | 实测（`frontend/tools/vk-wl-test.c`，cage 里跑）：`vkCreateWaylandSurfaceKHR` OK、`vkCreateDevice(+swapchain)` OK、`vkCreateSwapchainKHR` OK、4 张图 1024x768、**RESULT: OK** | **PPSSPP / DuckStation / Dolphin / Flycast 的 Vulkan 后端现在可以试了**（wayland 会话里）。关层用 `DISABLE_WSI_LAYER=1`。帧率仍需实测，GLES 仍是最稳默认 |
| 2026-11-27 00:50 | 说明 | 为什么不走 Mesa PanVK | 厂商 eMMC 里两条都装了（blob 1.3.276 + PanVK 1.4.335 + 同一个 WSI 层），但 PanVK 在 Bifrost 上是实验性驱动，性能/兼容都差，且要换内核 GPU 驱动（kbase→panfrost），会丢掉 blob 的 GLES 3.2 | 我们保持 blob + WSI 层：内核零改动、GLES 快、Vulkan 也有 surface | 不要为 Vulkan 切 PanVK | — || 2026-11-27 23:50 | **需求（最高）** | 镜像 SDL2 需同时支持 wayland+Vulkan 和 EGL/GLES | PPSSPP 的内置后端切换要求同一显示栈两个后端都可用。现状：系统 `libSDL2-2.0.so.0`（2.30.12）有 wayland/kmsdrm/GLES，但**未编 wayland Vulkan**（二进制里无 `VK_KHR_wayland_surface`）；AppDir 自带 SDL 2.32.10 有 Vulkan，但其 EGL 指向 Mesa（我们的 Mali 无 Mesa 驱动）→ `Could not get EGL display` | Vulkan 能用（自带 SDL）、GLES 不能用；或 GLES 能用、Vulkan 不能用，**无法在一套栈里切换** | 镜像：重建 SDL2，启用 `video-vulkan`（wayland surface）+ 使用系统 Mali EGL/GLES + 保留 kmsdrm/wayland | 一旦齐备，PPSSPP 可完全用系统栈（去掉 AppDir 的 glibc/SDL/EGL） |
| 2026-11-27 23:50 | 验证 | PPSSPP Vulkan 链路已跑通（wayland + weston kiosk） | 官方 1.20.4 二进制 + 自带 glibc loader + **系统 Vulkan loader**（禁用 AppDir 的 `libvulkan.so`）+ `VK_INSTANCE_LAYERS=VK_LAYER_window_system_integration` + `weston --config`（kiosk-shell）+ `SDL_VIDEODRIVER=wayland` + `GraphicsBackend=3`（经 `--appendconfig`，该构建不认 `--graphics=`以外的写法） | UI 完整、游戏可进、中文正常（替换 UI 字体为 wqy-zenhei）、swapchain 1024x768 创建成功 | 启动需 10~14s（Vulkan 管线编译） | — |
| 2026-11-27 23:50 | 注意 | PPSSPP 进程名是 `ld-linux-aarch64.so.1` | 用 loader 启动时 `comm` 不是 PPSSPP，`killall PPSSPP`/按名字杀**无效**，会残留多实例互相抢 DRM/wayland（表现为「UI 和 console 交替」「secondary instances」） | 之前多次误判的根源 | 杀进程必须用 `ps \| grep PPSSPPSDL \| awk '{print $1}' \| xargs kill -9` | — |
| 2026-11-27 23:50 | 注意 | `--graphics=` 支持情况因构建而异 | spruce 通用版（`PPSSPPSDL.64`）**不支持** `--graphics=`（当成 ROM 路径，日志报 `IsDirectory: stat failed`）；官方 1.20.4 支持 `--graphics=gles/software`，但**没有 Vulkan 编译**的是 spruce 版 | 后端切换必须写进 ini 或用 `--appendconfig`，不要假设 CLI 生效 | — |
| 2026-11-27 23:50 | 验证 | assets 完整性影响 UI | AppImage 自带 assets 缺 `font_atlas.meta`/`ui_images` 部分内容 → `Failed to generate UI atlas!`，表现为「只有游戏图标、没有菜单和文字」；补入上游 `frontend/assets/` 并放到**二进制旁的 assets 目录**（VFS 按 cwd/二进制目录找）后正常 | UI 黑屏/缺字的根因 | 部署时校验 `font_atlas.meta`、`ui_images` 存在 | — |
| 2026-11-28 00:00 | **决策** | 采用方案 A：补 Mesa panfrost（桌面 GL） | 经实测确认 PPSSPP 的 OpenGL 后端只请求桌面 GL 3.0~3.3（`Couldn't find matching EGL config`），GLES 不被使用；我们镜像无 Mesa/无 panfrost，而 eMMC 的 ROCKNIX 有 Mesa 26.0.4+panfrost → 能切 GL。自编 GLES 版 PPSSPP 后期维护不可持续，故选择补 Mesa | PPSSPP GL/Vulkan 双后端可切换；同时解锁其他桌面 GL 程序；panvk 也可能优于 blob+WSI 层 | 系统/镜像（详见下方施工单） | 保留当前 Vulkan-only 方案作为回退 |
| 2026-11-28 00:00 | 施工单 | 方案 A 需要系统侧的四项改动 | ①**内核**：`CONFIG_DRM_PANFROST=m`（`mali`/`bifrost_kbase` 已是模块，可共存但互斥占用 GPU，需运行时可切换）②**Mesa**：编 `libgallium` + `dri/panfrost_dri.so` + `libGL` + `libEGL_mesa`/glvnd（装 p2）③**驱动切换器**：`z4os-gpu mali|panfrost`（rmmod/insmod + 切 glvnd EGL vendor/ICD 路径；参考 ROCKNIX 的 `gpudriver`）④**栈约定**：前端固定用 mali（kmsdrm GLES）；需要桌面 GL 的游戏会话先切 panfrost 再起 | 使 PPSSPP 的 OpenGL 后端可用（Mesa 桌面 GL），并保留 Mali 的 GLES 性能 | 切换器必须在「前端已退出、无 DRM 占用」时执行；切换失败要能回滚到 mali | — |
| 2026-11-28 00:00 | 验证 | PPSSPP 二进制架构确认 | 两个构建均为 ELF64 / e_machine=0xB7（AArch64）：`AppDir/shared/bin/PPSSPPSDL`、`PPSSPPSDL.64` | 排除「误用 x86 桌面版」 | — | — |
| 2026-11-28 00:08 | 修正 | panvk 不作为 Vulkan 方案 | 上游反馈 panvk（Mesa Vulkan on panfrost）性能不佳；Vulkan 继续用 **Mali blob + WSI 层**，panvk 仅作兼容性备选 | 避免误把 panvk 当性能方案 | 方案 A 中 Mesa 只用于**桌面 GL**（PPSSPP 的 OpenGL 后端） | — |
| 2026-11-28 00:08 | 设计 | PPSSPP 后端改为「启动前选择」而非运行中切换 | 一次会话只能挂一个 GPU 驱动：mali 下无桌面 GL；panfrost 下 Vulkan 退化为 panvk（且慢）。因此 PPSSPP 的应用内切换不可行，改为前端提供「PSP 后端：Vulkan / GL」选项 | 满足「Vulkan 贴图异常的游戏改用 GL」的实际需求 | 前端：`launch.json` 增加 `gpu: mali|panfrost`；supervisor 执行前调 `z4os-gpu`；`run.sh` 按后端分两套（vk=wayland+mali+WSI，gl=wayland+panfrost） | 若系统侧暂不提供 panfrost，则 GL 选项置灰 |
| 2026-11-28 01:20 | **突破** | 自编 PPSSPP 1.20.4（GLES + Vulkan 双后端）成功 | 用 buildroot 工具链 + CMake `-DUSING_GLES2=ON -DUSING_EGL=ON -DUSING_X11_VULKAN=OFF`，源码 v1.20.4（ffmpeg 子模块 1.5GB）。**三处必要补丁**：①`PNG_REQUIRED_VERSION 1.7→1.6`（ARM64 强制 1.7，我们 sysroot 是 1.6.59）②`find_package(SDL2_ttf)` 后强制走 pkg-config（避免不存在的 CMake target）③`SDL/SDLGLGraphicsContext.cpp` 里 X11 代码用 `PPSSPP_USE_X11` 包起来（我们的 SDL 无 X11）。产物 `/apps/emulators/psp/ppsspp-gles`（22.9MB strip 后） | **一个二进制里 GL 和 Vulkan 都可用，应用内可直接切换**，全程只用 Mali blob（不需要 Mesa）；配我们的 `/apps/libs/sdl2`（含 wayland Vulkan） | 工具链/host cmake/ninja 已随 buildroot 存在，无需新增 | 构建脚本 `/tmp/ppbuild`（临时目录，重建需重跑） |
| 2026-11-28 01:20 | 结论 | PPSSPP 的「OpenGL」在 Linux 是**桌面 GL**，不是 GLES | 官方 1.20.4 二进制（非 GLES 构建）只请求 GL 3.0~3.3 → Mali 只有 GLES → `Couldn't find matching EGL config`；eMMC 的 ROCKNIX 版带 `USING_GLES2`（`/usr/bin/ppsspp` 21MB，v1.20.2 commit afbc66a31），所以它 GL 可用 | 解释了为何「官方二进制 GL 永远黑屏」，也说明补 Mesa 并非唯一解 | 自编 GLES 构建已替代 Mesa 方案 | — |
| 2026-11-28 01:20 | 验证 | 性能对照（战神，同机） | 我们的 Vulkan ≈25fps（cage）/ ROCKNIX ≈28~30fps；GL 后端 ≈20fps。已排除：温控（66°C）、governor（锁 2.016GHz 无效）。cage 下**卡顿明显减少**（帧节奏更稳）。尝试照抄 ROCKNIX 的 `FrameSkip=1/FrameSkipUnthrottle=True/VSyncInterval=True` 反而降到 20 且**导致无声**，已回滚 | 差距约 12~17%，方向：编译参数对齐（`-mcpu=cortex-a55`）、合成器细节、PPSSPP 设置组合 | 待办：性能优化 | 已还原 `/media/roms/SAVES/ppsspp/.../ppsspp.ini.bak.010006` |
| 2026-11-28 01:20 | 待办 | PSP 接入 supervisor（退出回前端） | 今晚是手动起 cage + PPSSPP，退出后不会回前端。需要：`run.sh`（用 ppsspp-gles + 我们的 SDL + cage/wayland + z4watch 退出键）+ `launch.json` 的 `needs=wayland`，由 supervisor 在游戏退出后重启前端 | 用户实际使用体验 | 前端/`run.sh` | 另需评估 supervisor 的 wayland 栈用 cage 还是 weston（本次测试 cage 帧节奏更好） |
| 2026-11-28 01:25 | **需求（前端）** | 设置页新增「CPU 模式」全局选项 | 现在每个模拟器要在自己 `run.sh` 里调 governor/频率；改为前端**全局设置**，所有游戏/模拟器共用。选项：**动态（schedutil）** / **锁 2.0GHz** / **锁 1.8GHz** / **锁 1.6GHz** / **锁 1.2GHz（省电）** | 一处设置全局生效，避免逐个脚本维护 | 前端：设置页加一项 + `settings.json` 存 `cpu_mode`；应用方式：固定档位 = `governor=performance` + `scaling_max_freq=scaling_min_freq=<目标>`，动态档 = `governor=schedutil` + 复位 min/max；开机应用一次（supervisor 不干预） | 设备可用频率：408000/600000/816000/1008000/1200000/1416000/1608000/1800000/2016000。注意锁高频会增加发热（实测 2.0GHz 满载约 66~68°C） |
| 2026-11-28 01:32 | 修正 | CPU 模式温度参考 | 之前记录的「锁 2.0GHz 满载 66~68°C」是**充电状态**下的数据；温度墙约 **83°C**。因此锁 2.0GHz 属安全范围，无需默认降档 | 避免把充电工况当成常态而误设保守默认 | CPU 模式默认建议：**动态**，玩家可自行改锁频；高负载 3D 游戏可锁 2.0G | — |
| 2026-11-28 15:40 | **后期优化项（平台）** | CPU 超频至 2.2GHz（整机收益） | 现状：RK3562 / NGP45H，4×A53，顶档 **2016MHz @1.125V**；OPP 框架上限 1.15V；vdd_cpu（RK817 buck1）范围 0.5~1.35V。分析：2.2GHz @1.15V 是该代 A53 的常见可达点（+9.5% 频率），**对 JIT/单线程受限的模拟器与游戏接近线性收益**（25→27、28→30），功耗约 +14%，满载温度预估 68→75°C（墙 ~83°C）。**不做为当前任务**，列入后期优化 | 整机单核性能提升，惠及所有模拟器/游戏，非 PPSSPP 特例 | 需系统侧改 **DTB 的 OPP 表**（opp-hz/opp-microvolt）+ **同步更新 thermal throttling OPP**（否则超频档不在降频表，过热不降频，危险）+ 稳定性验证（MMC 读写、长时间烤机、电量） | 建议形态：默认 2.0G，另加「实验：2.2G」可选档；GPU 900→1000MHz 亦可同批评估（对本项目收益小） |
| 2026-11-28 16:17 | 实现 | 前端「CPU 模式」全局设置（代码完成，待部署验证） | 设置 → 系统 页新增「CPU 模式」行，←→ 切换：动态 / 锁 2.0GHz / 1.8GHz / 1.6GHz / 1.2GHz。实现：直接写 cpufreq sysfs（固定档 `governor=performance` + `min=max=目标`；动态档 `governor=schedutil` + `min=408000/max=2016000`），`settings.json` 增 `cpu_mode`，启动时 `cpu_mode_apply()` 应用。不依赖任何外部脚本，supervisor 不干预 | 一处设置全局生效，所有模拟器共用，省掉每个 run.sh 单独调频 | 已本地交叉编译通过（223,536 字节） | 待设备空闲时部署 + 实测（切 2.0G 后读 sysfs 确认） |
| 2026-11-28 16:17 | 工具链 | 前端构建脚本化（补回丢失的依赖） | 发现 `stb_image.h`/`stb_image_write.h`/`icons.h` 一直依赖临时目录、已丢失。已下载 stb 到 `frontend/vendor/`，并从现有 `z4os-ui` 二进制里**提取** gear/wifi 图标 PNG（128×128，已确认 gear=icon0、wifi=icon1）+ 生成 battery 占位，固化 `vendor/icons.h` | 前端可重复构建，不再依赖临时文件 | 新增 `frontend/build-z4os-ui.sh`（含 `-I vendor`、`-lSDL2_ttf`、`-ldrm` 等完整参数）；`build-ppsspp-gles.sh` 也已固化 CMake 参数 + 三处补丁 | 验证：脚本一键构建出 223,536 字节二进制 |
| 2026-11-28 16:24 | 验证 | CPU 模式功能上线并实测通过 | 部署新前端（223,536 字节）到 `/apps/frontend/z4os-ui`（旧版备份 `z4os-ui.bak.161932`）。实测：①切「锁 2.0GHz」→ 四核 `gov=performance min=max=2016000`，`settings.json` 写入 `cpu_mode:1` ②手动改成 schedutil 后重启前端 → **自动恢复** performance+2.0G（持久化 OK）③切回「动态」→ `gov=schedutil min=408000 max=2016000`，频率正常浮动 | 全局 CPU 模式可用，模拟器无需各自调频 | 前端（已部署） | 部署教训：`/tmp` 会被清空，构建产物改为输出到 `frontend/build-out/`，且部署前后校验字节数 |

---

## 系统侧更新（2026-11-28，系统侧）

| 时间 | 项 | 状态 | 说明 | 前端需要做什么 |
|---|---|---|---|---|
| 16:20 | **软关机要反复按电源键** | ✅ 已修复并验证 | RK817 的 BSP 驱动从不写 `DEV_OFF`(0xF4 bit0)，只写需要引脚配合的 `SLPPIN_DN_FUN` → PMIC 停在半关机。已加 `system-shutdown/z4os-pmic-off` 写 `0xF4=0x01`。实测：**单次按键即可开机**，`OFF_SOURCE` 由 `0x04`→`0x08` | 无（继续调 `z4os-power poweroff`） |
| 19:36 | **关机漏电** | ✅ 已修复并验证 | 修复前 13.7h 掉 64%（≈176mA）；修复后**关机 3h9m 电量 39%→39%（0%）**。数据在 `/data/logs/power-history.log` | 无；建议设置页显示"关机后不掉电"已恢复 |
| 15:15 | **空闲管理** `z4os-idle` | ✅ 已部署 | 空闲 120s 关背光 → 600s `z4os-power suspend`；抑制条件：游戏运行中/无前端/充电中 | ① 设置项 → 写 `/data/config/idle_screen`、`idle_suspend`（秒，0=禁用）② "立即待机"按钮调 `z4os-power suspend` |
| 22:49(27日) | **挂起后 WiFi 死** | ✅ 已修复并验证 | `system-sleep/z4os-wifi`：pre 卸 aic8800，post 重载 + 重启 `z4os-wifi` + 重启前端（唤醒后约 2~4s 恢复） | 知道"唤醒会重启一次前端"是正常现象 |
| 15:50 | **SDL2 X11 后端** | ✅ 已编入 | `SDL_VIDEODRIVER=x11` 可建窗口（`SDL_video driver=x11`） | 2D 老程序可用；**X11 下 OpenGL 不可用**（无 libGL/GLX，报 `Could not get EGL display`） |
| 16:05 | **cage 内置 Xwayland** | ✅ 已启用并验证 | `WLROOTS_XWAYLAND=y` 重编 wlroots/cage；cage 栈下 `XOpenDisplay(":0")` + 建 1024x768 窗口 OK | `needs: "wayland"` 现在**同时支持 Wayland 和 X11**，最省内存 |
| 16:10 | **`needs` 四值** | ✅ 已部署 | `kms` / `wayland`(cage) / `weston` / `x11`(=weston)；supervisor 按需重建栈，失败写 `stack-error.json` 不静默回落 | `launch.json` 里按游戏选栈；`launch.sh` 里能读到 `Z4OS_STACK`/`DISPLAY`/`WAYLAND_DISPLAY` |
| 16:20 | **GLX / libGL** | ❌ 不补（有对照依据） | ROCKNIX 手持机 `DISPLAYSERVER=wl → mesa -Dglx=disabled`，同样没有 GLX；只有 X11 显示服务器的机型才编 | 需要 GL 的游戏走 wayland 栈（`angle=gles`） |
| 16:25 | **基线镜像 v4** | ✅ 已出 | `out/z4os-baseline-20261128.img`（sha256 `62138f62…`，rootfs `23618078`），包含以上全部 | 无需操作；需要重刷时用它 |
| 16:20 | **自检工具** | ✅ 已加 | `/apps/selftest/x11-test`（X11 窗口）、`vk-wl-test`（Vulkan surface/swapchain） | 回归时可手动跑 |

### 给前端的三个待办（系统侧已就绪）

1. **设置项接空闲**：`settings.json.standby` → 写 `/data/config/idle_screen`（=standby分钟×60）、`idle_suspend`（=×120）；`0` 表示永不
2. **"立即待机"按钮**：`system("z4os-power suspend >/dev/null 2>&1 &")`
3. **游戏栈声明**：`launch.json` 加 `"needs"`（SDL 游戏 `kms`；NW.js/X11 老程序 `wayland` 或 `weston`）

> 详细参数见 `docs/平台接口约定.md` §7.6（显示栈/needs）、§9.2（电源/空闲）、§9.3（PMIC 断电），
> 以及 `docs/前端开发速查.md` 的「2026-11-28 系统侧更新」一节。
| 2026-11-28 20:05 | 实现 | 对接系统空闲管理（待办①） | 设置 → 显示 → 待机时间改为 5 档：1/5/10/30 分钟 + **永不**（索引 4）。新增 `idle_apply()`：待机分钟数 → `/data/config/idle_screen`（=分钟×60）、`idle_suspend`（=分钟×120）；「永不」写 0。改动即写、启动时也应用一次。实测：切「永不」→ 两文件为 0，`settings.json.standby=4` | 系统 `z4os-idle` 按前端设置执行关屏/挂起 | 前端（已部署 223,576 字节） | 唤醒会重启一次前端属正常（系统 sleep hook 行为） |
| 2026-11-28 20:05 | 修复 | 设置项「不用按 A 就能用 ←→ 调值」的交互 bug | 原因：`activate()` 已有「按 A 进入调整态」逻辑（`setting_lock_idx=5` 待机），但 `nav()` 里残留了一条**直接调节**的旧路径绕过它；CPU 模式（新增）又照抄了这条旧路径。修复：删除两条直接路径，CPU 模式改用 `setting_lock_idx=6`，与滑条行为统一（A 进入 → ←→ 调整 → B 退出） | 交互一致，避免误触改设置 | 前端（已部署） | 教训：新增设置项必须复用 `setting_lock` 机制，不要新开直接调节分支 |
| 2026-11-28 20:05 | 实现 | 对接 `launch.json.needs` 四值契约（待办③） | 映射更新为：`nwjs/psp/dc/n64/saturn → wayland`（**cage 已内置 Xwayland**，比 weston 省 ~6.6MB），其余 → `kms`；`weston` 作为需要 weston 特性时的备选（当前不用）。`needs` 字段早已写入 launch.json | 游戏按需选栈，X11 老 ports 也能走轻量 cage | 前端（已部署） | 待端到端验证（随 PSP 接入 supervisor 一起测） |

---

## 前端回执 / 需求（2026-11-28 20:20）

| 时间 | 项 | 状态 | 说明 | 前端需要做什么 |
|---|---|---|---|---|
| 20:20 | **BUG：wayland 栈起不来（cage 被传了 WAYLAND_DISPLAY）** | ❌ 待修（系统侧） | `z4os-frontend-supervisor.sh` 的 wayland 分支把 `WAYLAND_DISPLAY=wayland-0` 直接放在 `cage` 的环境里（第 114~116 行）。wlroots 见到该变量会走 **nested（嵌套）** 后端，不去接管 DRM → 报 `Could not connect to remote display` 秒退 → 游戏 rc=1（前端表现为「闪退」）。实测对比：<br>❌ `WAYLAND_DISPLAY=wayland-0 ... /usr/bin/cage -- sh -c ...` → cage 立即退出<br>✅ `/usr/bin/cage -- env WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 sh -c ...` → 正常，子进程拿到变量 | 修法（第 114~116 行）：<br>`XKB_CONFIG_ROOT=... WLR_LIBINPUT_NO_DEVICES=1 \`<br>`    /usr/bin/cage -- env WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 sh -c "$GCMD"`<br>同时建议：cage 非 0 退出时写 `stack-error.json`（现在只看得到「游戏结束 rc=1」，分不清是栈挂了还是游戏挂了） |
| 20:20 | 状态 | 待办①空闲 / ②立即待机 / ③needs 均已完成或对齐 | ① 待机时间 5 档（含「永不」）已写 `idle_screen`/`idle_suspend`，实测 `永不` → 0/0；② 电源菜单「待机」本来就调 `z4os-power suspend`；③ `needs` 映射更新：`nwjs/psp/dc/n64/saturn → wayland`（cage 含 Xwayland），其余 `kms` | 前端无需再改；等 cage bug 修好后做 PSP 端到端验证 |

| 2026-11-28 20:00 | **BUG 已修（系统侧）** | cage 起不来（`Could not connect to remote display`）——**确认是系统侧 bug，已修复并实测** | 根因：`play_in_stack` 的 wayland 分支把 `WAYLAND_DISPLAY=wayland-0` 放进了 **cage 自身**的环境，wlroots 因此判定为 nested 后端（去连别人的显示）而不是接管 DRM。修法：cage 自身环境**不含** `WAYLAND_DISPLAY`，改为 `cage -- env WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 sh -c "$GCMD"`（只给子进程） | 实测（设备上）：`cage -- env WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 /apps/selftest/wlhello` → `已连接 Wayland / 窗口 640x480 / 完成`，cage 退出码 0；镜像已部署（rootfs `10751035`） | **请重跑一次 PSP（`needs: "wayland"`）做端到端验证**：应不再闪退，`last-game.json` 的 `rc` 应为 0 |
| 2026-11-28 20:00 | 清理 | 设备上遗留的 launch 文件已清 | 19:53 的 `launch.json`/`launch.sh`（含 `.done`）在部署重启后仍留在 `/data/config`，会在下次前端让出时被误触发；已删除 | 干净状态 | 无 |
| 2026-11-28 20:05 | **里程碑** | **PSP 正式接入成功（端到端）** | 前端 → `launch.json{cpu…,needs:"wayland"}` → supervisor 起 **cage**（含 Xwayland）→ `run.sh`（自编 ppsspp-gles + `/apps/libs/sdl2` + Vulkan WSI 层）→ `z4watch` 接管退出键 → SELECT+START → `rc=0` → 自动回前端。日志：`栈=wayland（cage -- 游戏，cage 内含 Xwayland）` / `游戏结束 rc=0` / `last-game.json {"id":"psp","rc":0,"duration_s":24}`；无残留进程 | PSP 从此可在前端正常启动/退出 | 前端（已部署）+ `/apps/emulators/psp/run.sh` | 曾有两次假故障：①cage 被传 WAYLAND_DISPLAY（系统侧，已由系统侧修复）②`/dev/shm/PPSSPP_ID` 残留导致「第二实例静音+不保存配置」（我们 kill -9 的后遗症，已在 run.sh 启动前清理） |
| 2026-11-28 20:05 | 修复 | PPSSPP「无声音 + 不保存配置」根因 | PPSSPP 用 POSIX 共享内存 `/dev/shm/PPSSPP_ID` 做多实例计数（`PPSSPP_ID=++buf->next`），`PPSSPP_ID>1` 时自动静音且不写配置。历史上大量 `kill -9` 跳过 `ShutdownInstanceCounter` → 计数残留。修法：`run.sh` 启动前 `rm -f /dev/shm/PPSSPP_ID`。实测：静音消失（`Opening default audio device`），配置可保存 | 避免「莫名静音/设置不生效」 | `psp/run.sh` | 同一坑也解释了之前「改 ini 被覆盖」的现象 |
| 2026-11-28 20:15 | 重构 | **统一启动器 + 每系统配置**（取代 14 份重复 run.sh） | 新增 `/apps/emulators/launch.sh`（通用 libretro 逻辑：zip 解压、改名 game.<ext>、SRAM 名、错误处理、退出码透传）+ `/apps/emulators/conf/<系统>.conf`（`KIND=libretro|exec`、`CORE=`、`EXTRACT=zip|none`、`NEEDS=`）。`psp.conf` 走 `KIND=exec` → 保留 `psp/run.sh`；`arcade.conf` 用 `EXTRACT=none`（zip 直通 FBNeo）。前端改为写 `exec /apps/emulators/launch.sh <sys> "<rom>"`；**`needs` 改为从 conf 的 `NEEDS=` 读取**（读不到才回退内置表），避免两处维护 | 加系统=加一个 conf 文件；解压/存档逻辑只有一份；栈选择可改配置不重编前端 | 前端（223,608 字节）+ 设备 `/apps/emulators/{launch.sh,conf/}` | 待 ROM 卡插回后回归：GBA（kms）/ 街机（zip 直通）/ PSP（exec） |
| 2026-11-28 20:15 | 设计 | 模拟器设置分两层（后续实现） | ①**能力配置**：`/apps/emulators/conf/<sys>.conf`（随模拟器发布，我们改）②**用户设置**：`/data/config/emulators/<sys>.json`（前端设置页写：分辨率倍数 `scale`、缩放算法 `filter`=pixel/linear、按键映射…）。`launch.sh` 已预留读取 `scale`/`filter` 并传给 z4run（z4run 尚未实现这两个参数，传了会被忽略） | 独立模拟器（PSP/NW.js）不需要我们做这些设置——它们有自己的配置；只有 libretro 那批需要 z4run 支持 | 下一步：z4run 支持 `--scale/--filter` + 前端模拟器设置页 | — |
| 2026-11-28 20:15 | 清理 | ROM 卡占位文件已删除 | 测试期造的 38 个 0 字节 `<系统>_NN.zip` 占位已全部删除（gba 8、sfc 5、psx 4、gb/gbc/md/nds/psp 各 3、dc/n64/saturn 各 2）；`r18` 游戏素材未动 | 扫库不再有假条目 | — | — |
| 2026-11-28 21:12 | 修复 | z4run 加载 FBNeo 段错误（rc=139） | 根因：z4run 的 `RETRO_ENVIRONMENT_GET_LOG_INTERFACE` 返回成功但把 `cb->log` 设为 **NULL**，FBNeo 在 `retro_init()` 里直接调用该回调 → 段错误（连一行日志都打不出）。修法：实现真实 `retro_log_cb`（vprintf 到 stderr）。修后 FBNeo 正常初始化（`[FBNeo] Running v1.0.0.03`），街机 60fps 满帧 | 街机核心可用了；也为其他大核心（flycast 等）铺路 | 前端 `frontend/z4run.c`（已重编部署 25,648 字节） | 教训：env 回调要么返回 0（不支持），要么给**有效**指针，不能「假装支持」 |
| 2026-11-28 21:12 | 修复 | 街机「Romset is unknown」 | FBNeo **用 zip 文件名匹配内置 romset 名**：`名将.zip` → 认不出 → 只显示 FBNeo 错误屏（但 z4run 帧计数照跑，所以看日志像在跑）。修法：文件名改成标准 romset（`名将.zip`→**`captcomm.zip`**，内容 `cc-1m.4a` 确认是 Captain Commando），显示名用 `/media/roms/ROM/fbneo/gamelist.xml` 映射回中文（前端本来就支持 gamelist） | 街机可玩，列表仍是中文名 | ROM 卡 + gamelist | **街机规矩：文件名=romset 短名，显示名=gamelist.xml** |
| 2026-11-28 21:12 | 工具 | 截图能力（前端 + z4run） | 前端：`Z4OS_SHOT` 首帧、`Z4OS_SHOT_LOOP=/data/shot` 每 2s 连拍（最多 20 张）；z4run：`Z4RUN_SHOT=/data/shot.bmp` 在第 90 帧存一张 BMP（SDL_SaveBMP）。注意 supervisor 的 `frontend.cmd` **只认可执行路径**，注入环境变量要用包装脚本（`/apps/frontend/shot-run.sh`） | 可远程排查画面问题（本次就是靠截图确认「Romset is unknown」错误屏） | 前端/z4run | BMP 可拉到 PC 用 PIL 转 PNG 查看 |
| 2026-11-28 21:46 | **里程碑** | **NDS 打通（DraStic + wayland 栈）** | 结论：ROCKNIX 同款的 **DraStic r2.5.2**（1.39MB，只依赖 libSDL2）从 eMMC 搬到 `/apps/emulators/nds/drastic`，走 `needs=wayland`（cage）+ `z4watch` 退出，实测能进、能退、回前端正常 | NDS 可玩，速度最快（免 BIOS） | `nds/run.sh` + `conf/nds.conf`（KIND=exec） | 菜单为英文（闭源 Linux 移植版没做菜单本地化；`resources/lang/chinese_cn` 存在但设置里的 Language 是 NDS 固件语言）。melonDS 独立版是 Qt6 依赖，放弃 |
| 2026-11-28 21:46 | 对比 | NDS 三个方案实测（本机） | **DraStic**：正常出图、免 BIOS、最快；**melonDS DS 核心**：需真实 BIOS（`builtin` 替代会 ARM9 data abort），有 BIOS 时潜力最好（软渲染实测 49fps）；**desmume2015 核心**：免 BIOS 但仅 33fps；**老 melonDS 核心**：23fps 且 FF3 白屏 | 选型依据 | — | 等用户提供 `bios7.bin`/`bios9.bin`/`firmware.bin` 到 `/media/roms/BIOS/` 后可再评估 melonDS DS |
| 2026-11-28 21:46 | 修复 | z4run 一批核心兼容问题（一次修完） | ①`GET_LOG_INTERFACE` 返回成功但回调为 NULL → FBNeo/snes9x 等段错误（改为真实 log 回调）②`GET_VARIABLE` 返回 1 且 value=NULL → 核心 strcmp 崩溃（改为返回 0）③核心只认 `data/size` 不读 path（改为 ≤256MB 整块读入内存）④帧计数漏算 dupe frame（改用主循环计数）⑤system 目录默认 `/apps` → 改为 `/media/roms/BIOS`，存档按机种分目录 ⑥`launch.sh` 加 `trap` + 信号转发清理临时目录（原来 exec 后 trap 失效） | FC/SFC/MD/PS1/GB/GBC/NDS 全部能跑 | `frontend/z4run.c`(26KB) + `launch.sh` | 顺带修了「/tmp 被临时目录占满导致 NDS 解压失败」 |
| 2026-11-28 22:08 | **NDS 定稿** | DraStic + BIOS 全链路可用 | ①BIOS 已装：`/media/roms/BIOS/{bios7.bin(16K),bios9.bin(4K),firmware_256.bin(256K)}`；DraStic 侧用软链 `drastic/system/nds_bios_arm7.bin→bios7.bin`、`nds_bios_arm9.bin→bios9.bin`、`nds_firmware.bin→firmware_256.bin`（**DraStic 要求固件正好 262144 字节**，用户提供的 512KB 是 DS+DSi 拼接，取前 256KB 可用）②DraStic 用自带 `unzip_roms=1` 直接吃 zip，`nds.conf` 设 `EXTRACT=none`（我们自己的 unzip 会因中文文件名失败）③`unzip_cache` **必须是本地目录**（软链到 exFAT 会导致 `Gamecard load failed`）④实测三个 ROM 全部 `Gamecard title` 正确加载 | NDS 可玩 | `nds/run.sh` + conf + drastic 配置 | 个别 ROM 本身损坏（同 ROM 在其他系统也黑屏），非我们问题 |
| 2026-11-28 22:08 | 修复 | 选机种后启动错误游戏（焦点/索引 bug） | 卡片绘制用 `games[filt[idx]]`（过滤映射），但 `launch_game(f.idx)` 直接拿过滤后下标去索引 `games[]` → 选了机种就启动列表里的**另一个**游戏。修法：`case 6/7` 用 `filt[f.idx]` 映射回 `games[]` 下标 | 启动目标与焦点一致 | 前端（223,672 字节） | 教训：过滤列表的下标必须经 `filt[]` 映射 |
| 2026-11-28 22:08 | 修复 | launch.sh 的 KIND=exec 分支收不到解压后的 ROM | 解压块原来只在 libretro 分支之后，exec 型（NDS/PSP）拿到的是原始 zip → DraStic 黑屏。修法：解压块提前到 KIND 分支之前，exec 分支也走解压（`EXTRACT` 控制）；同时修正「CORE 检查」位置（exec 不需要 CORE） | exec 型也能处理 zip | `launch.sh` | 注意 exec 分支用「后台+信号转发」而非 `exec`，否则临时目录泄漏 |
| 2026-11-28 22:08 | 工具 | BIOS 统一放置 | `/media/roms/BIOS/` 同时放 melonDS 命名（bios7/bios9/firmware.bin）与 DraStic 命名（软链）。`frontend/z4run` 的 system dir 已改为 `/media/roms/BIOS`，存档按机种写 `/media/roms/SAVES/<sys>/` | 以后加新 BIOS 有统一位置 | — | firmware.bin 因大小要求不同保留两份（512K 原版 + 256K 截取版） |
| 2026-11-28 22:52 | **需求（系统/镜像）** | 需要 `/storage` 目录（ROCKNIX 系独立模拟器硬编码） | 从 eMMC 搬来的独立模拟器都写死了 `/storage/...`：`yabasanshiro` → `/storage/.config/yabasanshiro/`、`/storage/roms/bios/yabasanshiro/`、`/storage/roms/savestates/saturn/`；Flycast / mupen64plus 大概率同源。我们根文件系统是**只读 squashfs**，无法创建 `/storage`。尝试二进制改路径（4 处替换）→ 触发 `std::__ios_failure ... Is a directory`，说明路径语义不止一处耦合，**打补丁不可维护** | N64/DC/SS 三个机种全部卡在这一条上 | 镜像：创建 `/storage`（符号链接到 `/data/storage`，或 tmpfs + 开机建目录），并保证 `/data/storage/{.config,roms/bios,roms/savestates}` 存在 | 这是多家 ROCKNIX 系模拟器的通用约定，建议系统侧一次做掉 |
| 2026-11-28 22:52 | 调研 | N64/DC/SS 的上游与可行性 | **Flycast** 独立版（31.9MB，EGL/GLES，无 Qt）；**YabaSanshiro** 独立版（3.4MB，SDL2+GLES，**已确认在 Mali 上创建 GLES 3.2 上下文成功**）；**mupen64plus** 2.5.x 插件式（`GLideN64` / `glide64mk2` / `rice`，另有 `-simple` 变体疑似 GLES 版）。三者都**不需要桌面 GL**（用户担心的 Mesa panfrost 压力不必要） | 确认路线：用独立模拟器 + GLES，不改 z4run、不补 Mesa | — | Flycast 需要 DC ROM、mupen 需要试 `-simple` 插件；Saturn 已被 `/storage` 阻塞 |
| 2026-11-28 22:55 | 决策 | **N64 / DC / Saturn 暂挂** | ①ROCKNIX 版独立模拟器路径硬编码 `/storage`，我们只读根无法满足；改二进制不可维护 ②ROCKNIX 版这些模拟器本身更新极慢（基本无维护）③用户倾向「自己编」（PPSSPP 已验证可行，可持续）。评估自编难度：**Flycast 中**（CMake `-DUSE_GLES=ON`）、**mupen64plus 中高**（GLideN64 GLES 需补丁）、**YabaSanshiro 高**（dynarec 绑分支） | 不阻塞当前可用系统（10 个已可玩） | 待定：自编 Flycast 作为试点 | 若做，Flycast 值得先试（源码干净、GLES 官方选项） |
| 2026-11-28 23:00 | 实现 | **EasyRPG 接入（上游核心）** | 用 buildbot 官方 `easyrpg_libretro.so`（14.6MB，EasyRPG Player 0.8.1.1）替代 eMMC 版；依赖只有 libc/libstdc++/libpng/libz，`frontend/z4run` 软件渲染直接能跑（实测 `EasyRPG Player ... libretro started`）。conf：`KIND=libretro, CORE=easyrpg, EXTRACT=none, NEEDS=kms` | RPG Maker 2000/2003 游戏可玩 | `/apps/cores/easyrpg_libretro.so` + `conf/easyrpg.conf` | 游戏是目录：内含 `RPG_RT.ldb`/`RPG_RT.ini` |
| 2026-11-28 23:00 | 实现 | **ONScripter 接入（独立版）** | 从 eMMC 取 `onscripter`（**ONScripter-Jh 0.7.6**，对中文友好）+ nsaconv/nsadec/sarconv/sardec；依赖通过 `/apps/libs/sdl2extra/` 补齐（SDL2_image/mixer、libjpeg8、libvorbis/ogg/mpg123、libbz2、libgomp）。运行确认：`ONScripter-Jh version 0.7.6`。conf：`KIND=exec, EXEC=ons/run.sh, EXTRACT=none, NEEDS=kms`；`run.sh` 用 `-r <游戏目录>` | 视觉小说可玩 | `/apps/emulators/ons/` + `conf/ons.conf` | 游戏是目录：内含 `nscript.dat`/`nscript.___`/`0.txt` |
| 2026-11-28 23:00 | 实现 | **前端支持「目录型游戏」+ 两个新分类** | `scan_sys_dir` 遇到目录时先用标志文件判断：`easyrpg`→`RPG_RT.ldb`、`ons`→`nscript.dat`、`r18`→`package.json`/`www/index.html`；命中则整个目录算一个游戏（`add_game_dir`，封面仍取 `media/<目录名>.png`）。机种分类新增 **EasyRPG / ONS**（NSYS 14→16）。实测游戏数 22→25（含 EclipseKnight 被正确识别） | 目录型游戏不再被漏扫 | 前端（223,696 字节） | **附带解锁 NW.js**：`r18/run.sh` + `conf/r18.conf`（`Z4OS_NWJS_OZONE=wayland`、GPU=gles、`Z4OS_NWJS_HOME=/media/roms/SAVES/nwjs`） |
| 2026-11-28 23:55 | **重大实现** | **z4run 支持 GLES 硬件渲染** | 新增完整 hw_render 宿主：①ES 3.2/3.0/2.0 逐级建上下文（SDL_GL_CreateContext + 剖面 ES）②自建 FBO+纹理+深度缓冲，`get_current_framebuffer` 返回之 ③核心渲染完贴屏（全屏四边形 + letterbox 保比例）④**只接受 GLES 类型请求**（桌面 GL/Vulkan 一律返回 0，让核心按规范回退——mkxp-z 按 4.6→3.3→ES 顺序试探，无脑接受会崩）⑤`context_reset` 回调 ⑥`get_proc_address` 走 SDL + dlsym 兜底 ⑦SEGV/ABRT/BUS/ILL 崩溃回溯 ⑧软件渲染路径零回归（GBA 仍 59.5fps） | 为 mkxp-z/N64/DC/SS 等 GL 核心铺路 | `frontend/z4run.c`（41,288 字节） | 构建脚本已加 `-lGLESv2` |
| 2026-11-28 23:55 | 调研 | mkxp-z 预编译核在本机崩在 `context_reset` | eMMC 的 `mkxp-z_libretro.so`（上游 white-axe/mkxp-z **2.4.2/09bf093**，libretro 分支）协商完全正确（拒 8 次桌面 GL → 接受 ES 3.2，`GL_VERSION=OpenGL ES 3.2`），但一进 `context_reset` 即 SIGSEGV（exit 139）。已排除：文件系统（ext4 同样崩）、栈限制、GL 函数缺失（proc 全解析成功）。核心自带信号处理盖住了我们的回溯 | 结论：预编译核不可用 | — | 上游 libretro 构建依赖 **WASI SDK 30 + binaryen 126**（stage1 生成 WASM 沙箱 Ruby），独立版需 MRI Ruby 3.1 —— 两条路都重，待决策 |
| 2026-11-28 23:55 | 约定 | **RTP 放置**（RPG Maker 运行时素材） | 核心只认 libretro 系统目录内的 RTP（字符串：`mounting RTPs from outside of the libretro system directory is not supported`、`/RTP`、`RTP1/RTP2/RTP3`）。我们的 system dir = `/media/roms/BIOS`，所以 RTP 放 `/media/roms/BIOS/RTP/RTP1|RTP2|RTP3/`（XP/VX/VX Ace），在 ROM 卡上（空间充足） | mkxp 游戏缺素材问题有解 | — | 用户已找到官方 RTP（VX Ace 压缩包 185MB） |
| 2026-11-28 23:35 | 待办 | FFMPEG 共享库（为将来的 mpv/串流/cpymo 准备） | 结论：**不需要 ffmpeg 命令行**（PC 端工具），只需共享库。eMMC 里有一套（FFmpeg 6.1，avcodec 60）：avcodec 10.36MB + avfilter 3.81MB + avformat 1.97MB + avutil 0.85MB + swscale 0.40MB + swresample 0.13MB + avdevice 0.07MB ≈ **17.6MB**，拷到 `/apps/libs/ffmpeg/` + `LD_LIBRARY_PATH` 即可，不动系统。依赖者：retroarch/mpv/kplayer/kebook/cpymo/plplay/moonlight | 未来加视频/串流/cpymo 时零改动接入 | 暂不实施 | 风险：eMMC 库是 ROCKNIX glibc 构建，需验证符号版本 |
| 2026-11-28 23:58 | 部署 | **RTP 全部安装到 ROM 卡** | 规则（来自 mkxp-z 源码 core.cpp）：RTP 根 = `<系统目录>/RTP`，核心枚举该目录并与游戏 Game.ini 声明的 RTP 名做**前缀匹配**（不区分大小写）；我们的系统目录是 `/media/roms/BIOS` → `/media/roms/BIOS/RTP/`。落地：`RPG Maker VX Ace`(779 文件/193MB，InnoSetup 静默安装) / `RPG Maker VX`(444/42MB，innoextract 1.9) / `RPG Maker XP`(882/20MB，innoextract) / `Standard`(882/20MB，XP 的别名——RMXP 游戏声明的是 Standard) / `RPG2000`(465/13MB，NSIS 用 7z 解) / `RPG2003`(675/17MB)。合计约 305MB | mkxp-z 与 EasyRPG 的素材问题解决 | 卡上 `BIOS/RTP/` | 工具：`innoextract 1.9`（Windows 版，免安装，放 `F:\RTP\_tools`）比 7z 更能解新版 InnoSetup |
| 2026-11-28 23:58 | 实现 | `launch.sh` 支持 conf 里的 `ENV=` | 新增通用机制：`ENV="K1=V1;K2=V2"` → 逐对 `export`。用于 EasyRPG 的 RTP 路径：`RPG_RTP_PATH=/media/roms/BIOS/RTP`、`RPG2K_RTP_PATH=…/RTP/RPG2000`、`RPG2K3_RTP_PATH=…/RTP/RPG2003`（字符串从 easyrpg 核心确认） | EasyRPG 能找到 RTP | `launch.sh` + `conf/easyrpg.conf` | 其他需要对核心注入环境变量的场景也能用 |
| 2026-11-29 00:25 | 实现 | **Flash (SWF) 支持接入 —— Ruffle v0.8.0** | 上游**有官方 aarch64 Linux 构建**（`ruffle-0.8.0-linux-aarch64.tar.gz`，34MB 未裁剪二进制，2026-11-19 发布，正好含「大规模 wgpu 性能重构」）。本机 glibc 2.41 ≥ 其要求 2.39 ✓，只依赖 libasound ✓。接入：①前端新增 **Flash** 分类（`.swf` 文件 + 目录内含 `.swf` 均识别）②`flash/run.sh` 自动找主 SWF（优先 shell/start/main/game/index 命名）③Ruffle 走 wgpu：默认 `-g vulkan`，可 `Z4OS_FLASH_BACKEND=gl` 切 GL 后端 ④全屏由 cage 负责 ⑤可选 `gptokeyb` 桥接（读游戏目录里的 `*.gptk` 映射） | Flash 游戏可用 | `flash/run.sh` + `conf/flash.conf` + `vendor/ruffle/ruffle` + `deploy-flash.sh` | 待设备开机验证；性能需实测（用户反馈 ROCKNIX 上很捉急） |
| 2026-11-29 00:25 | 调研 | 卡上 14 个 R18 游戏引擎盘点 | **NW.js 5 个**（EclipseKnight/meifantasy/斯特拉的漂流日记/Katagiri1/Katagiri2）✅；**ONS 1 个**（RenarisSaga 1458MB）✅；**mkxp-z 4 个**（Asanuma 368M/KnightGirl 182M/Naedoko 184M/NaedokoDemon 339M）⚠️ 等 GL；**PGMMV 1 个**（LEWD GOD，自带 ELF aarch64 原生 player，`gamedata/Resources/data/project.json`）🔧 可接；**Flash 3 个**（LOSTLIFE 257M/阳光下的真实 792M/Jam packed line tale 4982M）→ 本次接入 Ruffle | 支持面从 6 个扩到 10 个 | — | 布局仍在 `I:\r18game`（ROCKNIX 式），待改扫描逻辑或多根扫描 |
| 2026-11-29 00:32 | 实现 | **游戏分类与启动引擎解耦** | 用户要求「放哪个文件夹就显示在哪个分类」。实现：`Game` 增加 `eng[16]` 字段——`sys` 取所在目录名（决定分类/机种条），`eng` 由 `detect_engine()` 按标志文件识别（决定用哪个 `conf/<sys>.conf` 启动）。`launch_game()` 用 `lsys = eng[0] ? eng : sys`。效果：`ROM/r18/KnightGirl`（mkxp 游戏）显示在 r18 分类，但启动时走 mkxp 配置（不会误用 NW.js 启动器） | 混放不再出错 | 前端（227,872 字节） | `detect_engine()`：package.json/www/nw→r18；Game.ini/rgss3a→mkxp；nscript.dat/0.txt→ons；RPG_RT.ldb→easyrpg；目录含 *.swf→flash |
| 2026-11-29 00:32 | 优化 | Flash 启动器加 Vulkan 自动回退 + 画质旋钮 | `try_backend()`：先 `-g vulkan`，若 5 秒内非零退出则自动换 `-g gl`（Mali 的 Vulkan WSI 兼容性未知，留后路）。Vulkan 环境变量对齐 PSP（`VK_ICD_FILENAMES=/usr/share/vulkan/icd.d/mali.json`、`VK_ADD_IMPLICIT_LAYER_PATH`）。画质：`Z4OS_FLASH_QUALITY=low/medium/high/best` 写入 `preferences.toml`（矢量多的 SWF 用 low 明显省 CPU/GPU） | Vulkan 不可用也能跑；性能可调 | `run_flash.sh` | 后端强制：`Z4OS_FLASH_BACKEND=vulkan|gl` |
| 2026-11-29 00:51 | **需求（系统侧/Supervisor）** | **新增 `wayland-input` 栈（cage + 允许 libinput）** —— 详细版见《需求-wayland-input栈.md》 | Flash 游戏（Ruffle）是鼠标驱动，需要 `gptokeyb` 把 手柄→虚拟鼠标/键盘（uinput `Fake Keyboard`）。但 supervisor 在 cage 分支写死 `WLR_LIBINPUT_NO_DEVICES=1`（第 114/154 行），wlroots 会忽略所有 libinput 设备 → 虚拟鼠标无效。**实测对照**：weston 栈（未禁用 libinput）鼠标完全正常，日志确认 `event4 - Fake Keyboard: is tagged by udev as: Keyboard Mouse`；cage 栈则无反应。 | 请求：supervisor 增加 `needs=wayland-input` 分支 = 与 `wayland` 相同但**去掉 `WLR_LIBINPUT_NO_DEVICES=1`**（约 6 行），栈名上报 `wayland-input`。前端侧已就绪（`need_of_sys()` 会读 conf 的 `NEEDS=`），系统侧支持后我们改 `conf/flash.conf` 一行即生效 | supervisor `z4os-frontend-supervisor.sh` | 必须做成**按游戏可选**：SDL 类应用（NW.js/PPSSPP/libretro）自己读 evdev，若合成器同时读会**双重输入**。临时方案：Flash 现挂 `NEEDS=x11`（weston）——能玩但窗口模式不全屏、资源占用更高（Ruffle 已占 ~760MB） |

| 2026-11-29 01:25 | **已实现** | `wayland-input` 栈已加进 supervisor 并部署 | `read_needs` 接受该值；新增分支与 `wayland` 相同但**不设** `WLR_LIBINPUT_NO_DEVICES=1`；`Z4OS_STACK=wayland-input`。镜像已刷入设备（rootfs `b826328f`） | 前端 `conf/flash.conf` 写 `NEEDS=wayland-input` 即可生效 | — |
| 2026-11-29 01:25 | **重要更正** | `WLR_LIBINPUT_NO_DEVICES=1` **并不会禁用 libinput**（wlroots 0.18.2 源码 + 实测） | 源码（`backend/backend.c`）：只有 `attempt_libinput_backend()` **失败**时该变量才起作用（用于抑制报错）；成功时一律加入 libinput 后端。实测：cage 带/不带该变量，打开的 `/dev/input/event*` fd 数**完全相同**（event0/event2） | 所以"cage 因该变量屏蔽虚拟设备"这个归因不成立；`wayland-input` 保留但**可能修不了 Flash 鼠标问题** | 建议用原 `wayland` 栈再测一次 Flash |
| 2026-11-29 01:25 | **正面证据** | cage 会**热插拔接收** gptokeyb 的虚拟设备 | 实测：cage 运行中启动 `gptokeyb -c /apps/tools/gptk/default.gptk` → 系统出现 `Fake Keyboard`（input4/input5）→ cage 自动打开 `event4`/`event5`（fd 2→3→4） | 合成器侧输入链路是通的 | 若 Ruffle 仍收不到点击，方向应在客户端/映射层（wl_seat 指针焦点、相对 vs 绝对坐标、gptk 配置） |

---

## 系统侧回执（2026-11-29 01:40）

### 1. `wayland-input` 栈：已实现并部署 ✅

supervisor 现在接受 `needs: "wayland-input"`：

| 值 | 栈 | 说明 |
|---|---|---|
| `wayland` | cage（原样） | 保持现状 |
| `wayland-input` | cage + **不设** `WLR_LIBINPUT_NO_DEVICES` | 供 gptokeyb 等虚拟输入 |

- `Z4OS_STACK` 会报 `wayland-input`
- 前端只需 `conf/flash.conf` 写 `NEEDS=wayland-input`
- 镜像已刷入设备（rootfs `b826328f`）

### 2. 但要更正一个归因：那个环境变量**不会禁用 libinput**

wlroots 0.18.2 源码 `backend/backend.c`：

```c
struct wlr_backend *libinput = attempt_libinput_backend(session);
if (libinput) {
    wlr_multi_backend_add(multi, libinput);        // 成功 → 一律加入
} else if (env_parse_bool("WLR_LIBINPUT_NO_DEVICES")) {
    wlr_log(WLR_INFO, "starting without libinput backend");  // 仅抑制报错
}
```

也就是说它只在 **libinput 启动失败/无设备** 时抑制报错，不是开关。

实测也一致：cage **带/不带**该变量，打开的 `/dev/input/event*` fd 数完全相同。

**⇒ `wayland-input` 保留（成本为零），但可能修不了 Flash 鼠标问题。**

### 3. 正面证据：cage 会热插拔接收 gptokeyb 的虚拟设备

```
cage 运行中（input fd = 2：event0/event2）
→ 启动 gptokeyb → 系统出现 "Fake Keyboard"（input4）
→ cage 自动打开 /dev/input/event4（fd = 3）
→ 再启动一个 → event5（fd = 4）
```

合成器侧输入链路是通的。

### 4. 建议前端侧的排查方向

1. 先用**原来的 `wayland` 栈**重测一次 Flash（因为 env 变量改动效果为零）
2. 若仍不行，重点看客户端/映射层：
   - Ruffle/winit 是否绑定了 `wl_seat` 并拿到 pointer 焦点
   - gptokeyb 的鼠标是**相对移动**，游戏是否需要绝对坐标点击
   - gptk 配置里的 mouse 映射是否正确
3. 需要的话我可以写一个 **wl_seat 指针探针**（小 Wayland 客户端，打印收到的 pointer/motion/button），把"合成器有没有转发"和"gptokeyb 有没有发"分开定性

### 5. 测试期间的干扰（已清理）

我在验证输入栈时启动过 `gptokeyb`，残留了一段时间——那期间**你按方向键会让焦点移动**，就是它的虚拟键盘在注入。现已清理：
- `Fake Keyboard`：0 个
- gptokeyb 进程：0 个
- `/dev/input` 只剩 event0~3 四个真实设备

抱歉造成干扰。后续系统侧测试会：① 用 trap 强制清理 ② 清理后校验虚拟设备消失 ③ 尽量不在你使用设备时跑。

### 6. 顺带说明：设备刚才重启过一次

我为修复一次系统侧事故（误删 rootfs 空目录导致 `Failed to mount early API filesystems`）刷了 p2。**只写 p2**，`/apps`（178MB / 14 机种）和 `/data` 都完好，已校验：缺失文件 0 / 多余文件 0。

### 7. 未做项（用户决定）

- **前端启动前的 DRM 加固**（等 card0 释放）暂不加，出问题再处理

---

### 2026-11-29 01:00-01:45 前端条目（Flash / Ruffle 收尾）

| 2026-11-29 01:40 | **修复+结论** | **Flash 输入问题已解决（是前端的 gptokeyb 参数错误，非系统侧问题）** | 之前判断「cage 的 `WLR_LIBINPUT_NO_DEVICES=1` 屏蔽了虚拟输入」**是错的**。系统侧查 wlroots 源码确认：该变量**只抑制 libinput 启动失败的报错**，不是开关；实测 cage 运行中 gptokeyb 创建 `Fake Keyboard` 后，cage **自动热插拔打开 /dev/input/event4（fd=3）**，输入链路通。真正原因是我们 `gptokeyb` 调用少了 `-c`：`gptokeyb -k ruffle <map>` 会**忽略映射、不创建虚拟设备**；正确写法 `gptokeyb -k ruffle -c <map>`。修正后 **cage + 全屏 + Vulkan + 鼠标全部正常** | Flash 可玩（cage 栈，无需新栈名） | `run_flash.sh`、`conf/flash.conf`（改回 `NEEDS=wayland`） | 教训：gptokeyb 的映射必须用 `-c` 传。系统侧保留的 `wayland-input` 栈成本为零，留着无害 |
| 2026-11-29 01:40 | 结论 | **Flash 性能实测（LOSTLIFE）** | Ruffle 0.8.0 官方 aarch64 构建：SWF 原生 1024x546@30fps，实测 **5~8fps**；ruffle 单核 **109%**、GPU 仅 31%（400MHz）、内存 ~800MB、温度 47°C、CPU 满频 2016MHz → **确认 CPU 单核瓶颈**。已验证无效的尝试：`-g gl`（wgpu GL 后端要桌面 GL 3.3，我们只有 GLES → `Supported GL version is not sufficient`）、`--quality low --no-gui`（CPU 仍 109%，画质不影响）。源码确认 Ruffle **无 JIT**（AVM2 纯解释执行），且官方构建已用 `[profile.dist]`（LTO + codegen-units=1），自编只能加 `-C target-cpu=cortex-a55`（预期 +5~15%） | 接受现状：比 ROCKNIX 的 SDL2 版**操作更流畅**（他们那版操作都卡），帧数略低 | — | 与用户结论一致：两边都是单核瓶颈；我们的胜在可正常操作。后续若要提速只能自编渲染后端（SDL2/GLES），工程量大 |
| 2026-11-29 01:40 | 附带 | Flash 启动器默认加 `--no-gui` | kiosk 场景不需要 Ruffle 自带菜单/工具栏，少一层 UI 绘制；退出仍由 z4watch（SELECT+START）负责 | 略降开销 | `run_flash.sh` | 画质仍可 `Z4OS_FLASH_QUALITY=low/medium/high` 调 |

| 2026-11-29 14:50 | **已验证** | 关机耗电彻底解决（整夜实测） | 关机 12h11m：电量 **98% → 98%（0%）**，折算 **<3 mA**；修复前同场景 13.7h 掉 64%（≈176 mA）。软关机后**一次按键即可开机** | 前端设置页可以正常显示"关机不耗电"；不用再提醒用户"关机后要拔电池"之类 | — |
---

### 2026-11-29 18:00 前端条目（mkxp-z 自编核心接入 —— 真正的根因找到了）

| 时间 | 状态 | 事件 | 详情 | 影响 | 文件 | 备注 |
|---|---|---|---|---|---|---|
| 2026-11-29 17:00 | **解决** | **mkxp-z 自编核心在 z4run 下崩溃 —— 根因是我们的结构体字段顺序错** | 折腾了 3 小时的 SIGBUS 不是核心/GLES/沙箱问题，而是 `retro_hw_render_callback` 手抄错了顺序：真实 libretro.h 是 `context_type → context_reset → get_current_framebuffer → get_proc_address`，我们把 `context_reset` 放到了后面。后果连环：①`hw_init` 写 `get_current_framebuffer` 实际**覆盖了核心的 `context_reset` lambda**；②`main` 读 `context_reset` 读到的是 `version_minor`=2 → **调用地址 0x2** → SIGBUS；③核心的 `get_proc_address` 也错位 → 一次 proc 请求都没有（这点一度把排查带偏）。修正顺序后 `context_reset` 正常返回，立刻出帧 | mkxp 从"必崩"变成 **44~50fps 可玩** | `frontend/z4run.c`（结构体顺序 + 注释） | 教训：libretro 结构体不要手抄，要 `offsetof` 静态断言 |
| 2026-11-29 17:20 | 修复 | 我们的信号处理器会掩盖核心的陷阱机制 | mkxp-z 的 WASM 沙箱用 `SIGILL/SIGBUS/SIGUSR2 + siglongjmp` 实现陷阱，我们原来抢装 SIGSEGV/SIGBUS/SIGILL 处理器并 `_exit(139)`，把它的机制劫持了。现在**默认不装**，仅 `Z4RUN_DEBUG_SIGNALS=1` 时装，且改为**链式**（打印 pc/lr/寄存器 + `dladdr` 符号后转交核心原处理器） | 不再掩盖真因；调试信息还更强 | `frontend/z4run.c` | `si_code=-6 (SI_TKILL)` 是关键线索：自触发信号 ≠ 内存错误 |
| 2026-11-29 17:30 | 修复 | 核心选项必须用 V2 接口 | 核心对 `mkxp-z_fontScale` 做 `std::stof(get_core_option(...))`，宿主若 `GET_VARIABLE` 一律返回"未找到"，核心拿到空串 → `std::invalid_argument` → `terminate`。改为与 RetroArch 一致：`GET_CORE_OPTIONS_VERSION`(52)=2、接受 `SET_CORE_OPTIONS_V2`(67)、`GET_VARIABLE` 返回注册的默认值 | 核心初始化能过 | `frontend/z4run.c` | 注意 52 是 CORE_OPTIONS_VERSION，51 才是 INPUT_BITMASKS（早期写反了） |
| 2026-11-29 18:00 | 修复 | FBO 尺寸按核心真实分辨率 + 等比放大 | 原来按窗口 1024×768 建 FBO，游戏只渲染 544×416 → 画面只占左下角一小块。改为 `load_game` 后读 `av_info` 用 `base_width/height` 重建 FBO 附件（保留同一 FBO id，核心缓存仍有效），present 时按源宽高比等比放大居中 | **全屏正确显示** | `frontend/z4run.c`（`hw_resize`） | 日志会打印 `FBO 调整为 544x416` |
| 2026-11-29 18:00 | 修复 | RTP 路径与目录名 | 核心从 `system_dir/mkxp-z/RTP` 按 `Game.ini` 的 `RTP=` 名字前缀匹配。我们把 `BIOS/RTP/RPG Maker VX` 改名为 `BIOS/mkxp-z/RTP/RPGVX`（exFAT 无软链，只能改名），RPGVXAce/RPGXP/Standard 同样处理；EasyRPG 的 RPG2000/RPG2003 留在原位 | 读档/战斗不再因缺 TileA 退出 | 卡上目录 | 缺 RTP 的症状是"能进标题，读档后黑屏/退出" |
| 2026-11-29 18:00 | 配置 | mkxp.conf 改为 kms 栈 | 之前误配 `NEEDS=wayland`（会启 cage），而 z4run 本身就是直接开 DRM 的宿主 → 改为 `NEEDS=kms`，与 gba/psx/easyrpg 一致 | 少一层 cage，启动更干净 | `conf/mkxp.conf` | — |
| 2026-11-29 18:00 | **已验证** | mkxp-z 实测 | 自编核心 `2.4.2/650cb08`（GLES 后端，43MB strip），ES 3.1 上下文，KnightGirl 544×416：**44~50fps**，全屏、有声、手柄正常、**存档读取正常** | RPG Maker 全线可玩 | `/apps/cores/mkxp-z_libretro.so` | 不需要 ROCKNIX 的 libstdc++（系统自带 3.4.32 够用） |
| 2026-11-29 18:05 | 回归 | 软件渲染路径未受影响 | GBA（公主同盟）走 launch.sh 完整链路：**60.0 fps**；前端已恢复（pid 6199 持有 DRM） | 无回归 | — | 结构体改动只影响 hw_render 路径 |
| 2026-11-29 18:05 | 文档 | 新增 `mkxp-z接入与libretro宿主修复.md` | 完整记录根因、自编流程（stage1/stage2 的坑）、RTP 约定、调试开关 | 后续接手有据可查 | 工作区根目录 | — |

| 2026-11-29 18:20 | **修复** | **z4run 缺少帧节拍（游戏会快进）** | 主循环直接连续 `retro_run()`，没有按 `av.timing.fps` 限速。（曾观察到 Naedoko 103fps，但那次被**重复实例污染**——两实例抢 DRM 会闪屏、计数不准；干净环境复测 KnightGirl 49.7fps，无副作用）。现在按 `av.timing.fps` 做单调时钟节拍：超前补睡、落后重置基准（避免追帧）。GBA 实测 59.5fps（目标 59.73）✓ | 所有核心速度正确 | `frontend/z4run.c`（`now_us/sleep_us` + 主循环） | 可 `Z4RUN_FPS` 覆盖、`Z4RUN_NO_PACING=1` 关闭 |
| 2026-11-29 18:20 | 结论 | Naedoko 黑屏原因（游戏自身问题） | 日志显示 `Window_Command#draw_text: failed to load font (SDLError)` → 游戏自带 `Fonts/` 里的字体让 mkxp 字体解析失败（移走 `Fonts/` 后能启动到标题）。内置兜底字体（Liberation，350KB）本身正常。**用户确认这是旧的问题版本，卡上那份就是坏的** | 不再追查 | — | 后续若要更稳，可开 `-Dcjk_fallback_font=true` 用文泉驿做兜底（缺字体时中文不显示为方块） |

| 2026-11-29 19:15 | **改造** | **机种合并为单一 RPGMK，卡上目录也统一** | 用户需求：RPG Maker 全系列（EasyRPG 的 2000/2003、mkxp 的 XP/VX/VX Ace、NW.js 的 MV/MZ）不再分机种。前端机种表从 18 项减到 17：`EasyRPG`/`MKXP` 两项合并为 **`RPGMK`**（`ONS`、`Flash` 保留）；`ROMSYS` 对应改为 `rpgmk`。卡上目录重排：`ROM/mkxp/*` + `ROM/easyrpg/*` + `ROM/r18` 里的 RPG Maker 游戏 → `ROM/RPGMK/`；`RenarisSaga` → `ROM/ons/`；`LOSTLIFE` → `ROM/flash/`；预览图合并到 `ROM/RPGMK/media/`；删除空目录 `mkxp/`、`easyrpg/`、`r18/`。新增兜底 `conf/rpgmk.conf`（引擎识别不出时按 mkxp 试） | 界面只看到一个 RPGMK 机种；扫描结果 **29 个游戏**（RPGMK 4 / ONS 2 / Flash 1 + 各模拟器机种） | `z4os-shell.c`（SYS/SYSC/ROMSYS）、`conf/rpgmk.conf` | **启动仍按游戏内容自动识别引擎**（Game.ini→mkxp、RPG_RT.ldb→easyrpg、package.json→NW.js），存档目录按引擎名走，所以改目录**不丢存档**（实测 KnightGirl 仍读 `SAVES/mkxp/`） |
| 2026-11-29 19:15 | 验证 | 新目录启动回归 | 从 `ROM/RPGMK/KnightGirl` 走完整链路：**44.6fps**、无异常、存档目录不变；前端重扫 `library 29 games` | 目录重组无副作用 | — | 顺手删掉了 `r18/KnightGirl` 与 `mkxp/KnightGirl` 的重复副本（同大小/同文件数/Game.ini md5 相同，已核对后才删） |

| 2026-11-29 19:20 | 清理 | 删除测试占位游戏 | 删掉 `ROM/RPGMK/测试游戏` 与 `ROM/ons/测试ONS`（都是 128K 占位）。重扫后 **library 27 games**；`RPGMK` 剩 EclipseKnight/KnightGirl/Naedoko，`ons` 剩 RenarisSaga，`flash` 剩 LOSTLIFE | 卡上只剩真实游戏 | — | 前端重启后自动重扫即可 |

| 2026-11-29 19:20 | **修复** | **EclipseKnight（MV/NW.js）从前端进不去** | 报错 `Failed to create /media/roms/SAVES/nwjs/.config/nwjs/SingletonLock: Operation not permitted` → `Failed to create a ProcessSingleton` → `rc=21`。原因：**Chromium 的 SingletonLock 是符号链接，而卡是 exFAT（不支持软链）**。`run_r18.sh` 把 `Z4OS_NWJS_HOME` 指到卡上就必然失败。改为 ext4 上的 `/data/nwhome`（NW.js 包装脚本的默认值，之前的存档也一直在那儿：有 `Local Storage`）。清掉卡上的残渣 `/media/roms/SAVES/nwjs`（只有崩溃报告，无存档） | EclipseKnight 恢复可启动（Mali + renderD128 正常，CPU 21%） | `run_r18.sh`（→ `/apps/emulators/r18/run.sh`） | 结论：**Chromium/NW.js 的 profile 不能放 exFAT**，必须放 `/data` 这类支持软链的 FS |

| 2026-11-29 19:50 | 调研 | 核心版本与上游对比 | 用 git hash 反查提交时间：`mupen64plus_next 7c7f110`=2025-03-04（上游最新 2026-09-11）；`flycast c57b2e1`=2025-05-02（上游最新 2026-11-26）；`beetle_wswan v0.9.35.1`（上游 2026-07-31）→ **ROCKNIX 捆绑的核心普遍落后约 1~1.5 年**。用户确认方针：**优先上游**，eMMC 只作参考 | 已把 mupen64plus_next / flycast / beetle_wswan 换成 buildbot nightly（2026-11-28 构建），旧的存 `.emmc.bak` | `/apps/cores/` | 上游 N64 依赖桌面 `libGL.so.1`（我们只有 GLES）→ 需 `FORCE_GLES3=1` 自编；WS 上游核心名为 `mednafen_wswan` |

| 2026-11-29 21:10 | 进展 | N64 自编 GLES3 核心：能跑但黑屏 | 上游 mupen64plus-libretro-nx 用 `platform=arm64_cortex_a53_gles3` 自编成功（4.6MB）。核心跑 44fps、音频正常、ROM 识别正常，但画面全黑。**系统性排查**：video_refresh data=-1（核心认为画进 FBO）、FBO 附件/完整性/viewport 均正常、核心无 GL 错误；LD_PRELOAD 拦截显示核心确实往我们 FBO 画了 525 次并内部 blit；自建 glReadPixels 截图全黑；同宿主 mkxp 截图正常（12000/12288 非黑）→ present 路径没问题；**同一核心在 RetroArch 下有画面**。最强线索：RA 下核心请求桌面 GL，我们这里请求 GLES 3.1 → 核心 GLES 路径在 Mali 上输出黑帧 | 待继续：①FORCE_GLES 重编 ②宿主加 Vulkan hw_render 走 parallel-rdp ③照 RA 的 preferred API 回答改 | `/apps/cores/mupen64plus_next_libretro.so`、`conf/n64.conf`、`~/build/n64-lr` | 期间新增 z4run 调试能力：`Z4RUN_SHOT`（硬渲染截图）、`Z4RUN_TRACE`（env/proc/FBO/viewport 探针）、`Z4RUN_OPT_<key>`（核心选项覆盖）、`Z4RUN_ES30` / `Z4RUN_NO_STENCIL` |

| 2026-11-29 22:00 | 清理 | `/apps` 大扫除（1.3G→485M） | 删掉：RetroArch 测试副本 37.9M、核心 eMMC 备份 89M、DuckStation 解包目录 227M、PPSSPP 冗余（AppDir+3 个多余二进制）377M、独立版 flycast 30M、yabasanshiro 6.4M、独立版 mupen 9.5M、DraStic unzip_cache 48M。**空闲从 380M 提升到 1.2G** | 空间充足，可继续装核心/工具 | — | 保留：ppsspp-gles + assets、DraStic 资源、ruffle、onscripter |
| 2026-11-29 22:00 | **完成** | **全部 libretro 核心换成上游 nightly** | 从 buildbot（aarch64，2026-11-28 构建）拉取并替换：fceumm / snes9x / genesis_plus_gx / gambatte / mgba / pcsx_rearmed / mednafen_pce_fast / handy / fbneo / easyrpg（+ 之前已换的 mupen64plus_next、flycast、mednafen_wswan）。删除不用的 desmume2015 / melonds / melondsds（NDS 用 DraStic） | 核心版本统一到上游 | `/apps/cores/` | 批量测试（用 shell glob 避开中文文件名 locale 问题）：**fc 59.8 / sfc 59.8 / md 59.6 / gba 59.5 fps**；psx（铁拳3）15.4fps，**与 eMMC 版完全一致 → 是 SoC 硬件极限**（也是 DuckStation GPU 加速的价值所在） |

| 2026-11-29 23:30 | **解决** | **PS1 画面比例错（非方形像素）** | PS1 输出 384x224 / 256x240 这类非方形像素画面，我们按 w/h 算比例导致拉伸。改为使用 `av_info.geometry.aspect_ratio`（4:3），并处理游戏中途 `SET_SYSTEM_AV_INFO`/`SET_GEOMETRY` 更新 + 垃圾值保护（核心曾送来 1e34 的 aspect） | 铁拳3 比例正常 | `frontend/z4run.c` | 硬件/软件两条呈现路径都用该比例 |
| 2026-11-29 23:30 | **解决** | **PS1 帧率抖（38~60fps）** | 根因是 CPU governor 为 `schedutil`（1.4~1.8G 浮动）。前端新增 `cpu_boost_for_game()`：**点游戏时拉满 performance@2.016G**，回前端后 `cpu_mode_apply()` 按用户设置恢复 | 铁拳3 稳定 **60fps**（仅加载时掉） | `z4os-shell.c` | 温度仅 49°C，不是过热 |
| 2026-11-29 23:30 | **解决** | **/data 被游戏日志写满** | supervisor 的 `game.log` 从不轮转，一局跑了 319MB（/data 只剩 257M）。`launch.sh` 加轮转：启动游戏时若 >32MB 清空 | /data 恢复 576M 空闲 | `launch.sh` | — |
| 2026-11-29 23:30 | 尝试 | **PS1 硬件 GLES（SwanStation）** | 上游 swanstation 核心可跑：**59.7fps**、GLES 硬件渲染、音频正常。但**显示几何对不上**：它把 640x480 画在 1024x512 FBO 的子区域，且 BIOS/游戏切换时分辨率变化；`bottom_left_origin=1` 需要不同翻转；自动 bbox 检测在暗场景会抖动 | **暂缓**，PS1 继续用 pcsx_rearmed（软件，60fps） | `conf/psx.conf` 回退 | 已装好 swanstation 核心留待处理；详见接续点"PS1 硬件渲染待办" |
| 2026-11-29 23:30 | 修复 | 显示逻辑回归（mkxp 变反/出屏） | 期间为 SwanStation 引入的"FBO 保持 max + UV 子矩形采样 + blorigin 翻转"破坏了 mkxp（它的 max 大于 base）。已恢复原逻辑（FBO 缩到 base + 整块采样 + 始终翻转），新特性收进 `Z4RUN_UV_SUBRECT` 开关，默认关 | mkxp 回归 12000/12288 非黑 | `frontend/z4run.c` | 教训：hw 呈现改动必须同时回归 mkxp |
| 2026-11-29 23:30 | 新增 | z4run 调试/调优能力 | `Z4RUN_SHOT`（硬渲染截图）、`Z4RUN_DUMP_FBO`（FBO 内容存 BMP）、`Z4RUN_TRACE`（env/proc/FBO/viewport/drawbuf 探针）、`Z4RUN_OPT_<key>`（核心选项覆盖）、`Z4RUN_AUDIO_SAMPLES`、`Z4RUN_AUTO_DISP`/`Z4RUN_UV_SUBRECT`、`audio_underrun/drop` 计数 | 后续排查效率提升 | `frontend/z4run.c` | — |
| 2026-11-29 23:30 | 已知问题 | 音频欠载（约 2.5%） | `audio_underrun` 缓慢增长：PS1 NTSC 实际 59.94fps，我们节拍按 59.8 走，每秒少产 ~750 采样 → 偶尔补静音。曾试"音频时钟节拍"但实现有问题（压到 17fps），已默认关闭（`Z4RUN_AUDIO_CLOCK=1` 可开） | 轻微、可后续用动态重采样解决 | `frontend/z4run.c` | swanstation 下欠载更明显 |

| 2026-11-29 23:55 | **修复** | mkxp 画面上下颠倒（我引入的回归） | 为 SwanStation 加 UV 子矩形时把默认朝向写成了 `v=1-uv`（翻转），而原本写死的顶点 UV 是 `v=uv`（不翻转）。已恢复 `v=uv`；翻转/子矩形分别用 `Z4RUN_UV_FLIP=1`、`Z4RUN_UV_SUBRECT=1` 开启（默认都关） | mkxp 方向正确（用户确认） | `frontend/z4run.c` | 教训：hw 呈现的 UV 改动，**必须截图肉眼看方向**，不能只看"非黑像素数"（两种朝向的非黑计数是一样的，我之前就是这么被误导的） |

| 2026-11-29 22:30 | 尝试（**暂停**） | WOLF RPG Editor 游戏（妹幻想） | 按 `/mnt/g/技能包/wolfgame-handheld-port` 方案接入：不依赖 python3，自己写了 **`z4serve`**（C，18KB 独立进程静态服务，wasm MIME/HEAD/301/no-store 齐全）+ `run_wolf.sh` + NW.js 宿主。**突破性发现**：页面卡"准备中"的真因是——Browser Woditor 用**同步 XHR** 加载 `asset_manifest.json` 和资源，若 HTTP 服务跑在同一个 NW.js 系统侧程（Node）里，同步 XHR 会把系统侧程锁死 → 响应永远处理不了 → 死锁。改成**独立进程**后 `woditor.js`/`woditor.wasm`/字体资源全部正常加载，游戏能到「画面タッチで開始」 | 游戏能起来，但**输入点击打不通**（uinput 鼠标按键不被 Wayland/Chromium 接受）+ 之前移植测试表明**性能不流畅**（NW.js 占 120~146% CPU、765~800MB RSS，2GB 机器紧张）→ **暂停该线** | `frontend/z4serve.c`、`run_wolf.sh`、`wolf-host.js`；WOLF 机种已从前端撤掉 | 运行时文件保留在 `/apps/emulators/wolf/`，卡上游戏在 `ROM/wolf/meifantasy`；若将来重启：先解决输入（页面内合成点击的桥接已写好但未验证）+ 性能 |

| 2026-11-29 22:50 | **改善** | 启动游戏时的过渡画面不一致 | 现象：有的游戏启动显示系统启动图，有的显示命令行文字。原因：内核 `console=ttyFIQ0`（串口），但 **fbcon 绑在显示上**，前端退出 DRM 到模拟器接管之间，屏幕露出 framebuffer 里最后一次画的内容（开机文字/启动图取决于 VT 历史）。解决：新增 **`z4splash`**（C，13KB）：往 `/dev/fb0` 铺一帧主题色 `0a0d14` + 底部 4px 紫色强调线，`launch.sh` 一开始就调用 → 过渡期观感统一 | 过渡帧稳定为主题色（fb dump 验证：主体 RGB(20,13,10)、强调线 RGB(255,92,124)） | `frontend/z4splash.c`、`launch.sh` | 已验证向 tty1 写文字不会覆盖 fb（VT 处于图形模式），所以过渡帧能保持 |

| 2026-11-29 23:00 | 微调 | 游戏页排版（用户反馈：封面太挤、机种框文字贴边、色点挤文字） | 1) 封面间距 `px(14)`→`px(20)`（封面随列宽等比缩小）；2) 机种文字 x `30`→`25`（RPGMK 的 K 不再顶框）；3) 机种色点 `18`→`15`，与文字间距 2px→6px，左边缘离强调条 5px 不打架 | 用户确认"观感刚好" | `z4os-shell.c` | 侧栏宽 104dp 的约束下，文字起点 25 + 色点 15 是甜点 |

| 2026-11-29 23:30 | **解决** | **N64 黑屏（长期问题）** | 根因：`hw_present()` 结束后没清理 GL 状态，把 **FBO 的颜色纹理留在了 GL_TEXTURE0**；核心下一帧往挂着该纹理的 FBO 绘制 → Mali 判定 feedback loop → 绘制无效 + `GL_INVALID_FRAMEBUFFER_OPERATION(0x506)`。修复：present 结尾 `glBindTexture(0)/glBindBuffer(0)/glUseProgram(0)/glBindFramebuffer(0)`。排除了 9 个假设（上游 core、FBO 尺寸、UV、stencil、ES3.0、ACCEPT_GL、窗口尺寸、清屏覆盖、核心没画），过程中写了 3 个 LD_PRELOAD 探针（draw/blit 统计、GL 状态、FBO 配置、shader 编译） | `[present] nz=9/9`（原 0/9）、颜色数 26030（原 1）、**用户确认有画面** | `frontend/z4run.c` | 通用经验：前端必须给核心留干净的 GL 状态，尤其别把 FBO 颜色纹理留在采样单元上；Mali 对 feedback loop 比桌面 GL 严格 |

| 2026-11-29 23:40 | **修复** | **N64 摇杆无效** | `frontend/z4run` 的 `input_state()` 只处理 `RETRO_DEVICE_JOYPAD`，**完全没实现 `RETRO_DEVICE_ANALOG`**，所以所有需要模拟摇杆的核心（N64 的摇杆、PS1 的类比摇杆、DC 摇杆）都拿不到轴输入。修复：evdev 轮询里处理 `EV_ABS`（ABS_X/Y、ABS_RX/RY），按 `EVIOCGABS` 读到的范围（本机 -1800..1800，中点 0）线性缩放到 int16，并在 `input_state()` 里按 `RETRO_DEVICE_ANALOG` + `INDEX_ANALOG_LEFT/RIGHT` + `ID_ANALOG_X/Y` 返回 | 日志确认 `raw=1800 → 32767`、`raw=0 → 0`；**用户确认摇杆可用** | `frontend/z4run.c` | 顺带确认手柄设备为 `event3 = retrogame_joypad` |
| 2026-11-29 23:40 | 修复 | hw 截图上下镜像（调试工具） | 确认设备显示正确、但 `Z4RUN_SHOT` 硬件截图上下颠倒（mkxp 因 FBO 内容本身翻过而未暴露）。曾尝试负高度 BMP，PIL 处理不一致，最终恢复原实现 | 以屏幕为准 | `frontend/z4run.c` | 仅影响调试截图，不影响游玩 |

| 2026-11-30 00:20 | 进展 | **DC（flycast）首次启动** | 修了三处：1) flycast 依赖 `libgomp.so.1`（在 `/apps/libs/sdl2extra`），`launch.sh` 未设 `LD_LIBRARY_PATH` → 前端路径必然失败；已加 `LD_LIBRARY_PATH=/apps/libs/sdl2extra:/apps/libs/rocknix`。2) flycast 的 BIOS 要放 **`BIOS/dc/` 子目录**（`dc_boot.bin` 2MB + `dc_flash.bin` 128KB），放根目录不认。3) 无 BIOS 时会用 reios 卡在 `REIOS: Booting up / SYS_MISC 1` 死循环 | 有 BIOS 后能进游戏；但**画面约 1 秒闪一次**，且 CDI 的 `Game ID` 读成 `T0000`（疑似镜像问题） | `launch.sh`、`conf/dc.conf`（EXTRACT=zipcard） | 待办：①闪屏排查（怀疑核心在多个 FBO 间交替渲染 / video_refresh 不逐帧）②建议换 GDI/CHD 版游戏 |
| 2026-11-30 00:20 | **进展** | **SS（土星）跑通** | 四个核心对比：`yabasanshiro`/`kronos` 需 `libGL.so.1`（上游包，不可用）；`mednafen_saturn` 需 BIOS 但精度最高；`yabause` 可 HLE 无需 BIOS。补上 BIOS（`sega_101.bin`=日版 v1.01 MD5 `85ec9ca4…`、`mpr-17933.bin`=美欧、`saturn_bios.bin`=通用）后 **mednafen_saturn 33.6fps / yabause 32.5fps**，出现在正版 SEGA 授权画面 | SS 定为 `CORE=mednafen_saturn`，炸弹人可玩 | `conf/ss.conf` + 4 个核心 | BIOS 命名规律：日=`sega_101.bin`、美欧=`mpr-17933.bin`、yabause 另有通用名 `saturn_bios.bin` |

| 2026-11-30 00:55 | 功能 | 前端支持"光盘目录=一个游戏" | DC 的 GDI 需要同目录 track 文件，摊平放会互相覆盖。新增规则：目录内若含 `.gdi/.cue/.chd/.cdi/.ccd/.mds`，整个目录算一个游戏，**名字和封面都用目录名**（`ROM/dc/鸦-Karous/` → 卡片「鸦-Karous」+ `media/鸦-Karous.png`）。同时扩展名白名单补 `.cdi/.gdi/.ccd/.mds/.mdf`，封面扩展名大小写通吃 | 卡上「鸦-Karous」卡片+封面正常显示；库共 29 个游戏 | `z4os-shell.c` | 顺手修了 DC 游戏因 `.CDI` 不在白名单而不显示的问题 |

| 2026-11-30 00:55 | **解决** | **DC 崩溃/闪烁** | **上游 2026-11-26 版 flycast 有回归 bug**：GDI 版游戏启动即 `[COMMON] SIGSEGV @ (nil)`。改用 eMMC（ROCKNIX 2025-05 版）的 `flycast_libretro.so` 后：`Game ID=T47803M` 正常、**50.8~51.9fps、零崩溃**（跑《鸦-Karous》GDI）。新版备份为 `/apps/cores/flycast_2026.bak`。另：`flycast2021_libretro.so`（eMMC 里的另一变体）也能跑 57fps 但不加载 BIOS | DC 可用（老版核心） | `/apps/cores/flycast_libretro.so` | 教训：buildbot nightly 是滚动更新的，新≠好；遇到核心崩溃先试 ROCKNIX 兜底里的旧版 |

| 2026-11-30 00:46 | **修复** | **DC 无按键/提示未连接记忆卡** | 根因：`frontend/z4run` 从未调用 `retro_set_controller_port_device()`，等于没告诉核心"手柄已插上"。flycast 因此不初始化 Maple 总线 → **不查询任何输入**（探测日志 `[in]` 一条都没有）→ 按键全无、且手柄上的 VMU 记忆卡也不存在。修复：注册输入后调用 `retro_set_controller_port_device(0, JOYPAD)` + 其余 port 设 NONE | 探测日志出现 `[in] port0 dev1 idx0 id0..11`（22 条查询），**用户确认输入 OK** | `frontend/z4run.c` | 通用坑：很多核心（尤其带总线/外设模拟的）依赖这个调用；以后"按键全无"先查这里 |
| 2026-11-30 00:46 | 修复 | 光盘描述文件被当成空文件跳过 | `add_game()` 有"跳过 4096 字节以下文件"规则，而 `.gdi` 只有 87 字节 → 鸦-Karous 不显示。改为光盘描述文件（.gdi/.cue/.ccd/.mds）豁免大小检查（`add_game_ex(..., check_size=0)`） | 库从 29 → **30 个游戏**，鸦-Karous 卡片出现 | `z4os-shell.c` | — |
| 2026-11-30 00:46 | 记录 | 退出游戏方式 | 退出靠 `z4watch` 监听 **SELECT(314)+START(315) 同时按下** → SIGTERM。手柄位图确认支持 314。用户实测只按了 START 所以没退出 | — | `z4watch.c` | **这是有意设计**：`SELECT+START` 等价于「返回键」，因为部分机器没有 M/HOME/返回键。不是 bug，不要改成长按 START |

| 2026-11-30 00:55 | **完成** | **GB 可用** | 之前那个《口袋妖怪-红(汉化版)》在 gambatte 和 mgba 下都是纯白屏（25 秒后仍只有 2 种颜色），确认是 **ROM 本身的问题**（POKEMON RED 头正常、MBC1+RAM+BATTERY、非 CGB，但跑不起来）。用户换成新的宝可梦红 ROM 后：**能进游戏、画面与操作正常** | GB 机种可用 | 卡上 `ROM/gb/` | 结论：GB 管线一直没问题（GBC 早就证明），纯粹是坏 ROM |

| 2026-11-30 01:00 | **里程碑** | **16 个机种全部可用** | GBA / SFC / MD / FC / GB / GBC / PS1 / N64 / DC / SS / 街机 / NDS / PSP / RPGMK / ONS / Flash 全部通过实机验证。此前记录的"FC 有点问题"是用户笔误 | 🎉 机种全部就绪 | — | 后续转入优化与打磨（过渡图、PS1 硬件渲染、DuckStation 等） |

| 2026-11-30 00:53 | 新增（待测） | **KRKR 机种接入（KiriKiri2）** | eMMC 里早有现成 arm64 版 **KrKr2-Next**（`/usr/config/krkr2/krkr2_sdl2`，12.8MB，vcpkg arm64-rocknix 构建），不用自编。做法：二进制 + `krkr2.gptk` 装到 `/apps/emulators/krkr2/`，把它 DT_NEEDED 里系统缺的 **14 个库**从 eMMC 收进 `krkr2/lib/`（自包含，不污染 `/apps/libs`，共 34.7MB）。新增 `run_krkr.sh`（LD_LIBRARY_PATH + SDL_VIDEODRIVER=kmsdrm + gptokeyb + z4watch）、`conf/krkr.conf`（KIND=exec, NEEDS=kms）、前端加 **KRKR 机种**（SYS/ROMSYS/SYSC）与识别规则（`data.xp3` / `*.xp3` / `startup.tjs`），卡上建 `ROM/krkr/` | 前端机种表出现 KRKR，库扫描正常（30 games） | `run_krkr.sh`、`conf/krkr.conf`、`z4os-shell.c`、`/apps/emulators/krkr2/` | **待测**：还没有 KRKR 游戏，明天放一个进 `ROM/krkr/<游戏>/` 验证画面/字体/键鼠映射 |

| 2026-11-30 18:30 | **完成** | **过渡画面换成正式图**（原待办） | `z4splash` 升级：支持 PNG/JPEG（复用 `vendor/stb_image.h`），按比例居中最近邻缩放绘制，加载失败退回"纯色+紫线"兜底；新增 `Z4OS_SPLASH_OUT=<raw>` 测试模式（PC 上可用 qemu 验证缩放/像素序，无需设备）。默认图 `splash.png`（1024x768，**纯黑底** + 右下角「少女祈祷中」+ 下一行错开的斜体衬线 `Now Loading...` + 淡蓝花簇，参照用户给的参考图）。`launch.sh` 改为 `${Z4OS_SPLASH:-/apps/emulators/splash.png}`，用户可直接换图 | qemu 验证：1024x768 与 480x270 两种输入均正确缩放居中；fb 输出 3145728 字节、BGRX 像素序正确、观感确认 | `frontend/z4splash.c`、`frontend/splash.png`、`launch.sh` | 13KB 默认图；换图只需替换 `/apps/emulators/splash.png` |

| 2026-11-30 19:45 | **修复** | **过渡时偶尔闪出命令行** | 两个根因都在前端侧：① VT 一直是**文本模式**（从没设 `KD_GRAPHICS`）→ DRM master 一释放，fbcon 就把 VT 里的文字重画到屏幕，覆盖过渡帧；② 前端 `_exit(200)` 前没铺过渡帧，`launch.sh` 执行前有空档。修复：启动时 `ioctl(tty, KDSETMODE, KD_GRAPHICS)`（常驻图形模式，调试走 SSH/串口 ttyFIQ0）；退出前先跑 `z4splash` 铺帧；`launch.sh` 里已有的那次保留作兜底（三重保险） | 实验验证：停前端 → 铺帧 → 往 `/dev/tty1` 写文字 → fb 内容**不再被覆盖**（主色仍是过渡图的黑/花/白） | `z4os-shell.c` | 副作用：屏上不再有文字控制台（可接受，调试用 SSH/串口） |

| 2026-11-30 19:55 | **修复** | **首页「最近游玩」是假的** | 之前 `home_row("最近游玩", y, 0)` 只是把 `games[]` 前 5 个画出来，**没有任何记录逻辑**（`session.json` 只存光标位置）。实现：新增 `/data/config/recent.txt`（每行一个 ROM 路径，最多 12 条）；启动游戏时 `recent_push(g->rom)` 去重+插最前+截断；首页按该文件顺序映射回 `games[]`（找不到的跳过，空则显示占位文案） | 日志验证：预置 2 条真实路径 → `最近游玩 2 个（recent.txt 2 条）`；映射正确 | `z4os-shell.c` | 路径匹配用 `g->rom` 全路径，卡上游戏被删/改名会自动从最近列表消失 |

| 2026-11-30 20:05 | **优化** | **DC（斑鸠）帧率 39.5 → 54.5fps** | 先给 z4run 加了"核心选项全量转储"（`Z4RUN_TRACE` 下打印 `SET_CORE_OPTIONS_V2_INTL` 的 key/默认值/合法值），确认 flycast 走 ENV 68 注册。然后做 5 组对照实验（每组 40s）：基线 39.5 / alpha=per-strip 47.6 / **+oit_layers=16 → 54.5** / +关 mipmap+aniso 47.6（噪声）/ +降分辨率 320x240 45.5（无效，说明瓶颈在 CPU/SH4 不在 GPU）。最终写入 `dc.conf`：`alpha_sorting=per-strip (fast, least accurate)` + `oit_layers=16`，分辨率保持 640x480 | `[opt-ovr]` 日志确认两项生效；实测 47.5~54.5fps | `conf/dc.conf`、`frontend/z4run.c`（选项转储） | 换图/换核心后可用 `Z4RUN_TRACE=1` 复查选项是否仍生效 |

| 2026-11-30 21:10 | **新增（部署中）** | **WII/GC 与 PS2 两个机种接入** | ①**WII/GC**：用 eMMC/ROCKNIX 的 `dolphin-emu-nogui`（8.2MB aarch64）+ 它自带的 `Dolphin.ini`/`GFX.ini`（含中文 wiitdb），依赖 19 个库从 eMMC 收进 `wii/lib`；启动方式 `-p fbdev -v Vulkan -e <game>`（`-p fbdev` 直画 fb0，不需要合成器）→ `conf/wii.conf` NEEDS=kms。②**PS2**：ARMSX2 2.9.7 arm64 AppImage（PCSX2 的 ARM64 JIT 分支，自带 Qt 6.11.2），解包到 `/apps/emulators/ps2/squashfs-root`，补 libGLX/libOpenGL/libGLdispatch/libgmp/libgpg-error 等依赖；**界面走原生 Wayland（cage）可正常显示**（Xwayland+xcb 也可但多一层拷贝）；界面用 gptokeyb（`ui.gptk`：摇杆=鼠标、A=左键、B=右键、Y=Esc、START=Enter），**游戏模式不开 gptokeyb**（避免与 PCSX2 的 SDL 手柄输入重复）。③前端加 **WII、PS2** 两个机种 + `.rvz/.wbfs/.gcm/.dol/.elf` 扩展名；卡上建 `ROM/wii`、`ROM/ps2` | ARMSX2 界面在设备上正常显示并可操作；Dolphin 依赖/版本验证通过；前端 19 个机种 | `run_dolphin.sh`、`run_ps2.sh`、`conf/wii.conf`、`conf/ps2.conf`、`z4os-shell.c`、`/apps/emulators/wii/`、`/apps/emulators/ps2/` | 两个机种都**还没有实机跑游戏**；PS2 的 `Renderer` 仍是 -1（未选后端），等用户放 ISO 后验证 |
| 2026-11-30 21:10 | 记录 | PS2 BIOS 与字体 | BIOS 放到 `/media/roms/BIOS/ps2/`（scph10000 日 / scph39001 美 / scph30004 欧 / scph70004 欧V12，各 4MB）；ARMSX2 的 OSD/大屏模式需要 `NotoSansSC-Regular.ttf`（PCSX2 不自带 CJK 字体，缺了会弹联网下载），已放到 `/data/ps2-home/.local/share/ARMSX2/resources/fonts/`，并把包内 `resources/`（含 Roboto 字体、shader、GameIndex）整体复制到用户资源目录 | 字体弹窗消失 | — | 该 17.7MB 字体来自 Google Fonts 的 NotoSansSC 可变字体 |

| 2026-11-30 22:20 | **里程碑** | **PS2 打通（ARMSX2）** | 合金弹头5 实机跑通：**50~56fps、速度 ~90%、手柄可操作**。关键结论：①**必须用 `Renderer = 12`（OpenGL/GLES 3.2）**，`Renderer = 3`（Vulkan）在 `Opening GS...` 阶段直接 SIGSEGV（Mali v29 缺扩展）；②BIOS 放 `/media/roms/BIOS/ps2/`（scph10000/39001/30004/70004）自动识别；③`[Pad1]` 默认全是 `Keyboard/*`，必须手写 `SDL-0/*` 绑定才能用手柄（`Up/Down/Left/Right`=十字键、`Cross/FaceSouth`、`Circle/FaceEast`、`Triangle/FaceNorth`、`Square/FaceWest`、`LUp~RRight`=双摇杆）；④界面 Qt 在 1024×768 下偏大，映射对话框会被截断 → `QT_SCALE_FACTOR=0.8`；⑤自动映射会被 gptokeyb 的虚拟键盘污染（绑成 `Keyboard/*`），要手动绑或写 ini | PerfLog: 56.3fps / EE 67% / GS 38%；RSS 578MB；温度 54.8°C | `run_ps2.sh`、`conf/ps2.conf`、`/apps/emulators/ps2/`、`/data/ps2-home/.config/ARMSX2/inis/PCSX2.ini` | malisx2 驱动包已装（`v1.r44p1`），Vulkan 备用；OSD 字体 NotoSansSC 已补但 emulog 仍报 `Failed to load custom OSD font`（小问题） |
| 2026-11-30 22:20 | 修复 | 启动器自杀 bug | `run_ps2.sh` 曾被一条 `cat 文件 > 同一文件` 的命令清空成 0 字节并部署，导致前端点游戏后 1 秒 `rc=0` 闪退（零输出）；另外 `kill -TERM "${GPTO_PID:-0}"` 在 gptokeyb 未启动时会杀整个进程组（`kill 0`）—— 两处都已修（脚本重写 + `[ -n "$GPTO_PID" ]` 守卫） | 前端/命令行启动均正常 | `run_ps2.sh`、`run_dolphin.sh` | 教训：**永远不要 `cat a > a`**；shell 脚本必须有内容校验（这次靠 `RUN_RC=0` 且零输出才发现） |

| 2026-11-30 22:35 | **待系统侧处理** | **Vulkan 版本不一致（疑似系统级问题）** | 现象：PCSX2/ARMSX2 只要走 Vulkan 就崩（详见下方"Vulkan 崩溃记录"）。实测版本：**Vulkan loader = 1.3.262**；系统 Mali 驱动 `libMaliVulkan.so.1` 的 ICD json 声明 `api_version 1.3.0`、`vulkaninfo` 报设备 `apiVersion 1.3.303` / `driverInfo v1.g29p1`；malisx2 报 `1.1.368`。**系统侧判断：我们的系统 Vulkan 一直是 1.1，却配了 1.3 的 loader → 版本不匹配，应用按 1.3 请求特性时驱动侧不满足，表现就是初始化即 SIGSEGV。** 已把数据交给系统侧排查（是否降 loader / 换匹配的 ICD / 更新 Mali 用户态） | 已记录，待系统侧结论 | 见下节 | 我们的应对：PS2 走 **OpenGL (GLES 3.2)**，实测 56fps 稳定；Vulkan 路径暂时封存 |

### Vulkan 崩溃记录（2026-11-30，供系统侧参考）

**PS2（ARMSX2 2.9.7，PCSX2 ARM64 分支）**

| 驱动 | 现象 |
|---|---|
| 系统 Mali（`libMaliVulkan.so.1`，报 1.3.303 / `g29p1`） | `Opening GS...` 后 `Host fault: SIGSEGV (SEGV_MAPERR) at 0x0`，thread "GS" |
| malisx2 0.6.1（报 1.1.368 / `r44p1`） | 先打印 `Mali r44p1: disabling attachment-feedback-loop blend path (DEVICE_LOST workaround)`，随后 `SIGSEGV at 0x00747265706f7250`（该地址字节为 `"Propert\0"`，即把字符串当指针解引用） |

**版本实测命令与输出**

```sh
vulkaninfo --summary | grep -E "apiVersion|driverInfo"
# 系统：apiVersion = 1.3.303  driverInfo = v1.g29p1-12eac0...
# malisx2：VK_ICD_FILENAMES=<malisx2_icd.json> vulkaninfo --summary
#          apiVersion = 1.1.368

ls /usr/lib/libvulkan.so.1.*   # libvulkan.so.1.3.262 （loader 1.3）
cat /usr/share/vulkan/icd.d/mali.json
# {"ICD":{"library_path":"/usr/lib/libMaliVulkan.so.1","api_version":"1.3.0"}}
```

**系统侧初步结论**：系统 Vulkan 实际能力是 **1.1**，但 loader 是 **1.3**，版本不匹配；应用通过 loader 拿到的能力信息不可靠 → Vulkan 初始化期崩溃。

**已采取的措施**：
- `run_ps2.sh` 默认 `Renderer = 12`（OpenGL/GLES 3.2），实测 56fps，手柄正常
- 默认**不**劫持 `VK_ICD_FILENAMES`（用系统驱动）；需要 malisx2 时设 `Z4OS_PS2_VK=malisx2`
- malisx2 驱动包保留在 `/apps/emulators/ps2/malisx2/`（可随时切换）

**等系统侧修好后要复测**：PS2 的 Vulkan 后端（GG/更多游戏可能受益）、Dolphin 的 Vulkan 后端、其他 Vulkan 应用。

| 2026-11-30 22:45 | 记录 | **Vulkan 能力矩阵（系统侧核实）** | 系统侧实测：驱动自称 1.3.303，核心 1.3 命令（`vkCmdPipelineBarrier2`/`vkCmdSetCullMode`）真实可用、1.2 的 `timelineSemaphore`/`bufferDeviceAddress` 可用，但 **`VK_EXT_descriptor_indexing` 与 `VK_EXT_push_descriptor` 缺失**（`descriptorIndexing=false`）；`platform.json` 的 1.3 是硬编码推断。据此归因：**Ruffle / PPSSPP / Dolphin 只需 1.0~1.1 基础 → 正常；PCSX2/ARMSX2 需要 bindless → 必崩** | 解释了此前多起"Vulkan 莫名崩溃" | 见接续点"Vulkan 能力矩阵" | 选后端原则：默认 GLES；上 Vulkan 前先查程序是否引用 descriptor_indexing |

---

## 系统侧回执（2026-11-30 23:10）—— Vulkan 崩溃根因已定位

### 1. 版本疑问：1.3 是哪来的

厂商 blob **自己上报**的：`VkPhysicalDeviceProperties.apiVersion = 1.3.303`，
`driverVersion 29.1.0`，`driverInfo v1.g29p1-12eac0`。
我们 `platform.json` 之前只是把"有 loader + ICD"硬编码成 `"vulkan":"1.3"` —— 这点已修正。

### 2. 实测这个 1.3 有多"真"

| 项 | 结果 |
|---|---|
| 1.3 命令（`vkCmdPipelineBarrier2` / `vkCmdSetCullMode` / 提交） | ✅ **真实现**，实调不崩 |
| `synchronization2` / `dynamicRendering` | ✅ 报告支持 |
| `VK_KHR_push_descriptor` | ❌ **缺** |
| `VK_EXT_descriptor_indexing` | ❌ **缺** |

所以不是"假 1.3"，是**不完整的 1.3**。

### 3. PCSX2/ARMSX2 崩溃的根因（已复现，抓到现场）

在 cage 里跑 `Renderer = 3`（Vulkan），emulog 关键片段：

```
[1.9457] Opening GS...
[1.9707] Using Vulkan GPU 'Mali-G52' for automatic renderer check.
[2.0432] VK: Using non-push-descriptor texture binding fallback.   ← 走它自己的 fallback
Host fault: SIGSEGV (SEGV_MAPERR) at 0x0   thread "GS"
  pc 0x0        ← 调用了 NULL 函数指针
  lr armsx2-qt+0x9420dc
```

**结论：不是 loader 版本不匹配，也不是驱动主动崩** —— 是 ARMSX2 自己加的
"非 push-descriptor fallback" 路径里调用了一个 NULL 的函数指针。

补充：上游 PCSX2 现在**硬性要求 `VK_KHR_push_descriptor`**（社区帖原文：
*"The Vulkan renderer now requires VK_KHR_push_descriptor, which your driver doesn't support"*）。
ARMSX2 为兼容老驱动加了 fallback，但该 fallback 在"上报 1.3、却缺 push descriptor"的驱动上走不通。

### 4. 为什么 PPSSPP 的 Vulkan 正常

PPSSPP 的 Vulkan 后端只用基础 1.0/1.1 路径，不碰 push descriptor / descriptor indexing / 1.3 命令
→ 在"不完整 1.3"上照样跑。这也印证了根因判断。

### 5. 系统侧已做的改动

`platform.json` 的 `gpu` 现在报告实测能力（新增 `z4os-vkcheck`）：

```json
"gpu": { "gles": "3.2", "vulkan": "1.3", "vulkan_safe": "1.1",
         "vulkan_push_descriptor": false, "vulkan_descriptor_indexing": false }
```

**前端可据此自动选后端**：`vulkan_push_descriptor == false` 时，对需要 push descriptor 的应用
（PCSX2 系、Dolphin Vulkan）直接选 GLES，不用再手工试错。

```sh
z4os-vkcheck          # 人类可读
z4os-vkcheck --json   # 一行 JSON
```

### 6. 建议

- **PS2 保持 `Renderer = 12`（GLES）**，56fps 已很稳
- ARMSX2 的 Vulkan 要能用，需要它自己修 fallback 的 NULL 调用（把上面日志给作者即可：
  `pc=0`、`lr=armsx2-qt+0x9420dc`、"non-push-descriptor texture binding fallback"）
- **Dolphin 的 Vulkan 后端**大概率同样受 push descriptor / descriptor indexing 影响，先测 GLES
- 系统侧无法靠"降 loader"修复：loader 1.3 配 1.1 ICD 是合法组合，问题在 blob 的能力上报

| 2026-11-30 23:25 | **决策记录** | **Vulkan 驱动路线变更（系统侧 + 用户确认）** | 系统侧确认：当前 **G29 驱动的 Vulkan 1.3 受 Bifrost 架构限制无法补全**（缺 `descriptor_indexing`/`push_descriptor` 等 bindless 能力）。下游主要靠它支撑 **PPSSPP / flycast** 这类只需 1.0~1.1 特性的模拟器（性能/兼容性收益明显）。因此改为**第二条路线**：**系统层驱动 + 用户态按软件切换** —— 拉正经的**瑞芯微官方 G24 驱动**，之后在用户态根据运行的程序选择用哪套驱动，避免"软件看到 1.3 loader 就调用缺失能力"导致崩溃 | 决策已定，等待系统侧拉驱动/交付切换机制 | 见接续点"驱动路线" | **我们这边相关工作暂缓**：PS2/ARMSX2 继续用 OpenGL(GLES)；等切换机制到位后，为每个机种/模拟器指定驱动（PPSSPP、flycast 走 G29 Vulkan，PCSX2 需要 bindless 大概率仍走 GLES） |

| 2026-11-30 23:35 | 实验结论 | **malisx2 的 Vulkan 也崩：不是"声明不符"而是驱动本身** | 验证方法：把 malisx2 的 `malisx2_icd.json` 里 `api_version` 从 `1.3.0` 改成 **`1.1.0`**（如实声明），再让 PCSX2 走 Vulkan。结果：**仍然 SIGSEGV，且地址一致** `0x00747265706f7250`（字节为 `"Propert\0"`，几乎确定是 PCSX2 把 `VkPhysicalDeviceProperties` 里的字符串字段当指针读）。说明崩溃**不是** ICD 声明与实际版本不符导致，而是 **PCSX2 与 Mali 驱动的 `vkGetPhysicalDeviceProperties*` 交互 bug**。另：malisx2 自己会打印 `Mali r44p1: disabling attachment-feedback-loop blend path (DEVICE_LOST workaround)`，它是在打补丁的 blob 包装，不是独立实现 | 关键认知：**malisx2 换的只是 ICD/驱动，loader 仍是我们的 1.3.262**；"用 malisx2 就绕开 1.3 loader"的假设不成立 | `malisx2_icd.json`（已恢复原样）、`PCSX2.ini`（已恢复 Renderer=12） | **结论：PS2 走 GLES；真正解法是系统侧拉瑞芯微官方 G24（完整 Vulkan 1.1）** |

---

## 系统侧更新（2026-12-01 00:05）—— GPU 驱动多版本切换

### 背景
AURKNIX 只随系统带一个 `g29p1`，他们应用少所以没事；我们应用多，
单一 blob 会遇到兼容问题（这就是 Vulkan 崩溃之外的另一类隐患）。

### 已实现（未部署，等设备空闲）

- 系统里并存 **`g29p1`（默认）+ `g24p0`（G52 官方标准版）** 两套用户态 blob
- 新增 `z4os-gpu` 命令：`list` / `current` / `default <ver>` / `run <ver> -- cmd` / `env <ver>`
- **按应用选择**：`launch.json` 加 `"gpu": "g24p0"` 即可，supervisor 自动应用（子 shell 隔离）
- 全局默认：`/data/config/gpu.default`
- `platform.json` 新增 `gpu.blobs` / `gpu.default`

### 前端可以怎么用

| 场景 | 做法 |
|---|---|
| 某个模拟器在默认驱动下异常 | `conf/<机种>.conf` 或 `launch.json` 指定 `gpu: g24p0` 试一次 |
| 想全局退回标准版 | `z4os-gpu default g24p0` |
| 单次验证 | `z4os-gpu run g24p0 -- <模拟器命令>` |

### 待办
- 部署后实测 `g24p0` 的 GLES / Vulkan 表现（`z4os-gpu list` 会直接打印各版本 Vulkan 能力）
- 再决定各机种的默认驱动（PPSSPP/flycast 是否继续用 g29p1）

---

## 系统侧变更（2026-12-01 00:20）—— 默认 GPU 驱动改为 g24p0

### 变更内容

| | 之前 | 现在 |
|---|---|---|
| 系统默认用户态驱动 | `g29p1`（含 Vulkan） | **`g24p0`（RK 官方标准版，GLES-only）** |
| `g29p1` | 唯一 | 仍然存在，供需要 Vulkan 的应用按需选择 |

原因：g24p0 是 G52 的官方标准构建，GLES 兼容性最好（`rk_so_ver 10`）；
g29p1 是 RK 回移的 Vulkan 增强版，适合 Vulkan 应用但兼容面窄。
我们应用比 AURKNIX 多，所以默认用稳的那个、Vulkan 按需启用。

**实测（设备上，两版都跑通 `sdlglstep`）**

```
g29p1 → OpenGL ES 3.2 v1.g29p1-12eac0   （有 Vulkan：上报 1.3.303）
g24p0 → OpenGL ES 3.2 v1.g24p0-00eac0   （无 Vulkan：blob 里没有 ICD 入口）
```

### ⚠️ 重要：默认驱动没有 Vulkan

默认是 g24p0，所以**任何 Vulkan 应用如果不显式指定，会在 `vkCreateInstance` 失败**。

`platform.json` 现在会如实反映：

```json
"gpu": { "gles": "3.2", "vulkan": "none", "vulkan_safe": "none",
         "blobs": ["g24p0", "g29p1"], "default": "g24p0" }
```

（当默认 blob 有 Vulkan 时，vulkan 字段才会是版本号。）

### 怎么给单个应用启用 g29p1（Vulkan）

`launch.json` 里加一个 `gpu` 字段即可，supervisor 会自动设置环境（子 shell 隔离）：

```json
{ "id": "ppsspp-0001", "system": "psp", "rom": "...", "needs": "kms", "gpu": "g29p1" }
```

前端侧做法建议：在 `conf/<机种>.conf` 里加一行 `GPU=g29p1`，
`need_of_sys()` 写 launch.json 时一并写入 `"gpu"`（和已有的 `NEEDS=` 同样的机制）。

**建议标记 g29p1 的机种**（用到 Vulkan 的）：
- `psp`（PPSSPP Vulkan 后端实测正常）
- `wii/gc`（Dolphin，如用 Vulkan 后端）
- `dc`（flycast，如开 Vulkan）
- 其它默认 g24p0 即可（GLES 路线）

注意：PS2/ARMSX2 的 Vulkan 即使在 g29p1 下也会崩（缺 push_descriptor，应用侧 bug），保持 GLES。

### 全局默认（一般不用改）

```sh
z4os-gpu list          # 看两个版本 + 各自 Vulkan 能力
z4os-gpu current       # 当前全局默认（现在是 g24p0）
z4os-gpu default g29p1 # 全局切回 Vulkan 版（写 /data/config/gpu.default）
z4os-gpu run g29p1 -- <命令>   # 单次验证
```

### 一句话总结

**默认 g24p0（稳），需要 Vulkan 的应用在 `launch.json` 里写 `"gpu": "g29p1"`。**

---

## 系统侧回执（2026-12-01 01:15）—— Vulkan 1.1 降级层已实现并实测

### 1. 按你的《实现要点》实现情况

| 要求 | 实现 |
|---|---|
| ① `vkGetPhysicalDeviceProperties` → apiVersion 1.1 | ✅ |
| ② `vkGetPhysicalDeviceProperties2` → 同上 + pNext 链清理 | ✅ 1.2/1.3 属性结构清零（保留 sType/pNext） |
| ③ `vkEnumerateDeviceExtensionProperties` 过滤扩展 | ✅ 默认隐藏 13 个（descriptor_indexing / push_descriptor / dynamic_rendering / synchronization2 / copy_commands2 / maintenance4 / descriptor_buffer / AFBC 等），`VK_WRAPPER_HIDE` 可替换、`VK_WRAPPER_HIDE_ADD` 可追加 |
| ④ Features/Features2 清零 1.2/1.3 | ✅ |
| ⑤ 1.2/1.3 核心命令返回 NULL | ✅ **由 loader 自动完成**（设备报 1.1 后 `vkCmdBeginRendering` 本就返回 NULL，实测过），无需 wrapper 干预 |
| ⑥ `vkEnumerateInstanceVersion` 改不了 | ⚠️ 已确认（loader 侧 1.3.262 不变） |
| ⑦ gIPA / gdPA 一致 | ✅ gdPA 转发真实 ICD |

### 2. 实测结果（设备上）

```sh
z4os-gpu run g29p1-11 -- z4os-vkcheck
apiVersion = 1.1.0   sync2 = false   dynamic_rendering = false
扩展过滤：VK_EXT_descriptor_indexing / VK_KHR_push_descriptor / VK_KHR_synchronization2 均查不到
```

wrapper 本身工作正常，Vulkan 基础功能（instance/device/enumerate）不受影响。

### 3. ⚠️ 但 ARMSX2 仍然崩，位置完全一样

```
[3.5590] Opening GS...
[3.6982] VK: Using non-push-descriptor texture binding fallback.
Host fault: SIGSEGV (SEGV_MAPERR) at 0x0
  thread "GS"   pc 0x0   lr armsx2-qt+0x9420dc
```

**结论：ARMSX2 的崩溃与"看到 1.3"无关。**
它判断的是 **`VK_KHR_push_descriptor` 扩展是否存在**（即使我们报 1.1、也把该扩展藏掉，它照样走
"non-push-descriptor fallback"），而**它自己这个 fallback 路径里调了 NULL 函数指针**。

也就是说：你文档 §5 里"wrapper 能让 PCSX2 不再崩（干净失败）"这个预期**不成立** ——
它不是在版本判断上出错，而是 fallback 实现有 bug。

### 4. 现在的可选方案

| 方案 | 说明 | 代价 |
|---|---|---|
| A. 给 ARMSX2 作者报 bug | 我们有精确证据：pc=0、lr=+0x9420dc、日志行"non-push-descriptor texture binding fallback" | 0（等上游） |
| B. 写 push_descriptor 仿真层 | 拦截 `vkCmdPushDescriptorSetKHR` → 分配描述符集 + `vkUpdateDescriptorSets` + `vkCmdBindDescriptorSets`，让 ARMSX2 走**正常路径**（不触发 fallback） | 大（~500 行 + 调试），但技术上可行 |
| C. PS2 保持 GLES | 现状，56fps 稳定 | 0 |

### 5. 降级层保留价值

即使救不了 ARMSX2，`g29p1-11` 仍值得保留：
- 对"看到 1.3 就启用半实现路径"的应用，能避免踩到未完成的 1.2/1.3 功能
- 前端可按机种选择：`"gpu": "g29p1-11"`

用法：`launch.json` 写 `"gpu": "g29p1-11"`（supervisor 会自动设 `VK_ICD_FILENAMES`）。

| 2026-12-01 01:15 | **实测修正** | **包装层无法救 PCSX2（预期已修正）** | 系统侧交付"真降级 1.1 + 隐藏扩展"的 ICD 包装层后实测：ARMSX2 仍然崩，且 **pc 0x0 / lr `armsx2-qt+0x9420dc` 与不使用包装层时完全相同**；日志为 `VK: Using non-push-descriptor texture binding fallback`。反汇编定位到 `GSDeviceVK::ProcessDeviceExtensions` 内 `blr x25`（全局函数指针为 0）。**结论：崩溃与"看到 1.3"无关，是 PCSX2 自身 fallback 实现的 bug，包装层对此无效**。| 明确 PS2 只能走 OpenGL(GLES)，56fps | `Vulkan-ICD降级包装层-实现要点.md`（已修正 §4/§5） | 包装层对其他"版本敏感"的程序仍有价值；要追这个 NULL 指针可用 `VK_LOADER_DEBUG=all` 或 LD_PRELOAD 钩 `vkGetDeviceProcAddr` |

---

## 📄 系统侧变更文档（2026-12-01 01:50）

GPU 驱动多版本 + Vulkan 现状，已单独整理成文档，请前端读一下：

**`其他工作区/Z4OS-系统侧变更-20261201-GPU驱动多版本.md`**

要点：
- 默认档改为 `g24p0`（GLES 3.2，无 Vulkan）；`g29p1`（有 Vulkan）、`g29p1-11`（上报降级到 1.1）按需选
- 每应用用 `launch.json` 的 `"gpu"` 字段（建议 `conf/<sys>.conf` 加 `GPU=g29p1`）
- 显示栈（kms/wayland/weston）完全不受影响，只有 Vulkan 受影响
- `platform.json` 的 `gpu` 新增 `blobs` / `default`；默认档无 Vulkan 时 `vulkan` 为 `"none"`
- ARMSX2 的 Vulkan 崩溃根因：它自己的 fallback 调 NULL 指针（不是版本判断问题），
  `push_descriptor` 仿真层列为下阶段任务

| 2026-12-01 01:50 | **新增** | **前端支持 `GPU=` 按机种切换 Mali 驱动** | 系统侧改为"多版本 GPU 驱动"（默认 g24p0 = GLES-only；g29p1 = 带 Vulkan 1.3；g29p1-11 = 降级 1.1），通过 launch.json 的 `"gpu"` 字段选择。前端实现：新增 `gpu_of_sys()`，照 `NEEDS=` 的模式读 `conf/<sys>.conf` 的 `GPU=` 并写入 launch.json；`psp.conf` 标记 `GPU=g29p1`。**验证通过**：PPSSPP 日志显示 `Vulkan Device created: Mali-G52`、`Device API version 1.3.303`、`arm_release_ver: g29p1`，渲染管线正常编译 | PSP 在 Vulkan 后端下运行 | `z4os-shell.c`（gpu_of_sys）、`conf/psp.conf` | 其他机种暂不标记（Dolphin/flycast 的 Vulkan 待实测） |
| 2026-12-01 01:50 | **修复** | **启动器覆盖 LD_LIBRARY_PATH 导致 GPU 切换失效** | `psp/run.sh` 里是 `export LD_LIBRARY_PATH=/apps/libs/sdl2/lib:/usr/lib:/lib`（**覆盖式**），把 supervisor 注入的驱动目录冲掉 → `GPU=g29p1` 形同虚设，程序仍用默认 g24p0（无 Vulkan）→ PPSSPP 回退 Vulkan 失败闪退（`Could not initialize EGL` + `Failed to create Vulkan instance`）。改成追加式 `"/apps/libs/sdl2/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"`；并扫描全部 22 个 `run.sh`，仅 psp 有此问题（flash/ons 之前也修过） | 切换后 Vulkan 正常 | `/apps/emulators/psp/run.sh`、`fix_gpu_launchers.sh` | **教训：所有 exec 启动器必须用"追加式" LD_LIBRARY_PATH，绝不能前置/覆盖 `/usr/lib`**，否则会破坏按机种切驱动 |

| 2026-12-01 02:13 | 记录 | **"突发掉帧"是诊断命令造成的（观测者效应）** | 现象：Patapon（30fps 满速）偶发掉到 8fps。排查发现时间点与远程诊断重合：对 **7MB+ 的 `/data/logs/game.log` 做全文 `grep -ai`**、叠加 `pidof` 循环与多次 SSH 往返 → 在 exFAT 卡上读全文 + CPU 争抢，正好卡出 100ms 级停顿（=瞬时 8~10fps）。停掉诊断后不再复现。**教训：帧率敏感期禁止做全文 grep / find / sleep 采样循环**；只允许 `tail -c 64k` + 单次批量取数 | 掉帧消失 | — | 与 N64"信号处理器劫持核心陷阱"同类错误：**观测手段改变了被测行为** |
| 2026-12-01 02:13 | 决定 | PSP 暂留 GLES | 切到 Vulkan 后帧数反而降低 + 偶发 8fps（管线编译 40~95ms/条）；已把 `psp.conf` 的 `GPU=g29p1` 注释掉、`ppsspp.ini` 的 `GraphicsBackend` 从 VULKAN 改回 OPENGL(0)。**GLES 跑 Patapon 稳定满速** | 稳定 | `conf/psp.conf`、`ppsspp.ini` | 结论：**Mali 上 Vulkan 不适合 PPSSPP 这类 2D 重绘**；与 PS2 情况正相反，正好说明"按机种选后端"的价值 |

| 2026-12-01 02:13 | **实测** | **PS2 三款游戏验证结果** | 用户在实机跑完三款：①**合金弹头5（CHD，120MB）**：正常，稳定可玩；②**传颂之物（ISO，4.69G）**：正常，**帧数与音乐都稳定**（原本担心的"音频重负载"没问题）；③**勇者斗恶龙Ⅴ天空的新娘（ISO，2.56G）**：**显示完 SQUARE ENIX 的 LOGO 后有概率卡死** —— 按 START 会在进标题/片头动画时卡死；不按 START 则把前置 LOGO 播完后卡死 | 2/3 正常，DQ5 待修 | — | DQ5 卡死点明确（LOGO 之后 → 标题/片头之前），下次按下方清单排查 |

| 2026-12-01 12:15 | **认知修正** | **malisx2 的真实身份与使用条件（重要）** | 从 malisx2 包的 `MANIFEST.json` 看出：它不是"官方 Mali blob 的补丁包"，而是 **基于 Mesa 27.0.0-devel 的独立驱动**，通过 **kbase 内核接口 `/dev/mali0`** 驱动 Mali（G31/G51/G52/G76…），`"platforms": "display,headless"` —— **只支持 `VK_KHR_display` 直连与 headless，没有 wayland/xcb surface**。因此：①在 **Wayland(cage)** 下它**无法呈现**，必须走 **KMS 直连**；②我们此前用 `vulkaninfo --summary` 看到 `driverInfo: v1.r44p1-malisx2` 就认为"malisx2 工作正常"是**误判** —— vulkaninfo 只做设备枚举，**不创建 surface**，从未证明它能呈现画面 | 修正了对 malisx2 的认知；解释了为何"驱动包在也跑不起来" | 见接续点"malisx2 使用条件" | 下一步测试矩阵：①cage+malisx2（预期失败，验证判断）②**KMS 直连 + malisx2 + Qt `vkkhrdisplay` 平台插件**（ARMSX2 AppImage 自带，最可能成功）③确认 malisx2 是否暴露 `VK_KHR_display` |

| 2026-12-01 12:35 | **实测结论** | **malisx2 可用，但 ARMSX2 的 Vulkan 在两种驱动下都崩** | 按用户提示改用 malisx2 自带 `run-with-malisx2.sh` 启动（它会重写 ICD manifest 路径 + unset `VK_ADD_DRIVER_FILES`）。结果：**PPSSPP + malisx2 的 Vulkan 正常跑起来**（日志 `MESA: info: malisx2 ... driverInfo v1.r44p1-malisx2.0.6.1`，用户确认游戏正常）；但 **ARMSX2 仍崩，且崩在 malisx2 内部**：`pc libvulkan_malisx2.so+0x3334d4`，反汇编为 `ldr w26,[x1]; str wzr,[x1]` → **往只读页写**（调用方传了 const 指针当输出参数）。对比系统 blob 的崩法（`pc 0x0`，fallback 调空指针）→ **两种驱动两种崩法，都是 ARMSX2 的 Vulkan 客户端代码不健壮**，不是驱动问题 | 确认 malisx2 可用；PS2 继续 GLES | `check_malisx2.sh`、`malisx2/` | 附带发现：malisx2 的 job-manager 想做更优布局/JIT，但内核拒绝（`refused stride 72`、`refused MEM_JIT_INIT`）→ 退回 stock kbase，性能有损失但正确性 OK |

| 2026-12-01 12:45 | **新增（建议系统侧集成）** | **启用 ZRAM 作为 swap（512MB）** | 排查发现系统**完全没有 swap**（`/proc/swaps` 空），而内核已编入 zram（`CONFIG_ZRAM=y`，默认 `lzo-rle`）、`/dev/zram0` 存在但未配置。已在设备上手动启用：`lzo-rle` + 512MB disksize + `mkswap` + `swapon` + `swappiness=100`。脚本落到 `/apps/frontend/z4os-zram.sh`（幂等、可传 MB 参数）。**踩坑**：busybox 的 `swapon` **不支持 `-p` 优先级**，只能 `swapon <dev>` | `Swap: 512MB` 已生效；`/sys/block/zram0/mm_stat` 可读（本内核无 `mem_used_total`） | `z4os-zram.sh`、`/apps/frontend/z4os-zram.sh` | 建议系统侧做成开机自动（systemd unit 或 init 脚本）；512MB 起步，若压力大再调 1G；`CONFIG_ZSWAP` 未编译（无法用 zswap 替代） |

| 2026-12-01 12:55 | **实测结论** | **malisx2 对 PPSSPP 无性能提升（与 G29P1 持平）** | 严格 A/B（单实例、同一场景：战神 奥林匹斯之链）：G29P1(Vulkan) 与 malisx2(Vulkan，走其 wrapper 启动) **帧率基本无差异**。原因：①malisx2 是**为 ARMSX2 定制调优**的 Mesa 驱动；②它的 job-manager 想用更优布局/JIT 但被我们内核拒绝（`stride 72` / `MEM_JIT_INIT`），退回 stock kbase，性能有损。**结论：PPSSPP 用 G29P1 即可；malisx2 保留作为"需要高级扩展时的备选"**（它是唯一提供 `VK_KHR_push_descriptor` 的驱动） | PSP 定为 G29P1 + Vulkan | `conf/psp.conf`（GPU=g29p1）、`ppsspp.ini`（GraphicsBackend=3） | 更正一次误判：先前"malisx2 不如 G29P1"的对比不成立（那次从**前端**启动，实际跑的是 g24p0 无 Vulkan 的驱动） |

| 2026-12-01 13:25 | **实测结论（重要）** | **ARMSX2 Vulkan 在两种驱动、两种前端上都不成立（含 SDL 专用构建）** | 完整测试矩阵：①Qt 版 + blob Vulkan → 崩（`pc 0x0`，fallback 空指针）；②Qt 版 + malisx2 0.6.1 → 崩（`SEGV_ACCERR` 写只读页 `libvulkan_malisx2.so+0x3334d4`）；③**官方 SDL-handheld 构建（nightly-20261129，无 Qt，静态 SDL，KMSDRM）** + malisx2 0.6.1 → 同样崩；④SDL 版 + malisx2 **0.6.0** → 同样崩（`+0x335084`）；⑤SDL 版 + GLES → `VMManager::Initialize failed (result 1)`（SDL 版缺键盘输入源，另一个 bug）。**根因判断**：崩溃函数模式为 `ldr w26,[x1]; str wzr,[x1]`（把 0 写入 x1），且 `SEGV_ACCERR` 说明目标是**只读页**（.rodata 字符串），配合早前 blob 崩溃地址 `0x00747265706f7250`＝`"Propert"` → **ARMSX2 把字符串指针当"输出参数指针"传给 Vulkan 函数**（疑似 `vkEnumerateInstanceExtensionProperties` 参数错位）。**这是 ARMSX2 自身的调用 bug**，换驱动、换前端、加包装层都救不了 | PS2 唯一可用组合确认：**ARMSX2 Qt 版 + OpenGL(GLES)**，56fps | `/apps/emulators/ps2-sdl/`（310MB，暂留）、`/apps/emulators/ps2/malisx2-0.6.0/` | 待办：①向 ARMSX2 上游报 issue（附我们的崩溃证据）②或试更早 nightly（疑似回归）③`/apps` 剩余 ~499MB，若放弃 SDL 版可删 310MB |

| 2026-12-01 13:35 | **清理** | **清理 /apps 与 /tmp（释放约 1GB）** | ①删除 **ARMSX2 SDL-handheld 构建**（317MB，已证明跑不起来）②删除 malisx2 旧版 0.6.0（14.4MB，保留 0.6.1）③删除 `flycast_2026.bak`（35.8MB，新版崩溃备份）④删除 `kronos`/`yabasanshiro` 核心（12.8MB，需桌面 GL 跑不起来；保留 `yabause` 作土星兜底）⑤删除临时 home（`/data/ps2-sdl-home` 32.6MB、`/data/duck-home` 1.7MB）⑥**清 /tmp 里我们自己的测试日志 681.8MB**（tmpfs=内存！）⑦截断 `game.log` 352MB（PPSSPP debug 日志极啰嗦） | `/apps` 498M→**878M 可用**；`/data` 80%→**26%**；`/tmp` 681M→144K（**可用内存 1734MB**）；核心 19→16 个 | `launch.sh`（轮转阈值 32MB→**8MB**） | 教训：①tmpfs 里的日志等于吃内存 ②PPSSPP 单局能写几百 MB 日志，轮转阈值要小 |

| 2026-12-01 19:45 | **里程碑** | **Ren'Py 机种打通（第 18 个机种）** | 官方 **ARM Linux SDK**（`renpy-8.6.2-sdkarm`，161MB → 精简 94MB）部署到 `/apps/emulators/renpy/`；前端加 **RENPY 机种** + 识别规则（`game/script.rpyc`、`renpy/common/00start.rpy`、`*.rpa`）+ `conf/renpy.conf` + `run_renpy.sh`。**实测通过**：从前端启动 `the_question`（Ren'Py 官方示例游戏），UI 正常显示、操作正常、进程 RSS 335MB。**关键配置**（Ren'Py 默认找桌面 `libGL.so.1`，我们必须改指 GLES）：`SDL_VIDEODRIVER=kmsdrm` + `RENPY_RENDERER=gles2` + `SDL_OPENGL_LIBRARY=/usr/lib/libGLESv2.so.2` + `SDL_EGL_LIBRARY=/usr/lib/libEGL.so.1`。日志里 `Flip failed: no crtc property: active` **只出现一次且无害**（首帧警告，之后正常）。**注意 8.6 是 SDL3**（原子提交），但实测能工作；已备 8.5.3（SDL2）作为后备 | Ren'Py 打通；库 36 个游戏（含 the_question） | `run_renpy.sh`、`conf/renpy.conf`、`z4os-shell.c`、`/apps/emulators/renpy/` | 存档目录 `/media/roms/SAVES/renpy/<游戏名>/`（`--savedir`）；用户暂无真实 Ren'Py 游戏，the_question 可玩但内容短 |

| 2026-12-02 00:20 | **里程碑** | **Wii 打通（第 19 个机种）：输入问题解决 + 性能定性** | **输入**：ROCKNIX 的 nogui 版 Dolphin 依赖它自己的胶水层 —— `gptokeyb -sudokill dolphin-emu-nogui xbox360 &` 创建虚拟手柄 "Microsoft X-Box 360 pad"，Dolphin 通过 **evdev** 读它。照搬后**手柄可用**（之前手写 SDL/evdev 映射全部无效的原因就是缺这一层）。配置用 ROCKNIX 预置 profile：`WiiControllerProfiles/hremote.ini`（横握遥控器）→ `WiimoteNew.ini`，`GamecubeControllerProfiles/GCPadNew.ini.south` → `GCPadNew.ini`。**性能**：OSD 实测 Speed **60~67%**（模拟跑不满）、FPS 简单场景 49、普通 35~40；系统侧采样确认 **cpu3 单核打满 100%** → **CPU 瓶颈**。**malisx2 驱动对 Dolphin 无提升**（49.9/35~40，与系统 Vulkan g29p1 相同）。**GLES 后端不可用**（`Failed to initialize video backend!`），只能 Vulkan。异步着色器（ShaderCompilationMode=1）**反而更慢**（48→18），已回退 | Wii 可玩（CPU 受限，30~50fps 波动） | `run_dolphin.sh`（含 gptokeyb）、`/apps/emulators/wii/bin/{gptokeyb,control-gen}`、`/data/gptokeyb/`、`/data/dolphin-home/.config/dolphin-emu/` | WiiWare 小游戏（水晶防线 R2，34MB）未测，可能跑满速；官方 arm64 AppImage 已下载但设备上传受 Wi-Fi 掉线阻塞（`/apps` 剩 777MB） |

| 2026-12-01 22:20 | **重要结论** | **音频毛刺根因：欠载（不是削波、不是硬件）** | 系统侧实测 + 复核确认：libretro 核心**按视频帧产音频**，flycast 只有 39~44fps → 每秒只产 0.65 倍速音频 → 44.1k 消费必然把缓冲抽干 → 欠载补零 = 滋滋。GB(59fps) underrun=0 干净是铁证。**修复**：z4run 缓冲 2048→**4096** + 打开前**预填 100ms** + 欠载**保持样本**（不补零）；各引擎音量留余量（z4run 80/PPSSPP 78/PCSX2 78/Dolphin 70）；Dolphin 延迟 2→40ms；PPSSPP 缓冲 256→1024。**回退**：DRC 拉伸音频方案（帧率差 35% 时延迟无限累积、音画不同步） | 欠载 41020→4808（仅启动期） | `frontend/z4run.c`、各模拟器 ini | 教训：RetroArch 的 DRC 只在 ±3% 可用；大差额必须提帧率 |
| 2026-12-02 01:15 | **调研结论** | **官方 Dolphin arm64 AppImage 暂不可用** | 下载官方 2609b arm64（88.55MB，sha256 校验通过）→ 设备解包 255.8MB → 补系统库（libGLX/libOpenGL/libgmp/libgpg-error）→ **官方包只带 Qt xcb 插件、无 Wayland 插件** → Xwayland 下启动成功但 `Failed to initialize video backend!`（X11 需 `VK_KHR_xcb_surface`，我们的 Mali 只提供 wayland 表面） | 官方版阻塞；ROCKNIX nogui 版仍是可用方案 | `run_dolphin_official*.sh`、`/apps/emulators/dol-x`（255.8MB，可删） | 传 88MB 整包 SSH 必掉线；**分块上传（8MB×N + 逐块校验）成功** |
| 2026-12-02 01:50 | **实测更正** | **Wii/GC 性能是"分游戏"，不是一律卡** | 补测 **水晶防线R2（WiiWare，34MB）：Speed 100% / 50fps 满速**；星之卡比 Wii 仍 60~67%（CPU 单核 cpu3 100%）。配置层面已确认最优（`CPUThread=True`、`EFBAccessEnable=False`、1x+AA/AF 全关），无可调空间 | 总表/接续点已改"分游戏" | `Z4OS-机种支持总表.md`、`Dolphin-构建选型.md`（§3 标注作废、§5 加实测备注） | 轻量/WiiWare 是这台机器的甜点 |
| 2026-12-02 02:00 | **实测更正** | **PS2 传颂之物"稳定"结论有误：AVG 正常但 FMV 卡到爆** | 用户复测发现：跳过场动画时正常，**播放 FMV 时严重卡顿**。原因：PS2 过场是 **IPU(MPEG2) 软解**，PCSX2 用 CPU 解，4×A53 扛不住；换 GLES/Vulkan 后端都救不了。相关项（MTVU、Fast Disc Speed）已开 | PS2 定性改为"AVG/2D 可玩，带大量 FMV 的游戏体验受损" | `Z4OS-机种支持总表.md`、接续点 | 验收教训：**必须跑完整过场**，不能跳 |
| 2026-12-02 02:40 | **里程碑（部分）** | **ARMSX2 升级 3.0：UI 能起来了，Vulkan 仍崩（崩因定位到指令级）** | 3.0（2026-12-01 发布）替代 2.9.7（上游 issue #1096 指出 2.9.7 对 Mali 有回归）。部署要点：①3.0 的 `usr/bin/resources/fonts` **为空**，需从 2.9.7 整包复制（30.2MB）②Qt 需 `libGLX.so.0` ③字体必须放 `usr/bin/resources/fonts/`。**结果**：GLES 正常跑；**Vulkan 能拉起 UI**（2.9.7 连 UI 都不行），GS 初始化崩在 `GSDeviceVK::ProcessDeviceExtensions()+0x947b20` 的 `blr x25`。**崩因**：pc 解码出 `"TimeDom…"`（`VK_EXT_calibrated_timestamps` 相关字符串）—— 但**两个驱动都有该扩展（rev2）** → 判定为 **ARMSX2 自身"函数名→指针表"读取错位**（读到了相邻的 name 字段） | Vulkan 从"驱动缺能力"改判为"ARMSX2 查表 bug" | `ARMSX2-Vulkan问题整合.md`（新增 §10）、`/apps/emulators/ps2-30`（240.8MB）、`test_armsx2_30.sh` | malisx2 已按官方布局展平为 `malisx2/0.6.1/`、删除手写 ICD json（只走 wrapper） |
| 2026-12-02 02:55 | **新增文档** | **《Z4OS 机种支持总表》+《ARMSX2-Vulkan问题整合》** | 总表：20 机种全通、引擎/显示/存档/实测帧率/瓶颈一览；ARMSX2 整合：设备栈事实、6 种尝试矩阵、两次崩溃反汇编、已排除/未排除假设、给分析侧的提问清单与实验建议 | 两份文档 + 均已有备份 | `Z4OS-机种支持总表.md`、`ARMSX2-Vulkan问题整合.md` | 分析侧可直接接手 |

| 2026-12-02 02:45 | **升级+清理** | **PS2 正式切换到 ARMSX2 3.0，删除 2.9.7** | ①`ps2/run.sh` 的 `ROOT` 改为 `/apps/emulators/ps2-30/squashfs-root`（`BASE` 保留给 malisx2）②3.0 的 Qt 需要 `libGLX/libOpenGL/libgmp` → 在 `LD_LIBRARY_PATH` **追加** `/apps/emulators/wii/lib`（不覆盖原有）③删除旧 2.9.7 的 `squashfs-root`（221.5MB），保留 `malisx2/0.6.1`、`ui.gptk`、`run.sh` | **验证**：`cage -- launch.sh ps2 <游戏>` → pid 存活、RSS 559MB、CPU 165%（GLES 正常）。`/apps` 280.5MB → **502.1MB** | `run_ps2.sh`、设备 `/apps/emulators/ps2/run.sh` | 重要更正：ARMSX2 3.0 里 **`Renderer=14` 才是 Vulkan**（`3` 不是）；Vulkan 仍崩（见 ARMSX2 文档 §10.9） |

| 2026-12-02 19:45 | **重要纠正** | **"自编 PPSSPP 慢"是误判 —— 实为诊断干扰（观察者效应）** | 用户报告 Patapon 3 个位数 fps。排查中发现：把 ROCKNIX 的 ppsspp 二进制搬到我们系统跑 = **30fps / 100% 速度**，初判"我们自编版有性能问题"。但随后**干净环境客观测量**（日志帧计数、单实例、无并发诊断）：我们的二进制 **音频开 41fps / 音频关 45fps**；用户从**前端零干扰**启动也稳定 **30fps**。→ **结论推翻**：我们的自编版正常，之前的个位数是我自己后台诊断（SSH 轮询/grep 大文件/第二个实例）导致的干扰 | PSP 无需更换二进制；保留自编版 | `run_ps2.sh`/`psp/run.sh`（已切回自编 ppsspp-gles） | 教训：**做性能测试时必须停止一切诊断活动**（这条在 Patapon 8fps 事件后已记录，本次又犯） |

| 2026-12-02 21:50 | **里程碑** | **PortMaster 移植完成（上游 2026.11.17 beta）** | 系统缺 bash/python/dialog，从 eMMC 拷入自足运行时（55MB，全在 `/apps`）；补 SDL2_mixer/image/ttf 及解码库；补 coreutils（busybox 参数不兼容）。路径适配：`control.txt` 的 `directory=media/roms`、`config.py` 新增 Z4OS 分支（`ports_dir=/media/roms/ports`）。数据种子：官方 ports.json（1526 端口）合并进 source.json（**version 必须=2**，v1 会被删重建）；`runtimes.json` 手工生成 51 条（md5 全验证）。踩坑：`libs_dir` 是**双层** `ports/PortMaster/PortMaster/libs`；exFAT 不支持软链；`pugwash` 用 `PM_LAUNCH_ENV_ONLY` 才能保住我们的 SDL 路径；`hm_ports.py` 需加空数据防御否则"运行时管理"崩溃 | GUI 可用、51 运行时 Verified、1526 端口可浏览 | `PortMaster-适配.md`（新）、`/apps/emulators/portmaster/`、`/media/roms/ports/` | 前端 PM 图标待做 |

| 2026-12-02 22:05 | **新增端口软件** | **OldBits Hub 安装并跑通（静态重编译游戏库）** | 上游 2026.11.30-1807 包（13MB）解压到 `/media/roms/ports/OldBitsHub/`（脚本支持嵌套布局）；写 `run-z4os.sh` 启动器（cage + 退出回前端）。**两个坑**：①它自带的 SDL2 2.32.10 在 wayland 下初始化失败 → 改用系统 SDL；②bash 5.3 需 readline 8.3，`LD_LIBRARY_PATH` 必须 `runtime/lib:/usr/lib` 顺序。**网络误判纠正**：设备可直连 oldbits.net（TLS1.3/1.5s），之前"连不上"是 curl 缺 libcurl + python 缺 CA 证书 | Hub 界面可用、183 游戏目录可浏览；游戏下载待实测 | `PortMaster-适配.md`（附录）、`/media/roms/ports/OldBitsHub/`、`/media/roms/oldbits/` | 前端 OLDBITS 机种待做 |

| 2026-12-02 22:15 | **新增工具** | **文件管理器：DinguxCommander 自编并跑通（手柄可用）** | 选型：Dingux/OpenDingux 出身、为掌机设计的 SDL2 双栏管理器（zfteam/DinguxCommander-sdl2）。自编 SDL_image 2.6.3（静态，仅 PNG/JPEG；坑：configure 取了宿主 pkg-config 路径，需改 Makefile）。三个补丁：①窗口 1024×768（内部 320×240 × 3.2，正好 4:3）②缩放铺满 ③手柄映射（去掉 ODROID 宏，实测按钮号 0=A/1=B/2=X/3=Y/4=L1/5=R1/8=SELECT/9=START/**13-16=十字键**，并修掉 joymap[16] 越界导致的右键失效） | 手柄完整可用；中文不支持（已回退字体） | `Z4OS-文件管理器-DinguxCommander.md`（新）、`/apps/emulators/filemgr/` | 用户更想要"图标式"文件管理器，后续做 |

| 2026-12-02 22:50 | **UI 调整** | **顶部标签 L1/R1 循环 + 机种顺序重排 + 左侧栏对称排版** | ①`case 310/311`（L1/R1）由 `if (tab>0)`/`if (tab<NTABS-1)` 改为取模循环（键盘 q/e 同步）②机种表按需求重排：**全部置顶** → 14 个机种**字母序**（DC/FC/GB/GBA/GBC/MD/N64/NDS/PS1/PS2/PSP/SFC/SS/WII）→ **街机 → Flash → RPGMK → ONS → KRKR → RENPY**；`SYS[]`/`SYSC[]`/`ROMSYS[]` **三表同步重排**（配色与系统 ID 跟随各自机种，不会串）③左侧栏：上下各留 16px 箭头带、箭头水平居中且距边 8px（修掉"上箭头出框"）、列表整体下移 6px | 标签可循环；机种顺序符合预期；侧栏排版对称 | `z4os-shell.c`、`/apps/frontend/z4os-ui` | 过程中曾误判"顶部标签不可聚焦"，加了 reg 补丁后又撤销（标签本来就靠 L1/R1 切换） |

---

## 系统侧回执（2026-12-03 22:05）

今天系统侧的改动，**给前端的文档已补全到 16 节**（`Z4OS-系统侧变更-20261201-GPU驱动多版本.md`）：

| 节 | 内容 |
|---|---|
| §12 | **CPU 超频档**（2016 默认 / 2208 可选，`z4os-cpu-oc on|off|status|boot`） |
| §13 | ⚠ 频率控制权冲突 + `platform.json` 字段语义 + 状态不一致 |
| §14 | **OTG 外接设备**（键盘/手柄；外接手柄是 `js1`，别硬编码 `js0`） |
| §15 | **蓝牙现状**（BLE-only，经典不支持；配对 UI 必须自带 agent） |
| §16 | v8 镜像计划 |

要点：
1. CPU 档位统一走 `z4os-cpu-oc`，**不要直接写 `scaling_max_freq`**
2. 游戏退出恢复频率用 `z4os-cpu-oc boot`（别硬写 2016）
3. 外接手柄是 `js1`，遍历 `/dev/input/js*`
4. 蓝牙配对需要前端 UI 自己注册 BlueZ agent

契约文档同步更新：§17 CPU、§18 蓝牙、§16 OTG。

| 2026-12-03 22:30 | **修复（待部署）** | **前端不再覆盖系统侧的 CPU 超频档（`Z4OS_CPU_CEIL`）** | 系统侧 12-03 加了 CPU 超频：`z4os-cpu-oc.service` 开机按 `/data/config/cpu-oc` 在 **2016(1.15V) / 2208(1.20V)** 间切换；`platform.json` 暴露 `cpu.max_khz / oc / oc_max_khz`。**冲突**：我们前端 `cpu_mode_apply()` 写死 `scaling_max_freq=2016000`，前端一启动就把系统侧刚开的 OC 压回去（现场：OPP 表有 2208000、cpu-oc 标志存在，但 max_freq 恒为 2016000）。**修复**：新增 `cpu_max_init()` 运行时读取上限 —— `cpu-oc` 存在 → `oc_max_khz`（并 clamp 到 `cpuinfo_max_freq`）；不存在 → 2016000（不吃安全档）。`cpu_boost_for_game()` 与动态档都用该上限；设置页切换 CPU 模式时重读；启动打印 `cpu ceiling = N kHz (oc=?, hw_max=?)` | 前端与超频功能不再互相踩 | `frontend/z4os-shell.c`（未部署，等基线重刷后一起） | 另：`z4os-cpu-oc on/off/status` 可命令行控制；UI 将来可加"性能模式"开关 |

| 2026-12-03 22:25 | **重构（待部署）** | **CPU 频率控制权交回系统（按系统侧 §13 约定）** | 系统侧在 `Z4OS-系统侧变更` §13 定了契约：①前端不再写 `scaling_max_freq` ②切档统一调 `z4os-cpu-oc on/off` ③游戏退出调 `z4os-cpu-oc boot` ④前端只设 governor。**实现**：新模式 **4 档** —— 动态(`schedutil`) / 标准 2.0GHz(`oc off`+`performance`) / **超频 2.2GHz**(`oc on`+`performance`) / 省电(`powersave`)；原 1.8/1.6/1.2G 档删除（那需要写 max_freq，违反契约且系统不支持 underclock）；`cpu_boost_for_game()` 改为**只设 governor**；启动/游戏退出调 `z4os-cpu-oc boot`，修掉"标记已开启但 max_freq=2016"的不一致 | 前端与超频不再互相踩；`platform.json` 的 `max_khz`（结果）/`oc_max_khz`（能力）/`oc`（标记）语义按系统侧澄清使用 | `frontend/z4os-shell.c`、`/tmp/z4ui/z4os-ui`（232,336 字节，未部署） | 迁移注意：旧 `settings.json` 的 `cpu_mode` 若是 3/4 会被 clamp 到 0（动态） |

| 2026-12-03 21:00 | **文档整理** | **建立《文档索引》+《UI 规格》两份主文档** | ①`文档索引.md`：40 份文档按归属（前端/系统/分析侧）与状态（现行/历史/过时）分类；确认工作区是**四会话共享**（系统侧工作区在别处，只在此写对接文档；分析侧只出文档）②`Z4OS-前端-UI规格.md`（12 节）：布局/像素体系/页面清单/焦点 act 码表/按键映射/状态持久化/启动契约/视觉 token/性能规则/扩展指南；替代已过时的 v0.1/v0.2 设计稿 | 后续所有 UI 改动有唯一权威规格 | `文档索引.md`、`Z4OS-前端-UI规格.md` | 写规格时核对代码，发现我"凭记忆"写的按键表有 5 处错误（307/308/312/313/314 全错），已按代码修正 |
| 2026-12-03 21:10 | **新增工具** | **全按键实测工具 `z4keymap`（多设备版）+ 键值表骨架** | 三视角一次输出：evdev code / **SDL 按钮索引**（按设备 BTN 升序推断，与 SDL2 编号规则一致）/ 标准 BTN 名；**同时监听所有 /dev/input/event***（关键：电源/HOME/返回分散在 `rk809 pwrkey`、`adc-keys` 等独立节点）。设备实际有 4 个输入节点：event0=pwrkey、event1=rk817 Headset、event2=adc-keys、event3=retrogame_joypad | 工具就绪（18KB），待设备空闲实测 | `frontend/z4keymap.c`、`build-out/z4keymap`、`Z4OS-全按键键值表.md` | 物理键清单扩充到 20 项（含电源/重启/HOME/返回/L3/R3）；确认 **HOME ≠ 电源键**，电源键由前端"长按 2 秒"识别 |
| 2026-12-04 00:45 | **部署+验证** | **CPU 契约重构上线：超频不再被前端覆盖** | 部署新前端（232,336 字节）后实测：UI 切「超频 2.2GHz」→ `z4os-cpu-oc status` 显示 **max_freq=2208000、vdd_cpu=1200mV、四核 cur=2208000**（负载下确认真的跑到 2.2G）；`settings.json cpu_mode=2`。前端**不再写 scaling_max_freq**，只调 `z4os-cpu-oc on` + 设 governor；启动/游戏退出调 `z4os-cpu-oc boot` | 与系统侧超频功能不再互相踩，契约（§13）落地 | `/apps/frontend/z4os-ui`、`frontend/z4os-shell.c` | 另加 `Z4OS_VOL_RETRY`：开机 3 秒内每 500ms 重试一次 `z4os-volume set`（PipeWire sink 起得比 ALSA 慢） |
| 2026-12-04 01:00 | **实测结论** | **PipeWire 切换验证：欠载被消除，但跑不满帧率的问题仍在** | PSP：音频正常 ✅。DC（鸦-Karous）A/B：PipeWire 下 **underrun=0**（dummy 设备时 45 万）→ **PipeWire 确实吃掉了欠载/爆音**；但 fps 只有 28（开场）/18（游戏内）。排除链：音频后端（PipeWire vs dummy 同 fps）、GPU 锁 900MHz（不变）、CPU 2.2GHz+performance（不变）、内存 1.6G 可用、温度 45°C → 都排除。CPU 仅 1.2 核 → **核心单线程瓶颈**（flycast SH4 / pcsx_rearmed NEON 软渲染）。PS1 铁拳3 稳定 33~35fps | 音频问题定性为"已缓解"，帧率问题定性为"核心单线程" | 见 `Z4OS-音频-PipeWire切换预案.md` | 历史记录"DC 50~53fps"可能是 BIOS/菜单场景，实机场景需重测 |
| 2026-12-04 01:15 | **方法论（重要）** | **手动复现游戏性能必须复制 supervisor 环境，否则测出一半性能** | 手动跑 `launch.sh` 时缺三项环境，PS1 只有 9~15fps（用户实测 33~35）：①`XDG_RUNTIME_DIR=/run/z4os` ②`SDL_VIDEODRIVER=kmsdrm` ③`LD_LIBRARY_PATH=/usr/lib/mali/<GPU档>`。另：**游戏启动阶段 fps 很低（PS 标/加载 9→15），要跑 1 分钟才升到稳态**——测 25 秒会误判 | 以后自动化性能测试统一用封装脚本复现 supervisor env + 至少 60s 采样 | `frontend/` 测试脚本 | 这是"观察者效应"之外的第二类测量陷阱 |

| 2026-12-04 01:45 | **决策记录** | **CPU「超频」档故意使用 `performance` governor（不优化成 schedutil）** | 实测空闲时 CPU 占用 0%、温度 43°C，但频率钉在 2208000 —— 这是**用户有意为之**：本机瓶颈是单核，`schedutil` 的升频延迟会造成帧率抖动（历史 PPSSPP/Patapon 出现类似卡顿）。掌机场景"稳频 > 省电"。**后续任何人看到"空闲仍满频"不要当成 bug 去改** | 避免其他会话/未来的自己误改 | `Z4OS-前端-UI规格.md` §7、`frontend/z4os-shell.c` 的 `cpu_mode_apply()` | 若将来要做"省电模式"，另开一档，别动超频档 |

| 2026-12-04 02:00 | **未解问题（明天查）** | **整机性能劣化：PPSSPP/DC/PS1 在"轻微负载"下卡顿抖动，重启无效** | 现象：前端界面空闲很流畅（CPU 0%），但任何模拟器一跑就抖（**PPSSPP 20~30fps 抖动**、DC 28→18、PS1 33~35）；**重启无效**；**插充电器也无效**。排除链（全部实测）：CPU 4 核全在线且满载 2208MHz/performance ✓、thermal 无降频（58~59°C，触发点 75°C）✓、电池电压稳定 3.52V 无跌落 ✓、内存 1.7G 可用/swap 0 ✓、GPU 锁 900MHz 无改善 ✓、**DDR 锁 1056MHz 仅 +5%** ✗。发现：**GPU 56 分钟里 1,249,168ms 停在 300MHz**（simple_ondemand load 仅 25%，永不升频）、**负载 5.3 但 CPU 只用 70%**（大量线程等待） | 未解决 | 见右列"明天验证清单" | 已编好 `Z4OS_GPU_BOOST` 补丁（进游戏锁 GPU/DDR）但**未部署**——因为锁满频也没解决，说明还有更深原因 |

| 2026-12-04 21:20 | **交接文档** | **《整机性能劣化：现象与证据汇总》交接系统侧** | 整理所有实测证据：①现象（劣化期任何模拟器低负载下卡顿；**重启无效、插电无效、关机冷启动恢复**）②数据（CPU 4核2208满频、59°C无降频、3.52V稳定、内存充足；**GPU 56分钟里 1249168ms 停 300MHz**、**负载 5.3 但 CPU 仅 70%**）③排除表（CPU/热/电/内存/音频/vsync/GPU锁频/DDR锁频全部实测排除）④时间线（12-02晚坏→03早好→03晚坏→04晚冷启动好）⑤给系统侧的取证清单（`sysrq-t` 任务栈、`sched_debug`、`perf`/`ftrace`、ROCKNIX 对照） | 系统侧可据此直接排查，不用重复我们的实验 | `Z4OS-整机性能劣化-交接系统侧.md`（新） | 用户判断可能是 **CPU 进程阻塞**；我们缺"劣化期运行时快照"这份决定性证据 |

| 2026-12-04 22:05 | **修复** | **DC 音频延迟根因解决：flycast 跳帧保逻辑速度** | 现象：DC 音频延迟越来越重。根因：DC 只跑 44fps → 每秒只产 44/60=**74.5% 音频** → 播放端 100% 消费 → 我们只能"保持样本"（音频走得比画面慢）→ 每 10 秒攒 1~2 秒延迟。**修复**：`dc.conf` 的 ENV 加 `flycast_threaded_rendering=enabled` + `flycast_auto_skip_frame=enabled` → 逻辑跑满 60fps、只跳渲染帧。实测（50 秒采样）：**underrun 增速 5900/s → 165/s，逻辑速度 87% → 99.6%**，显示 ~51fps | 音画同步，延迟不再累积 | `/apps/emulators/conf/dc.conf`（备份 `dc.conf.bak_2157`） | 显示帧数降低是必然代价（30fps 以上人眼不易分辨） |
| 2026-12-04 22:10 | **方法论** | **用"音频收支"精确测量逻辑速度（不要只看 fps）** | `underrun` 持续增长 = 逻辑 <100%（缺口 = 增速÷44100）；`drop` 增长 = >100%；**两者都不涨 = 正好 100%**。实测 DC：旧配置 87%（5900/s），开跳帧后 **99.6%**（165/s） | 有了统一、可量化的性能判据，不再靠"感觉卡" | `Z4OS-模拟器性能策略-保逻辑速度.md` | 另：**测试必须先清理重复实例**——两实例抢 CPU 时会误测成 87%（真实 99.6%） |
| 2026-12-04 22:15 | **调查结论** | **PS1（pcsx_rearmed）本身就在保逻辑速度；DC/PS1 瓶颈是模拟而非渲染** | 实测 PS1 铁拳3：underrun≈0（268 次）→ 逻辑 100%，显示 18~35fps 随场景；`frameskip_type`/`threshold`/`gpu_thread_rendering` 五组配置**结果完全相同**（内部自适应跳帧写死、外部改不动）。DC 侧：降低内部分辨率（42.3→44.4fps）、关帧缓冲模拟、线程渲染组合**均无显著收益** | 定策：**统一"保逻辑速度"**；不再在渲染选项上折腾 | `Z4OS-模拟器性能策略-保逻辑速度.md`（新） | 待评估：N64/Wii/SS/NDS/mkxp-z 的跳帧能力 |

| 2026-12-04 23:40 | **新功能** | **无封面游戏自动使用封面池（20 张，哈希稳定分配）** | 需求：没封面的游戏原本空白。实现三级查找：①游戏自带封面 ②`/apps/assets/covers/fallback/<sys>.png` 机种兜底 ③**`/apps/assets/covers/pool/` 封面池**（按 rom 路径 FNV-1a 哈希取模，同一游戏永远同一张）④纯色卡。前端会自动裁 3:4 + 圆角，标题始终叠加显示 | 36 个游戏里没封面的全部有图了，视觉不再有空洞 | `frontend/z4os-shell.c`、`/apps/assets/covers/pool/`（20 张 228×304） | 图片先缩到 **228×304**（576×768 原图 600KB → 124KB，省内存与传输时间） |
| 2026-12-04 23:45 | **排障（教训）** | **"封面不显示"的真凶是残留的 `_default.png`** | 现象：加了池也不显示，甚至原来的兜底也不显示。排查：①二进制含新代码 ✓ ②池文件可读 ✓ ③加 `COVDBG` 日志发现游戏走的是 `fbk=/apps/assets/covers/fallback/_default.png` —— 那个文件**之前 rm 没生效**（仍在），优先级高于池，于是全部显示成纯深色卡 | 删除后池立即生效 | — | 教训：**改完要用日志验证实际取值**，别假设脚本里的 rm 成功 |
| 2026-12-04 23:50 | **新增调试工具** | **`Z4SHOT=1` 环境变量触发前端自截图** | 前端在 `it_count>20` 后每 8 次迭代存 3 张 BMP 到 `/data/shot_N.bmp`（`SDL_RenderReadPixels` + `stbi_write_bmp`）。用途：远程排查 UI 显示问题，不用靠用户描述。**注意**：UI 空闲时主循环只有 5~8Hz（等 200ms），所以迭代阈值不能设太大 | 以后 UI 问题能直接看画面 | `frontend/z4os-shell.c` | 用法：停服务 → `XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm Z4SHOT=1 /apps/frontend/z4os-ui` → 取 `/data/shot_0.bmp` |

| 2026-12-05 00:05 | **文档更正** | **封面查找是 5 级不是 3 级** | 更正前文表述：①游戏自带封面 → ②`fallback/<sys>.png` → ③`fallback/_default.png` → ④`pool/` 哈希池 → ⑤纯色卡；游戏名始终叠加。当前生效链为 ①→④→⑤（②③目录为空） | 文档与代码一致 | `Z4OS-前端-UI规格.md` | 记录：`_default.png` 若存在会盖住池子（优先级更高） |

| 2026-12-04 23:44 | **素材更新** | **封面池换成"带文字"版本（20 张）** | 用户提供 `G:\压缩图\文字`（288×384，约 195KB/张），统一缩到 **228×304** 后替换整个 `pool/`（2.7MB）。截图验证：文字（"没封面，不理你"/"就这？没有封面"/"没封面也干饭"…）在屏幕上清晰可读，20 张均匀分给所有无封面游戏，有封面的游戏不受影响 | 无封面游戏的占位不再空洞 | `/apps/assets/covers/pool/` | 命名带 `text-` 前缀；池子按文件名排序后哈希分配 |
| 2026-12-04 23:48 | **工具用法更正** | **UI 截图用 `Z4OS_SHOT`，不要用后加的 `Z4SHOT`** | `Z4OS_SHOT` 是**之前为游戏冒烟测试（`/data/smoke_*.bmp`）加的实现**，现在同样可用于截 UI：`Z4OS_SHOT=/data/ui_shot.png /apps/frontend/z4os-ui` → 直接输出 PNG。我先前加的 `Z4SHOT=1` BMP 钩子**空闲时不触发**（UI 不脏→不重绘→走不到渲染末尾的钩子），不可靠 | 以后排查 UI 直接截图，一步到位 | `frontend/z4os-shell.c`（Z4OS_SHOT 为原有实现） | 标准用法：停服务 → 带 `XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/<档>` 手动跑 → 取图 |

| 2026-12-04 23:55 | **代码清理** | **删除冗余的 `Z4SHOT` 截图钩子，统一用 `Z4OS_SHOT` / `Z4OS_SHOT_LOOP`** | 今晚临时加的 `Z4SHOT=1`（连拍 3 张 BMP）与既有机制重复，且**空闲时不触发**（UI 不脏→不重绘→走不到渲染末尾钩子）。已整块删除（748 字节），二进制 236,744 → **232,616 字节**。现在前端只有一套截图能力：`Z4OS_SHOT=<路径>`（单张 PNG）/ `Z4OS_SHOT_LOOP=<前缀>`（每 ~2s 一张，最多 20 张） | 代码干净，工具单一来源 | `frontend/z4os-shell.c`、已部署 | `Z4OS_SHOT_LOOP` 适合抓动态问题（闪屏/抖动/跳帧） |

| 2026-12-05 01:45 | **实测（用户）** | **CPU 超频对 PS2 有真实收益：50~60fps** | 用户夜间实测：PS2 合金弹头5 在 `z4os-cpu-oc on`（2.2GHz/1.2V）下 —— **复杂场景 50fps、简单场景顶满 60fps**（此前 56fps 且复杂场景掉得更明显）。印证超频对 CPU-bound 的 PS2 模拟有效 | 超频功能价值确认；PS2 体验提升 | `Z4OS-机种支持总表.md`（已更新） | 注意：超频档用的是 `performance` governor（故意，稳帧优先） |

| 2026-12-05 16:50 | **重要修正** | **`flycast_auto_skip_frame=enabled` 是非法值，一直被静默忽略** | 用 `Z4RUN_TRACE=1` 打印核心选项定义发现：该选项合法值只有 `disabled / some / more`（默认 disabled），我们写的 `enabled` 不在列表 → **跳帧从未生效**；同时 `flycast_threaded_rendering` 默认就是 `enabled`（白设）。改为 `auto_skip_frame=some` 后实测 DC：显示 49fps、underrun 增速 1440/s（逻辑 ~97%），用户确认音频延迟明显改善 | DC 音频延迟问题真正解决 | `dc.conf`（备份 `.bak_1650`）、`Z4OS-模拟器性能策略-保逻辑速度.md` | **教训：libretro 选项写非法值不会报错**，必须用 Z4RUN_TRACE 核对合法值 |
| 2026-12-05 16:45 | **调优** | **按 PipeWire 重新定音频缓冲** | z4run 默认 4096 样本/100ms 预填 → **2048 样本/40ms**（可 `Z4RUN_AUDIO_SAMPLES`、`Z4RUN_AUDIO_FILL_MS` 覆盖）；ONS 的 `SDL_AUDIODRIVER=alsa` → `pulse`；Dolphin `Latency 40→20`；PCSX2 `BufferMS 50→30`、`OutputLatencyMS 20→15`；PPSSPP 已是 256/无额外缓冲不动；**DC 例外**：`512 样本/10ms`（它逻辑裕度小，需要低延迟配置） | 整体音频延迟下降，DC 体感明显改善 | z4run.c / run_ons.sh / Dolphin.ini / PCSX2.ini / dc.conf | 备份：`Dolphin.ini.bak_1631`、`PCSX2.ini.bak_1631` |

| 2026-12-05 16:50 | **审计** | **全部音频配置合法性检查通过** | 逐项核对：①libretro 核心选项只有 flycast 3 项（`alpha_sorting=per-strip` / `oit_layers=16` / `auto_skip_frame=some`）全在枚举内 ②Dolphin `[Core] Latency=20` 合法 ③PCSX2 `[SPU2/Output] BufferMS=30`、`OutputLatencyMS=15`、`OutputLatencyMinimal=false` 合法（Backend=Cubeb）④PPSSPP `AudioBufferSize=256`（合法下限）、`ExtraAudioBuffering=False` ⑤ONS `SDL_AUDIODRIVER=pulse` 已部署 ⑥全盘无其它 `SDL_AUDIODRIVER` 残留 ⑦z4run 56,056 字节新版已部署 | 排除"写了但没生效"这类隐患 | — | 备注：`flycast_oit_layers` 在 per-strip 排序下是冗余项（无害）；**核对方法**：libretro 用 `Z4RUN_TRACE=1` 看合法值，独立模拟器看 ini 的 section+key 是否符合其 schema |

| 2026-12-05 17:00 | **换装** | **NDS 从 DraStic 换成 DSperate v4.2.0（开源 GPLv3）** | DraStic 闭源且多年停更；DSperate 是 clean-room 重实现 DraStic 技术（JIT+NEON+melonDS 特性），活跃维护（v4.2.0 / 2026-11-30），**原生 KMSDRM 零拷贝**（dma-buf import + kms scanout）、**内置 FreeBIOS**（免 BIOS）、**内置中文翻译**、自带 10 槽存档/金手指/成就。部署到 `/apps/emulators/nds2/`（6.4MB aarch64 动态版），`nds.conf` 改为 KIND=exec、NEEDS=kms（旧配置备份 `nds.conf.drastic_bak_1655`，DraStic 保留可回滚） | NDS 有了可持续维护的方案，且中文开箱可用 | `/apps/emulators/nds2/`、`conf/nds.conf`、`Z4OS-NDS-DSperate.md`（新） | 实测日志：`drm 1024x768@60`、`GPU present on Mali-G52 (dma-buf import, kms scanout)`、自动纠正 ABXY 反转 |
| 2026-12-05 17:02 | **配置** | **DSperate 中文菜单 + 手柄热键** | `[ui] language = zh_CN` → 菜单中文（内置翻译，无需外部 po）；`[padhotkeys] modifier = leftshoulder`（默认 `guide`/HOME 本机没有）→ **L1+START 呼出菜单**，用户实测弹出正常、导航正确 | 中文 + 可用的菜单入口 | `/media/roms/SAVES/nds2/.config/dsperate/dsperate.ini` | 其它默认热键：L1+R1 存档、L1+十字左右切槽、L1+SELECT 布局、L1+Y 换屏 |
| 2026-12-05 17:05 | **重要发现** | **DSperate 的 GPU 3D（Vulkan）在本机 Mali-G52 上正常工作** | 开 `[video] gpu3d = true` 后日志：`gpu3d: on (Vulkan)`、`gpu lean: 1x (no MSAA), D32S8, one-pass translucency`、管线编译 1495ms→10ms（磁盘缓存）。**同一台机器上 ARMSX2 的 Vulkan 崩溃，DSperate 却不崩** → 反证 **ARMSX2 的 Vulkan 问题在应用侧，不是驱动** | 给 ARMSX2 的上游反馈增加证据；NDS 可选更高画质 | ini `[video]` | 还可开 `gpu3d_scale=2`（3D 2 倍分辨率）、`video.aa`（Vulkan=4x MSAA） |

| 2026-12-05 17:20 | **清理** | **腾出 ~488MB：删 DraStic + 垃圾文件 + 两个损坏 ROM** | ①旧 NDS 模拟器 DraStic（233.8MB，已被 DSperate 取代）②`/data/logs/.iotest.bin` + `.cdread.bin`（64MB，早期 I/O 测试垃圾）③`/data/smoke_*.bmp` 等冒烟截图（55MB）④前端旧备份 16→4 个（3.1MB）⑤旧存档 `/media/roms/SAVES/nds`（384KB）⑥两个 ROM zip 有问题，用户要求删除：**最终幻想3**（79.5MB）、**符文工房2**（80.8MB） | `/apps` 可用 485→721MB（57%），`/data` 可用 357→453MB | — | **保留**：`/apps/emulators/ps2`（14.4MB，ps2.conf 指向它来拉起 ps2-30）、`ps2-30`（240MB ARMSX2 3.0）、系统侧诊断 `degraded-*.txt`、最新 2 组前端备份 |

| 2026-12-05 17:35 | **评估结论** | **3DS 不做（硬件瓶颈 + 无 aarch64 官方构建）** | 用户提到 Azahar 2127 有重大性能更新，评估后放弃：①官方只有 Linux x86_64（AppImage/libretro）与 Android arm64（bionic，glibc 加载不了），**无 Linux aarch64 包** ②2127 的性能提升中 Mali +15% 来自 **Android ADPF**（Linux 无效），对 Linux 有效的仅性能回归修复 ③自编需 CMake≥3.25/C++20/Qt6/oaknut，且预期仅 5~15fps（A53@2.2G + 2GB 跑 2×ARM11@268MHz） | 明确不做，节省时间 | `Z4OS-机种支持总表.md`（新增"评估过但不做"清单） | 判断原则：**有官方 aarch64 构建 + 预期 20fps 以上** 才投入 |

| 2026-12-05 18:55 | **实测完成** | **全按键键值表实测完成（3 个 input 设备）** | 用 `z4keymap` 逐键实测，得到权威映射：**手柄** A=305/304=B、X=307、Y=308、L1/R1=310/311、L2/R2=312/313、SELECT=314、START=315、HOME=316、L3/R3=317/318、**十字=544/545/546/547（按键事件非 HAT 轴）**；**独立键** 电源=116(rk809 pwrkey)、**返回=1(KEY_ESC, adc-keys)**、音量±=115/114（波轮，ADC 按键）。确认前端原有映射全部正确 | 键值有了权威来源，写新程序不用猜 | `Z4OS-全按键键值表.md`（重写）、UI 规格 §6 | 教训：按键分布 3 个设备；A/B 与标准 Linux 手柄相反 |
| 2026-12-05 18:58 | **更正（已回退）** | ~~前端新增硬件返回键处理~~ → **不需要，SDL 已覆盖** | 实测 `adc-keys` 发 `KEY_ESC(1)`，一度在 `vol_read()` 里加了 `code == 1 → go_back()`。用户指出**返回键一直可用** → 查明前端本就有 `case SDLK_ESCAPE: go_back()`，而 SDL 键盘层会把 evdev KEY_ESC 映射成 ESC。**该补丁已撤销**（否则与 SDL 路径重复触发，按一次退两级） | 避免重复触发 bug；确认返回键走 SDL 键盘路径 | `frontend/z4os-shell.c`（恢复 232,616 字节，已部署） | **教训：加裸 evdev 处理前，先确认 SDL 是否已经转发了同一个键** |

| 2026-12-05 19:55 | **实测完成** | **摇杆（模拟轴）实测：4 轴 ±1800、无漂移、L2/R2 非模拟** | `capabilities/abs=1b` → 只有 ABS_X(0)/ABS_Y(1)/ABS_RX(3)/ABS_RY(4)，范围均 **-1800~+1800**、中点 0、静止回零无漂移。**没有 ABS_Z/ABS_RZ** → L2/R2 是纯按钮（312/313），非模拟扳机。前端目前不用摇杆（导航走十字 544-547）；将来若要加，死区建议 ±270(15%) | 摇杆能力明确，避免误以为有模拟扳机 | `Z4OS-全按键键值表.md` §七 | 与 z4run 日志里"摇杆范围 -1800..1800（中点 0）"一致 |

| 2026-12-05 19:05 | **新功能** | **游戏页新增「Ports」分类（扫描 /media/roms/ports）** | 实现 `scan_port_dirs()`：按 PortMaster 约定（`config.json` 的 label/icon/launch/needs + 启动脚本）扫描子目录，追加进 `games[]`（`sys="port"`）；`launch_game()` 加 port 分支：直接 `exec <脚本>`（不走统一 launch.sh），needs 取 config 的 `needs`（缺省 wayland）。跳过 PM/OldBits/autoinstall | 移植游戏自动出现在游戏页 | `frontend/z4os-shell.c` | 新增 `Game.needs_hint` 字段 |
| 2026-12-05 19:06 | **新功能** | **软件页改为动态列表：PortMaster / OldBits / APPS 自动扫描** | `scan_softs()` 固定加 PortMaster(`run.sh`)、OldBits Hub(`run-ui.sh`)，再扫 `/media/roms/APPS/*`（同 config.json 约定）→ `softs[]`；`page_apps()` 用动态数组画磁贴，`activate()` case 9 → `launch_script()`（写 launch.json/sh + 拉频 + 让出） | 软件入口不用改代码就能加 | 同上 | 新建 `/media/roms/APPS` 目录 |
| 2026-12-05 19:03 | **修复** | **PM/OldBits 旧启动脚本导致闪退（嵌套 cage + 自杀式 stop）** | 两个脚本都是旧写法：`systemctl stop z4os-frontend` + 自己 `cage --`。现在 supervisor 已按 `needs` 管栈 → 嵌套合成器 + 杀自己 → rc=127/闪退。改为只跑自己：PM 用 `run.sh`（本身无 systemctl），OldBits 新增 `run-ui.sh`（去掉 stop/cage/start） | 两个都能从软件页启动成功 | `/apps/emulators/portmaster/run.sh`、`/media/roms/ports/OldBitsHub/run-ui.sh` | **原则：脚本内部不得碰前端/cage**，交给 supervisor |
| 2026-12-05 19:04 | **坑（记录）** | **exFAT 不支持符号链接 → 移动 port 后库丢失** | wiliwili 从 `/apps` 挪到 ROM 卡后闪退：`libbz2.so.1.0: cannot open shared object file`。原因：软链在 exFAT 上无法保留（`cp -a` 静默丢弃）。修复：库移到 `/apps/libs/wiliwili`（ext4，软链可用），`launch.sh` 里 `LD_LIBRARY_PATH` 指过去 | 程序在 ROM 卡、库在 /apps，各自合适 | `Z4OS-前端-Ports与APPS入口规范.md` §四 | 另一解法：把软链复制成真实文件 |
| 2026-12-05 19:08 | **新功能** | **空分类自动隐藏（游戏页侧栏）** | 新增 `sys_count()` / `chip_ok()`：某机种 0 个游戏就不画 chip；导航自动跳过空分类；当前分类变空自动回「全部」。实现要点：侧栏改为遍历"可见分类表" `vis[]`，`sel_chip` 仍用真实索引 | 界面更干净（例：Ports 为空时不再显示） | 同上 | 需在文件顶部原型区补 `chip_ok` / `refilter` 原型（否则 nav 里隐式声明报错） |
| 2026-12-05 19:10 | **文档** | **新增《Ports 与 APPS 入口规范》** | 记录：两个目录的角色（ports=游戏页 / APPS=软件页）、config.json 字段、脚本查找顺序、启动链路、exFAT 软链坑、supervisor 时代脚本写法、三步加新软件的流程 | 后续加 port/软件有章可循 | `Z4OS-前端-Ports与APPS入口规范.md`（新） | 当前实例：PM/OldBits/wiliwili |

| 2026-12-05 19:30 | **新功能** | **模拟器页：独立模拟器入口 + 按机种的核心设置 UI** | 上半区 3 个磁贴（PPSSPP / ARMSX2 / DSperate）：**无参数启动**进入各自界面（`run.sh` 已改为"有 ROM 才传参"）。下半区 9 个机种磁贴（dc/fbneo/fc/gb/md/n64/psx/rpgmk/sfc）→ 打开该机种**全部核心选项**（从 `/apps/emulators/conf/coreopts.txt` 读定义），`↑↓` 选择、`←→` 改值（**立即写入** `/data/config/coreopts/<sys>.conf`）、`B` 返回。`launch.sh` 启动时把该 conf 转成 `Z4RUN_OPT_*` 环境变量 → 核心真正生效（日志可见 `[opt-ovr]`） | 核心参数不用再改 conf 文件，机种级设置有了 UI | `frontend/z4os-shell.c`、`/apps/emulators/launch.sh`、`conf/coreopts.txt` | 选项定义由 `Z4RUN_TRACE=1` 批量导出（10 个机种 789 条，452KB）；gba/gbc/saturn/wii 因加载方式不同暂未导出 |
| 2026-12-05 19:28 | **修复（3 处）** | **核心设置页的三个 bug** | ①`[dc]` 段名比较时带了 `]` → 永远 0 项 ②解析 `key|def|vals` 时没在第二个 `|` 处截断 → 默认值里混进可选值列表（`per-triangle (normal)|per-strip`）③改值/移动只置 `dirty` 没置 `page_dirty` → 画面不刷新（看起来"按键无效"） | 现在选项显示、改值、刷新都正常 | 同上 | **教训**：`dirty`（整帧）与 `page_dirty`（页面纹理）是两个开关，页面内容变化两个都要置 |
| 2026-12-05 19:26 | **修复** | **DSperate / PPSSPP 无 ROM 启动失败** | `run.sh` 直接传 `"$1"`，无参数时变成空参数 → DSperate 报"文件无法读取"并退出。改为 `if [ -n "${1:-}" ]` 才传参 | DSperate 无 ROM → DS 固件菜单；PPSSPP 无 ROM → 主界面 | `/apps/emulators/nds2/run.sh`、`psp/run.sh` | 空字符串参数 ≠ 无参数 |

| 2026-12-05 20:00 | **新功能** | **核心设置中文化（自建词典，99% 覆盖）** | 上游核心**不带翻译**（实测 `SET_CORE_OPTIONS_V2_INTL` 的 `local` 全 NULL；Crowdin 翻译不落仓库）。自建 `/apps/emulators/conf/coreopts_zh.txt`（`K:键=中文` / `V:值=中文`），前端首开核心设置时加载，未翻译项自动"去前缀+下划线换空格"。覆盖 **462/466 = 99%**（8 机种，rpgmk 除外） | 核心设置界面中文可读，且**改词只需重启前端** | `conf/coreopts_zh.txt`、`frontend/z4os-shell.c`（`zh_load()`）、`frontend/coreopts_zh_src.txt`（生成源） | 术语按用户校对：**信号制式**（非"电视制式"）、**纹理细节**（非"Mipmap 过滤"）、过扫描区、记忆卡、光枪/准星 |
| 2026-12-05 20:02 | **优化** | **未翻译选项的可读化降级** | 原来直接显示裸键名（`flycast_vmu1_pixel_on_color`），改为**去掉核心前缀 + 下划线换空格**（`vmu1 pixel on color`） | 少数未覆盖项也不再难看 | 同上 | 前缀表：flycast_ / pcsx_rearmed_ / snes9x_ / genesis_plus_gx_ / gambatte_ / fceumm_ / fbneo- / mupen64plus- |
| 2026-12-05 20:05 | **文档** | **新增《核心选项中文词典》（机制+术语表+维护）** | 记录：为什么自建（Crowdin 不落仓库）、文件格式（K:/V:）、术语表（经用户校对）、重复模式规则、改词流程、rpgmk 例外 | 以后加机种/改词有章可循 | `Z4OS-核心选项中文词典.md`（新） | 生成源与选项全集都留在 `frontend/`，可复现 |

| 2026-12-05 20:08 | **修复** | **首页焦点乱跳（同一游戏出现在两行）** | 最近游玩与收藏都注册 `act=7`，`focus_find(7, idx)` 永远返回第一次出现的位置 → 焦点从下方收藏项跳到上方同款。改为**两行不同 act**：最近游玩 `act=7`、收藏 `act=17`，并给 `activate()` 加 `case 17`（收藏行也能直接启动） | 重复游戏允许保留，焦点各自独立 | `z4os-shell.c`（`home_row()` 增 `act` 参数） | 通用原则：**焦点标识 (act, idx) 必须全局唯一**；同一物品出现在不同区域要用不同 act |
| 2026-12-05 20:10 | **修复（2 处）** | **侧栏空分类导致空行 + 焦点跳回 NDS** | ①绘制用 `(i - first)`，`i` 是真实 chip 索引、`first` 是可见位置 → 位置算错出现空行 ②`nav()` 切机种时没跳过空分类，落到隐藏 chip 上焦点丢失 | 侧栏连续无空行，焦点按可见顺序移动 | `z4os-shell.c`（侧栏绘制 / `nav()` 的 `act==2` 分支） | 空分类隐藏是**绘制层**改动，导航层必须同步做 skip |
| 2026-12-05 20:12 | **调整** | **标签栏顺序：首页 / 游戏 / 软件 / 模拟器 / 其他** | 软件页（PM/OldBits/APPS）比模拟器设置更常用，两者对调；页面分发同步（tab2=软件、tab3=模拟器） | 常用入口前移 | `z4os-shell.c`（`TABS[]` + 渲染分发） | 会话里保存的旧 tab 号会错位一次，L1/R1 一次即恢复 |
| 2026-12-05 20:15 | **调整** | **模拟器页/核心设置页顶部对齐软件页** | 模拟器页首行文字 `px(64)→px(78)`；核心设置页标题 `px(26)→px(78)`、列表顶 `px(56)→px(112)` | 三页顶部文字基线一致 | `z4os-shell.c` | 基准值来自 `page_apps()` 的 `px(78)` |
| 2026-12-05 20:18 | **修复（回归）** | **PPSSPP 选 Vulkan 后重进变回 GL** | 不是 PPSSPP 的锅：白天改写 `psp/run.sh`（加"无 ROM 开界面"分支）时**丢了 3 样环境** —— `LD_LIBRARY_PATH=/apps/libs/sdl2/lib`（少了 `/lib`，落到系统 SDL）、`:/usr/lib:/lib` 尾巴、`VK_ICD_FILENAMES` + `VK_ADD_IMPLICIT_LAYER_PATH`。系统 SDL 无 Vulkan 窗口支持 → `SDL_CreateWindow` 失败 → PPSSPP 回退 GL 并把 GL 写回配置 | 恢复原版环境后，Vulkan 设置可保存（实测退出后 ini 仍为 `GraphicsBackend = 3 (VULKAN)`） | `/apps/emulators/psp/run.sh` | **教训：改启动脚本前必须 diff 备份**；隐性依赖（库路径/ICD/层路径）漏一条就表现为"某功能莫名失效"。当时唯一备份是改写后的版本，靠 `build-ppsspp-gles.sh`/`fix_gpu_launchers.sh` 与文档记录才复原 |
| 2026-12-05 20:22 | **新功能** | **核心设置：Y = 恢复本机种默认** | 删除 `/data/config/coreopts/<sys>.conf` 并重新加载，底部提示更新为 `←→ 改值  A 下一个  X 精简/全部  Y 恢复默认  B 返回` | 用户改乱后一键复原（FBNeo 事故后补） | `z4os-shell.c` | 覆盖文件本身可随时删，`launch.sh` 读不到就用核心默认值 |
| 2026-12-05 20:25 | **新功能** | **核心设置精简模式（默认只显示常用项）** | 白名单 `/apps/emulators/conf/coreopts_common.txt`（一行一个 key）；前端加载时标记 `common`，`coreopts_visible()` 生成可见列表；`X` 切换精简/全部；标题显示 `N 项（常用/全部）` | 466 项 → 常用 91 项，界面不再淹没 | `z4os-shell.c`、`conf/coreopts_common.txt` | 可见列表用 `copt_vis[]` 间接索引，`core_sel` 改为相对可见列表 |
| 2026-12-05 20:28 | **调整** | **RPGMK 从核心设置移除** | 314 项基本是 EasyRPG 的游戏文件列表，不给用户改；`coreopts_index_scan()` 遇到 `[rpgmk]` 直接跳过 | 模拟器页只剩 8 个机种磁贴 | `z4os-shell.c` | 数据仍留在 `coreopts.txt`（其他用途可用） |
| 2026-12-05 20:32 | **优化** | **非默认值橙色高亮 + FC 精简** | 值颜色：改动过 `0xffc46b`（橙）、默认灰、选中强调色；FC 白名单砍掉光枪/高清素材包/内存初始值/NTSC 滤镜 | 一眼看出哪些选项被动过 | `z4os-shell.c`、`coreopts_common.txt` | — |
| 2026-12-05 20:36 | **优化** | **常用项压到 10~12 / 机种 + 核心选项去重** | 白名单从 116 条精简到 **91 条**（DC12/PS112/N6412/MD12/SFC12/FC9/GB10/街机12）；同时发现 `coreopts.txt` 里 FC 段每项重复 2 次（早期跑了两次），前端加载加**按 key 去重**，设备数据也 awk 去重（789→745 行，FC 44 项唯一） | 列表干净、无重复行 | `z4os-shell.c`、`conf/coreopts.txt`、`conf/coreopts_common.txt` | dump 脚本今后应按"每机种只跑一次"或先清空日志 |

| 2026-12-05 20:44 | **修复** | **DSperate 无 ROM 启动直接退出（退出码 2）** | 根因：DSperate **没有 BIOS/firmware dump 时只能直接引导游戏，进不了 DS 菜单**。卡上其实一直有 `/media/roms/BIOS/{bios9.bin,bios7.bin,firmware.bin}`，只是没接到 ini。已在 `dsperate.ini` 的 `[paths]` 插入 `bios9`/`bios7`/`firmware`/`games` 四项 | 无 ROM 启动现在能进真正的 DS 菜单（时钟取自主机、loader 卡可列 `/media/roms/ROM/nds` 的游戏） | `/media/roms/SAVES/nds2/.config/dsperate/dsperate.ini` | 顺带把 `[padhotkeys]` 的 `load_state` 改到 `mod+select`、新增 `screenshot = mod+rightshoulder`，消除 `load_state = mod+leftshoulder 与修饰键冲突` 的警告 |
| 2026-12-05 20:46 | **认知/决策** | **DSperate 设置入口的结论与排期** | DSperate **没有独立设置界面**：全部设置（布局/缩放/滤镜/音频/手柄/存档/金手指）都在**游戏中的暂停菜单**（`frontend/src/frontend/sdl/menu.cpp`），另有 `dsperate.ini` 与命令行参数。上游 [beebono/dsperate](https://github.com/beebono/dsperate)（GPLv3，CMake+Ninja+C++17+SDL2）。两条路：①改上游加 `--menu`（要交叉编译整包，且每次升级重打补丁）②**前端复刻设置界面**（读写 ini）。**用户决策：走 ②，列入后期美化项目，今日不做** | 模拟器页的 DSperate 磁贴定位为"进 DS 菜单"，设置入口另行复刻 | `Z4OS-待办清单.md`（P2 #7） | 验证工具：新增 `frontend/z4padprobe.c`（SDL 手柄按钮/绑定探测）、`frontend/z4inject.c`（uinput 注入，含定时脚本模式） |
| 2026-12-05 20:47 | **文档** | **新建《Z4OS 待办清单》（Living Backlog）** | 集中记录 P0 系统侧 / P1 功能 / P2 美化 / 暂不做（有结论的），并把散落在接续点里的待办归并进来 | 以后"后期再说"的事有固定去处 | `Z4OS-待办清单.md`（新）、`文档索引.md` | 规则：完成一项划掉并写入日志；新想法先进清单再定优先级 |

| 2026-12-05 20:50 | **待办** | **DSperate 设置界面复刻（P2）** | DSperate 无独立设置界面，设置全在游戏内暂停菜单。计划：前端读/写 `dsperate.ini`（画面布局/缩放/滤镜/线性过滤/LCD 网格/音频/手柄/帧率），做成类似"核心设置"的页面 | 让用户不进游戏也能改 DSperate 设置 | 只动前端 + ini | 用户已决策：**先复刻，不改上游源码**；排入后期美化，今日不做 |
| 2026-12-05 20:50 | **待办** | **gba / gbc / saturn / wii 的核心选项导出（P1）** | 这 4 个机种 ROM 是 zip/chd/iso，dump 时加载路径不同，`Z4RUN_TRACE` 抓到 0 项 | 补齐核心设置入口 | 只动 `coreopts.txt` + 白名单 | 需要针对每种加载方式单独跑一次 dump |
| 2026-12-05 20:50 | **待办** | **NDS 暂停菜单热键验证（P1）** | 需在 DS 菜单画面按 L1+START，确认能否唤出 DSperate 暂停菜单（A 能 / B 不能 / C 进不去） | 决定模拟器页 DSperate 磁贴的定位 | 无 | 自动注入验证失败（SDL 键盘不支持热插拔、虚拟手柄未被采纳），只能手动确认 |
| 2026-12-05 20:50 | **待办** | **其他页设计（P0）** | 前端第 5 个标签仍为空占位；候选：文件管理器 / 系统信息 / 关机重启 / 屏保 | 补齐五页 | 只动前端 | 需先与用户对需求 |
| 2026-12-05 20:50 | **待办** | **中文化 DC / PortMaster（P2）** | 前端已中文，flycast 与 PortMaster 内部仍英文 | 体验一致性 | 视各自是否支持语言包 | flycast 核心选项已由我们词典覆盖，其自身菜单暂无解 |
| 2026-12-05 20:50 | **待办** | **每游戏独立核心设置（P2，用户推迟）** | 现阶段性能够用，用户认为可能不必按游戏设置 | — | 只动前端 | 用户明确"后面再说" |

> **待办汇总**：以上各项的详细说明、状态与"暂不做结论"统一维护在 [`Z4OS-待办清单.md`](Z4OS-待办清单.md)（Living Backlog）。

| 2026-12-05 21:00 | **修复** | **`saturn.conf` 是空文件（土星游戏根本无法启动）** | 排查发现 `/apps/emulators/conf/saturn.conf` 不存在/为空，`launch.sh` 直接报"缺配置"。补建：`KIND=libretro` / `CORE=mednafen_saturn` / `NEEDS=kms` / `EXTRACT=none` | 土星游戏现在能启动（顺带核心选项也能导出了） | `/apps/emulators/conf/saturn.conf`（新） | 备份：`/tmp/coreopts.txt.bak4` |
| 2026-12-05 21:02 | **新功能** | **GBA / GBC / Saturn 的核心选项接入（补齐 P1 #3）** | 三个机种重新导出：**GBA(mgba) 17 项 / GBC(gambatte) 32 项 / Saturn(beetle_saturn) 34 项**，追加为 `[gba]`/`[gbc]`/`[saturn]` 段（`coreopts.txt` 745→831 行）。白名单 +32 条（124 条），中文词典 +49 条（357 条） | 核心设置从 8 机种扩到 **11 机种**，常用项合计 **125 项** | `conf/coreopts.txt`、`conf/coreopts_common.txt`、`conf/coreopts_zh.txt` | 之前抓到 0 项的根因：①saturn.conf 空 ②gba/gbc 的 zip 中文名经 SSH 往返变 `?` 导致解压失败。**设备上必须用 glob 展开，别把文件名往返传** |
| 2026-12-05 21:03 | **结论** | **Wii 没有 libretro 核心选项可导** | `wii.conf` 是 `KIND=exec` → 走 Dolphin 独立版 `dolphin-emu-nogui`（无 GUI、无核心选项）。Dolphin 设置只能改 `/data/dolphin-home/.config/dolphin-emu/` 的配置文件 | Wii 不出现在核心设置里；若要做需单独做"配置文件编辑页" | — | 与 DSperate 同属"无独立 UI 的模拟器"，见待办 P2 #7 思路（读/写配置文件） |

| 2026-12-05 21:04 | **待办** | **反向贡献核心选项中文词典到上游（P3）** | 用户对比了 PC 版 RetroArch 的核心选项翻译，结论是"还不如我们自己做的"。我们的 357 条词典可反向提交到 flycast/mgba/gambatte/beetle_saturn/snes9x/pcsx_rearmed 等项目的 Crowdin。**背景：系统与前端本来也计划开源**，故一并列入 P3 | 回馈上游、提升生态整体质量 | 只涉及文档/翻译提交 | 代价：维护两条线（本地词典仍是主用）。同时补充 P3 另两项：开源发布准备（许可证盘点、不含 ROM/BIOS）、公开前清理硬编码信息 |

| 2026-12-05 21:10 | **修复** | **模拟器页磁贴高亮不跟随焦点** | 高亮用的是 `sel_emu` / `sel_core`，这两个变量**只在按 A 时**更新；方向键移动焦点时高亮不动。新增 `focus_is(act, idx)`，直接用当前焦点项判定 | 按键移动能看出选中哪个磁贴 | `z4os-shell.c`（`page_emu()`） | 通用教训：**画"选中态"要用焦点，不能用"最后按下的对象"** |
| 2026-12-05 21:11 | **优化** | **核心设置磁贴显示项数** | 副标题从写死的"核心选项"改为 `%d 常用 · %d 项`；`coreopts_index_scan()` 里顺带统计每机种总数/常用数（`copt_tot[]`/`copt_com[]`） | 进页前就能知道内容多少 | 同上 | 统计在扫描时一次完成，无额外 IO |
| 2026-12-05 21:12 | **修复** | **核心设置页可能整页空白无提示** | 某机种没有常用项时列表为空、界面像坏了。加空状态："该机种没有常用项 —— 按 X 显示全部选项" + 底部按键提示 | 空态可理解 | 同上 | — |
| 2026-12-05 21:14 | **修复** | **首页收藏行按 Y 无法取消收藏** | `fav_toggle_focused()` 只接受 `act==7`（最近游玩/游戏页），收藏行是 `act=17` → 被拒并提示"选中一个游戏再收藏"。改为接受 7 或 17 | 收藏行能正常取消收藏 | 同上 | 12-05 引入 act=17 时的疏漏 |
| 2026-12-05 21:18 | **优化** | **五页后台逐步预热（消除切页冷启动卡顿）** | 首帧之后空闲时**每轮渲染一页**（抑制 `SDL_RenderPresent`，不闪屏），把文字/卡片/封面纹理预热进缓存。实测冷启动首帧 189~263ms → 预热后切页恢复常态（平均 23~30ms/帧） | 切页不再卡顿，且不阻塞开机 | 同上（`prewarm_step()` / `tab_focus_sync()`） | 第一版是开机一次性预热，实测给启动加了 ~0.8s 阻塞，改成逐步 |
| 2026-12-05 21:20 | **修复** | **切页后焦点回"全部"但过滤仍是旧机种** | 切页硬编码 `focus_idx = 0` → 回游戏页焦点落在第 0 个 chip（全部），而 `sel_chip` 没变 → 高亮与实际列表不一致。新增 `tab_focus_sync()`：目标是游戏页时把 `want_chip_focus` 指向 `sel_chip`；4 个切页入口（L1/R1、q/e、顶栏点击）全部接上 | 焦点与过滤状态一致 | 同上 | — |

| 2026-12-05 21:32 | **修复** | **核心设置按 Y 恢复默认后显示"没有常用项"** | `coreopts_reset()` 调 `coreopts_load(core_sys)`，而 load 内部又 `snprintf(core_sys, sizeof(core_sys), "%s", sys)` —— **源与目标是同一块内存**，`snprintf` 属未定义行为，实际把 `core_sys` 写成空串，于是匹配不到 `[dc]` 段 → 0 项。两处加保护：load 先拷临时缓冲、reset 传局部副本 | 恢复默认后列表正常（值回默认、非默认橙色消失） | `z4os-shell.c`（`coreopts_load()` / `coreopts_reset()`） | 教训：`snprintf(dst, n, "%s", src)` 在 dst==src 时是 UB，必须用临时缓冲 |
| 2026-12-05 21:34 | **优化** | **核心设置改为窗口式（对齐设置页风格）** | 原来是整页列表；改为：全屏暗背景（黑 170）+ 居中 **760×512** 圆角面板 + 阴影 + 边框 + 标题分隔线；标题显示机种友好名（`sys_label()`：dc→DC、psx→PS1、fbneo→街机）+ `N 项（常用/全部）`；列表 **11 行**，选中行左侧紫色竖条 + 卡片底；底部按键提示 | 视觉与设置页统一，信息密度更合适 | `z4os-shell.c`（`page_coreopts()` 重写、`sys_label()` 新增） | 窗口尺寸按用户要求"比设置页 660×420 大一点"定 760×512；曾试过 860×620 偏大 |
| 2026-12-05 21:36 | **修复** | **核心设置窗口后面透出模拟器磁贴的焦点框** | 两处：①`page_emu()` 画磁贴时 `focus_is()` 仍生效 → 加 `!core_open` ②更关键的是 `render()` 末尾有个**全局焦点框 pass**（对所有页面统一画一圈紫色描边），它不认识模态窗口 → 条件加 `!core_open` | 弹窗期间只有窗口内部高亮，底图干净 | `z4os-shell.c`（`page_emu()`、`render()` 焦点框段） | 该 pass 是"页面无关"的公共绘制，模态窗口必须显式接管 |
| 2026-12-05 21:38 | **调试工具** | **新增两个截图用钩子** | `Z4OS_CORE=<sys>`：启动即打开该机种核心设置窗口；`Z4OS_SETLOCK=<idx>`：启动即打开设置页并锁定该项（传 `-1` 只开页不锁）。配合已有 `Z4OS_TAB` / `Z4OS_SHOT` 可**离线截图验证 UI 状态** | 不用手动按键就能截到任意界面状态，便于自查和回归 | `z4os-shell.c`（main 里两个 getenv 钩子） | 本轮 4 个 UI 问题都是靠"截图确认"发现并验证的 |
| 2026-12-05 21:40 | **尝试→回滚** | **设置页锁定高亮实验（已完全还原）** | 尝试给设置页做"更明显的锁定态"：锁定行加卡片底 + 紫框 + 紫色文字、待机/CPU 行同款、标题右侧动态提示（`调整中：←→ 改值 · A 解锁 · B 返回`）、锁定时忽略上下键、去掉分类行第二层焦点装饰。**用户看过后要求还原** | 已按 21:25 快照逐字节还原 `page_settings()` 与 `setting_slider()`（脚本比对一致） | `z4os-shell.c` | 保留的只有核心设置窗口那部分；设置页交互（A 锁定 + 高亮）列入待办重新设计。**教训：源码替换必须按"函数体大括号配对"定位** —— 本轮一次误把函数原型当函数体，删掉约 2000 行，靠快照恢复 |
| 2026-12-05 21:52 | **工具修复** | **备份脚本备注里的 `/` 会建出嵌套目录** | `backup-local.sh` 用 `backups/<时间戳>_<备注>/` 直接拼路径，备注含 `/`（如 "QA:5修1优化(高亮/收藏Y/预热/切页焦点)"）就变成多级目录，恢复时按名取不到。现在备注里的 `/ : ( ) 空格` 统一替换为 `_` | 快照目录扁平、可脚本化恢复 | `backup-local.sh` | 本轮恢复源码时就踩到了这个坑（靠 `find` 才定位到实际路径） |

| 2026-12-05 22:10 | **优化** | **设置页：A 锁定后提亮（焦点移动只留淡提示）** | 之前"锁定态"只有 10% 白框、几乎看不见；改为：**按 A 锁定**后该行提亮（半透明卡片 + 细边框），且**锁定后焦点移走仍保持**（按 `(act,idx)` 反查当前帧焦点矩形，不依赖焦点位置）；未锁定时保持原来的淡提示 | 一眼看出"哪一项正在被调整" | `z4os-shell.c`（`render()` 焦点装饰段、`activate()` 锁定处） | 首版把提亮画成不透明卡片 → 盖住了"亮度"文字和滑条；改半透明后文字清晰。另：圆角半径与焦点框不一致（8 vs 20）→ 统一为 20 |
| 2026-12-05 22:20 | **事故+修复** | **设备端 `z4os-ui` 被写成半截文件（49,152 字节）** | 一次工具调用被中断，`cat > .new` 只写了一半就 mv 覆盖了线上二进制（运行中的进程因已加载不受影响，但下次重启会启动失败）。重建并从源码部署恢复（254,848 字节），**md5 本地=设备核对一致** | 前端恢复正常 | `/apps/frontend/z4os-ui` | **教训：部署必须校验 md5**。为此新增 `frontend/deploy-ui.sh`：构建 → 上传 `.new` → **md5/大小校验** → 通过才覆盖 + 重启，不一致就放弃（线上文件不动） |
| 2026-12-05 22:22 | **工具** | **新增 `Z4OS_FOCUS=<n>` 调试钩子** | 启动后首帧把焦点移到第 n 项，配合 `Z4OS_SETLOCK` / `Z4OS_SHOT` 可离线截取任意焦点状态 | UI 回归验证更快 | `z4os-shell.c`（main 钩子 + 主循环应用） | 注意：用钩子强改焦点会与真实操作状态不同（曾被误读成 BUG），截图验证时要在无人操作时进行 |
| 2026-12-05 22:30 | **新功能** | **核心设置：A 选中后才可改值（防误触）** | 交互从"焦点所在项直接 ←→ 改值"改为：**A 选中**（卡片底+紫竖条+值变紫）→ ←→ 改值；**未选中时 ←→ 不改值、↑↓ 也不移动**；再按 A 取消；B 先取消选中再关窗。X/Y 随时可用 | 避免误触改坏核心参数（用户明确要求） | `z4os-shell.c`（`core_lock` 状态 + `activate`/`nav`/`go_back` + 绘制） | 与设置页的 A 锁定交互保持一致，两处操作习惯统一 |
| 2026-12-05 22:36 | **优化** | **核心设置底部提示简化** | 从 `A 选中/取消 ←→ 改值 X 精简/全部 Y 恢复默认 B 返回` 简化为 **`A 确认   B 返回   X 常用/全部   Y 恢复默认`** | 界面更干净（左右改值是习惯操作不必提示） | `z4os-shell.c` | — |

| 2026-12-05 22:46 | **改版** | **模拟器页扁平化（去掉分类，单行提示）** | 原来分"独立模拟器 + 核心设置"两块；改为**一个扁平网格**：顶部单行 `模拟器设置选项`，3 个独立模拟器 + 11 个机种核心共 14 项平铺；磁贴底部两行 —— 上行机种（PSP/PS2/NDS/DC…）、下行模拟器或核心名（PPSSPP/ARMSX2/flycast…）；激活统一走 `act=18`：前 3 个启动模拟器，其余打开对应核心设置 | 信息密度更合理，视觉更简洁 | `z4os-shell.c`（`page_emu()` 重写、`core_label()` 新增、activate `case 18`） | 长核心名精简：pcsx_rearmed→pcsx、genesis_plus_gx→genplus、beetle_saturn→beetle、mupen64plus→mupen64 |
| 2026-12-05 22:50 | **改版** | **模拟器页 / 软件页统一为方形卡片（177×177，3 行 5 列）** | 卡片从 177×130 改成正方形，为以后放图标预留空间；实测 3 行 × 5 列 = 15 个可放进 1024×768（`3×177 + 2×22 = 575`，可用约 600） | 两页视觉统一，最多容纳 15 项 | 同上 + `page_apps()` | 软件页同时只显示名字（去掉分类副标题） |
| 2026-12-05 22:55 | **新功能** | **图标支持（铺满 + 自动发现 + 裁透明边）** | ①图标来源：`config.json` 的 `icon` → `<启动脚本同名>.png/jpg/jpeg/webp` → `icon.*` → `<目录名>.*`；固定入口/模拟器/机种用 `/apps/assets/icons/<名字>.png` ②加载时**按 alpha 通道裁掉透明边**再拉伸铺满整块卡片（很多 PNG 图标带留白，等比缩放永远填不满）③底部压 `cover_title()` 的渐变遮罩 + 名字 | 有图标就是应用墙效果，没图标退回文字卡 | `z4os-shell.c`（`icon_fill_tex()`、`Soft.icon`） | wiliwili 实测：`config.json` 里 `"icon":"WiliWili/icon.png"` 直接生效 |
| 2026-12-05 22:58 | **优化** | **文字卡也压底部渐变遮罩 + 文字基准统一** | ①纯文字卡也画 `gradient_scrim(g,120)`（与图标卡/封面同一套），底部有层次 ②文字统一按 `cover_title` 的基准：单行在 `-30`、两行在 `-52/-30`，字号 13/14（之前软件页用 18 号居中、模拟器页 `-48/-26`，比图标卡高约 10px） | 图标卡与文字卡名字在同一水平线 | `z4os-shell.c`（两页绘制分支） | 教训：`text_ccy` 是"居中对齐"，`text` 是"顶部对齐"，混用会导致基线差半行 |
| 2026-12-05 23:05 | **新功能** | **网格页滚动（超 15 项按行滚动）+ 右侧细滚动条** | ①`page_emu()` / `page_apps()` 改为只画可见 3 行，`emu_top`/`soft_top` 按焦点行自动调整 ②新增 `grid_nav()`：方向键按索引移动（左右不跨行、上下跳 5），越界即停 ③切页回来用 `want_emu_focus`/`want_soft_focus` 恢复原选中项 ④滚动提示先用 ▲▼，随后按要求换成**与游戏页同款的右侧细滚动条**（3px 轨道 + 比例滑块） | 内容多了能翻，最多可扩展 | `z4os-shell.c`（`grid_nav()`、`tile_scrollbar()`、两页重写） | 用"临时 APPS 测试目录（16 项）"验证过滚动与滚动条，测试完已清理。**注意扫描只认 `APPS/<应用>/` 一层**，测试目录建深了会扫不到 |

| 2026-12-05 23:50 | **清理** | **移除 8 个未使用/别名的机种配置** | 前端没有分类的：`lynx` / `pce` / `ws` / `r18`（r18 是之前临时加的）；别名（有效配置与正式系统相同）：`easyrpg`(=rpgmk) / `mkxp`(=krkr) / `snes`(=sfc) / `ss`(=saturn)。全部 `mv` 到 `/data/config/removed-confs-20261205/`（可随时恢复） | conf 从 29 个减到 **21 个**，与前端「20 机种 + wolf」完全对齐 | `/apps/emulators/conf/` | 校验脚本确认前端所有机种都有 conf，无缺失 |
| 2026-12-05 23:52 | **新增** | **加 WOLF 分类** | `ROM/wolf/` 有游戏但没有分类入口，只在"全部"里出现。在 `SYS[]`/`ROMSYS[]`/`SYSC[]` 插入 `WOLF`（颜色 `0x9f8f6f`），位置在 RENPY 之后、Ports 之前；`sys_label` 也补了 `wolf→WOLF` | WOLF RPG 游戏有了独立分类 | `z4os-shell.c` | 分类总数 22 → **23**（全部 + 21 机种 + Ports） |

| 2026-12-06 00:20 | **新功能** | **图标正式接入（16 个机种/模拟器/软件图标）** | 用户提供 480×480 图标，本地统一缩到 **256×256 PNG** 后上传：`portmaster/oldbits` + 机种 `dc fc gb gba gbc md n64 nds psx ps2 psp sfc saturn wii`（原文件名 `ps1→psx`、`ss→saturn` 做了改名）。同时替换 APPS 里 wiliwili 的图标（原图备份为 `icon.png.bak`） | 模拟器页/软件页变成图标墙 | `/apps/assets/icons/*.png`、`/media/roms/APPS/wiliwili/WiliWili/icon.png` | **传输教训**：230KB+ 的单文件、3.8MB 的 tar 流都会卡住（多次超时）；缩到 ~90KB 后 16 个全部一次通过，且逐文件校验大小 |
| 2026-12-06 00:35 | **修复** | **图标边缘 1px 白线** | 用户反馈 wiliwili 图标最右有 1px 白线。`icon_fill_tex()` 在裁完 alpha 透明边后**再内缩 1px**（图像足够大时） | 边缘干净，不影响观感（用户已确认可接受裁剪） | `z4os-shell.c`（`icon_fill_tex()`） | 对所有图标生效 |
| 2026-12-06 00:38 | **修复** | **模拟器磁贴图标找不到（命名不一致）** | 图标按机种名提供（`psp.png/ps2.png/nds.png`），而代码原来按 `EMUS[].label`（`PPSSPP/ARMSX2/DSperate`）查找。改为：模拟器先试**机种名小写**，再退回 label | 三个模拟器图标正常显示 | `z4os-shell.c`（`page_emu()` 图标路径） | 机种（核心设置）仍按 sys key：`dc.png`、`psx.png`… |
| 2026-12-06 00:40 | **修复** | **图标卡出现重复机种名** | 图标本身已印机种名（PSP/PS2/DC…），界面又叠了一行"机种"，视觉重复。有图标时**只压核心名**（`cover_title`），无图标时仍两行 | 图标卡干净，无重复文字 | 同上 | 无图标的"街机"仍是两行文字卡 |

| 2026-12-06 00:46 | **补齐** | **街机（fbneo）图标补上，14 个磁贴全部有图** | 用户补了街机机柜图（480×480），本地缩到 256、上传为 `/apps/assets/icons/fbneo.png`（77.6KB，大小校验一致） | 模拟器页不再有文字卡，全部图标化 | `/apps/assets/icons/fbneo.png` | 图标目录现在 **17 个**（16 机种/模拟器 + 2 软件入口 = 实际 18 张，含 portmaster/oldbits） |

| 2026-12-06 00:48 | **修复** | **软件页图标直角露出（卡片圆角不贴合）** | 图标是矩形纹理直接铺满卡片，卡片圆角 20 → 图标直角露在外面（PortMaster/wiliwili 明显，OldBits 因边缘暗不明显）。修法：生成图标纹理时加**圆角 alpha 遮罩**（半径按卡片比例 `20/177`），边角 1px 抗锯齿 | 所有图标卡片的四角与卡片圆角完全贴合 | `z4os-shell.c`（`icon_fill_tex()`） | 对模拟器页同样生效；图标纹理按路径缓存，重启后生效 |

| 2026-12-06 01:40 | **优化** | **PS2 界面模式移除 gptokeyb（虚拟鼠标）** | 用户把 ARMSX2 切到"大屏模式"后手柄可完全操作界面，不再需要把手柄映射成鼠标。`ps2/run.sh` 删掉 gptokeyb 启动/清理/trap 全部逻辑，界面模式直接 `z4watch AppRun`；游戏模式不变。实测：ARMSX2 界面正常启动、**无 gptokeyb 进程** | 少一个常驻进程、少一层输入转换，界面响应更直接 | `/apps/emulators/ps2/run.sh`（旧版备份 `run.sh.bak_HHMM`） | `ui.gptk` 保留未删（万一要回滚）；`ps2.conf` 的 NEEDS 仍为 wayland |

| 2026-12-06 16:35 | **优化** | **无封面占位图换代（Zero4 OS 原创封面模板）** | 用户新做 20 张占位图（288×384），本地缩到 **192×256**（平均 94KB）上传，删除旧的 20 张 `text-*.png`；旧池子备份 `/data/config/covers-pool-backup-20261206.tar`。新图元素：顶部 `Zero4 OS` 标 + 原创角色插画 + `NO COVER` 标识 + 右下**通用分级角标 `ALL`** | 无封面游戏不再突兀，整体更像正经封面 | `/apps/assets/covers/pool/`（20 张） | 设计意图：`ALL` 是模仿分级标识的**通用角标**，刻意避开真实分级/角色形象，全套原创以规避版权与授权风险；**不要当 BUG 改掉** |

| 2026-12-06 16:40 | **性能修复** | **快速翻页卡顿（封面反复解码）** | 根因：真实封面是 300~800KB PNG，单张解码 **200~300ms**；内存缓存只有 **24 张**（一屏 10 张，翻 3 屏就淘汰重解）→ 翻 4~5 页开始卡。修法：①**封面缩略图磁盘缓存**：首次解码后裁 3:4 + 降采样到 240×320，写到 `/data/cache/coverthumb/<哈希>.png`，以后只读小图 ②内存缓存 **24 → 64**（34 个游戏全部装得下，不再淘汰）③`Z4OS_WARM_COVERS=1` 一次性预热钩子 | 快速翻页不再卡顿（用户实测确认） | `z4os-shell.c`（`cover_thumb_path`/`downscale_rgba`/`warm_covers`） | 实测：34 张全解码 **3594ms**；读缩略图 **1316ms**（含建纹理 ~38ms/张）。缩略图共 33 张 / 6.5MB |
| 2026-12-06 16:38 | **修复** | **缩略图写不进 `/data/cache`** | 代码用单层 `mkdir("/data/cache/coverthumb")`，但父目录 `/data/cache` 不存在 → 静默失败（预热报"34 张成功"但目录里 0 张）。改为先建父目录，并给 `stbi_write_png` 失败加日志 | 缩略图正常落盘 | 同上 | 教训：单层 mkdir 不建父目录，失败要打日志 |

| 2026-12-06 16:50 | **修复** | **模拟器页图标卡缺少机种文字** | 之前为了消除与图标内印的机种名重复，有图标时只压核心名；用户要求**机种行要显示**。现在图标卡也恢复两行：机种（`-52`，13px，浅灰）+ 核心名（`-30`，14px），底部遮罩从 120 加深到 **150** 保证文字可读 | 每个磁贴都能看到机种 + 核心名 | `z4os-shell.c`（`page_emu()` 图标分支） | **更正**：图标素材本身无任何文字（纯设备图，规避版权）；之前看到的"重影"其实是我们自己叠的文字，误判为素材自带 → 两行布局就是正确形态，无需再改 |

| 2026-12-06 17:05 | **文档** | **新增《开源素材与许可证清单》** | 为开源做准备，把素材边界写清楚：①**红线**（ROM/BIOS/商业封面/官方 logo 不入库）②原创素材（图标 17 张、占位图 20 张均为自制、无文字无官方标识）③第三方组件许可证（SDL2 zlib、stb MIT/PD、文泉驿 GPLv2+字体例外、各模拟器核心 GPL、**Mali 用户态驱动为专有不可开源**）④商标指示性使用说明 ⑤发布前 7 项待办 | 开源时不会误带有版权/授权风险的素材 | `Z4OS-开源素材与许可证清单.md`（新）、`文档索引.md` | 待用户决定项目自身许可证（建议 GPLv3 与生态一致，或 MIT 更宽松）；字体实测为 `wqy-zenhei.ttc` |
| 2026-12-06 17:02 | **更正** | **撤回"图标带机种文字"的错误结论** | 之前误把界面自己叠的"机种"文字当成图标素材里印的，据此删掉了机种行。经查图标为**纯设备图无任何文字**（用户专门规避版权生成），两行布局（机种+核心名）是正确形态，已恢复 | 模拟器页显示正确 | `z4os-shell.c` | 教训：判断素材内容要直接看原图（`qa_icon_dc.png` 已核对） |

| 2026-12-06 17:07 | **新功能** | **其他页：独立的磁贴动作 + 关于页（开源协议与声明）** | ①修复隐藏 BUG：其他页磁贴原来复用 `act 9`（软件页的启动动作），按 A 会**启动软件**；改为独立 `act 19` ②按 A 的行为：显示与声音→设置窗口、关于→关于窗口、其余→提示"该功能还在做" ③新增 `page_about()`：可滚动模态窗口，内容从 **`/apps/assets/legal/about.txt`** 读取（改文案不用重编译），含项目介绍/开源协议/第三方组件/厂商二进制声明/商标声明/素材声明 | 关于页能真正展示开源协议与声明；其他页不再误启动软件 | `z4os-shell.c`、`/apps/assets/legal/about.txt`（新，40 行） | 内置兜底文案（文件缺失时也能显示）；`Z4OS_ABOUT=1` 可直开关于页截图 |
| 2026-12-06 17:09 | **修复** | **模态页漏出底层焦点框（关于页）** | 和核心设置同样的问题：`render()` 末尾的全局焦点框 pass 不认识新模态页 → 条件加 `!about_open` | 关于页干净 | 同上 | 以后每加一个模态页都要记得加这个条件（已连续踩两次） |
| 2026-12-06 17:10 | **优化** | **关于窗口尺寸与核心设置统一** | 860×600 / 14 行 → **760×512 / 12 行**，标题/分隔线/底部提示的边距也与核心设置窗口对齐 | 两个模态页视觉一致 | 同上 | — |

| 2026-12-06 17:15 | **排查/结论** | **"点击关于却启动 PS2" 的排查结论** | 现象：其他页点"关于"启动了 ARMSX2 并载入《传颂之物》。加 `Z4OS_TRACE_ACT` 日志复测：**`activate act=19 idx=7 tab=4` → 正确打开关于页，无任何启动**。17:11 那两次 `rc=200 → 启动游戏: ps2` 发生在**部署切换窗口**（当时 `launch.json` 残留着上一次的 PS2 游戏），新实例启动后被 supervisor 当成本次请求执行 | 当前行为正确；其他页不会启动软件/游戏 | `z4os-shell.c`（`activate` 日志改为 `Z4OS_TRACE_ACT` 开关） | 教训：部署/重启期间不要操作机器；`launch.json` 是"最后一次启动请求"，残留时异常退出会被误执行 |

| 2026-12-06 17:38 | **认知/根因线索** | **全局性能劣化的根因线索：CPU 实际降频但报告仍显示满频** | 用户抓到：机器在劣化状态下 **CPU 实际频率被降下去了，但频率报告仍是满的** → 之前所有"温度/占用/频率看起来正常"的观测都是假象，这是长期没找到劣化根因的关键原因。**具体触发条件仍在查**（疑似温控/电源管理/固件级降频） | 排查方向从"看起来正常"改为"必须直接读 `/sys/.../scaling_cur_freq` 并做长时采样" | — | 与《Z4OS-整机性能劣化-交接系统侧.md》联动；后续测性能必须记录真实 cur_freq 曲线 |
| 2026-12-06 17:40 | **调整** | **CPU 第 4 档「省电」改为「均衡 1.8GHz」** | 原"省电"用 `powersave` governor 锁 408MHz —— 除前端外几乎什么都跑不动，且游戏启动时只改 governor 不改频率上限，等于游戏也被锁 408。改为：`z4os-cpu-oc off` 回 stock 上限 → **锁 min=max=1800000** → governor=performance。实测 1800MHz 可长期稳定不降频，作为低功耗/兜底档更实用 | 低功耗档真正可用；也避开"降频后性能塌陷"的坑 | `z4os-shell.c`（`cpu_mode_apply()` 第 4 档、新增 `cpu_set_freq_fixed()`、模式名改为「均衡 1.8GHz」） | 实测：`scaling_min=max=1800000`、governor=performance、`/data/config/cpu-oc` 无标记；设置页文案已更新 |

| 2026-12-06 17:39 | **新功能** | **其他页「系统信息」页** | 模态窗口（760×512，与关于页同规格），11 行只读信息：前端程序体积、内核版本（`uname`）、运行时长（`/proc/uptime`）、内存（`/proc/meminfo` 可用/总量）、三个分区占用（`statvfs`：/apps、/data、ROM 卡）、屏幕与视频栈、当前 CPU 频率+档位、最高温度（遍历 `thermal_zone*`）、游戏库/收藏数。`B` 返回 | 用户可自查内存/存储/温度/频率，排查问题不用连电脑 | `z4os-shell.c`（`page_sysinfo()`、`human_size()`、`fs_usage()`）；新增头文件 `sys/statvfs.h`、`sys/utsname.h` | 值随每次重绘刷新；`Z4OS_SYSINFO=1` 可直开截图。实测：1800MHz / 50.1°C / 内存 1.7G 可用 / ROM 卡 24.7G 已用 |

| 2026-12-06 18:05 | **重构** | **其他页精简为 3 项（去重）** | 用户确认：与设置页重复的「显示与声音」「网络」删掉（设置页为准）；「主题」「存档管理」「金手指」暂不做。其他页改为 **3 列磁贴**：系统信息 / 按键测试 / 关于 | 其他页不再和设置页功能重叠，语义清晰 | `z4os-shell.c`（`page_other()`、`case 19` 重新映射 0/1/2） | 设置页保留显示/声音/手柄/网络/系统五个分类 |
| 2026-12-06 18:06 | **新功能** | **其他页「按键测试」页（诊断用）** | 模态窗口：17 个按键方块（A/B/X/Y、L1/R1/L2/R2、方向键、SELECT/START/HOME/L3/R3，标注内核键值）+ 4 条摇杆轴（X/Y/RX/RY，±1800 映射成条形）；按下实时点亮。`pad_read()` 新增**原始按键状态记录**（`pad_raw[KEY_MAX+1]`）与 `EV_ABS` 采集，仅在按键测试页打开时触发重绘 | 可当场验证手柄每个键/摇杆是否正常，排查输入问题不用连电脑 | `z4os-shell.c`（`page_input_test()`、`pad_read()` 原始状态记录） | 布局 5 列 4 行；`Z4OS_INPUTTEST=1` 可直开截图 |
| 2026-12-06 18:09 | **修复（严重）** | **其他页越界导致前端 SIGSEGV 崩溃循环** | 改其他页循环边界时**字符串替换误匹配**：`for (i<8)` 实际没改到（`items[]` 只有 3 项 → 越界读 `items[3..7]`），反而把**温度扫描循环** 8→3 改错了。supervisor 日志连续 `rc=139`（18:08:40/44/47、18:09:25/29/32） | 两处修正后正常；温度行恢复遍历 8 个 zone | `z4os-shell.c` | **教训**：批量替换必须带足够上下文（如函数内上文），改完逐处 diff 校验；裸 `for (int i = 0; i < 8; i++)` 这种串极易误匹配 |

| 2026-12-06 18:15 | **优化** | **按键测试页独享输入 + SELECT+START 退出** | 问题：测试页打开时按键仍驱动前端（按 A/B 会顶掉页面）。改为 `pad_read()` 在测试页打开时**记录原始状态后直接 continue**（吞掉所有按键/摇杆事件，不派发前端动作），仅 **SELECT+START 同时按下**关闭页面；打开时清零 `pad_raw`/`pad_ax` 避免残留；顶部/底部提示改为 `SELECT+START 退出`。用户实测确认功能完整 | 测试页可放心按任意键，不会误操作前端 | `z4os-shell.c`（`pad_read()`、`page_input_test()`） | 底部通用状态栏保持常显（用户确认那是通用逻辑，不需要隐藏） |

| 2026-12-06 18:24 | **新功能** | **设置 → 网络：Wi-Fi 扫描 / 连接 / 密码输入** | ①设置「网络」分类显示**当前 SSID + IP**（`wpa_cli status` + `ip addr`，`\xNN` 转回 UTF-8，中文 SSID 正常）②「扫描并连接 Wi-Fi …」打开列表：`wpa_cli scan` + `scan_results`，去重、信号 4 格、加密/开放标记 ③选中加密网络 → 虚拟键盘输密码 → **写 `/boot/wpa.conf`** → 后台跑既有 `/usr/bin/z4os-wifi.sh`（含 DHCP 与 3 次重试），**不改开机逻辑** | 机器上可直接换 WiFi，不必再改 /boot/wpa.conf | `z4os-shell.c`（`page_wifi()`、`wifi_scan_start/read`、`wifi_connect()`、`hex_unescape()`、设置页网络分类、`case 25`）；沿用 `/boot/wpa.conf` + `z4os-wifi.sh` | 密码明文显示（用户选择）；`Y 完成 / START 取消 / B 退格`；`Z4OS_WIFI=1`、`Z4OS_WIFI_OSK=1` 可截图 |
| 2026-12-06 18:31 | **优化** | **虚拟键盘压扁（高度 420→300）** | 用户反馈 OSK 整体偏高、按键可更扁。面板 `px(420)`→**`px(300)`**，边距 18→12、间隙 6→4，输入框 `-64/52`→`-54/44`；底部提示移入面板内部（行区预留 16px），不再压住设置页文字 | 键盘更紧凑，不遮挡上方内容 | `z4os-shell.c`（`osk_draw()`、`osk_layout()`） | 提示文案保持 `A 输入 · B 退格 · X 切大小写 · Y 完成 · START 取消` |

| 2026-12-06 18:38 | **修复** | **虚拟键盘打开时焦点仍在前端（方向键/A 穿透到下层）** | 原因：我把 Wi-Fi 列表的判断写在了 `osk_open` 之前 —— 键盘弹出后 `↑↓` 还在移动网络列表、`A` 还在触发连接。修法：`nav()` 与 `activate()` **最前面**先判 `osk_open`（`osk_nav` / `osk_activate` 直接返回）；`X` 在键盘打开时切大小写 | 键盘真正"接管"输入 | `z4os-shell.c`（`nav()`、`activate()`、`pad_read` case 307） | 教训：**模态层判断的顺序 = 优先级**，新模态一定要插在最前面 |
| 2026-12-06 18:41 | **优化** | **OSK 标准键盘化定版** | 按用户要求照搬标准键盘逻辑、去掉提示条：①删掉 `123`（顶部已有数字行）②删掉 `Caps/Ctrl/Alt/Tab`③删掉右上角 `⌫`（字体无字形且底部已有退格）④底部功能行 = **空格（宽）/ 退格 / 完成**⑤去掉底部提示条⑥面板 **420 → 272** | 键面自解释、更紧凑、更像真键盘 | `z4os-shell.c`（`OSK_R0/R1/R2/R4`、`osk_draw`、`osk_layout`） | 键位逻辑：↑↓←→ 移动、A 输入、X 切大小写（Shift）、B 退格、Y/完成 提交、START 取消 |

| 2026-12-06 18:43 | **优化** | **OSK 按键归到标准位置** | 用户指出"完成=回车、退格=退格"，按标准键盘布局调整：**退格**移到数字行最右（Backspace 位），**完成**移到 asdf 行最右（Enter 位，功能与回车一致，不多行输入），底部只剩**整条空格** | 键位符合直觉，不需要教学 | `z4os-shell.c`（`OSK_R0/R2/R4`） | 面板高度维持 272；键盘逻辑（↑↓←→ / A / X 大小写 / B 退格 / Y·完成 提交 / START 取消）不变 |

| 2026-12-06 18:52 | **重构** | **OSK 重写为 4 行标准键盘（补符号层）** | 用户要求：加符号输入、Shift 切层、去掉左 Shift、空格移到右 Shift 左边省一行、按键要像真键盘那样错位。重写整段 OSK：①**4 行**：数字行（含退格）/qwerty+\ /asdf+'（含完成）/zxcv+符号+空格+Shift②**两套表**：普通层 + Shift 层（大写 + 符号 `~!@#$%^&*()_+ {}|:"<>?`），几何完全一致③**统一 1u 键宽**，按标准键盘错位 `0/0.25/0.5/0.75u`④空格 2.6u 在右 Shift 左边⑤面板 272px | 输入体验接近真键盘，能输符号密码 | `z4os-shell.c`（OSK 段落整体重写：`O0-O3`/`P0-P3` 表、`OSK_TAB`、`OSK_INDENT`、`osk_layout/draw/nav/activate`） | `Z4OS_OSK_SHIFT=1` 可截图 Shift 层；键位逻辑不变（A 输入 / X 或 Shift 切层 / B 退格 / 完成 提交 / START 取消） |

| 2026-12-06 18:56 | **优化** | **OSK 四行右边缘对齐** | 用户要求 `\` 与「完成」加长、空格/Shift/退格收窄，让右侧对齐。第一次算错：**漏算了数字行开头的 `` ` `` 键**（那行是 13 键 + 退格），仍溢出 1u。改为以 **14.2u** 为共同右边界重算：退格 1.2 / `\` 1.95 / 完成 2.7 / 空格 2.4 / Shift 1.05，错位保持 0/0.25/0.5/0.75 | 四行右端（退格、`\`、完成、Shift）落在同一条线上 | `z4os-shell.c`（OSK 表宽度、`U = avail/14.2`） | 教训：布局算宽度要把首行所有键数数全，别只看字母键 |

| 2026-12-06 18:58 | **修复** | **OSK 里按 B 会退出到设置页（不是退格）** | `go_back()` 里 `wifi_open` 判在 `osk_open` 之前 → B 先把被键盘挡住的网络列表关了，看起来像"退出键盘"。修法：`go_back()` 最前面先判 `osk_open`（B=退格，空文本时不动作），删掉后面重复分支。至此 `osk_open` 在 **`nav()` / `activate()` / `go_back()` 三处都排第一** | 键盘真正独占输入 | `z4os-shell.c`（`go_back()`） | **规律（已第三次踩）**：模态层判断顺序 = 优先级；新模态必须插在最前，且 nav/activate/go_back 三处都要检查 |

| 2026-12-06 19:00 | **事故 + 设计修正** | **前端写 `/boot/wpa.conf` 导致设备失联（越界操作）** | 现象：让用户测试"断开后重新连接"，点「完成」后连不上；重启后也扫不到 WiFi，设备完全离线（ping 不通）。根因：我把 WiFi 凭据写进了 **`/boot/wpa.conf`**，密码一旦写错，开机脚本 `z4os-wifi.sh` 就再也连不上。**`/boot` 属于系统侧工作范围，前端不应写入** —— 这是设计错误 | 设备需系统侧恢复 `boot/wpa.conf`（或系统侧支持 `/data` 回退）；前端改为只写自己的目录 | 待改：`wifi_connect()` 写 `/data/config/wpa.conf`；新增 `/apps/frontend/z4wifi.sh` 负责应用；启动时自动补连；写入前备份 + 12 秒连不上自动回滚 | **教训**：跨界写目录（尤其 boot）必须先确认归属；WiFi 凭据这种"错了就失联"的状态，必须备份 + 失败回滚 |
| 2026-12-06 19:02 | **修复（代码已改，待部署）** | **WiFi 三大问题** | ①**扫描列表要按键才刷新**：主循环在扫描期间没触发重绘，`page_wifi()` 里的计时判断永远不执行 → 主循环加 `if (wifi_open && wifi_scanning) dirty = 1` ②**重启后扫不到 WiFi**：开机脚本失败时 supplicant 没起来，`wpa_cli scan` 无结果 → `wifi_radio_ensure()` 先 `ip link set wlan0 up`、检测 supplicant 没跑就拉起；仍为空则**回退 `iw dev wlan0 scan`** 解析（`signal:` / `RSN:` / `SSID:`）③**点完成连不上无反馈**：解码后的 SSID 去首尾空白、密码长度 <8 直接提示、连接后 **12 秒判定**并显示「已连接 / 连接失败」 | 三个已知问题在代码层已修 | `z4os-shell.c`（`wifi_radio_ensure()`、`wifi_scan_read()` iw 回退、`wifi_connect()` 校验、主循环自动重绘与状态轮询） | **设备离线，尚未部署**；源码已改完，网络恢复后立即构建部署验证 |

| 2026-12-06 19:39 | **接口接入** | **Wi-Fi 全面改走系统侧 `z4wifi` 命令（事故后重建）** | 系统侧 v13 提供 `/usr/bin/z4wifi`（`status` / `scan` / `connect <SSID>`（密码走 stdin）/ `apply` / `off|on`，失败自动回滚，凭据 `/data/config/wpa.conf` 0600）。前端按要求改造：①**删除**所有写 `/boot/wpa.conf` 的代码与自建 supplicant 拉起 ②状态解析 `z4wifi status` ③扫描后台跑 `z4wifi scan` 读 `/tmp/z4wifi_scan.txt`（`SSID|信号|wpa`）④连接用 `fork`+**stdin 传密码**执行 `z4wifi connect` ⑤每 2 秒轮询状态，`COMPLETED`+IP → 已连接，15 秒未成 → 失败（系统已回滚） | 前端不再越界、连接结果有明确反馈；实测列表能扫到 6 个网络 | `z4os-shell.c`（`wifi_status_load`/`wifi_scan_start`/`wifi_scan_read`/`wifi_connect`、主循环轮询、`page_wifi` 状态行） | 依据：《Z4OS/docs/平台接口约定.md》第 20 节 |
| 2026-12-06 19:37 | **修复** | **扫描列表一直空白（"没扫到网络"）** | `z4wifi scan` 实测要 **4 秒**，而前端只等 2.5~3 秒就判定为空。改为：结果为空且未超过 **12 秒**时保持"仍在扫描…"并继续轮询文件 | 列表在约 4 秒后自动出现 | 同上 | 教训：外部命令耗时不可假设，异步结果要"等到超时才判空" |

| 2026-12-06 19:50 | **排查/给系统侧** | **`z4wifi` 三个 BUG（导致前端连不上/假成功）** | 实测定位：①**镜像没有 `pkill`/`pgrep`** → `supplicant_up()` 的 `pkill` 静默失败 → 旧 supplicant 存活、新实例因 control interface 冲突退出 → `wpa_cli` 读到旧连接 → **假成功**（错误密码 2 秒"已连接"、rc=0）②`is_connected` 只看 `COMPLETED`+IP，不校验目标 SSID ③`z4wifi apply/on` 报 `line 75: SSID: parameter not set`（`do_apply` 没解析配置到变量）。证据与建议补丁已写入《平台接口-追加要求》**P0-6** | 前端已加防护：连接结果必须 `ssid == 目标` 才算成功，否则提示"连接 X 失败，已回滚到 Y" | 前端无改动（等系统侧修）；`Z4OS-平台接口-追加要求.md` 新增 P0-6 | 期间一次误测把 `/data/config/wpa.conf` 写成错误密码，已从 `/boot/wpa.conf`（只读）恢复，坏文件留档 `wpa.conf.bad_HHMM`；设备联网正常 |

| 2026-12-06 20:40 | **验证 + 调整** | **系统侧 v14 修复验证通过；前端连接超时放宽** | 系统侧 v14 修了 P0-6 三个 bug（`pidof`+`kill` 替代缺失的 pkill、等控制接口就绪、`is_connected` 校验 SSID、`do_apply` 解析配置、`do_connect` 幂等短路）。实测：①`z4wifi apply` rc=0 ②正确密码 connect 当前网络 → 即时 `已连接`（幂等）③**错误密码连另一个网络 LSJ202 → 15 秒失败、`已回滚到: 零肆の1800`、rc=1**，约 60~90 秒后网络完全恢复。因为回滚耗时可能超过前端 25 秒兜底，把前端超时放宽到 **120 秒**并改文案为「连接超时（系统仍在回滚，稍后看状态）」 | UI 不会在系统还在回滚时误报；失败/回滚链路可信 | `z4os-shell.c`（主循环连接超时 25s→120s） | 待用户实测 UI 连接（同网/异网/错密码三种） |

| 2026-12-06 20:45 | **发布策略** | **WiFi 失败提示中性化 + 提交发布版要求给系统侧** | 用户指出：回滚兜底只是开发期保险，**发布包不能带固定凭据（含其 WiFi 信息）**，正常语义应为"密码错 → 连接失败"。前端改动：失败提示改为中性的「连接 X 失败」，不再显示"已回滚到 Y"（不暴露旧网络）。给系统侧新增《平台接口-追加要求》**P0-7**：①发布镜像不得预置 `/boot/wpa.conf` ②出厂不含 `/data/config/wpa.conf(.bak)` ③回滚兜底做成开关，发布版默认关 ④日志不记 PSK ⑤发布打包脚本清理凭据 | 发布版语义正确、不泄露 WiFi 信息 | `z4os-shell.c`（失败提示）、`Z4OS-平台接口-追加要求.md`（P0-7） | 用户在测「回滚」场景时提出；正常连接（同网/异网）已实测通过 |

| 2026-12-06 21:25 | **新功能（待部署）** | **SSH 开关持久化** | 之前用 `systemctl start/stop dropbear`（重启恢复）。改为 **`systemctl enable --now` / `disable --now`**，开关状态重启后保持；提示文案也标明"重启后仍关闭/仍开启"。**设备当前离线，部署未完成**（构建产物 md5 600f7e59…，等设备回来上传） | SSH 开关语义正确（持久） | `z4os-shell.c`（`case 27`） | 已确认系统用 `dropbear.service` |
| 2026-12-06 21:23 | **认知** | **系统侧确认：没有常驻 WiFi 自愈进程；WiFi 开关暂不持久** | 系统侧回复：没有常驻自愈进程（之前 `apply ok` 是其它触发）；并提出**我们的 Wi-Fi 开关不持久**（重启会恢复为开），他们会新增持久的 `z4wifi` ON/OFF 接口，好了通知我们接入。当前前端开关仍是 `z4wifi off/on`（临时生效） | 等系统侧接口后改成读/写持久状态 | — | 接入时要改：状态显示用"是否启用"而非"链路是否 up"，开关调持久接口 |

| 2026-12-06 21:38 | **部署完成** | **SSH 开关持久化已部署** | `systemctl enable --now / disable --now dropbear`，设备在线后部署成功（活跃）。关闭后重启仍为关闭，需在 UI 或命令行重新开启 | SSH 开关语义正确 | `z4os-shell.c`（`case 27`） | — |
| 2026-12-06 21:40 | **安全审计** | **摸清当前 SSH 认证方式（供发布决策）** | `dropbear -F -R` 监听 22；**root + 公钥**：`/root/.ssh/authorized_keys` 仅一把 ed25519（指纹 `nMO2n/…`，注释 `z4os-debug`，即我们用的 `id_ed25519`）；**但密码登录也开着**（未加 `-s`，root shadow 里有 `$5$` 哈希）→ 知道 root 密码即可登录；主机密钥在 `/etc/dropbear/`（重刷镜像会重新生成）。私钥在 WSL `$HOME/.ssh/id_ed25519`（非 git 仓库，未被跟踪） | 发布前需收紧（见下条） | — | 建议：发布版禁密码登录或设强随机密码、出厂不带开发 key、固定 host key |

| 2026-12-06 21:45 | **发布策略（系统侧计划）** | **发布版将加系统通用密钥并清开发 key** | 系统侧计划：发布前添加一把通用密钥、清除开发 key，方便他人连接同时保护作者信息安全。前端侧提醒已写入 P0-9：通用密钥=万能钥匙，建议**出厂默认关闭 SSH**（我们的开关已持久化），并同步清理 WiFi 凭据与 wifi.log 里的个人 SSID；出厂建议"SSH 关 / Wi-Fi 开（无凭据）" | 发布安全策略更完整 | `Z4OS-平台接口-追加要求.md`（P0-9 补充） | — |

| 2026-12-06 21:50 | **发布策略定案** | **SSH 出厂默认保持开启（通用密钥 + 清开发 key）** | 用户说明：机器**没有有线连接 PC 的正常途径**，SSH 是小白唯一能和电脑通讯的通道，默认关掉等于断绝这条路；且是游戏机、信息泄露风险有限。定案：出厂 SSH 开启、随镜像发布通用系统密钥、清除开发 key、每台生成 host key；Wi-Fi 凭据仍必须清。前端"SSH 开关"保留（持久 enable/disable）供用户临时关闭 | 发布策略明确 | 修正 `Z4OS-平台接口-追加要求.md` P0-9（作废"默认关闭 SSH"方案） | 我之前的"默认关闭"建议与产品前提冲突，已改 |

| 2026-12-06 21:58 | **修复（待部署）** | **开关状态不刷新 + 关闭态扫描出转义 SSID** | ①**SSH/Wi-Fi 开关点完状态不变**：点完后只重绘一帧，`systemctl`/`z4wifi` 还没执行完 → 读到旧状态且之后无重绘。加 `net_pending` 机制：切换后 **6 秒内持续重绘**，状态自然落定 ②**Wi-Fi 关闭/掉线时 `z4wifi scan` 输出 `\xe9\x9b\xb6…` 转义 SSID**（系统侧 scan 的回退路径没解码），选中后连接必失败。前端加 `wifi_clean_ssid()` 兜底：含 `\xNN` 自行解码；并在开关为关时拦截连接、提示先开开关 | 开关状态即时反馈；中文 SSID 不再显示转义 | `z4os-shell.c`（`net_pending`、`wifi_clean_ssid()`、连接前开关校验） | **设备目前离线（Wi-Fi 开关被关），改动未部署**；同时给系统侧报 P0-10 |

| 2026-12-06 22:15 | **排查/工具改造** | **"重启前端"会把 WiFi 带掉（强相关）；部署改为不重启** | 用户反馈今天频繁掉线，且**不是误触开关**；时间上严格对应 `systemctl restart z4os-frontend`。已排除 supervisor/service 里的网络操作（supervisor 无 wifi 调用、service 无 ExecStopPost、`ExecStartPre=z4os-platform.sh` 只读 DRM）。怀疑 USB WiFi（aic8800 外挂模块）受重启瞬间的 USB/供电/调频扰动。**前端规避**：`deploy-ui.sh` 新增 `NO_RESTART=1`（只切换文件、不重启，下次开机生效），后续部署都用它 | 部署不再触发掉线 | `deploy-ui.sh`（新增 NO_RESTART 分支）、`Z4OS-平台接口-追加要求.md`（P0-11 待系统侧协助定位） | 已用该模式部署「SSID 兜底解码 + 开关刷新」修复（md5 e0dc0b91…，**下次开机生效**） |

| 2026-12-06 22:40 | **根因确认（系统侧）** | **前端重启导致 WiFi 掉线 = systemd cgroup 连带清理，v17 已修** | 根因：supplicant 若由**前端进程**拉起（`z4wifi connect/on`），会落在 `z4os-frontend.service` 的 cgroup；前端 restart 时 `KillMode=control-group` 把整个 cgroup 清掉 → supplicant 被杀且无人拉起 → WiFi 掉线、不自愈。以前 supplicant 由开机脚本（`z4os-wifi.service`）拉起，所以前端重启无影响 —— 这解释了"今天大改 WiFi 后才出现"。v17 改为独立单元 `z4os-wpa.service`（`Restart=always`），`z4wifi` 起停改走 `systemctl start/stop z4os-wpa` | 前端重启/游戏启动退出不再影响 WiFi | 系统侧 v17；说明文档《Z4OS-WiFi掉线排查-给前端.md》 | **实测验证**：重启前端后 supplicant pid 不变（1145）、cgroup=`z4os-wpa.service`、连接保持 COMPLETED、网关 ping ok |
| 2026-12-06 22:41 | **恢复** | **部署恢复"切换后重启"** | v17 修好后，前端重启不再影响 WiFi，`deploy-ui.sh` 恢复正常重启流程（`NO_RESTART=1` 保留作为应急选项） | 部署即时生效 | `deploy-ui.sh` | 本次重启同时让 22:12 部署的「SSID 兜底解码 + 开关刷新」生效（294,632 字节） |

| 2026-12-06 22:45 | **修复** | **SSH 开关"点了自己翻回开"：`/etc/systemd/system` 只读** | 根因：`systemctl disable --now dropbear` 报 `Failed to disable unit: File /etc/systemd/system/multi-user.target.wants/dropbear.service: Read-only file system` → 服务没停，1.5 秒后重新读状态又变回"开"。修法：不用 enable/disable，改为 **`systemctl stop/start dropbear` + 标记文件 `/data/config/ssh-off`** 做持久化；前端启动时按标记恢复（有标记 → stop，无 → start）。同时开关做**乐观更新**，点了立即反映 | SSH 开关行为正确且持久（用户实测通过） | `z4os-shell.c`（`case 27`、main 启动恢复段）、标记 `/data/config/ssh-off` | 镜像 `/etc/systemd/system` 只读，任何"改 unit 文件"的做法都行不通 |
| 2026-12-06 22:40 | **修复** | **WiFi 关闭卡顿** | 关闭后网卡 down，`z4wifi status` 变慢（每条命令等超时），而设置页每 2 秒轮询一次 → 界面卡。修法：关闭后 **8 秒内暂停状态轮询**（`net_hold_until`），开关本身乐观更新立即变色 | 关闭不再卡，开启也快（用户实测"很快"） | `z4os-shell.c`（`net_state_load()`、`case 26/27`） | SSH 开关过渡期 1.5 秒 |

| 2026-12-06 22:52 | **新功能** | **其他页「目录帮助」页** | 用户要求：告诉用户 ROM / 封面 / Ports / 软件应该放哪个目录。新增第 4 个磁贴「目录帮助」（其他页改为 4 列 4 项），打开模态窗口显示目录约定，内容从 **`/apps/assets/help/dirs.txt`** 读取（改文案不用重编译），缺文件时用内置兜底。覆盖：`/media/roms/ROM/<机种>/`、封面（同目录 `media/`，同名 png/jpg，也认 `images/`、`covers/`）、`/media/roms/ports/<游戏>/`（内含启动脚本）、`/media/roms/APPS/<应用>/`（config.json + 脚本 + 图标）、图标与占位封面路径、以及"放好后重启前端生效" | 用户可直接在机器上查目录约定 | `z4os-shell.c`（`page_dirs()`、`dirs_load()`、其他页 4 项、`case 19` 映射 0/1/2/3）；`/apps/assets/help/dirs.txt`（25 行） | `Z4OS_DIRS=1` 可直开截图；磁贴副标题改为「版本与硬件」「文件放哪里」避免拥挤 |

| 2026-12-06 23:00 | **收尾** | **今日收工：文档与快照补齐** | 补全《工作日记》12-06 段落、《接续点》「收工点」章节（设备状态/完成项/明天可接活/开工注意事项），并打收工快照 | 今日上下文完整可续 | `Z4OS-前端-工作日记.md`、`Z4OS-前端-接续点.md` | 今天共 52 条改动日志 |

| 2026-12-07 00:25 | **修复/诊断** | **软件页入口按"懒加载时卡未挂载"状态定死；PM 名字偶发异常** | 现象：插卡后软件页 PM 磁贴名字偶发变成某个 patapon 游戏路径；无卡时 OldBits 显示而 PM 不显示。根因方向：`scan_softs()` 是**懒加载**（第一次进软件页才扫），若那一刻卡未挂载/挂载慢，入口集合就按当时状态定死且不再重扫。修法：①**启动即扫**（`scan_library()` 后 `scan_softs()`）②进入软件页时检测 `/media/roms/APPS` 可访问性变化 → 自动重扫 ③扫描时打印每个入口的 `label/exec/script`（诊断日志） | 入口集合随卡挂载状态正确刷新；下次异常可直接从日志判断 | `z4os-shell.c`（`scan_softs()` 日志、main 启动扫描、`page_apps()` 挂载变化重扫） | 日志实测：`soft[0] PortMaster exec=1`、`soft[1] OldBits Hub exec=1`、`soft[2] wiliwili exec=1` |

| 2026-12-07 00:39 | **修复** | **软件页图标错位（PM 显示成 OldBits 图标）** | 无 ROM 卡时软件页只剩 1 项，但显示的是"PortMaster 名字 + OldBits 图标"。根因：图标赋值用的是 `softs[nsofts-1]`，当 OldBits 因脚本不在卡上而 `soft_add` 提前 return 时，`nsofts` 没变 → **oldbits.png 覆盖到了 PortMaster 上**。修法：记录 `add` 前后下标（`_before`），只有 `nsofts > _before` 才设图标；APPS 扫描里同样的写法（`access(ip) && nsofts > 0`）一并修正为 `nsofts > _nb` | 入口图标/名称一一对应；无卡时 PM 仍显示且图标正确（实测） | `z4os-shell.c`（`scan_softs()`、`scan_apps_dir()`） | 之前"PM 名字变成 patapon 路径"很可能也是同类越位写入；现已加启动日志 `soft[i] label/exec/script`，再犯可直接定位 |
| 2026-12-07 00:41 | **工具** | **`deploy-ui.sh` 偶发挂起（12 分钟无输出）** | 部署脚本在 `systemctl restart` 之后的等待步骤偶发卡住；本次改为手动流程（构建 → 上传 → md5 校验 → 切换 → 重启）一次成功。**待办**：给 deploy 脚本的每步加 `timeout` 保护 | 部署可靠性 | `deploy-ui.sh`（待改） | 手动部署命令已可用，必要时照做 |

| 2026-12-07 16:45 | **修复（回归）** | **RPGMK 游戏全部闪退 = 12-06 误删引擎别名 conf** | 现象：RPGMK 游戏进不去、ONS 同样闪退。排查：ONS 是 `run.sh` 硬编码 `SDL_AUDIODRIVER=pulse` 但镜像已无 `pipewire-pulse`（改 ALSA 后正常）；RPGMK 更关键——supervisor 日志报 **`launch: 缺配置 /apps/emulators/conf/mkxp.conf`**：前端按 `detect_engine()` 识别的**引擎名**选 conf（`mkxp`=Game.ini、`easyrpg`=RPG_RT.ldb、`r18`=NW.js package.json），而 12-06 清理时我把这三个当"别名"删了 | 从备份 `/data/config/removed-confs-20261205/` 恢复 `mkxp.conf`/`easyrpg.conf`/`r18.conf`，并核对对应实体存在（mkxp-z 43MB、easyrpg 14MB、r18/run.sh）。实测 `launch.sh mkxp <RPGMK 游戏>` 正常启动 | `/apps/emulators/conf/{mkxp,easyrpg,r18}.conf`、`/apps/emulators/ons/run.sh`（`SDL_AUDIODRIVER=alsa`） | **教训**：conf 有**两套命名空间** —— 机种分类名（dc/psx/rpgmk…）和引擎识别名（`mkxp`/`easyrpg`/`ons`/`renpy`/`r18`/`wolf`/`flash`）。清理 conf 时必须两套都保留；判断"无人引用"不能只看 grep 结果 |
| 2026-12-07 16:43 | **修复** | **ONS 闪退：音频后端 pulse 不存在** | `ons/run.sh` 写死 `SDL_AUDIODRIVER=pulse`，音频栈改造后镜像只剩 pipewire（无 pipewire-pulse）→ SDL 初始化失败 `rc=255`。改为 `alsa`（PSP 的 run.sh 早就是 alsa） | ONS 正常启动（用户实测通过） | `/apps/emulators/ons/run.sh`（备份 `run.sh.bak_16386`） | 其余 SDL 模拟器（PSP）本来就是 alsa；mark：以后新增 SDL 应用默认用 alsa |

| 2026-12-07 21:25 | **重大进展（系统侧）** | **全局性能劣化已解决 + TF 卡槽启用 UHS** | ①**全局劣化解决**（系统侧）——我方观察：`settings.json` 的 `cpu_mode=1` 但实际 `scaling_max_freq=1800000`、governor=performance，说明系统侧现在有限制/稳定工作点 ②**TF 卡槽可跑 UHS**：内核 `new ultra high speed SDR104 SDXC card`，总线 198MHz；实测**卡上 4.7GB ISO 顺序读 256MB 用 3 秒 ≈ 85 MB/s**（页缓存 256MB/s 级），比低速模式（约 20~30MB/s）提升明显 | PS2/NDS/PSP 大镜像加载更快；封面/资源读取不再是 IO 瓶颈 | 系统侧侧（本次前端无改动） | 待确认：劣化根因（电压/OPP/温控/DDR？）与 CPU 档位表是否简化为 2 档；后续可复测各模拟器加载时间 |

| 2026-12-07 21:30 | **根因确认（系统侧）** | **全局劣化根因：ATF 频率表与内核报告值不一致** | 系统侧定位：**ATF（ARM Trusted Firmware）频率表里 2016 档写的是 `2016000063`，而内核实际报 `2016000000`** —— 两者不匹配导致降频/劣化。修复后当前只有 **1800 / 2016** 两个频点，明天系统侧再加 **2206 OC** 档后交接。**今日不动 CPU 档位**，前端 UI 待 OC 档交接后一起调整 | 劣化问题闭环，CPU 频点收敛 | 系统侧侧（ATF 频率表） | 待办 #20：OC 档交接后统一调整前端 CPU 档位 UI |

| 2026-12-07 21:34 | **修复（内存越界）** | **软件页 PM 名字偶发变成游戏/封面路径 —— 根因：封面缓存数组越界** | 现象：PM 磁贴名字变成路径（先后出现过 patapon / 勇者斗恶龙 的封面路径 `/media/roms/ROM/ps2/media/…`），重启前端即恢复。根因：12-06 为让 34 个游戏封面全部缓存，把上限从 24 改成 **64**，但**只改了判断、没改数组**：`static Cover covc[24];` + `if (ncov < 64) slot = ncov++;` → 第 25 条起越界写入，正好覆盖相邻的 `softs[]`，把 `softs[0].label`（PortMaster）写成 `Cover.path`。修法：`#define COV_CACHE 64` + `covc[COV_CACHE]` + `ncov < COV_CACHE` | 名字不再乱；已用 `Z4OS_WARM_COVERS=1`（预热 34 张）复验，三个软件名全部正确 | `z4os-shell.c`（`covc` 声明与上限统一为 `COV_CACHE`） | **教训**：改"缓存上限"必须同时改数组尺寸；这类越界不崩、只悄悄写坏相邻全局变量，最难查。以后统一用 `#define XXX_CACHE N` 一处定义 |

| 2026-12-07 21:40 | **澄清/验证** | **EclipseKnight 不是文件损坏，是 RPG Maker MV（NW.js）** | 用户以为该游戏缺文件要重拷。实际目录为 `package.json` / `www/` / `port.ini`（`engine=MV`），是 **NW.js 打包的 RPG Maker MV 游戏**；之前报 `Data/Scripts.rxdata` 缺失是**我用 `rpgmk`（mkxp-z）方式强行启动**导致的假象。正确路径：`detect_engine()` → `r18` → `conf/r18.conf` → `r18/run.sh`（wayland + ANGLE GLES，profile 在 `/data/nwhome`）。实测在 cage(wayland) 栈下 `/opt/nwjs/z4os-nw` 正常启动（dbus 报错属环境正常噪声） | 无需重拷文件；MV 游戏走 r18 路径可跑 | 无（未改代码） | 12-06 恢复的 `r18.conf` 正好是这条路径的前提；分类仍显示在 RPGMK（按目录分类、按引擎启动） |

| 2026-12-07 21:48 | **重构（命名）** | **引擎名 `r18` → `rpgmk-mv`** | 用户指出 `r18` 容易被误解，实际它是 **RPG Maker MV（NW.js 打包）**。改动：①前端 `detect_engine()`/`is_game_dir()` 的引擎名改为 `rpgmk-mv` ②设备 `/apps/emulators/r18/` → `/apps/emulators/rpgmk-mv/` ③`conf/r18.conf` → `conf/rpgmk-mv.conf`（旧文件留档 `removed-confs-20261205/r18.conf.renamed`）④EXEC 指向新路径 | 命名直观；MV 游戏仍走 wayland+ANGLE GLES | `z4os-shell.c`（2 处字符串）、`/apps/emulators/conf/rpgmk-mv.conf`、目录改名 | 实测 `launch.sh rpgmk-mv EclipseKnight` → NW.js 正常启动。**系统侧若有引用 `r18` 的脚本/文档需同步改名** |

| 2026-12-07 21:50 | **新功能** | **PortMaster 游戏接入：识别 + 启动链路打通** | ①**识别**：PortMaster 的启动脚本放在 `ports/` 根目录（`Celeste.sh`），数据在同名子目录；新增"根目录 `*.sh` 也算游戏"的扫描（名字=脚本名，封面=`ports/<名>.png`），游戏库 34 → **36** ②**默认栈**：port 游戏默认 **kms**（实测 wayland 下 FNA3D 拿不到 GL，kms 下正常）③**启动环境**：注入 `controlfolder`/`HOME`/`XDG_DATA_HOME`/`PATH`/`LD_LIBRARY_PATH`，用 PM 自带 `bash`（镜像无 `/bin/bash`），`SDL_AUDIODRIVER=alsa` ④`/apps/emulators/portmaster/PortMaster/libs` 改指向卡上真正有 squashfs 的目录（原来指向空目录） | Celeste 实测：`mono Celeste.exe` 启动、`GAME DISPLAYED (5269ms)`、`DONE LOADING (12581ms)`，`gptokeyb` 自动拉起 | `z4os-shell.c`（`add_port_script`、`scan_port_dirs`、port 启动脚本）、`/apps/emulators/portmaster/PortMaster/libs` 软链 | `Celeste.sh` 打了临时补丁（controlfolder → `/apps/.../PortMaster`，备份 `.bak_pm`），等系统侧做兼容层后撤销 |
| 2026-12-07 22:20 | **需求（给系统侧）** | **PortMaster 路径兼容：卡挂载点 /storage/roms 软链 + PM 目录 bind mount** | PM 游戏脚本默认把 `controlfolder` 算成 `/storage/roms/ports/PortMaster`（我们挂在 `/media/roms`）→ 找不到 `control.txt`。**不改名**（改名成本：fstab + platform.json + 8 个 /usr/bin 脚本 + launch.sh 4 处 + 5 个模拟器 run.sh + 前端源码 13 处 + 脚本/文档几十处）。建议系统侧：①镜像里加软链 `/storage/roms → /media/roms`、`/roms → /media/roms`（根分区 ext4 支持；exFAT 卡内不支持软链）②开机 `mount --bind /apps/emulators/portmaster/PortMaster /media/roms/ports/PortMaster`（卡上那个目录只有 config/themes/libs，没有 control.txt） | 之后 PM 游戏脚本零改动即可运行，我方临时补丁可撤销 | `Z4OS-平台接口-追加要求.md` P0-12 | 根分区运行时只读 → 软链需打进镜像，或用 tmpfiles/mount unit 早期创建 |

| 2026-12-07 22:26 | **验证通过（用户实机）** | **Celeste（PortMaster）实机可玩** | 用户实机测试确认从游戏页 Ports 分类启动 Celeste 正常进入游戏（kms 栈 + PM 环境 + ALSA + gptokeyb）。至此 PortMaster 接入链路验证完成 | PortMaster 游戏可用 | 无（仅验证） | 等系统侧 P0-12 后可撤销 `Celeste.sh` 临时补丁 |

| 2026-12-08 20:00 | **修复（v23 副作用）** | **端口 bind 遮住 PM 运行时库 → 移到 bind 覆盖范围之外** | v23 的 `z4os-pmbind` 把 `/apps/.../PortMaster` bind 到 `/media/roms/ports/PortMaster`，而 PM 运行时库（1.9G / 51 个 squashfs）此前被我放在 `ports/PortMaster/PortMaster/libs`（**bind 目标内部**）→ 被遮住，`/apps/.../libs` 软链悬空 → Celeste 报 `mono: command not found`。修法：①`portmaster-libs/libs`（bind 之外）接收全部运行时库 ②`config/themes/pugwash.txt` 移到 `/apps/.../PortMaster`（ext4 可写）③`/apps/.../libs` 软链指回 `portmaster-libs/libs` ④重跑 `z4os-pmbind.sh` | 恢复原版 `Celeste.sh` 后实测：3 进程（bash/gptokeyb/mono），`GAME DISPLAYED 5422ms`、`DONE LOADING 13618ms` ✅ | 卡布局（libs/config/themes 位置）、`/apps/.../libs` 软链、`Celeste.sh`（还原，`.bak_pm` 已清理） | **教训**：卡上目录一旦被 bind/挂载覆盖，放在里面的数据会"消失"；运行时库应放独立目录 `portmaster-libs/` |
| 2026-12-08 19:56 | **验证** | **系统侧 v23 交付：P0-12 已实现** | 系统侧采纳建议并做得更省事：①根分区软链 `/roms → /media/roms`、`/storage/roms → /media/roms`（squashfs 内真实软链）②`z4os-pmbind.service` 把 `/apps/.../PortMaster` bind 到 `/media/roms/ports/PortMaster` ③`z4os-frontend.service` 加 `ExecStartPre=-/usr/bin/z4os-pmbind.sh` 做热插拔兜底 ④自检新增第 27 段 | `/storage/roms/ports/PortMaster/control.txt` 可达；PM 游戏脚本**零改动**即可运行 | 系统侧侧（v23） | 我方仅需把运行时库移出 bind 范围（见上一条） |
| 2026-12-08 19:56 | **新文档** | **CPU 三档接口（v22）** | 系统侧交付《Z4OS-CPU档位-给前端.md》：省电 1800 / 标准 2016 / 超频 2016+1.30V（AVS 顶到 ~2240 实测）。前端只调 `z4os-cpu-oc on/off/status`，**禁止**写 `scaling_*`；频率显示用 `实测等效`；含低电量 guard、`/boot/no-oc` 保护、3 次失败自动关闭 | 设备 v22 字段齐全（`saver_khz/stock_khz/oc_khz/oc_uv/temp_c`），`模式: 标准（2016）` 正常 | 待办 #20 进入实施阶段 | 已在文档末尾追加 Q1~Q6 给系统侧（省电档命令、实测等效显示、platform.json 路径、温度基准、guard 识别、v21 兼容） |

| 2026-12-08 20:18 | **测试（Silksong）** | **Silksong 起不来：缺 LÖVE 运行时（PM libs 无 love squashfs）** | 该 port 是两段式：Stage-1 用 LÖVE 设置页写 `launch_config.env`，Stage-2 才跑 `unityloader`。实测（kms + PM env + 自带 bash，`bash -x` 追踪）最后停在 LÖVE UI 的 `exec`，进程秒退。核查：`PM/libs` 里**没有任何 love squashfs**（只有 dotnet/godot/python/qt/renpy…），`love_ui/` 只有 `.lua` 无引擎二进制；另 `silksong/unityloader.libs` 也不存在 | 需 PM 联网安装该 port 时补齐依赖，或手动放 `love_*.squashfs` 到 `portmaster-libs/libs` | 无（仅诊断） | 失败信息被脚本重定向到 `/dev/tty0`，日志里只剩 `No sudo present.`（非致命）；`control.txt` 的 sudo 探测在无 sudo 时会走 `ESUDO=""` 分支，正常 |
| 2026-12-08 20:18 | **产品决议** | **CPU 档位定稿：3 档，默认省电 1.8G，去掉动态** | 用户决定：掌机负载变化大，动态调频跟不上会卡顿，因此只保留 **省电 1.8G（默认）/ 高频 2.0G / 超频 2.2G**。**现状阻塞**：`z4os-cpu-oc` 只有 `status/on/off/boot`，没有设置 1800 的命令（on 只管超频）→ 已在 CPU 文档第 9 节写明，并作为 Q1 的硬需求等系统侧回复 | 系统侧回复 Q1 后即可实现三档 UI | 待办 #20 | 文档：`Z4OS-CPU档位-给前端.md` §8 提问 + §9 决议 |

| 2026-12-08 20:54 | **新功能** | **CPU 三档 UI 实装（省电 1.8G / 高频 2.0G / 超频 2.2G）** | 按 V25 接口：①三档，去掉「动态」，**默认省电 1.8G** ②切档走 `z4os-cpu-oc mode saver\|stock\|oc`（旧版回退 `safe/off/on`）③频率显示用「档位标称」/`platform.json.cpu.nominal_khz`，不用瞬时值 ④状态改读 `/run/z4os/platform.json`（不再 `popen status`）⑤启动时以系统实际档位为准（`platform.json.cpu.mode`），不再用 settings 覆盖 ⑥无任何提示文字（用户要求：UI 只给三档） | 设置 → 系统 → CPU 模式 显示「省电 1.8GHz / 高频 2.0GHz / 超频 2.2GHz」；系统切档后 UI 跟随（截图验证 saver→stock） | `z4os-shell.c`（NCPU_MODE=3、CPU_MODE_NAME、`cpu_mode_apply` 异步化、`cpu_status_load` 读 platform.json、主循环延迟刷新、SETLOCK 调试钩子自动切 tab） | 待实机确认切换手感 |
| 2026-12-08 20:54 | **修复** | **切档卡顿（2.0 会卡住）—— 同步阻塞 UI 线程** | 原实现：按键处理里同步 `system("z4os-cpu-oc mode ...")` + 同步 `popen("z4os-cpu-oc status")` 读状态；实测命令本身 0~1s，但二者叠加在渲染线程里 → 界面"卡住"。修法：①切档命令**后台执行** `(cmd &)` ②乐观显示所选档位 ③2.5s 后主循环读 platform.json 回填真实状态 ④删掉 popen，改直接读 JSON 文件 | 切档不再阻塞渲染 | `z4os-shell.c`（`cpu_mode_apply`、`cpu_refresh_at`、主循环刷新块） | 实测 `mode stock` 1s、`mode saver` 0s；用户实机再确认 |
| 2026-12-08 20:50 | **验证** | **V25 上机验证** | `mode saver/stock/oc` 三档均生效（vdd 1075/987/1300mV，模式与持久化正确，`/data/config/cpu-mode` 写入）；`status` 已有「档位标称」「限频原因」；`/etc/z4os/platform.json` 软链存在；切档后 platform.json 自动刷新（v25） | CPU 三档链路全通 | 无 | **观察到一个小问题，反馈系统侧**：`限频原因` 一直显示 `freq_fallback ghz=0.168`，即使切到 2016/超频也不清除 —— 疑似开机时空载采样触发的回退原因未被重置，建议系统侧确认是否为残留状态 |

| 2026-12-08 20:57 | **调整** | **档位命名：省电 → 默认；首次启动默认 1.8G** | 用户要求"省电"改叫"默认"（更好听）。同时补上首启逻辑：`/data/config/cpu-mode` 不存在时自动应用 saver（1.8G），确保"默认档"名副其实 | 设置 → 系统 → CPU 模式 显示「默认 1.8GHz / 高频 2.0GHz / 超频 2.2GHz」；截图验证 | `z4os-shell.c`（`CPU_MODE_NAME`、启动首启判断） | 系统侧 `status` 仍用"省电"字样，前端解析按关键词匹配（省电→0），不影响 |

| 2026-12-08 21:01 | **问题反馈（系统侧）** | **`实测等效` 采样异常 → 超频档被误降为省电且不恢复** | v25 压测：4 核满载 12 秒，`scaling_cur_freq=2016000` 时 `实测等效` 仅 0.29~0.38 GHz（最低 0.046）；据此触发 `freq_fallback`，超频被自动降为省电（vdd 1300→1075），卸载后不恢复；`模式` 行在超频/省电间抖动，vdd 随之跳变，疑似 ocvol 反复加载；`限频原因` 残留不清。温度：纯 busy loop 满载达 77~81°C，接近一阶段墙 | 前端 UI 不受影响（只显示档位/标称），但**超频体验会被系统误降档破坏** | 已写进 CPU 文档 §10.1，附逐秒采样表与 4 条建议 | 已把设备恢复到 `mode oc`（vdd 1300mV，`/data/config/cpu-mode=oc`） |

| 2026-12-08 21:20 | **实测澄清** | **`cpuclk` 读数 ≈ 实际/4；超频抖动来自 DT 热保护（75°C trip）** | ①`cpuclk` 120M adds 空载 0.220s → 0.546 GHz，`×4≈2.18GHz` 与超频档吻合；单核负载读数不变（0.539），四核负载降到 0.25~0.41（采样线程被抢）→ 结论：模拟器单核场景**不会**误触发 `freq_fallback`，但判据本身不可靠 ②档位抖动根因：`soc-thermal` trip0=**75°C** 即用 `cpufreq-cpu0` 限频，单核负载 78~81°C 时在 2016↔1800 反复切换 ③`/run/z4os/cpu-cap` 残留 `freq_fallback ghz=0.046` | 前端 UI 无影响；超频体验受系统热策略影响 | 写入 CPU 文档 §10.2，附数据与 4 条建议 | 设备已恢复 `mode oc`；四核满载非真实场景（模拟器基本单核），用户确认不需担心温度墙 |

| 2026-12-08 21:25 | **产品决议+实现** | **本机型 CPU 只保留两档：默认 1.8G / 高频 2.0G（隐藏超频）** | 依据实测：OC 需 1.30V 稳住 2.2G，而本机 thermal passive trip 在 **75°C**；Celeste 2D 负载即达 79~80°C，被反复限频 → CPU 在 1800↔2016 抖动、帧时间不稳。决定：本机型只给两档；**超频保留给另一款有独立 CPU 散热的机型**。实现：`NCPU_MODE=2`、名称「默认 1.8GHz / 高频 2.0GHz」、apply 只映射 saver/stock；若系统残留 `oc` 标记则启动自动落回 `stock` | UI 只剩两档，截图验证；系统当前 saver | `z4os-shell.c`（NCPU_MODE、CPU_MODE_NAME、margs/fargs、启动同步、settings clamp） | OC 代码路径保留（`z4os-cpu-oc mode oc` 仍在，前端不暴露） |

| 2026-12-08 22:10 | **调研（Azahar/3DS）** | **Linux aarch64 只有社区 anylinux 构建；本机预期不可流畅，先做可行性验证** | 上游 azahar 2127.1 资产：Linux 只有 x86_64 AppImage；aarch64 仅 Android/macOS 平台；Linux aarch64 桌面唯一可用是 pkgforge `Azahar-2126.2-anylinux-aarch64.AppImage`（80.1MB，2026-11-01）。Mali 修复均已包含（最近 2024-11：older Mali performance workaround、gles mali crash、GL_MAX_TEXTURE_BUFFER_SIZE/Bifrost 64KB）。硬件对照：CPU 单核 A53@2.0 估计 PassMark 500~700 vs 要求 1800（最大短板）；GPU Vulkan ICD 存在；内存 2GB 临界。**预期：轻量 2D 15~25fps，3D 基本不可玩** | 产出《Z4OS-Azahar3DS-可行性评估.md》；正在下载 AppImage 实测 | 新增文档 | 需用户提供 `.3ds`/`.cia` ROM 才能实测帧率；若最终不可玩则记录为"本机型不支持 3DS" |

| 2026-12-08 22:40 | **调研补充（Azahar RF）** | **Azahar RF 为 Adreno 专用，Mali 不适用；路线仍用标准版** | `rfandango/azahar-rf` 自带 Turnip（Adreno Vulkan 驱动）并绑定 Adreno 特性 → Mali 无法受益；传闻性能数据均来自骁龙平台。可借鉴其 GPU 无关调优：关硬件着色器 + 保留 Shader JIT + 清 shader cache + 关右眼渲染 + 1x 分辨率 + Vulkan | 结论写入可行性评估 §6；待 ROM 到位按该配置首测 | 文档 | 设备当时离线（22:40 后），待恢复后继续 |

| 2026-12-08 23:05 | **实测（Azahar）** | **模拟器本体可运行，卡在加密 ROM（Azahar 不支持加密 ROM）** | 完成 AppImage FUSE 运行、cage/wayland 启动、核心初始化（Input/FS/CFG）、配置预置（关硬件着色器/关右眼/1x/Vulkan）、密钥部署（aes_keys/seeddb/boot9）。ROM `OR_1.4_R1.0_CHS.3ds` flags[7]=1（NoCrypto=0）→ 加密 → `Failed to determine system mode (Error 8)`。据 Azahar 2124.3 release note，加密 ROM 支持**永久禁用**，密钥无效 | 阻塞：需解密版 ROM；接入骨架（ROM 目录/run.sh/conf/AppImage/用户目录）已就绪可复用 | `Z4OS-Azahar3DS-可行性评估.md` §7；设备新增 `/apps/emulators/3ds/`、`conf/3ds.conf`、`/media/roms/ROM/3ds/`、`/media/roms/apps/azahar.AppImage` | 退出 Azahar 后已恢复前端（active，/data 370MB 可用）

| 2026-12-08 23:55 | **重大成果（3DS）** | **Azahar 在本机可玩（Pokemon OR，加密 ROM 已解密）** | ①加密 ROM：PC 侧 `3DS-Decrypt` 的 `decrypt_3ds.py` 解密（2GB/2 分钟，AES-128-CTR）→ NoCrypto=1 ②手柄：`gptokeyb` 映射成 Azahar 默认键位（3ds.gptk），实测生效 ③GPU：发现 900MHz OPP 错位（900000063），boost 改 800MHz 后卡顿明显改善 ④内存：实测 310~330MB 可用、无 OOM、zram 正常 → 非内存问题 ⑤实测 CPU 26~55%、温度 47~56°C、用户确认"能玩" | 3DS 可玩；已准备好接入前端模拟器页 | `/apps/emulators/3ds/{run.sh,3ds.gptk}`、`conf/3ds.conf`、`media/roms/ROM/3ds/PokemonOR.3ds`、`media/roms/apps/azahar.AppImage`、前端 `gpu_ddr_boost` | 待系统侧修 GPU OPP 后把 boost 恢复 900MHz |
| 2026-12-08 23:55 | **修复（影响所有模拟器）** | **前端 GPU boost 一直静默失败（900MHz OPP 错位 → 实际 300MHz）** | `gpu_ddr_boost()` 写 `900000000`，但该档位 OPP 实际是 `900000063`，`dev_pm_opp_set_rate` 失败 → GPU 卡 300MHz。改为 **800000000**（实测可用最高档）。影响 PS2/PSP/DC 等所有 3D 游戏 | 已部署（299,288 字节） | `z4os-shell.c` `gpu_ddr_boost()` | 系统侧修复 OPP 后可改回 900；DDR 频点实测全部正常 |

| 2026-12-09 00:05 | **调研（模拟器选型）** | **四个候选的 aarch64 可用性核查** | Flycast 独立版 / Ymir（SS）都有 pkgforge anylinux aarch64 AppImage（2026-12-02 构建）→ 可直接 FUSE 运行；DuckStation 官方提供 Linux ARM64 AppImage；RMG（N64）只有 Flathub aarch64 + AUR PKGBUILD，官方无 aarch64 AppImage → 需自编译或借 ROCKNIX 构建。建议尝试顺序：Flycast → Ymir → DuckStation → RMG | 写入《Z4OS-模拟器选型-待评估.md》§5 | 无（调研） | 待办 #23~#26 |

| 2026-12-09 21:25 | **系统侧通知（GPU 900 已修）** | **GPU 900MHz 档的 OPP 错位已修复，可把 boost 改回 900** | 根因与 CPU 2016 同源：固件（ATF）频率表每个域的最后一项被 OR 了 0x3F —— GPU 表是 `900000063`，而 DTB 的 gpu-opp-table 写的是 `900000000`，于是 `dev_pm_opp_set_rate` 找不到 OPP（-34），GPU 静默停在 300/800。系统侧已把 DTB 的 GPU OPP 改为固件精确值（`opp-900000063`，含 j-od 变体） | 设备实测：`available_frequencies` 出现 **900000063**；`max_freq` 可设 900000063（不再报 -34）；开机以来 `failed to find OPP` **0 条**（修复前每 ~100ms 一条，累计 1528）。系统侧已把 GPU 上限预置 900000063 待游戏验证 | DTB `fix-board-dts.py` 新增 4y 段 | **前端要改的**：`gpu_ddr_boost()` 里把 `800000000` 改回 **`900000063`**（注意不是 900000000！）；建议先跑一局 3DS/PS2 观察 5 分钟无掉帧、`dmesg | grep "failed to find OPP"` 为 0，再开放 UI 的 900 档。不稳可随时回退 800000000 |

| 2026-12-09 21:30 | **修复（系统侧）+ 前端自适应** | **GPU 900MHz 档位已由系统侧修复；前端改为 900 优先/800 兜底** | 实测设 900 → `cur=900000063`（实际时钟），dmesg 无 OPP 错误 → 系统侧修好了 OPP/时钟表。前端 `gpu_ddr_boost()` 改为：写 900 → `usleep(30ms)` → 读回 `cur_freq`，若 <850MHz 说明是旧镜像，自动退到 800；`apply-3ds-integration.sh` 的 run.sh 同逻辑（shell 版 `sleep 0.1` + 读回判断） | 新旧镜像都能拿到最高 GPU 频率 | `z4os-shell.c`（gpu_ddr_boost 自适应）、`apply-3ds-integration.sh` | 构建 299,328 字节，待部署（和 3DS 接入一起） |

| 2026-12-09 21:35 | **新功能（3DS 接入）** | **3DS 正式接入前端：游戏页机种 + 模拟器页 Azahar 磁贴** | ①`SYS/ROMSYS` 增加 3DS（NDS 之后）②`has_rom_ext` 增加 `.3ds/.cci/.cia` ③`sys_label`/`core_label` 增加 3ds ④`EMUS` 增加 `{ "Azahar","3DS","/apps/emulators/3ds/run.sh","wayland" }` ⑤`3ds/run.sh`：有 ROM → `-f` 全屏进游戏；无 ROM → 打开 Azahar GUI（设置用）⑥从 AppImage 提取 Azahar 图标生成 `covers/fallback/3ds.png`（63KB） | 游戏库 36 → **37**（PokemonOR 被扫到）；游戏页出现 **3DS 分类**；模拟器页出现 **Azahar 磁贴**；`launch.sh 3ds <rom>` 实测启动成功（gptokeyb + azahar -f） | `z4os-shell.c`（7 处）、`/apps/emulators/3ds/run.sh`、`/apps/assets/covers/fallback/3ds.png`、`apply-3ds-integration.sh` | GPU 自适应生效：实测 `900000063` + DDR 1056000000 |

| 2026-12-09 21:55 | **修复** | **3DS 退出后前端不回来：dwarfs 孤儿进程阻塞 cage** | 现象：SELECT+START 能退游戏，但前端不拉起。根因：AppImage 的 `dwarfs` 进程 `comm` 是 **`memfd:dwarfs`**，run.sh 里按 comm 匹配 `dwarfs` 杀不到 → 孤儿进程存活 → `cage` 不退出 → supervisor 一直等。修复：`kill_leftovers()` 改用 **cmdline 包含 azahar/dwarfs** 匹配（排除自身 PID）。另加：3DS 启动统一走 `z4watch`（SELECT+START 退出） | 实测循环：启动→杀 azahar→dwarfs=0 cage=0→GPU/DDR 还原→前端自动恢复（UI 14918） | `/apps/emulators/3ds/run.sh`、`frontend/apply-3ds-integration.sh` | 教训：`/proc/*/comm` 会被截断/带前缀，杀进程优先用 cmdline 匹配 |

| 2026-12-09 22:10 | **新工具** | **z4vmouse：临时虚拟鼠标（uinput）** | Azahar GUI 没有物理鼠标/触摸无法操作。gptokeyb 只能做移动不能做鼠标按键（虚拟设备 `comm=Fake Keyboard`、BTN 能力为空），因此自写 `z4vmouse`（C，uinput）：创建 `Z4OS Virtual Mouse`（REL_X/Y + BTN_LEFT/RIGHT/MIDDLE），读 `retrogame_joypad`：左摇杆移动光标（固定 60Hz 节拍、6px/拍、死区 250）、A=左键、B=右键、X=中键。退出由 z4watch 处理 | 实测可用："可以用了"；从模拟器页进 Azahar GUI → 虚拟鼠标操作 → SELECT+START 退出 → 前端自动恢复（真实 UI 路径验证通过） | 新增 `frontend/z4vmouse.c`、`frontend/bin/z4vmouse`、`/apps/frontend/z4vmouse`；`3ds/run.sh` GUI 模式改用它 | 初版按事件批次发移动导致"一卡一卡"，改固定 16ms 节拍后顺滑 |

| 2026-12-09 22:30 | **测试（Flycast 独立版）** | **GUI 可用但游戏 SIGSEGV（自带 Mesa zink/panvk 不稳）** | ①GUI/手柄：Flycast 2.7 anylinux aarch64 AppImage 可启动，SDL 原生识别 `retrogame_joypad`，虚拟鼠标可操作 ②BIOS：需放 `~/.local/share/flycast/{dc_boot.bin,dc_flash.bin}`，否则 REIOS 循环 ③游戏：读盘成功（Game ID）后 ~30s SIGSEGV；渲染栈为自带 Mesa `zink Vulkan 1.3 (Mali-G52 MESA_PANVK)`，缺 `VK_EXT_depth_clip_enable` ③强制系统 libmali（`/usr/lib/libEGL.so.1→libmali.so.1`）+ 自带其余库：进程静默退出（glslang/pulse 依赖混杂） ④中文文件名在设备 shell 下变 `?`，需 `find -exec` 或 ASCII 名 | 结论：DC 继续用 libretro core；独立版暂不接入。AppImage 保留（38MB），解包目录已删（省 210MB） | 新增测试产物 `/media/roms/ROM/dc/game.cdi`（斑鸠副本，可删）；`Z4OS-模拟器选型-待评估.md` §6 | 已恢复前端（active）、GPU/DDR 常态 |

| 2026-12-09 22:50 | **替换（DC）** | **Dreamcast 从 libretro 核心切换到 Flycast 独立版（Vulkan）** | ①新建 `/apps/emulators/dc-flycast/run.sh`：GPU 900 自适应 boost、`z4watch`（SELECT+START 退出）、GUI 模式自动启 `z4vmouse`、退出清理 flycast/dwarfs 残留 ②`conf/dc.conf` 改为 `KIND=exec`（旧文件备份 `dc.conf.core-bak`）③`flycast_libretro.so` 改名 `.disabled` 停用 ④前端 `EMUS` 增加 `{ "Flycast","DC",... }` 磁贴 ⑤删除 `conf/coreopts.txt` 的 `[dc]` 段（旧核心版磁贴来源，备份 `.bak.dc-removed`） ⑥Flycast 配置：**backend=vulkan**（Mali-G52 原生驱动，避开自带 Mesa zink 崩溃）、`FastGDRomLoad=yes`、`ShowFPS=yes`、`Resolution=480` | 实测：中文名 ROM（斑鸠.CDI）直接可启动、`Vulkan API 1.1 Device Mali-G52`、GPU 900MHz、退出后残留 0、前端自动恢复；模拟器页只剩一个 "DC Flycast" 磁贴 | `dc-flycast/run.sh`、`conf/dc.conf`、`conf/coreopts.txt`、`z4os-shell.c`(EMUS)、`/data/flycast-home/.config/flycast/emu.cfg` | 关键坑：Flycast 自带 Mesa zink/panvk 在 Mali 上约 30 秒 SIGSEGV；改用 `backend=vulkan` 后稳定。配置文件备份 `emu.cfg.before-reset` |
| 2026-12-09 22:50 | **测试（DC 设置调优）** | **Flycast 社区配置验证** | 按社区建议试：分辨率 480 native、FastGDRomLoad 开；额外调优尝试：640 分辨率（扛不住）、`AutoSkipFrame=1`、关 Fog/ModifierVolumes、`vsync=no` —— 其中**关 Fog 导致画面显示不全**，已全部回默认，保留 backend=vulkan / FastGDRomLoad / ShowFPS / Resolution=480；设置项交给用户后续在 GUI 里继续研究 | 当前为默认画质 + Vulkan，稳定 | `emu.cfg` | 用户后续自行在 GUI 调优；改完需正常退出才会写盘 |

| 2026-12-09 22:55 | **优化（DC 启动脚本）** | **Flycast GUI 支持原生手柄导航，去掉虚拟鼠标** | 用户确认 Flycast GUI 可完全用手柄操作 → `dc-flycast/run.sh` 不再启动 `z4vmouse`（Azahar 仍需虚拟鼠标，两套分开）。清理 `HELPER_PID` 逻辑与注释，`sh -n` 校验通过 | GUI 模式下由 Flycast 原生 SDL 手柄处理，无多余虚拟设备 | `/apps/emulators/dc-flycast/run.sh`（备份 `.bak.mouse`） | 结论：**Azahar GUI 需要虚拟鼠标，Flycast GUI 不需要** —— 以后接新模拟器先确认其 GUI 是否原生支持手柄 |

| 2026-12-09 23:35 | **替换（Saturn）** | **SS 从 mednafen_saturn 核心切换到 Ymir 独立版（Vulkan）** | ①新建 `/apps/emulators/saturn-ymir/run.sh`：BIOS 自动复制（sega_101/mpr-17933 → Ymir roms/ipl）、GPU 900 自适应、z4watch、GUI 模式启 z4vmouse、退出清理 ymir/dwarfs ②`conf/saturn.conf` → `KIND=exec`（备份 `saturn.conf.core-bak`）③`mednafen_saturn_libretro.so` 改名 `.disabled`、删除 `coreopts.txt` 的 `[saturn]` 段 ④前端 `core_label` saturn→ymir、`EMUS` 加 `{ "Ymir","SS",... }` | 实测 `launch.sh saturn` 启动成功（Ymir -f -d）、退出残留 0、前端恢复；用户确认"比核心强" | `saturn-ymir/run.sh`、`conf/saturn.conf`、`coreopts.txt`、`z4os-shell.c` | Ymir 默认后端已是 Vulkan（设置里可见）；土星负载重，CPU 2.0G 时温度到 74-75°C 触发降频 |
| 2026-12-09 23:40 | **修复（GPU boost 探测）** | **自适应 boost 误判导致锁 800MHz** | 现象：Saturn 启动后 GPU 只有 800MHz。根因：探测用 `cur_freq` 回读（启动瞬间 GPU 还在 300MHz 空闲）→ 误判"900 不可用"→ 降 800。修复：前端 `gpu_ddr_boost()` 与 3 个 run.sh（3ds/dc-flycast/saturn-ymir）改为**读 `min_freq` 写回值**判断；sleep 0.2s | 之后确认为**热降频**（GPU 也是 thermal cooling device）：900 写入成功（min=900000000），高温时 cur 被压到 800；温度回落即恢复 | `z4os-shell.c`、`3ds/run.sh`、`dc-flycast/run.sh`、`saturn-ymir/run.sh` | 结论：GPU 800 ≠ bug，是散热上限；CPU 用 1.8G 档可降低触发 |

| 2026-12-09 23:50 | **修复（图标）** | **模拟器页 SS 磁贴图标缺失** | EMUS 磁贴图标路径为 `/apps/assets/icons/<sub 小写>.png`，Ymir 的 sub 是 "SS" → 找 `icons/ss.png`，但目录只有 `saturn.png`。已复制 `saturn.png` → `icons/ss.png` | 截图确认 SS 图标恢复 | `/apps/assets/icons/ss.png` | 另外在 `covers/fallback/` 也放了 ss/saturn 兜底 |
| 2026-12-09 23:55 | **查证（N64）** | **RMG / m64p / simple64 维护与 aarch64 情况** | ①RMG GitHub Releases 只有 x86_64 AppImage（v0.9.1）；**Flathub 有 aarch64**（v0.9.1，2026-11 发版，活跃）②m64p 最后正式 release v2021.5.30；simple64（继任者）**已归档停止开发**（2025-02）③PS1 的 `pcsx_rearmed` 即现用核心，无需动作 | 决策：**N64 暂缓**，继续用 mupen64plus_next 核心；RMG 需 flatpak+runtime（约 1GB）或编译 Qt6 | `Z4OS-模拟器选型-待评估.md` §11、待办 #23/#24/#25/#26 | 今晚收工点已写入接续点 |

| 2026-12-10 00:17 | **验证（GPU 900）** | **GPU 900 档实测正常，可以正式恢复** | 游戏实测确认：系统侧 36 秒采样 `devfreq` 工作点稳定在 **98% 负载 @ 900000063Hz**，`failed to find OPP` 0 条，温度 48~50°C；前端侧体感也确认 900 工作正常 | `gpu_ddr_boost()` 可正式改回 `900000063`，UI 的 900 档可开放 | `z4os-shell.c` `gpu_ddr_boost()` | 至此 CPU 2016 / GPU 900 / SD UHS 三个"厂商 DTS 埋坑"全部闭环 |

| 2026-12-10 20:30 | **新功能（显示，本地待部署）** | **z4run 增加缩放/过滤/叠加层；前端设置页加「显示」三项** | ①`frontend/z4run.c`：`calc_viewport()` 支持 `fit/integer/stretch`（整数缩放=像素完美）、纹理过滤 `linear/nearest`、后处理叠加层 `scanline/lcd/crt`（预生成纹理 + alpha 混合，**无 GLSL**）②新增 CLI 参数 `--scale/--filter/--overlay/--overlay-alpha`（launch.sh 早已预留 `--scale/--filter`，此前 z4run 不识别会当成核心路径）③`launch.sh` 读 `/data/config/display.json`（全局）与 `/data/config/emulators/<sys>.json`（机种）传参 ④前端核心设置页顶部插入 3 行伪选项（`@scale/@filter/@overlay`），值存 `emulators/<sys>.json`，不写进核心选项文件 | 本地编译通过：z4run 60,664 字节 / 前端 303,496 字节；设备系统侧占用中，**未部署** | `frontend/z4run.c`、`launch.sh`、`z4os-shell.c`、`deploy-display.sh` | 讨论结论：扫描线/CRT-lite/GBA 像素感都不需要 GLSL；真 CRT（曲率/色散/荫罩）才需要，暂不做 |

| 2026-12-10 21:05 | **新功能（显示）已部署** | **缩放/过滤/叠加层/叠加强度 上线（V30 镜像）** | ①z4run 65,120 字节：`calc_viewport()` 整数/等比/拉伸、纹理过滤、叠加层（GL 与 **SDL 软件核心路径都支持**）；叠加层按**游戏像素网格**对齐（GBA 240×160 → 960×640 cell=4×4）②前端 303,496 字节：核心设置页顶部 4 行（缩放方式/过滤/叠加层/叠加强度）+ 分隔线；值存 `emulators/<sys>.json` ③launch.sh 读 json 转 `--scale/--filter/--overlay/--overlay-alpha` ④修 `Z4OS_CORE` 调试钩子（补 tab=3 + 定位磁贴） | 实测：GBA 公主同盟 整数缩放+最近邻+LCD 网格（alpha 45 效果自然）；SFC 扫描线/CRT 生效（暗角可见）；设置页 4 项显示"已修改"高亮；V30 下 GPU 900 正常（cur=900000063） | `frontend/z4run.c`、`z4os-shell.c`、`launch.sh`、`deploy-display.sh` | 坑：软件核心走 SDL 路径，叠加层需单独实现；网格默认 alpha 100 太重，降到 60（GBA 用 45） |

| 2026-12-10 21:15 | **交互改版（设置页）** | **设置页两层视图：精简 ⇄ 核心设置（X 三态循环）** | ①`core_all` 改为 `core_view`（0=精简/1=常用/2=全部）②`coreopts_visible()` 按视图过滤：精简只显示 `@scale/@filter/@overlay/@alpha`，核心视图不显示它们 ③X 键三态循环 + 提示/计数文案随视图变化 ④打开设置默认"精简" ⑤新增调试钩子 `Z4OS_COREVIEW=0|1|2` | 截图验证：精简 4 项（GBA）、核心常用 10 项、"全部"可展开；用户确认"这样好一点" | `z4os-shell.c` | 上一版的"分隔线"方案被两层视图取代 |

| 2026-12-10 21:18 | **简化（设置页）** | **两层视图简化为两态：通用设置 ⇄ 核心设置** | 按用户要求去掉"常用"中间层：`core_view` 0=通用（只显示 `@` 收敛项）/1=核心（显示全部核心选项）；X 两态切换；标题显示 `N 项 · 通用设置/核心设置`；提示固定为 `X 通用/核心` | 截图验证：GBA 通用 4 项、核心 17 项（全部） | `z4os-shell.c` | 打开设置永远先看到通用设置 |

| 2026-12-10 21:40 | **新功能（通用设置补两组）** | **音频 2 项 + 存档 1 项加入通用设置；显示项改中文名** | ①显示项改名：显示模式（倍数缩放/全屏显示）、缩放过滤（线性缩放/像素点缩放）、显示滤镜（关闭/扫描线/液晶网格/显像管）、滤镜强度（0~100，10 一档，默认 40）②音频延迟（低延迟 20ms/标准 40/高 80）、音频缓冲（小 1024/中 2048/大 4096）→ `Z4RUN_AUDIO_FILL_MS` / `Z4RUN_AUDIO_SAMPLES` ③自动存档（关/1 分钟/2 分钟）→ z4run 新增 `Z4RUN_SRAM_AUTOSAVE`，主循环按间隔写 SRAM ④launch.sh 从 `emulators/<sys>.json` 读数值项并 export | 实测：`音频预填 20ms`、`1024 样本`、30 秒后自动写 `公主同盟.srm` 1 次；设置页 7 项中文显示正常 | `frontend/z4run.c`、`z4os-shell.c`、`launch.sh` | 值仍存英文 token（full/integer/linear/nearest/none/scanline/lcd/crt），界面翻译在 `disp_val_of()` |

| 2026-12-10 21:45 | **修义（显示模式）** | **「全屏显示」= 等比全屏不拉伸；去掉拉伸语义** | 用户澄清：全屏显示指等比填满不拉伸。改为两项：**倍数缩放**（integer）/ **全屏显示**（fit）；z4run 里 `full` 不再映射到 stretch（stretch 仅保留内部兼容，UI 不暴露）；旧 json 值 `full`/`stretch` 在读取时自动迁移为 `fit`（PS1 已验证显示"全屏显示"） | PS1 通用设置显示「全屏显示」✅；GBA 显示「倍数缩放」✅ | `frontend/z4run.c`、`z4os-shell.c` | 存储 token：`integer` / `fit` |

| 2026-12-10 21:50 | **新功能（即时存档）** | **SELECT+L2 存档 / SELECT+R2 读档；移除「自动存档」设置项** | ①z4run 接 libretro `retro_serialize_size/serialize/unserialize`，单槽路径 `<SAVES>/<sys>/<stem>.state` ②输入层识别 312(L2)/313(R2)：按住 SELECT 时触发存/读档，并做防连发 ③存/读档闪屏反馈（绿=成功 红=失败 蓝=读档）④去掉通用设置里的「自动存档」行（6 项）⑤测试钩子 `Z4RUN_TEST_STATE=save`（第 N 帧存、N+60 帧读） | 实测：`即时存档 -> 公主同盟.state (405568 字节)`、`即时读档 <- ...（成功）`；设置页 6 项 | `frontend/z4run.c`、`z4os-shell.c` | 组合键码假设 L2=312 / R2=313（与前端肩键一致），需实机确认 |

| 2026-12-10 21:55 | **验证（即时存档）** | **SELECT+L2/R2 组合键实机确认有效** | 用户实机测试：按 SELECT+L2 闪绿光（存档）、SELECT+R2 闪蓝光（读档），键码假设正确（L2=312 / R2=313） | 功能闭环 | — | 单槽 `.state`，退出仍写 SRAM |

| 2026-12-10 21:57 | **新功能（提示条）** | **即时存档/读档改为顶部半透明标签反馈；去掉整屏闪光** | ①`frontend/assets/` 预渲染 5 张 420×84 PNG 标签：即时存档成功(绿框)/即时读档成功(蓝框)/存档失败/读档失败/没有即时存档(橙框)，字体用 OFL 的思源黑体 Lite ②z4run 引入 stb_image，解码后按需建 SDL/GL 纹理，在屏幕上方居中绘制（SDL 与 GL 两条路径都实现），显示 1.5 秒 ③`state_feedback()` 只弹标签不再闪屏 | 实测截图：`即时存档成功`、`即时读档成功` 均正确显示；存/读档文件 405,568 字节 | `frontend/z4run.c`、`frontend/assets/*.png`（部署到 `/apps/frontend/ui/`） | z4run 体积 65,640 → 159,856 字节（stb_image） |

| 2026-12-10 22:00 | **样式（提示条）** | **提示标签改为与顶部标签栏同款：面板色 #1c2231、圆角 20、无边框** | 按用户要求统一风格：去掉彩色外框，背景用前端 `C_PANEL`（0x1c2231，alpha 238），文字 `C_TXT`（0xeaeef5），圆角 20 与顶栏一致；5 张 PNG 重新生成并部署到 `/apps/frontend/ui/` | 截图确认：标签为深蓝面板、无边框、顶部居中 | `frontend/assets/*.png` | 仓库内保留生成脚本参数（思源黑体 Lite，OFL） |

| 2026-12-10 22:12 | **交互调整（即时存档提示）** | **标签回归短名；打开开关时弹 2 秒提示框** | ①通用设置里「即时存档」标签恢复为 4 字（不再内联快捷键）②`toast_set_ms()` 支持自定义时长（原固定 1.2s）③在 `coreopts_step()` 里检测 `@state` 切到「开」时弹 `SELECT+L2 存档 / SELECT+R2 读档`，2 秒 ④新增调试钩子 `Z4OS_TOAST=<文本>` 启动即弹提示（截图用） | 截图确认：底部居中半透明提示条显示完整文案；设置页 7 项 | `z4os-shell.c` | 提示在开启时才弹，关闭不弹 |

| 2026-12-10 22:16 | **新功能（按键反向）** | **通用设置新增「AB 反向」「XY 反向」** | ①前端通用设置加两行（开/关，存 `swap_ab`/`swap_xy`）②launch.sh 读 json → export `Z4RUN_SWAP_AB` / `Z4RUN_SWAP_XY` ③z4run `input_state()` 里按需交换 A/B、X/Y（不影响 SELECT 组合键判断） | 截图确认通用设置 9 项；默认都是关 | `frontend/z4run.c`、`z4os-shell.c`、`launch.sh` | 用户最初说"核心设置页"，实际要的是通用设置，已按通用设置实现 |

| 2026-12-10 22:20 | **修复（保存丢字段）** | **通用设置改动后重启丢失（AB/XY 反向、即时存档显示回默认）** | 根因：`disp_save()` 的 fprintf 只写了 scale/filter/overlay/alpha/audio 五个字段，`state_hotkey`/`swap_ab`/`swap_xy` 从未写盘（之前几次字符串替换未匹配上却没报错）。修复：整段重写 `disp_save()`，用 `DISP_CUR()` 宏统一写 10 个字段。验证：`Z4OS_SAVE_TEST` 钩子把 AB 反向置 1 后保存，json 变为 `..."swap_ab":1,"swap_xy":0` | 保存后 json 含全部字段；重新打开设置能读回 | `z4os-shell.c` | 教训：大段 fprintf 的替换要用断言，否则静默失败 |

| 2026-12-10 22:32 | **素材（3DS 图标）** | **换上新的 3DS 主机图标；3DS 游戏封面恢复用新图标做兜底** | ①用户提供的 480×480 3DS 主机图，存 `frontend/assets/icons/3ds.png`，部署到 `/apps/assets/icons/3ds.png`（此前缺失，模拟器页的 3DS 磁贴只能用兜底图）②同步替换 `/apps/assets/covers/fallback/3ds.png`（原来是 Azahar 的图标，被当成 3DS 游戏封面）③旧图备份到 `/data/config/backup-display/fallback-3ds-azahar.png` | 模拟器页 3DS 磁贴显示新主机图标；游戏页 3DS 游戏封面改为新图 | `frontend/assets/icons/3ds.png`、`/apps/assets/covers/fallback/3ds.png` | 图标目录现在 18 个，覆盖全部模拟器磁贴 |

| 2026-12-10 22:38 | **修复（兜底封面规格）** | **3DS 游戏封面裁切位置不对：方形图标被当 3:4 封面用** | 查 `covers/fallback/README.txt`：兜底封面必须是 **3:4 竖版**（如 228×304/570×760），前端会按 3:4 裁切。之前直接把 480×480 方形图标复制成 `fallback/3ds.png` → 裁切后构图偏移。修复：①`icons/3ds.png` 保留方形图标（模拟器页磁贴用）②`covers/fallback/3ds.png` 用主机图**等比铺满 3:4 后居中裁切**生成（570×760），无边框③顺手把 `saturn.png`/`ss.png` 也从方形改成 570×760④清空 `/data/cache/coverthumb` 强制重生成缩略图 | 部署后 3DS/Saturn 兜底封面为 3:4 竖版 | `frontend/assets/covers/fallback/*.png` | 优先级：游戏封面 > 机种 fallback > _default > 颜色；`_default.png` 目前缺失（可选补） |

| 2026-12-10 22:45 | **更正（封面兜底设计）** | **恢复原设计：无封面游戏走 pool 哈希池（20 张），fallback/ 目录保持为空** | 读改动日志确认：2026-12-04 实现 5 级查找 ①游戏封面 ②fallback/<sys>.png ③fallback/_default.png ④pool/（20 张用户自制占位图，按 rom 路径哈希稳定分配）⑤纯色；**当时 ②③ 目录故意留空，实际生效链 = ①→④→⑤**。我 12-09/10 往 fallback/ 塞的 3ds/saturn/ss 把池子挡住了 → 已删除（备份到 `/data/config/backup-display/fallback/`） | 加 `Z4OS_COVDBG=1` 验证：`PokemonOR (3ds) -> /apps/assets/covers/pool/cool-smile-2.png` ✅ 恢复设计 | 设备 `/apps/assets/covers/fallback/` 仅剩 README；仓库本地生成的 3 张移到 `frontend/assets/optional-fallback/` | 教训：加"兜底"前先确认原设计的优先级，别把空目录当成缺失 |

| 2026-12-10 22:47 | **文档** | **新增《Z4OS-素材逻辑-封面图标.md》** | 会话压缩后素材细节容易丢，单开文档记录：①游戏封面 5 级查找链（含"fallback 目录故意留空"的约定与两次踩坑）②模拟器图标命名/查找/裁切细节 ③占位图池 20 张的哈希分配与替换流程 ④尺寸规范 ⑤提示条素材与生成方式 ⑥调试钩子（Z4OS_COVDBG 等）⑦历史事故清单 | 接续点顶部已加指引；全文 146 行 | `Z4OS-素材逻辑-封面图标.md` | 以后忘素材逻辑先查这份 |

| 2026-12-10 22:52 | **重构（封面兜底）** | **移除遗留 fallback 层，封面查找简化为 3 级** | 旧逻辑：①游戏封面 ②fallback/<sys>.png ③fallback/_default.png ④pool(20) ⑤纯色；②③ 早已是历史遗留（一直留空，还两次被误填挡住池子）。本次：①删掉 `cover_fallback()` 函数与 3 处调用（含 warm_covers）②删设备 `/apps/assets/covers/fallback/` 目录（README 备份到 backup-display）③系统信息页文案改为"占位封面池 /apps/assets/covers/pool/（20 张，按 ROM 哈希分配）" | 实测 COVDBG：13 个无封面游戏全部落到 pool（如 `PokemonOR (3ds) -> pool/cool-smile-2.png`）；covers 下只剩 pool | `z4os-shell.c`、`Z4OS-素材逻辑-封面图标.md` | 现在链＝①封面 →②池→③纯色 |

| 2026-12-10 22:55 | **收工** | **设置体系完整收尾** | 通用设置 9 项（显示/音频/存档/按键反向）+ 核心设置两态切换；即时存档组合键与提示条；封面/图标/占位图逻辑清理并成文。今日 30+ 条改动，全部部署验证 | 设备前端 active，307,632 字节 | 接续点已更新 | 下次做金手指/每游戏设置/其他页/细节优化 |

| 2026-12-10 23:22 | **工程（测试）** | **新增冒烟测试脚本 tests/smoke-test.sh** | 客观评价里最大短板是"没有自动化验证"。脚本通过 SSH 跑 11 项检查：①设备在线 ②前端/z4os-ui/z4run 状态与体积 ③库扫描数量 ④封面兜底是否走 pool（Z4OS_COVDBG）⑤设置页两态截图（Z4OS_CORE/COREVIEW）⑥设置写盘含 swap_ab（Z4OS_SAVE_TEST）⑦即时存档写入（Z4RUN_TEST_STATE）⑧残留进程为 0 | 首次跑 10/11（库扫描日志范围不够），修 `-n 400 → -n 3000` 后 **11/11 全过** | `frontend/tests/smoke-test.sh` | 用法：`bash tests/smoke-test.sh`；改动后必跑 |

| 2026-12-10 23:50 | **系统侧通知（v30 汇总）** | **移除 cpu-guard + GPU 900 高温稳档（都影响前端）** | ①**cpu-guard 已移除**：当初"低电量性能下降"实为固件 63Hz bug（插充电器亦复现），且实测 50% 电量满载时电池瞬跌 3.543V 会被误判压到 1800 → 游戏中途莫名掉性能。`platform.json.cpu.guard.active` 现在恒为 false，`status` 不再有「限频原因」行，前端可去掉"已自动降档"提示 ②**GPU 900 高温掉档修复**：900 档 OPP 电压零余量（min=target=max=1.0V）导致 59°C 就静默退 800；放宽上限到 1.05V 后 63.5°C 仍稳 900000063（游戏内 4 分钟 0 报错） | 前端可放心开放 GPU 900，不必"热了锁 800"；档位只由用户选择决定，无系统自动压档 | 系统侧 v30（rootfs d1fe2b69 / DTB 805ea542）；`docs/整机劣化-排查交接.md` §二十一 | 设备已刷 v30 并验证；CPU 电压扫描结论：保持 1.2V |

| 2026-12-11 20:12 | **优化（设置页滚动）** | **设置弹窗补齐滚动条 + 滚动位置钳制** | 排查发现通用/核心两视图其实**共用** `core_top` 滚动逻辑，但：①没有任何滚动条视觉 ②`core_top` 不会随项数变少而回收（理论上残留会导致空页）③通用设置 9 项一屏放得下，所以从未滚动，看起来像"没有滚动"。本次：①项数 ≤ 一屏时强制 `core_top=0` ②`core_top` 上限钳制 ③绘制前用 `core_sel` 反推，保证选中项可见 ④右侧加细滚动条（仅超一屏显示，样式同游戏页） | 截图：核心设置 17 项右侧出现滚动条；通用 9 项仍不显示（正常）；冒烟 11/11 | `z4os-shell.c` | 通用项一旦超过 11 条会自动滚动 |

| 2026-12-11 20:26 | **更正（前面判断错了）** | **"通用设置没有滚动逻辑"是我的误判** | 我此前在客观评价里写"设置页固定 COPT_ROWS 11 行、无滚动"，实际代码 `nav()` 的 `core_open` 分支用 `core_sel/core_top` 对两个视图**共用滚动**；只因通用设置 9 项放得下一屏，从未触发。为拿证据新增调试钩子 `Z4OS_COPT_PAD=N`（追加 N 个假项），实测：通用视图塞到 15 项 → 右侧出现滚动条、显示到 @pad2、计数 1/15 ✅ | 截图 `qa_pad0.png`（通用 15 项）/`qa_pad1.png`（核心 23 项） | `z4os-shell.c` | 结论：滚动逻辑一直有；本次补的是滚动条视觉 + 位置钳制 + 测试钩子 |

| 2026-12-11 20:36 | **新功能（左摇杆映射）** | **通用设置新增「左摇杆」：原始 / 十字键（N64 不显示）** | ①z4run 新增 `Z4RUN_STICK_AS_DPAD`：开启时按阈值 600 把 `g_axis[0]` 的 X/Y 映射为 JOYPAD 的 LEFT/RIGHT/UP/DOWN，同时**屏蔽左摇杆模拟输出**（避免双重输入）②前端通用设置加一行（`@stick`，值 `0=原始 / 1=十字键`），存 `stick_as_dpad`③**N64 机种加载时自动剔除该项**（N64 需要模拟摇杆）④launch.sh 读 json 导出环境变量⑤z4run 启动打印 `input swap_ab/swap_xy/stick_as_dpad` 便于验证 | 截图：GBA 通用 10 项含「左摇杆 原始」；N64 9 项无该项；实测日志 `stick_as_dpad=1` 生效；冒烟 11/11 | `frontend/z4run.c`、`z4os-shell.c`、`launch.sh` | 方向符号假设：X 正=右、Y 负=上；实机若反了再调 |

| 2026-12-11 20:40 | **修复（保存丢字段，第二次）** | **通用设置退出后不保存：`disp_save` 又漏了新字段 + json 裸值解析错位** | 根因两层：①`disp_save()` 是逐字段手写的 fprintf，新增 `stick_as_dpad` 后没同步（上次已犯过一次）②`json_str_of()` 遇到**不带引号的数字**（旧格式 `"overlay_alpha":40`）会把下一个键名当值读进来 → 值整体错位（实测保存出 `"overlay_alpha":"audio_fill_ms"`）。修复：①`disp_save()` 改成**遍历所有 `@` 项**自动写（配 `disp_json_key()` 映射表），以后新增选项不用改保存代码 ②`json_str_of()` 支持裸值（读到 `,`/`}` 为止） ③`disp_load()` 同样改成遍历 `@` 项 | 实测：保存后 json 完整 10 字段；重开设置「左摇杆」读回「十字键」✅；`Z4OS_SAVE_TEST` 钩子扩展为同时置 swap_ab+stick；冒烟新增 stick 字段检查，**12/12 通过** | `z4os-shell.c`、`frontend/tests/smoke-test.sh` | 教训：保存/读取都不该逐字段手写；已用"遍历"根除这类 bug |
| 2026-12-11 20:40 | **澄清（需求）** | **左摇杆映射的目标：摇杆与十字键同时可用（除 N64 外）** | 用户澄清：除 N64 外其他机种没有模拟摇杆需求，映射是为了"两条路都能控制"。当前实现正是如此：开启后 ①十字键照常输出 ②左摇杆按阈值输出同样的方向 ③左摇杆不再输出模拟值（避免双重输入）。N64 机种不显示该项 | 行为符合需求 | — | 方向符号（X 正=右 / Y 负=上）待实机确认 |

| 2026-12-11 20:46 | **调整（左摇杆文案/默认）+ 测试隔离** | **左摇杆改「开/关」，默认开；测试不再污染用户配置** | ①`@stick` 值 `0/1` 显示为 关/开，默认 `1`（开）：开启后十字键与左摇杆同时生效 ②发现冒烟测试的 `Z4OS_SAVE_TEST` 改的是真实 `gba.json` → 把用户配置改出"AB 反向=开"；改为使用**假机种 `ztest`**（写 `emulators/ztest.json`，测完删除），彻底不碰用户文件 ③清理被污染的 `gba.json`（备份到 `backup-display/gba-polluted-20261211.json`），恢复全默认 | 截图：GBA 通用 10 项，左摇杆=开，其余全默认；冒烟 **12/12** | `z4os-shell.c`、`frontend/tests/smoke-test.sh` | 默认值：fit/linear/none/40/40/2048/即时存档开/AB关/XY关/左摇杆开 |

| 2026-12-11 20:55 | **修复（左摇杆默认值不生效）** | **要"设置里关一次再开"才生效：launch.sh 无 json 时不导出环境变量** | 根因：默认"开"只存在于前端 UI（`def=1`）；`launch.sh` 只在 `emulators/<sys>.json` 里读到 `stick_as_dpad` 才 export，文件不存在时 z4run 默认 0 → 第一次进游戏不生效，改一次写出 json 后才生效。修复：`launch.sh` 补默认值——**除 n64 外，缺省 STICKPAD=1**（与 UI 默认一致）。验证：无 json 时 GBA 日志 `stick_as_dpad=1`；显式 0 时 `stick_as_dpad=0`；N64 无日志（三个都为 0） | 默认开、关都正确传递 | `launch.sh` | 其他默认值（scale/filter/overlay/alpha/audio/state）z4run 内建已是同值，无需补 |
| 2026-12-11 20:55 | **测试（稳定性）** | **冒烟测试封面项偶发失败 + 测试污染** | ①COVDBG 原来只在"画到的游戏"打印，首屏无无封面游戏时 0 条 → 改为**扫描后统一打印**（与视口无关），现稳定输出 9 条 ②设置写盘测试改用假机种 `ztest`，不再改用户 `gba.json` ③新增"左摇杆默认映射"检查 | 冒烟 **13/13 通过** | `z4os-shell.c`、`frontend/tests/smoke-test.sh` | 冒烟现在是 13 项 |

| 2026-12-11 21:00 | **优化（中文化）** | **核心设置值补中文：新增 26 条值翻译** | `coreopts_zh.txt` 的值映射从 18 条扩到 44 条：`ON/OFF`、`Enabled/Disabled`、`True/False`、`None`、`Autodetect/Auto-detect`、`Remove Known`、`Grayscale`、`Color/Colour`、`Low/Medium/High/Highest`、`Fast/Normal/Accurate/Best`、`Auto/Manual` 等 | 截图：GBA 核心设置里 `机型=自动侦测`、`GB 配色=灰度`（原来是 Autodetect/Grayscale）；冒烟 13/13 | `frontend/coreopts_zh.txt`（部署到 `/apps/emulators/conf/`） | 词典是全局值映射，通用词优先；个别核心专有值仍会显示英文 |

| 2026-12-11 21:10 | **修复（两个音量 BUG）** | **①音量框被焦点框遮挡 ②游戏中音量键无效且无音量框 ③音量框消失太慢** | ①前端 `draw_volume_osd()` 原来在焦点框之前绘制 → 移到**整帧最后**（焦点框之后）②z4run 从未读音量键：新增读取 `/dev/input/event2`（KEY 114/115），调整后用 `z4os-volume set N` 改系统音量，并显示 OSD（预渲染 21 档 PNG `vol_00..vol_100`，SDL/GL 两条路径）③z4run 软件音量默认 80 → **100**（改由系统音量控制，避免双重衰减）；初始音量读 `settings.json` 的 volume ④OSD 时长统一 **2 秒**；前端到期强制重绘（原来只在有输入时重绘，导致 OSD 滞留） | 截图：前端 OSD 盖在游戏卡片之上；游戏内 OSD 显示「音量 75%」（`Z4RUN_VOL_TEST` 钩子）；冒烟 13/13 | `z4os-shell.c`、`frontend/z4run.c`、21 张 `frontend/assets/vol_*.png`（部署到 `/apps/frontend/ui/`） | 调试钩子：`Z4OS_VOLTEST=<pct>`（前端 OSD）、`Z4RUN_VOL_TEST=1`（游戏内模拟音量键） |

| 2026-12-11 21:12 | **修复（音量退出不同步）** | **游戏内改音量，退出回前端还是旧值** | 根因：游戏内改的是系统音量（`z4os-volume`），前端只在自己设置页改时才写 `settings.json`，游戏内改动没有回流。修复：z4run 每次改音量写交接文件 `/data/config/volume.txt`；前端启动 `settings_load()` 之后检测该文件 → 覆盖 `set_volume`、应用系统音量、写回 `settings.json`、删除交接文件 | 实测：`volume.txt=33` → 前端启动后 `settings.json` 从 50 变 33、系统音量 33、交接文件删除、日志 `音量同步自游戏内 33%`；已把音量恢复为 50；冒烟 13/13 | `frontend/z4run.c`、`z4os-shell.c` | 交接文件是单向的（游戏→前端），前端改音量仍直接写 settings.json |

| 2026-12-11 21:16 | **新功能（UI 音效）** | **全局焦点移动加小音效（合成 tick）** | ①Python 合成 28ms "嗒" 声（1850→1150Hz 下滑 + 快速衰减包络，48kHz 16bit mono，2.7KB），存 `frontend/assets/sfx/move.wav` → 部署 `/apps/assets/sfx/` ②前端 `sfx_init()`：`SDL_InitSubSystem(SDL_INIT_AUDIO)` + `SDL_LoadWAV` + `SDL_OpenAudioDevice`（回调空、QueueAudio 播放）；失败仅日志不崩溃 ③主循环检测 `focus_idx` 变化 → `sfx_move_play()`（连按去重：队列里还有就不叠加）④受系统音量控制（`set_volume=0` 时不响） | 设备日志 `音效就绪（2688 字节）`；冒烟 13/13 | `z4os-shell.c`、`frontend/assets/sfx/move.wav` | 音色参数可调（时长/频率/幅度）；确认/返回音效暂未加 |

| 2026-12-11 21:32 | **新功能（音效可选风格）** | **音效加大 + 新增「清脆」音色并可在设置里切换试听** | ①圆润版 `move.wav` 幅度 0.22→**0.70**（32ms，2000→1200Hz）②新增清脆版 `crisp.wav`（18ms，3200→2200Hz + 1.5ms 噪声瞬态、更陡衰减，0.70）③设置 → 声音页新增「按键音效」行（圆润/清脆），A 切换**立即试听**，存 `settings.json` 的 `sfx_style` ④前端同时加载两份音频，播放时按设置选 | 截图：声音页显示「按键音效 圆润 / A 切换·立即试听」；日志 `音效就绪（圆润 3072 / 清脆 1726 字节）`；冒烟 13/13 | `z4os-shell.c`、`frontend/assets/sfx/{move,crisp}.wav` | 音色/幅度仍可继续调 |

| 2026-12-11 21:38 | **音效调音 + 确认/返回音效** | **清脆版降亮度/降音量；新增 A/B 音效** | ①清脆版：去掉噪声瞬态、频率 3200→2600/2200→1700、时长 18→22ms、峰值 0.40（圆润 0.48），与圆润响度接近②新增 `ok.wav`（A：1100→1500Hz 两段上扬，66ms，峰值 0.47）、`back.wav`（B：1200→820Hz 两段下滑，70ms，峰值 0.48）③前端音效槽从 2 个扩到 4 个（圆润/清脆/确认/返回），A/B 按键触发，各自 80ms 去重 | 设备日志 `音效就绪（圆润 3072 / 清脆 2112 / 确认 6334 / 返回 6720 字节）`；冒烟 13/13 | `z4os-shell.c`、`frontend/assets/sfx/*.wav` | 听感可继续微调 |

| 2026-12-11 21:45 | **定稿（音效）** | **导航固定清脆；确认/返回音量降 20%；移除音效风格设置** | ①`sfx_move_play()` 固定用 `crisp.wav`（缺失才回退圆润）②`ok.wav`/`back.wav` 幅度 0.62→0.49（峰值 0.47/0.48 → 0.37/0.38）③设置 → 声音页移除「按键音效」行（不再需要风格选择），占位消失 | 截图：声音页只剩音量滑条；设备日志四份音效均加载；冒烟 13/13 | `z4os-shell.c`、`frontend/assets/sfx/{ok,back}.wav` | 圆润版 `move.wav` 保留但不再使用（备用） |

| 2026-12-11 21:58 | **工程（清理）** | **死代码 / 未用变量 / snprintf 截断清理完成：警告 51 → 0** | 按审计报告执行第 0 步：①删除 12 个未使用函数 + 11 个未使用变量②缓冲扩容 14 处（Game.name 96→256、rom/img 300→512、GLent.base 128→384、copts_index 16→1024、zh 词典 96→256、ip/p2/gl/sysdir/cfg/rows/wifi_msg/t 等）③新增 `ccpy()` 有界拷贝并替换 10 处截断点④修 1 处误导性缩进⑤过程中误删 `rectv`/`cpu_set_gov` 导致链接失败，回滚快照重做（教训：删函数只信编译器 unused 列表） | `-Wall -Wextra` **0 警告**；冒烟 13/13；行数 5936→5819；源文件 234,120→229,610 字节 | `z4os-shell.c` | 下一步可做区段重排或拆文件 |

| 2026-12-11 22:12 | **重构（区段重排）** | **代码按模块重排：24 个错位区段 → 27 个准确区段 + 自动原型区** | ①把散落在各区段的 `#define`(35行)/`enum`(2)/`typedef`(33行)/`static` 全局变量(224行) 全部提升到文件头「头文件区」②自动生成 **208 个函数原型**（去行尾注释、跨行签名归一化），放在所有区段之前 → 函数定义顺序不再影响编译③按真实依赖重排 24 个区段，并**新建 3 个区段**：硬件伽马（DRM）、输入设备（手柄/电源键/音量键）、页面（首页/游戏/搜索）④函数级归位：`px/col`→主题、`gamma_*`→硬件伽马、`utf8_len`→字体、`grad_tex/gradient_scrim/cover_title`→封面、`grid_fr/page_*/home_row`→页面、`pad_*/power_*/vol_*/draw_volume_osd`→输入设备、`render`→渲染 | 内容等价校验：函数名 208/208 一致、宏 39/39 一致、代码行 0 新增 0 丢失；`-Wall -Wextra` **0 警告**；冒烟 **13/13**；二进制 312,320 字节 | `z4os-shell.c`（6,089 行） | 重排过程两次踩坑：原型区被排到末尾导致隐式声明、注释行尾导致 5 个原型漏生成——均已修正 |

| 2026-12-11 22:30 | **复核（重排验证）** | **重排后严格复核：函数体字节级一致 + 阴影修复 + 静态分析 0 警告** | ①208 个函数体与重排前快照逐字节对比 **0 差异**②宏/代码行多重集对比 **0 增删**③原型 208 个全覆盖④`-Wall -Wextra` 本文件 0 警告；`-Wshadow -Wstrict-prototypes -Wmissing-prototypes` 剩余 4 条全部来自 stb 第三方头⑤`-fanalyzer` **0 警告**⑥修 7 处局部变量遮蔽（`tab`→`jm/lm/sm/rows`、`scan_apps_dir` 的 `base`→`bn`、`e`→`ei`），逐条验证语义等价⑦冒烟 13/13 | 代码库达到 `-Wall -Wextra -Wshadow -fanalyzer` 全干净；二进制 312,312 字节 | `z4os-shell.c` | 可以进入拆文件阶段 |

| 2026-12-11 22:55 | **重构（第三次归位）** | **核实分析侧反馈并修正：GPU 段大杂烩 / WiFi 拆两段 / 渲染段重复** | 反馈核实结果：①`page_power/page_settings/launch_game/activate/go_back` 确实在 968 行的「设置/CPU/GPU/电源/系统信息」段（行号 4392/4420/4613/4692/4852 与反馈一致）②WiFi 被拆成「关于与 WiFi」8 函数 +「WiFi 实现」1 函数③**额外发现**：`渲染` 段重复（`render` 在正文、`bg_build` 被排到文件末尾 6060 行）。修正：把大段按函数归属拆成 6 个新段 —— 页面：设置/电源(4)、页面：系统信息(4)、页面：关于/其他(2)、设置持久化与显示切换(7)、硬件调频 CPU/GPU(11)、动作分发 启动/A/B(3)、提示条(2)；`net_state_load` 并入「关于与 WiFi」(9 函数)，删除「WiFi 实现」；`bg_build` 并入「渲染」(2 函数)；原段剩余注释整理为「调频与电源约定（说明注释）」 | 区段 **29 → 33**；函数体与上一版**逐函数字节对比 0 差异**；`-Wall -Wextra` 0 警告、`-fanalyzer` 0 警告；冒烟 **13/13**；行数 6,135 | `z4os-shell.c` | 过程中两次踩坑：漏 preamble 导致 includes 消失、括号计数切分把函数塞进别的函数 → 最终改「行区间切分」才稳 |

| 2026-12-11 23:00 | **核实（z4run 反馈）** | **分析侧 3 条建议 + 2 条 P2 逐条核实** | ①手抄 libretro 结构体：**属实**（20+ 个结构体手写、0 个 _Static_assert、api_version 拿到未校验；当前布局与官方头一致，含 hw_render_callback 顺序）②AUTO_DISP 每秒整帧 glReadPixels：**属实**（每 60 帧、默认关、Mali 同步点 1~5ms）③循环 system()：**部分属实**（仅 2 处、都在音量按键路径、非每帧、命令后台化；调频 system() 不在 z4run）④绝对节拍：**属实**（相对 sleep + 落后 2 帧丢弃欠账）⑤Z4RUN_GLCHECK：**属实缺失**（glGetError 只在 TRACE 分支） | 报告 `Z4OS-z4run-反馈核实-2026-12-11.md`（含逐条证据行号 + 优先级建议：P0 vendor libretro.h/断言、P1 GLCHECK/绝对节拍…） | 文档 | 明天可先做 P0+P1 |

| 2026-12-11 23:32 | **方案对比** | **评估分析侧 v3 拆分执行手册** | v3 相比我方 8 文件方案：分 5 批 + git 逐批回滚、像素级截图 diff（host 0 / 设备 0.05%）、全局 ownership 分析、按函数归属拆 CPU/GPU/launch、STB/JSON 变体等实战坑——**方法论明显更强，采纳为执行框架**。核对出的偏差：①设备无 `timeout`（改加 `Z4OS_SHOT_EXIT`）②段号体系不同（38 子注释段 vs 33 严格段，必须按段名+函数名定位）③清单含已删除的 `cpu_set_freq_fixed` ④我们已是 0 warning，可执行更严标准 ⑤我们已有 208 个自动原型，拆分时直接搬 ⑥host SDL2 待确认 ⑦设备路径/ssh 需参数化 ⑧git 与现有快照/冒烟并用 | 产出 `frontend-源码研究/z4os-shell-拆分执行手册-v3.2-我方修订.md`（含 8 点修订 + 8 文件方案与 v3 的对应表 + 明日执行顺序） | 文档 | 明天按 v3.2 执行：批 0 先行 |

| 2026-12-11 23:40 | **收工** | **代码质量大扫除：0 警告 + 33 段结构 + 拆分方案就绪** | 今日完成：设置页滚动条/左摇杆/N64 例外、修复退出不保存（改遍历式保存）、核心选项值中文化、三个音量 BUG、UI 音效定稿、死代码清理（51→0 警告）、区段重排（33 段 + 208 自动原型）、三次复核（函数体字节级 0 差异）、第三次按反馈归位、z4run 五条建议核实、拆分手册 v3 评估（产出 v3.2 修订） | `z4os-shell.c` 6,135 行 / 0 警告；`z4os-ui` 312,320；z4run 164,576；冒烟 13/13 | 文档：接续点 2026-12-11 收工点、审计报告、v3.2 修订、z4run 核实、日记 | 明天：批 0（含 Z4OS_SHOT_EXIT）→ 批 1~4 拆文件；z4run 可选 P0/P1 |

| 2026-12-12 17:58 | **方案增补** | **v3.4：截图分级门禁 + 批 0 拆 0a/0b + 拉日志** | ①核实"/data 污染截图"成立：首页/游戏/软件页依赖 recent/favorites/ROM，settings 依赖 settings.json，sysinfo 每次读数都变 → 采用**分级门禁**：A 级静态页（about/dirs/osk/inputtest/core 用假机种）像素门禁；B 级（settings/home/games）用固定 profile 覆盖 /data/config 再拍（trap 还原）；C 级（软件页/wifi/sysinfo）只存档不判定 ②批 0 拆为 0a（仅 Z4OS_SHOT_EXIT，`running=0` 不裸 exit）与 0b（目录/头文件/Makefile），0a 已实现并 0 警告编译通过（312,320 字节），待设备上线部署验证 ③截图脚本同时拉 stderr 日志 ④确认 PC 侧 PIL/numpy/git 可用，SDL2_ttf 缺（host 构建暂不可用） | `frontend-源码研究/z4os-shell-拆分执行手册-v3.4-增补.md`；`z4os-shell.c` 已加 SHOT_EXIT | 文档 + 代码 | 设备上线后做 0a 验证 → 0b |

| 2026-12-12 18:20 | **拆分 批 0 完成** | **0a（SHOT_EXIT）+ 0b（工程架子）+ 截图门禁全部落地** | ①0a：截图后 `running=0` 正常收尾，设备实测 2.25s 自退、退出码 0 ②0b：`frontend/src/app.c`+`frontend/include/z4os.h`+`theme.h`+`Makefile`，**二进制与 baseline 逐字节一致**（`-ffile-prefix-map` 对齐 `__FILE__`）③git 目录放 WSL 原生盘（`/mnt/g` chmod 不支持），`frontend/tools/git.sh` 包装；4 个 commit：baseline→0a→0b→0b-2 ④`frontend/tools/shots.sh`（22 张矩阵 + profile + trap 还原 + 拉日志）、`frontend/tools/gate.sh`（A 0 / B 0.05% / C 报告）、`frontend/tools/diff.py` ⑤实测确定性：同二进制两遍 A/B 级全部 **0 像素差**，sysinfo 0.02%、wifi 0.2% | 端到端门禁通过；修正 setlock_12 无效→setlock_5 | `frontend/src/`、`frontend/include/`、`Makefile`、`frontend/tools/` | 下一步批 1（叶子模块） |

| 2026-12-12 18:30 | **拆分批 0 收尾** | **截图门禁可用（A/A2/B 全绿）+ git 5 commit** | ①0a 已部署验证（2.25s 自退）②0b 二进制与 baseline 逐字节一致 ③git 目录放 WSL 原生盘（`/mnt/g` chmod 限制），`frontend/tools/git.sh` ④`frontend/tools/shots.sh` 20 张矩阵 + profile + trap 还原 + 图/日志同拉 + PIL 校验重试 ⑤`frontend/tools/gate.sh` 四级门禁；实测同二进制两遍：A/A2/B 全过（OSK 仅光标 0.0065%），sysinfo 0.018%、wifi 14%（C）⑥修正 setlock_12→5、移除 focus3 | 门禁通过 ✅；5 个 commit（baseline/0a/0b/0b-2/0b-3） | `frontend/tools/`、`Makefile`、`frontend/include/`、`frontend/src/` | 下一步批 1 叶子模块 |

| 2026-12-12 19:05 | **拆分完成** | **z4os-shell 单文件 6,135 行 → 43 个模块（全部批次验证通过）** | 按 v3.3/v3.4 方案完成全部拆分：批 1 叶子模块 9 个、批 2 数据服务 17 个、批 3 页面 12 个、批 4a 状态机 3 个、批 4b 渲染 1 个。`app.c` 仅剩 main/on_term/check_stack_error/ccpy（687 行）。每批：`make dev` 0 警告 → 设备冒烟 13/13 → 截图门禁 A/A2/B 全过 → git commit。最终 43 文件 / 约 6,100 行，部署二进制 MD5 与本地一致（`398217978f68…`），前端 active | 0 警告 0 错误；冒烟 13/13；门禁全绿；9 个 commit（0a/0b/0b-2/0b-3 + 批1~4b） | `frontend/src/*.c`、`frontend/include/`、`Makefile`、`frontend/tools/` | 后续新功能按模块加；可选 z4os.h 再细分 |

| 2026-12-12 19:20 | **整理（拆分后）** | **全局按归属下沉 + 原型按域拆头 + check_stack_error 归位** | ①17 个 app.c 独占全局改回 static，从 extern 列表移除②原型拆成 5 个头（gfx 54 / data 63 / sys 44 / ui 31 / core 16），z4os.h 从 497 行降到 **271 行**③check_stack_error 移到 platform.c，app.c 降到 **658 行**（只剩 main/on_term/ccpy） | 0 警告；冒烟 13/13；门禁全过（OSK 0 差异）；MD5 `1edcd12c…` | `frontend/include/*.h`、`frontend/src/app.c`、`frontend/src/platform.c` | commit `01d01ee` |

| 2026-12-12 19:35 | **z4run 加固（6 阶段）** | **ABI 钉死 + 热路径减负 + GLCHECK + 绝对节拍 + 删误导开关** | ①`frontend/z4run_min.h` 手抄 ABI + **16 个 `_Static_assert`** + 版本记录，运行期校验 `retro_api_version`②`env_str()` 缓存：**71 处 getenv → 1 处**（`hw_present` 每帧 15 次 environ 扫描消失）③`AUTO_DISP` 改早期扫描 + 几何变化重扫（保留 `ALWAYS` 开关）④`Z4RUN_GLCHECK` 双点检查 → **抓到初始化期一次性 0x0506**，稳态 0⑤固定节拍改 `clock_nanosleep(TIMER_ABSTIME)`⑥删除 `Z4RUN_AUDIO_CLOCK` 分支、underrun 口径注释、几何变化强制清 2 帧。期间 z4run 首次纳入 `-Wall -Wextra`，修掉 9 条历史警告 | `frontend/z4run.c` 2,292 行 / `frontend/z4run_min.h` 179 行；二进制 165,032；0 警告；冒烟 13/13；GBA 59.3~59.5fps underrun 0；N64 39fps 正常 | 6 个 commit（`7982429`…`7bd3a5d`）；文档 `Z4OS-z4run-加固记录-2026-12-12.md` | 可选：debug.c/audio.c/hw.c 抽取（非必须） |

| 2026-12-12 20:15 | **z4run 抽取（7a/7b）** | **z4run.h 全局 extern + z4run_audio.c 抽出；debug/hw 延后（有明确原因）** | 7a：84 个文件级 static → extern，`EnvEnt` 命名结构体，行为不变（59.1fps / underrun 0 / 冒烟 13/13）7b：`audio_cb/audio_batch/audio_sample` 纯搬到 `frontend/z4run_audio.c`，Makefile `dev-z4run` 改为编译 `frontend/z4run*.c`（59.0fps / underrun 0 / 冒烟 13/13）。7c/7d 延后：`dump_fbo_bmp` 括号匹配抽取被字符串/注释干扰导致截断；`hw_present` 内 TRACE 块与 `du/dv/v0` 局部变量耦合，需先改块再搬 | 二进制 173,528；本地/设备 MD5 一致 `da753730…`；前端 active | 2 个 commit（`ccd8c94`、`c637429`）；文档补充"下次顺序" | 下次：先改 TRACE 为带参函数 → 搬 debug → 最后 hw |

| 2026-12-12 19:50 | **z4run 三块抽取完成** | **z4run.c 2,258 → 1,521 行：audio/debug/hw 三模块** | 7a 全局 extern（84 个）→ 7b `frontend/z4run_audio.c`(37) → 7c-1 探针抽成函数 → 7c-2 `frontend/z4run_debug.c`(319) → 7d `frontend/z4run_hw.c`(493)。`frontend/z4run.h` 164 行、`frontend/z4run_min.h` 178 行。每步单独 commit + 实机验证。踩坑：朴素括号匹配被字符串干扰（已写 C 感知匹配器）、`env_str/HW_VS/GL 常量`需显式暴露、多行原型截断、`_GNU_SOURCE` 位置、TRACE 块与局部变量耦合需先改再搬 | 0 警告；GBA 59.1fps / underrun 0；N64 38.4fps + TRACE/SHOT/GLCHECK 正常；冒烟 13/13；二进制 178,720 | 4 个 commit（`9d755a6`…`555f7d2`）；文档更新 | z4run 拆分到此完成，后续新功能按模块加 |

| 2026-12-12 20:35 | **ROM 卡兼容（前端 B + 系统侧需求）** | **前端支持 ROCKNIX/EmuELEC 卡；A（挂载服务）交系统侧** | B：`canon_sys()` 系统目录别名（nes→fc、snes→sfc、megadrive/genesis→md、dreamcast→dc、mame/fba/arcade→fbneo、ports→port），未知/元数据目录不再当系统（System Volume Information、EE_DATA、BGM、bezels、ebook…）。A 需求文档：`Z4OS-给系统侧-ROM卡兼容-需求-2026-12-12.md`，参考实现 `frontend/system/device/z4os-romcard.sh` + `.service`（tmpfs+bind 合成，已在两张真卡实测：ROCKNIX STORAGE/ext4、EmuELEC EEROMS/vfat；EE 卡扫描 512 个游戏）。注意：设备 rootfs 是 squashfs 只读，服务进不了当前镜像，需系统侧下次刷机带上 | 0 警告；EE 卡 512 games；ROCKNIX 布局/存档绑定正常；冒烟/门禁待 Z4OS 卡插回 | commit `2cc94c4`；系统侧需求文档 | 系统侧进 A 后跑一次 Z4OS 卡冒烟+门禁 |

| 2026-12-12 22:30 | **系统侧通知（ROM 卡兼容完成）** | **ROCKNIX / EmuELEC 卡可直接玩，五场景全部验收通过（v35）** | 系统侧新增 `z4os-romcard`（tmpfs 合成 + bind）：自动识别三种布局并统一投影到 `/media/roms`，前端契约不变（仍只认 ROM/BIOS/SAVES/STATES）。实测矩阵：Z4OS 卡 `z4os/premounted`、STORAGE+roms 卡 `rocknix`、EEROMS 卡 `ee`、无标签 exfat（内容探测）`ee`、无卡 `empty`。本轮修 8 处（含 eMMC STORAGE 误判、卡上 ports 未 bind、快路径失效等） | 同步发现并修掉参考实现里的 6 个坑；`platform.json` 语义变更见下：`rom_mounted` 改为读 romcard 状态（不再用"是否挂载点"），新增 `rom_layout`(`z4os|rocknix|ee|empty`) 与 `rom_label` | 系统侧 v35（rootfs 33f45fdc / DTB 805ea542）；`docs/ROM卡兼容-实现计划.md`、`Z4OS-给系统侧-ROM卡兼容-需求-2026-12-12.md` | **前端待办**：① 按 `rom_layout` 做系统目录别名（EE 卡根布局）② 确认 `ROM/ports` 与 `ports/` 是否重复计数 ③ 无卡时读 `rom_mounted=false` 显示"未检测到 ROM 卡" |

| 2026-12-12 21:30 | **前端适配 ROM 卡 v35** | **rom_layout/rom_label 接入 + 系统信息显示卡标签 + ports 去重 + 截图钩子修复** | ①解析 `platform.json` 新增 `rom_layout`/`rom_label`，系统信息页显示「ROM 卡 (STORAGE·rocknix)」②`canon_sys` 不再把顶层 `ports/port` 当系统（统一走 `/media/roms/ports` 专用扫描，避免 ROM/ports 与 ports/ 重复计数）③截图钩子重构 `maybe_shot()`：跳过预热帧、无卡页也能截图（此前无卡 + `Z4OS_TAB=1` 会拍到预热中的首页，属测试钩子缺陷） | 0 警告；无卡页显示「未检测到 ROM 卡」正确；有卡 sysinfo 显示 `STORAGE·rocknix`；`rom_mounted=false` 时提示正常 | commit `a809e4b` | Z4OS 卡插回后跑冒烟 13/13 + 截图门禁 |

| 2026-12-12 21:36 | **ROM 卡大库修复** | **EE 卡 512 截断/机种缺失/占位封面不生效 全部修复（5865 games）** | 用户报：EE 卡机种显示不全、占位封面没完全应用。定位：①`MAX_GAMES=512` 把 5743 个游戏截断，`filt[512]` 还直接越界（段错误）②扫描时每游戏 6 次 stat 探测封面，慢且外卡 gamelist 路径常不存在 → 空白卡。修：`MAX_GAMES 8192` + `filt[MAX_GAMES]`；封面改 `cover_find()` 绘制时按需查找 + 失败回退占位池；扫描耗时日志 + 截断提示；`cps1/2/3→fbneo` 街机别名 | 0 警告；EE 卡 5865 games（原 512）；chips 完整；占位封面全部生效；扫描 787ms；整机启动约 3s | commit `d4330d0` | 自有 Z4OS 卡插回后跑冒烟 13/13 + 门禁；EE 卡部分 GBK 文件名仍显示 `?`（卡编码问题，不影响启动） |

| 2026-12-12 21:56 | **Z4OS 卡复测 + 门禁修正** | **冒烟 13/13、门禁全过；修掉 HUD 电池变化导致的 0.04% 假差异** | Z4OS 卡（LAYOUT=z4os）复测：37 games、chips 正常、真实封面正常、扫描 7ms。门禁曾因右上角状态栏（电量 46%→100%）面板变宽、阴影外扩产生 0.04% 假差异 → `diff.py` 对 x>700/y<100 的 HUD 区域加遮罩；A/A2/B 全部通过 | 冒烟 13/13；门禁通过；`library 37 games` | commit `28a7616` | 无 |

| 2026-12-12 22:35 | **PS2/Vulkan 打通** | **ARMSX2 3.0.3 + malisx2 0.7.0 + Vulkan loader 1.3.274 + 字体，Vulkan 不再崩** | 对照 dArkOS 实现（`christianhaitian/dArkOS` 的 `armsx2/scripts/ps2.sh`）：`VK_ICD_FILENAMES` 指 malisx2、Renderer=14、SDL/Qt 布局、字体位置。我们侧修 5 处：①ARMSX2 3.0→3.0.3（Vulkan 崩溃修复）②malisx2 0.6.1→0.7.0（G52/v7，1.1+4xMSAA）③**系统 libvulkan 1.3.262 与 malisx2 在 GS 初始化崩（`libvulkan.so.1+0x4542c`）→ 内置 dArkOS BSP 同款 1.3.274 并优先加载**④3.0.3 缺 `NotoSansSC-Regular.ttf`（OsdFontPath）→ 补字体⑤启动前清理残留 armsx2-qt（双实例抢 DRM="进去又退出"） | 单实例稳定存活 22s+、无 SIGSEGV、malisx2 driverInfo `v1.r44p1-malisx2.0.7.0`；待 PS2 游戏实测 | commit `06ccec1`；`run_ps2.sh` | 需要一张有 PS2 ROM 的卡实测帧率；建议系统侧进镜像时带 libvulkan ≥1.3.274 |

| 2026-12-12 22:40 | **PS2 输入修正** | **移除 gptokeyb 虚拟鼠标/键盘（大屏模式手柄导航，虚拟输入冲突）** | 大屏模式（Big Picture）原生支持手柄；gptokeyb 的虚拟键鼠会与 PCSX2 SDL 手柄输入冲突。启动器不再拉起 gptokeyb，只清理残留 | 实测 ARMSX2 3.0.3 + malisx2 0.7.0 单实例存活、gptokeyb 无残留 | commit `f814f17`；`run_ps2.sh` | 用 PS2 游戏实测输入/帧率 |

| 2026-12-12 22:45 | **PS2 设置保存修复** | **不再每次启动强制 Renderer=14（用户改“自动”被覆盖的根因）** | `run.sh` 之前每次启动 `sed Renderer=14`；改为尊重 ini，只有显式 `Z4OS_PS2_RENDERER=14\|12` 才覆盖。实测 `Renderer=-1`（自动）启动/退出保持不变 | 设置持久化验证通过 | commit `f814f17` 后续提交；`run_ps2.sh` | 若其它项仍不保存，查 z4watch 退出信号（SIGKILL 会导致不落盘） |

| 2026-12-12 22:55 | **PS2 实机闭环（Vulkan）** | **勇者斗恶龙Ⅴ（SLPM-65555）Vulkan 跑通：52.5→59.9 fps，之前不能玩的现在能玩** | 用户实测：PCSX2 3.0.3 + Auto→Vulkan（malisx2 0.7.0 / Vulkan 1.1.368），PerfLog 52.5/59.9/59.0 fps，EE 46~63% / GS 14~30% / GPU 33~34%，中文翻译文件已加载。对比旧 GLES 55.9fps 更稳，且此前无法运行的 DQ5 已验证可玩 | 实机帧率/画面/可玩性通过 | commit `06ccec1`/`f814f17`/`a56e314`；`run_ps2.sh` | 系统侧镜像建议带 libvulkan ≥1.3.274 |


| 2026-12-14 23:05 | **系统更新（v42–v48）** | **FFmpeg 6.1.5 + rkmpp 硬解/硬编进镜像；低电量切 2016 掉频修复；cpuclk PMU 版** | ①`ffmpeg`/`ffprobe` 在镜像（软解 h264/hevc/vp9、libx264 软编、kmsgrab）②rkmpp 硬解 `h264_rkmpp`/`hevc_rkmpp`/`vp8_rkmpp`/`vp9_rkmpp`，硬编 `h264_rkmpp`（RK3562 仅 H.264 硬编；hevc 硬编不支持）③实测 1080p30 硬解 3.26× 实时，4K30 0.86×（建议最高 1080p）④`z4os-cpu-oc.sh` 修低电量首切 2016 掉频；`cpuclk` 改 PMU 版（输出→实测 NNNN MHz）⑤新增 `rockchip-mpp` 外部包与 ffmpeg 0008/0009 补丁 | 前端可用 `libav*` 或 `/usr/bin/ffmpeg`；接口 `platform.json.cpu.*` 不变 | `system/`（v48 交付包）；FFmpeg 6.1.5 | 后续可做视频播放/录屏 |


---

## v0.4.5（2026-12-31）— 机种栏重排 + NGC 独立机种/目录 + Wii/GC Dolphin 直读/统一横握/4:3/VISkip 配置自动 seed

- **用户要求**：J2ME 先不做；先重排机种；NGC 与 WII 分开两个目录；Wii/GC 用自己的虚拟手柄直读（不用 gptokeyb）；统一横握；4:3 画幅；开启并固化跳帧（Dolphin 仅 VISkip，用户确认接受 VISkip 自动跳帧）；先真实 GC 游戏验证再发布。
- **机种重排/NGC**（tracked 9 文件 +31/-18）：`frontend/include/z4os.h` NSYS 24→25；`frontend/src/app.c` SYS/ROMSYS 新顺序（**全部→PSP→PS1→PS2→FC→SFC→GB→GBC→GBA→NDS→3DS→N64→NGC→WII→MD→SS→DC→街机→Flash→RPGMK→ONS→KRKR→RENPY→WOLF→Ports**）+ 两条 `_Static_assert`；`library.c` SYSC 25；`apps_scan.c` `ngc/`+`gamecube`/`gc` 别名；`cardinit.c` CI_ROMSYSTEMS 23 目录；`ui_emu.c` sys_label NGC/WII；`ui_dirs.c` 内置回退；`frontend/assets/i18n/dirs.en-US.txt`；`tools/release/apps-payload.txt`（**4041 项**：+`apps/emulators/conf/ngc.conf`、+3 `wii/config` ini，−`wii/bin/control-gen`/`wii/bin/gptokeyb`/`wii/run.sh.z4os.bak`）。
- **Wii/GC Dolphin 配置（apps）**：`apps/emulators/wii/run.sh` **4,702B `2a5c321ebec7624318f4745a98cfb6ae`**（gptokeyb 启动块/GPTO_*/SDL_GAMECONTROLLERCONFIG_FILE/cleanup 删除，仅清理旧残留 gptokeyb；每次启动从 `apps/emulators/wii/config/` seed 三配置；按 platform.json screen 自适应 **4:3→AspectRatio=2 / 宽屏→0**；**NGC 路径 `ngc/|gamecube/|gc/` → Dolphin.ini `[Core] SIDevice0=6`（GCPad1），Wii→0**；存档软链保留）；`wii/config/WiimoteNew.ini` **531B `f4237aa5…`**（`Options/Sideways Wiimote=True`、`Device=evdev/0/retrogame_joypad`、反引号控件名：A=`Button 1`、B=`Button 0`、1=`Button 3`、2=`Button 2`、−=`Button 8`、+=`Button 9`、Home=`Button 10`、Shake=`Button 4`、D-pad=`Button 13–16`|`Axis 1/0`、IR=`Axis 3/2`）；`GFX.ini` **63B `7b23949387f650a29a29d5f6e3135e75`**（`AspectRatio=2`/`Crop=False`/`[Hacks] VISkip=True`）；`GCPadNew.ini` **970B `666aeebaad28ef7b16f11c4ed9ba1bc2`**（GC：A=Button1、B=0、X=3、Y=2、Z=7、Start=9、Hotkey=8、D-pad=13–16、Main=Axis1/0、C-Stick=Axis3/2、L/R=4/5、L/R-Analog=4/5、Triforce Coin=10/Service=6；无扳机轴/FF/Rumble）。
- **根因与更正**：Dolphin 本构建仅 evdev 输入后端（无 SDL）→ `SDL/0/...` 无效；控件名含空格需反引号 `` `Button 1` ``；正确设备名 **`retrogame_joypad`**（retro+game；此前误写 `retorgame_joypad` 为拼写错误）；最终 Dolphin evdev 直读 `retrogame_joypad` + 自带映射 + Sideways 成立，gptokeyb 移除；之前“保留 gptokeyb/不能直读”结论作废。标题闪烁随直读+统一横握+4:3 消失，与 VISkip 无关（用户 A/B：开 VISkip 不闪且更流畅，保留 VISkip=True）。
- **验证**：前端 clean rebuild（bump 后由前端补 UI 0.4.5 hash/数据）；AIS `.203`：机种顺序/PSP 最前、NGC/WII 独立入口、`gamecube/` 别名 `[sys] NGC 1`；Wii 卡比全键用户确认通过（gptokeyb 消除、CI 仅 evdev/0/retrogame_joypad、标题不闪、4:3 铺满、VISkip 更流畅）；SELECT+START 正常回 Home（此前“重进”为 autolaunch 测试残留 env，删 dropin 后还须 restart z4os-frontend）；`/data/dolphin-home` 三配置 seed 重建通过；真实 NGC《塞尔达传说 黄昏公主》ISO（1,053,171,712B）从 UI 启动：SIDevice0=6、GCPadNew 被读，用户按 A 进 Choose a Quest Log 并确认按键没问题；慢但可玩（2016MHz performance、55.5°C、714MB、load2.1、无 OOM/拷贝；用户接受，不做 GFX 加速试验）；《最终幻想 水晶防线R2》统一横握可玩（用户“已经在玩了，没问题”）；Wii/GC 配置 payload 4041，废弃 wii gptokeyb/control-gen/旧备份物理删除。
- **发版**：用户确认发 v0.4.5；系统镜像沿用 v105（无系统改动）；仅前端/apps 更新；NGP/XF 发布时离线仍 v0.4.3，上线后先补 v0.4.4 再本批。最终 UI/apps 数据待补。

## v0.4.4（2026-12-30）— 多碟游戏启动 4s 大字提示 + SELECT+R1/L1 弹换盘列表选盘

- **用户要求**：自动检测无法覆盖全部游戏，保留手动换盘；先要求“启动多碟游戏时弹 ~2s 的框显示换盘快捷键”，随后因 FF8/FF7 等反向换盘（从 Disc 2/3/4 开新游戏要被要求插 Disc 1）改为“**快捷键弹列表选盘**”，并要求启动 OSD 字体加大、时间延长到 4s。
- **实现**（工作树 4 文件：`frontend/z4run.c`、`frontend/z4os-osd.c`、`frontend/z4run_min.h`、`frontend/include/osd_client.h`；+294/-10）：
  - 启动提示：进入多碟游戏约 0.5s（frame 30）发一次 `hint disc`；OSD 画 **720×128 圆角提示卡**（标题 26px、快捷键行 22px，中英随系统语言），显示 **4s** 自动消失；仅 `num_images≥2` 弹一次，单碟/无 Disk Control/OSD 不可用不弹；`Z4RUN_NO_DISC_HINT=1` 可关。
  - 换盘列表：**SELECT+R1 或 SELECT+L1 → 暂停游戏 + 居中弹换盘列表**；显示核心真实盘名（接 ext Disk Control env 57/58 `get_image_label`，如“生化危机 2 A/B”“Final Fantasy VIII Disc 1..4”）；当前盘标“· 当前”，默认高亮下一张；`↑↓/L1/R1` 选、`A` 确认、`B` 取消；确认后关列表→恢复音频/模拟→按原顺序 `Eject(true)→set_image_index→Eject(false)`（与 v0.4.0 相同，`disc_swap_to(target)`）；取消不切盘；**OSD 不可用（kmsdrm）回退旧的直接下一张/上一张**；不做自动检测。
  - 调试：`Z4RUN_TEST_HOTKEY` / `Z4RUN_TEST_DISC_MENU` 钩子；`hint disc`/`discmenu` OSD IPC。
- **验证**：`make dev-z4run`/`dev-osd`/`osd` 0 warning；最终 **z4run `19c21fcacead451e0af2e1eda9618b02`/195,680B**（旧 `777f4542`/190,608B）、**z4os-osd `43f533efeb68725e25ed3058fd127ee2`/54,320B**（旧 `8d6742d9`/49,992B）；z4watch/UI 未变（UI 仍 0.4.3 构建 `d3c6bd2f`）。AIS `.203` 实测（RE2 m3u）：启动 4s 大提示（实拍 `v043-verify/AIS/hint4s-h1.png`，+2.4s 仍显示、+4.4s 消失）；SELECT+R1 开列表（`discmenu-hotkey.png`：生化危机 2 A · 当前 / 生化危机 2 B 高亮 / ↑↓ 选择 A 确认 B 取消）；A 确认 `menu closed → eject=1 → switching to disk 1: 生化危机 2 B.cue → swap 0→1 / 2 → eject=0`，CD-ROM `SLPS_01511`，18.4fps 继续、进游戏画面（`discmenu-confirm-frame600.png`）；B 取消 `swap_count=0` 游戏继续；单碟《恶魔城》不弹。注：frame 60（开机加载中途）强行换盘会让核心停帧，非用户场景（游戏运行/提示时操作）。NGP/XF 离线未更新，上线后补部署/验证。
- **发版**：用户确认发 **v0.4.4**；系统镜像沿用 v105（inputnorm `0e934366`，无系统改动）；仅前端/apps 更新（UI 重建 + z4run/z4os-osd 新二进制）。apps/镜像资产数据待补。

## v0.4.3（2026-12-29）— 游戏页排序：机种优先 + 组内拼音/字母/数字首字母顺序

- **用户反馈/要求**：“游戏页面排序方式是什么，看着像首字母但顺序不对”；明确要求“**优先按机种顺序，然后每个机种里面游戏按首字母排序**”。
- **根因**：`cmp_games` 已机种优先(`sys_rank`)但组内 `strcmp(name)` 是 UTF-8/Unicode 码位序（AIS FC 实测：三国志→三目童子→中东战争→人间兵器→兔宝宝…不是拼音）；英文大小写/符号不直观；`qsort` 在 Ports 扫描之前，Ports 按目录顺序追加、组内无序。
- **修复**（新增 `frontend/include/game_sort.h`、`frontend/src/game_sort.c`、`frontend/tests/unit/test_game_sort.c`；改 `frontend/src/apps_scan.c`、`frontend/Makefile`）：`game_name_cmp` 排序键——数字 0-9 在前、英文 A-Z 忽略大小写、中文用既有 `PY_INIT` 拼音首字母；同首字母按整名首字母序列细分（如 超级魂斗罗 `cjhdl` < 超级马里奥兄弟 `cjmlaxd`）；标点/★/《》跳过；表外汉字/假名排字母后；最后忽略大小写全名/原全名兜底。`cmp_games` 机种优先不变（`SYS[]`/左侧机种栏顺序 DC→FC→GB→…→Ports）；`qsort` 移到 Ports 扫描之后；Makefile 注册 `test_game_sort` 单测。
- **验证**：clean rebuild 后 host/cross/dev-z4run 全 0 warning；`make test`/`SAN=1` PASS（含 ALL GAME SORT TESTS PASSED）；strings UI `0.4.2=0/0.4.3=4`、host `0.4.3=5`。**最终 UI `d3c6bd2f49f25c09e802785772083150`/528,016B**（host `df89ef61…`/2,168,216B；z4run/z4watch/osd 不变）。apps：UI d3c6bd2f、ui.en-US `0f92ce88…`/267、about.en-US `a8c47c8d…`、legal about `6fa09998…`；coreopts/zh/pool/allowlist 未动。**三台部署并核验** About `Z4OS 0.4.3`/System Info `Z4OS ver0.4.3 / z4os-shell 0.4.3 (515.6KB)`/设置 `Z4OS 0.4.3`、均 Home、dropin0、无残留进程。AIS（281 games、ROM 卡已挂载）排序实拍 `v043-verify/AIS/v043-sort-top.png`：斑鸠→鸦-Karous(DC)→爱的小屋→阿拉丁→兵蜂→冰山登山者→超惑星战记→超级魂斗罗(FC)，FC 尾部 杀戮战场→三目童子→…→淘金者2；与预览版 9390aca3 一致。NGP/XF 库为 0、排序仅在 AIS 视觉验证（同一代码/单测通过）。OSD：PPSSPP AIS 36%/NGP 42%/XF 42%（音量恢复 35/40/40）；AIS FBNeo 19 项/UNIBIOS 保留。
- **发版**：用户确认发 **v0.4.3**；系统 rootfs/镜像 v105 不变（inputnorm `0e934366`，系统侧确认不出 v106，v0.4.2 handoff 继续有效），仅前端/UI 与 apps 变更。apps **`z4os-apps-v0.4.3.tar.zst` 422,208,335B/4040 成员/SHA-256 `a6c62bcbf1da80e0806cd3f3979596fedf9415b46e53b5445f6fa5981c671b2f`**；镜像沿用 `z4os-20261229-v105.img.zst`（304,381,647B/SHA `c547b246…`）。随 v0.4.3 tag/Release 发布。

## v0.4.2（2026-12-29）— 核心设置修复与标准化、启动焦点、inputnorm回零、OSD sway、新封面池

- **核心设置（前端+apps数据）**：修复多词多选值被逗号拆碎/cur32截断/旧非法token卡死（US完整值表+Copt64+非法值回退）；FBNeo核心设置按RA标准化19项（17通用+NeoGeo Mode/Memcard Mode），移除全部1941动态DIP并自动清理旧覆盖，保留用户UNIBIOS；coreopts32f195bf/462488B、zhcb902bc8/16204B。
- **启动/返回焦点错位**：预热页focus污染、切页旧focus、坏快照半恢复、Home最近act7全库下标4根因修复；坏快照回滚干净首页第一项。
- **摇杆回零不稳定/游戏飘（系统 inputnorm）**：虚拟uinput fuzz/flat54→0，回中0事件不再被内核defuzz过滤（原ABS_Y卡-43）；用户态径向死区216保留；AIS已运行新二进制/松手四轴0,0,0,0；XF/NGP需同版rootfs。
- **全局 OSD 独立模拟器不显示（设备配置）**：全局OSD仅sway启用；AIS/NGP历史frontend.mode=kmsdrm导致不显示，已切回sway并验证三台PPSSPP中z4os-volume OSD正常（AIS/NGP/XF）；kmsdrm无全局OSD，发布说明明示。
- **封面/README/合规**：新冒险者20张占位图池（hash0950e749…）替代旧池，allowlist更新；README五张DEMO演示官图更新；旧备份不入发行包；用户确认保留UNIBIOS。
### v0.4.2 内容明细（2026-12-29）— inputnorm fuzz/flat=0 回零修复、全局 OSD 仅 sway 的设备配置修复、发布资产

- **摇杆回零（系统代码）**：`system/board/z4os/src/z4os-inputnorm.c` 将虚拟 uinput 的 `CANON_ABS_FUZZ/FLAT` 54→0（用户态 `CANON_ABS_DEADZONE 216` 径向死区保留、正负对称）；旧二进制 `344da836…` 回中 ABS_Y 卡 -43，新二进制 `0e934366…` 实拨松手两次采样四轴 0,0,0,0（AIS）。rootfs `ab7e8b53…`/SHA `fe9f738c…`/318,926,848B 已含该二进制。
- **全局 OSD（设备配置，无代码）**：`z4os-osd` 只在 `Z4OS_STACK=sway` 启动/绘制；AIS/NGP 历史 `frontend.mode=kmsdrm` 导致独立模拟器无 OSD，已切回 sway/wayland（XF 原本 sway），三台 PPSSPP 中 `z4os-volume set` OSD 实测显示（41/42/42%）。kmsdrm 仍可用但无全局 OSD，若再回退会复发。
- **v0.4.2 发布**：v0.4.1→v0.4.2 版本位/legal/SOURCE-OFFER/README/发布说明；apps `z4os-apps-v0.4.2.tar.zst` 422,209,437B/4040成员/SHA `2487b37f…`（UI `bc987d8b…`、catalog `10bd754c…`、coreopts `32f195bf…`、zh `cb902bc8…`、新冒险者20图池）；通用镜像 `z4os-20261229-v105.img.zst` 304,381,647B/SHA `c547b246…`（raw `7ebcdec7…`/3,959,422,976B），p2 前缀=rootfs、boot 哈希一致、90-selfcheck 154 项通过（0 ✗）。NGP/XF 的 inputnorm 更新随系统侧后续 rootfs 补验。

### v0.4.2 内容明细（2026-12-27）— 封面占位图池换代（冒险者20张）+ apps allowlist 同步；UNIBIOS 由用户确认保留

- **用户需求/合规**：替换旧占位图池（旧蓝发女仆“鲸鱼娘”虽为提示词生成，角色原型仍属原作者，发布不合适）；新“冒险者”形象为用户自生成、无原作者原型问题，更贴封面风格。用户确认 NeoGeo `UNIBIOS` 保留（AIS `/data/config/coreopts/fbneo.conf` `fbneo-neogeo-mode=UNIBIOS`，默认DIPSWITCH/MVS首次启动会花屏；UNIBIOS不花、区域自由，属用户数据不入repo）。
- **apps资产（ignored，尚未发行）**：`apps/assets/covers/pool` 整池替换为 `adventurer2-01.png … adventurer2-20.png`（20张、192×256 RGB、共 **1,995,251B**；旧池20张1,922,667B已删；内容哈希 `md5sum pool/*.png|md5sum` = **0950e749fdb310b2a363fa24d42dd88b**）。分配机制不变；真实封面优先。旧池备份只留档：本地covers-pool-backup-zero4-20261227.tar、AIS /data/config/covers-pool-backup-20261227.tar，**不入发行包**。AIS实测4个无封面游戏换新冒险者图、真封面不变；Z4OS_WARM_COVERS=1 全量113张失败0；清coverthumb旧117个/3376KB后用新池重烘113张失败0（96个/2756KB，covfail0）；清dropin回Home，UNIBIOS/fan manual100/RGBoff60保留。
- **tracked allowlist修复**：`tools/release/apps-payload.txt` 仍列旧20个`cool-*`/`pixel-*`文件（apps旧池删除后下次pack-apps会`payload member missing`，新池也不会进包）→ 原位替换为 `apps/assets/covers/pool/adventurer2-01..20.png`；总条目仍 **4040**；无旧pool/covers-backup条目；全部4040项 exists or symlink。**不改源码**：UI仍252f577c/523688B、host b00f7f68、z4run777f4542、coreopts32f195bf、zhcb902bc8、catalog81be12af/267不变。试pack到/tmp：422,209,436B/4040files/SHA `83649ed99a1da29ec70346eb9b2cea0351b0846b897d7782e63e671df9a66981`（仅验证，已删；归档内pool恰20张adventurer2、无旧图/备份；coreopts/zh/UI在包内）。
- **状态**：基于main7aeb947（v0.4.1）；本commit=allowlist+changelog；**未bump/tag/打包发行**；v0.4.1 tag/资产未动；NGP离线未部署/未验证新池/本版。当前v0.4.1后待发：51fd4b8多词值、54c5bf1FBNeo标准化、7aeb947启动焦点、本allowlist+新封面池；若用户确认 **v0.4.2**，pack apps必须为 **UI252f577c + coreopts32f195bf + zhcb902bc8 + 新adventurer2池**。

### v0.4.2 内容明细（2026-12-27）— 开机/重启后焦点显示首页第一项、按A启动别的内容：预热焦点/切页旧焦点/坏快照/Home act7下标修复

- **现象/日志根因**：同boot返回时，prewarm tab1/tab2把`focus[]`换成软件页act9；返回首页保存快照成`tab=0 act=9 idx=0`，恢复时首页找不到act9→高亮停在首页第一项但快照已恢复sel_chip/search/sel_game等半状态，按A用旧焦点/错下标启动。4点：①`prewarm_step()`只恢复tab/focus_idx未恢复focus[]/page_lock，预热窗口按A用预热页条目；②`go_back()`/`tab_focus_sync()`切页不清旧focus/不置page_dirty，软件页B回首页后A用旧act9并写坏快照；③`return_focus_apply()`找不到(act,idx)却保留当前焦点而已恢复sel_*，sel_chip非全时filt[f.idx]非恒等；④Home最近行act7是games全库下标，case7却按过滤后下标`filt[f.idx]`启动（旧bug）。
- **修复（4前端源码 +59/-6）**：`render.c` prewarm前保存focus[]/nfocus/focus_idx/tab/page_lock，render后恢复focus[]+lock（预热仍只烘缓存不present）；`nav.c` `tab_focus_sync()`加`focus_reset(); page_dirty=1; dirty=1;`，几何导航仅`tab==1`写sel_game；`action.c` Home(tab0) act7直接`launch_game(f.idx)`（全库下标，不写sel_game），游戏页仍走filt映射；`go_back()` tab!=0→0加focus_reset+page_dirty+dirty；`return_focus.c`新增static `rf_home_first_clean()`清tab/focus/nfocus/sel_game/sel_chip/sel_emu/sel_tile/sel_core/grid_first/fav_page/fav_focus/page_lock/cat_req/set_first_req/search_str/search_open/soft_top/emu_top+refilter+dirty；落位失败调用它并日志`返回焦点未找到 …（回滚干净首页第一项）`。
- **验证/载荷**：UI **252f577cad926a02761c807878d50296/523,688B**；host app b00f7f68…；z4run777f4542不变；clean host/cross/dev-z4run0warn、test/SAN PASS、strings唯一0.4.1；coreopts32f195bf/462488B、zhcb902bc8/16204B、catalog81be12af/267未动；apps UI同步252f577c，旧UI备份.bak.pre-focusfix=cba1274a。AIS `.203`：坏快照tab0 act9 idx0 sel_game5 sel_chip4 grid_first1 search=a→日志回滚干净首页第一项；按A启动mslug2（core日志Romset name mslug2/Initialized driver for mslug2），新快照tab0 act7 idx93/sel_chip0/search空；退出z4run同boot→返回落位tab0 act7 idx93→focus_idx0，预热完成、快照消耗；再按A仍mslug2；第三次退出仍合法落位。截图focusfix-badrollback/afterA/return-home/home。清场Home、无z4run/无快照；marker stock/govperformance/fan manual100/RGBoff60、dropin0/mount0、AIS 26 ROM未动。独立Docker tests/checkprivate/preflight/diff/sync过。
- **状态/限制**：基于main54c5bf1（v0.4.1）；**未bump/tag/打包**；v0.4.1 tag/资产未动；NGP `.156`离线/低电未部署/未验证本修复已记录。若用户确认 **v0.4.2**：apps需用**UI252f577c** + coreopts32f195bf + zhcb902bc8；加上51fd4b8/54c5bf1/本修复。当前main已含4个v0.4.1后修复，待用户定版本。

### v0.4.2 内容明细（2026-12-27）— FBNeo 核心设置标准化：`[fbneo]` 30→19（参考 RA，去1941动态DIP；旧覆盖自动清理）

- **用户要求**：“不要从1941导，参考RA做标准核心设置；核心设置里怎么有好几个1941”。根因：`[fbneo]`段原用1941 dump的30项=通用16项+14个`fbneo-dipswitch-1941-*`（静态per-system清单塞了单游戏DIP）。对比RA与三份核心注册dump(1941 30/captcomm29/mslug2 48)：通用 Core Options 17项（含`fbneo-diagnostic-input`，1941旧dump没有）+ NeoGeo共享2项（`fbneo-neogeo-mode` 7值含DIPSWITCH/MVS/AES/UNIBIOS；`fbneo-memcard-mode` disabled/shared/per-game）；其余为按当前ROM动态DIP+16 debug-dip，静态per-system不收录。
- **数据**：`[fbneo]`30→**19项**（17通用+2 NeoGeo），删除全部1941 dip，不引入其它动态DIP；其它9段不变（fc44/gb32/gbc32/gba17/md62/n64 65/psx60/sfc43/rpgmk314）；全文件698行/0处1941。新 `apps/emulators/conf/coreopts.txt` md5 **32f195bfbb9509a17331b0f498e1f0c0/462,488B**（上版60546a0e…/463,191；备份copt-fix-20261227/coreopts.txt.pre-fbneo-standard）；新 `apps/emulators/conf/coreopts_zh.txt` **cb902bc8c0900ab84d3a99e4ba4e25cc/16,204B**（+K诊断输入/Neo Geo 模式/记忆卡模式；+V DIPSWITCH/MVS/AES/UNIBIOS/per-game/shared等翻译）。UI **cba1274ac25c1d59a329137e1715088d/523,688B**；host f8a0d2db…；z4run777f4542、catalog81be12af/267/about未动；strings仍唯一0.4.1；clean rebuild host/cross/dev-z4run0warn、test+SAN PASS。**apps数据ignored尚未进发行包**，v0.4.2待用户确认后再打包apps。
- **前端tracked1 `frontend/src/ui_emu.c`**：`coreopts_load()`读取用户覆盖时，若key不在当前选项表→`copt_repaired=1`；函数末尾`coreopts_save()`重存→打开一次核心设置即自动清掉旧1941覆盖行，合法用户值（含`fbneo-neogeo-mode=UNIBIOS`）保留；未变其它加载/保存逻辑。
- **验证**：新表结构fbneo19/其它不变/1941全文件0；374个UI项default全在vals/无重复/空项/最长值42,2956,3005；新3个key确在fbneo_libretro.so字符串中（旧fbneo-dipswitch-1941无）；zh新翻译齐全。AIS `.203`实测：打开FBneo核心设置显示`19项`无1941；旧`fbneo.conf`31行→**19行**自动清1941且`mode=UNIBIOS`保留；NeoGeo模式显示Universe BIOS→Enter→→DIPSWITCH（按DIP开关）→←UNIBIOS；其它用户设置保留；清场Home、无z4run、dropin0/mount0、fan manual100/RGBoff60；临时文件清。**动态per-game DIP（1941金币/难度、mslug2 BIOS/Unibios_mode等）静态清单仍不显示**（RA按当前ROM动态给；若以后要做需另设计按ROM读取）。NGP `.156`离线未部署/未验证全部改动；v0.4.1 tag/资产未动；未bump/tag/Release。

### v0.4.2 内容明细（2026-12-27）— 核心设置多词多选项“改了就回不去”修复（完整值表 US 分隔 + Copt64 + 非法值归一化）

- **现象/根因**：模拟器→核心设置，多词多选值（FBNeo 采样插值 `4-point 3rd order`、GB 内置调色板 `GB - DMG` 等）改后回不去。旧 `apps/emulators/conf/coreopts.txt` 把多词值按空格/逗号拆 token（`4-point,3rd,order`/`GB,-,DMG`），`coreopts_step` raw cur 匹配不到→回第0项；旧9段385项中31默认不在旧vals、52项值列表不全。`Copt.def/cur[32]`又截断完整值（最长42，如`PixelShift 28 - GB Washed Yellow Backlight`）；AIS旧token脏值`fbneo...Difficulty=(Easiest)`、`gb...internal_palette=GB`无回退。非翻译回写。
- **数据修复**：独立aarch64 dumper只dlopen core/set_environment/init（FBNeo另load_game 1941.zip）从设备core重导9段：fbneo30/fc44/gb32/gbc32/gba17/md62/n64 65/psx60/sfc43；key集合/顺序/条数与旧表一致；**`\x1f`(ASCII US)分隔完整值**（值本身可含逗号，如`TWB64 272 - Gold, Silver, and Bronze`），旧逗号格式仍兼容读；特例md `genesis_plus_gx_overclock`默认`100%`→`100`（core值表只有100..500）；rpgmk314项原样未动。新 `apps/emulators/conf/coreopts.txt` md5 **60546a0e7bad032615cd254b26a0fdc4/463,191B**（旧42062a42…/463,219B，备份copt-fix-20261227/coreopts.txt.old）；`apps/` ignored，需下次发行重新pack apps（当前未打包/未发新版）。
- **前端2文件**：`include/z4os.h` `Copt.def[32]→[64]`、`cur[32]→[64]`；`src/ui_emu.c` `copt_val_sep`/`copt_val_member`（优先/旧逗号兼容）；`coreopts_load` 对非法cur→def并仅当修复时`coreopts_save()`重存（幂等）；`coreopts_step`按新分隔符拆值，cur不在列表先找default，再回第0项。最长值42/默认28/最长vals2956/最长行3005，3200/4096够用；尾随空格值按原样保留（load/save不trim）。UI **ea8b2099e10a7a2632829d4de9fc767b/523,688B**；host app f5584012…/2,158,200B；z4run777f4542、catalog81be12af/267/about未动；clean rebuild host/cross/dev-z4run0warn、make test+SAN=1 PASS；strings唯一0.4.1。
- **验证**：新表与设备dumps的385个UI项逐值比对 **0差异**；默认全部在值表内、无重复/空项/超长；全选项循环模拟回默认/全部可达；AIS `.203` 部署新UI+新coreopts：FBneo采样插值 `4-point 3rd order→disabled→2-point 1st order→4-point 3rd order→←→` config一致（coptfix-fbneo-step1..5.png）；GB `internal_palette GB→GB - DMG` 自动修，TWB64_3 idx70的含逗号`TWB64 272 - Gold, Silver, and Bronze`可选并←→回271/272；恢复TWB64_3默认；5个已保存conf（fbneo30/gb32/gbc32/gba17/psx60）新表bad0，diff仅2处旧token归一化，其它用户设置保留；清场Home、dropin0/mount0、marker stock/govperformance/fan manual100/RGBoff60；卡上26 ROM未动。
- **状态/限制**：基于main b9c0642（v0.4.1）；commit仅 tracked2+changelog；**未bump/tag/Release，v0.4.1 tag/资产未动**；`apps/coreopts`新数据尚未进入任何发行资产，旧v0.4.1 apps仍是旧coreopts。**NGP `.156` 离线未部署/未验证新表+新UI**；上线后应部署同一套并核自动修复。FBNeo核心版本FYI：设备自报v1.0.0.03 261128 GITd31b388（2026-11-28 nightly commit d31b388；上游buildbot nightly分发，非2019老版）；更新非必须，若追新nightly需重导coreopts+回归常用ROM。是否发补丁版 **v0.4.2** 待用户确认（届时需要bump版本位、重编UI、pack含新coreopts的apps、NGP补验或写限制）。

## v0.4.1（2026-12-27）— CPU 档位持久、首局性能修复；AIS 有风扇机型 OC 2.2GHz 第三档

- **v101 CPU 档位重启复位**：`z4os-cpu-oc.service` 删除 `ExecStop=/usr/bin/z4os-cpu-oc off`（旧 off→stock 覆写用户 marker）；档位以 `/data/config/cpu-mode` 为权威，开机由 boot 应用。
- **v102 首次进游戏 governor race**：`z4os-cpu-oc.sh` 把 `set_gov_auto` 提前到 toggle/set_max 之前，写完 governor 后只动 max，不再覆盖游戏写的 performance。
- **v103 首次启动应用仍降频**：stock 档默认始终 performance（schedutil 仅 saver）；前端删除每次启动重复的 `cpu_boot_sync()`（避免 boot 的 1800→2016 toggle/verify 与首局 governor/GPU 锁频相撞导致 CPLL fallback 1800）；开机由 systemd 应用一次。
- **v104 AIS 超频 2.2GHz 第三档**：AIS DTB 有 pwm-fan → `oc_available=true`；NGP/XF 无 → 无第三档、`mode oc` 拒。前端动态三档（仅 AIS 显示“超频 2.2GHz”）、读 platform.json `cpu.oc_available`；设置保存/重启保持 OC、切回 stock/saver 正常。系统 `flock` 串行化并发切档，caller/ppid 写日志。OC 1.3V（AVS 实测 2146–2153MHz）；**已知限制：单核/游戏 ~62.8°C 稳态无限频，4核满载到78.7°C/75°C trip 会 1800↔2016 限频，风扇200也压不住**（详见 v104 明细/发布说明）；低电按用户指示不做自动降档/提示（LED已有）。
- **v0.4.0 全部内容保留**（多碟换盘、gamelist自动补全、封面缓存、充电图标/电流判据、摇杆死区、风扇 UI/驱动）。主要载荷：v104 clean raw `z4os-20261227-v104.img`，rootfs `57c792bc…`，系统镜像v104；前端 UI v0.4.1 重建。**未改 XF55H（继续暂缓）**；v0.4.0/v0.3.9 tag 与资产不动。详见 `docs/release-notes-v0.4.1-short.md`。

### v0.4.1 内容明细（2026-12-27）— v104：AIS 有风扇机型开放超频 2.2GHz 第三档（1.3V）+ flock/caller + 前端动态三档

- **需求**：用户“AIS 有风扇了可以开 OC”。OC 可用性跟 DTB 走：`z4os-cpu-oc.sh oc_available()` 与 `z4os-platform.sh CPU_OC_AVAILABLE` 同为 `[ -f /etc/z4os/oc-available ] || [ -d /sys/devices/platform/pwm-fan ]` → AIS DTB有 pwmfan=true；NGP45H/XF55H 无→false，`z4os-cpu-oc mode oc` rc1 且 marker 不变。platform.json `cpu.oc_available` 做前端能力位。OC=insmod z4os-cpu-ocvol.ko uv=1300000（OPP 2016000 抬到1.3V，AVS 拉高实测），回 stock 自动 rmmod/回1200mV。
- **系统2文件**（相对b759aca）：`z4os-cpu-oc.sh` 8f021617…→**2625afd301356bd1c582421298d3c014**；`z4os-platform.sh` 71a3d81d…→**27999f3900bcecacfa086e056168c962**；+ `system/docs/2026-12-27-v104-ais-oc-flock-hotfix.md`。新增：脚本顶部 `flock 9`（/run/z4os/cpu-oc.lock）串行化前端异步 mode 调用，避免快速连切marker/gov不一致；cpu-oc.log mode行加 `caller=<comm> ppid=<ppid>`；保留 v101 去ExecStop/v102次序/v103 stock performance。rootfs含 `/usr/bin/flock`。
- **前端11文件**：`cpu_state.h` 加 `cpu_oc_available`、`cpu_refresh_tries`；`cpu.c` 从 platform.json cpu.oc_available 解析（入口重置，缺字段/旧rootfs→0）、`cpu_mode_count/clamp/step`、NCPU_MODE=3、cpu_mode_apply支持 saver/stock/oc（fallback safe/off/on）；`app.c` CPU_MODE_NAME加“超频2.2GHz”，直接采用系统tier0/1/2、不再把tier2落回stock；启动先 `cpu_status_load()` → `settings_load()` → `cpu_mode_clamp`（只有夹值改变才 `settings_save()`：AIS true保2不写回1，NGP/false 2→1归一化）；nav按可用档循环（AIS 0/1/2，NGP0/1，无能力不发oc）；settings/ui_settings/ui_sysinfo clamp显示；i18n +`超频 2.2GHz=Overclock 2.2GHz`。**review修复**：①settings_load在能力读取前夹掉已存mode2的顺序bug；②OC切换实际需≥3–8s（set_high_toggle/verify/ocvol/refresh_platform），2.5s刷新会读旧stock tier把UI回退2.0：改为切档后在platform tier追上目标前每500ms重读（最多24次，约12s），不一致不覆盖手动选择，超时才接受系统实际。最终 UI **a67833c27a8a979f6132431a777c7b1b/523,688B**（70483477/eede2633作废）；catalog **415bd3bb67b5d9c4aa05470dc8dc42df/267**；z4run777f4542不变。
- **交接/构建物**：`z4os-system-20261227-v104.tar.gz` 2,614,739B / 409条 / SHA-256 `93a4ef845f12c591319983b34a5a52298efd606b7f638d85d95805d494ff1042`；preflight过/包md5与工作树一致。新rootfs **57c792bca0add77057f49f376dbf551c** /318,926,848B / SHA-256 `d35133c675ddea881425ae4ac54add830a7bc52988da216552655bd2c24e2a51`；新raw `out/z4os-20261227-v104.img` 3,959,422,976B / SHA-256 `a79255de37c0080ac1942ccf77876568a2e8af8d195dd2947c61358d2fd9f35f`；p2md5==rootfs；AIS已推 v104（02:31:47重启）；NGP修复为从TF/dev/mmcblk1p2启动v104（PC直写p2读回md5一致），oc_available=false、mode oc rc1。我独立用unsquashfs确认rootfs内flock可执行、cpu-oc.sh md5 2625afd3…/platform 27999f39…及flock代码；sh -n/preflight/check-private/diff/sync/Docker tests过。最终UI独立Docker tests/check-private/preflight/diff/sync/strings唯一0.4.0过。
- **验证/已知限制**：AIS `.203` `mode oc`：vdd1300mV、cpuclk2146–2153MHz、govperformance、markeroc；**重启仍oc/UI超频2.2GHz**（系统02:31:47重启后vdd1300+前端`v104-final-ais-05-oc-afterreboot.png`）。前端修复后 `v104-oc-t0/t2_5/t4/t6/t8` 均显示超频2.2（UI不回退），`04-stock20`回高频2.0。热压（AIS充电中）：单核 yes180s+fan auto 47→56→62.8°C稳态、PWM100→150~2100MHz、cd0无限频（≈游戏负载OK）；4核 yes180s+fan auto 最高78.7°C、PWM→200、~75°C passive trip(75000)使max1800↔2016抖；4核+fan manual200恒定 77–80°C、cd0↔1反复限频 → **4核满载1.3V风扇200也压不住**，known limit。低电按用户明确指示不做CPU自动降档/提示（LED已有）；之前21% saver×2→stock×2经用户确认是UI按键切档非低电策略；已加caller/ppid日志供定位。NGP旧rootfs(前UI70483477)A/B：无oc字段cpu_mode2→1并save/不发oc；模拟AIS true时mode2保持显示超频；恢复原stock两档循环正常。XF未验证/未推仍两档。
- **状态**：v0.4.0（462bf00）后 system hotfix 链 v101→v104；本commit=`frontend11 M + system2 M + doc + changelog`；**不自动bump/tag/Release**；v0.4.0/v0.3.9 tag与资产未动；XF未动。若用户确认补丁版按v0.4.1（需带v101–v104、新rootfs57c792bc/raw v104/UI a67833c2/catalog415bd3bb）。

### v0.4.1 内容明细（2026-12-27）— v103 hotfix：首次启动应用仍降频（CPLL toggle/verify 撞首局）→ stock 改 performance + 去前端重复 boot

- **实测根因（v102后仍有fallback）**：stock开机+PMU采样+前端`Z4OS_AUTOLAUNCH_SYS=ps2`真实launch→scaling_cur=2016000时PMU实测396/577/520/395/590MHz，`cpu-oc.log fallback want=2016000 ghz=0.573 -> 1800000`→max变1800000。链条：前端`cpu_boot_sync()`（app.c:205）每次启动后台再跑`z4os-cpu-oc boot`→do_boot stock的set_high_toggle(1800→sleep1→2016)+verify撞第一次进游戏的cpu_boost(performance)+GPU/DDR锁频→2016 CPLL锁不住→verify读0.573→fallback1800；退出重进=前端重启再boot，verify通过恢复2016。AURKNIX开机即performance、无toggle/verify所以无此问题。
- **修法A+B（2源码）**：A `system/board/z4os/scripts/z4os-cpu-oc.sh`：do_mode stock改`set_gov_perf`；do_boot stock分支先`set_gov_perf`再`set_high_toggle`（**stock档默认始终performance，学AURKNIX；saver仍schedutil；1.2V保持不动；保留v102先governor后toggle次序**）；md5 725a4647…→8f021617…。B `frontend/src/app.c`：删除启动时`cpu_boot_sync();`调用（不再每次前端启动重复boot/重复toggle+verify；开机由z4os-cpu-oc.service应用；cpu_status_load仍读状态/首次无marker仍cpu_mode_apply）；md5 a8e320d3…→23814c07…。重编UI **7e840eb94ead6910ec5825a1ccdc05f8/523,560B**（旧fe3db5b3，.bak.pre-v103；已部署AIS/NGP；strings仍唯一0.4.0）。
- **交接/验证**：`z4os-system-20261227-v103.tar.gz` 2,621,081B/411条/SHA-256 `284149b54a56b1b346b4392d4ff4611cfb2fa72b890724e348ac49a54c1149f5`；相对main e72de5c改2源码+新doc `system/docs/2026-12-27-v103-cpu-performance-governor-hotfix.md`；preflight过/包md5与工作树一致。新rootfs `5e84cebfac4984105710fb07597e185b`/318,922,752B/SHA `acc1f61054493e557e690831bce44cf51069baa44a6b986fa14b8dd4f4584d5a`；新raw `out/z4os-20261227-v103.img` 3,959,422,976B/SHA `fa55666bdebf8063260d68c0c5dfa6f6608229904982a00173bd77425eddfae8`；p2md5==rootfs；已推AIS（01:43:28重启）/NGP（01:47:30重启）；90-selfcheck过；rootfs内脚本md5 8f021617…及set_gov_perf已用unsquashfs独立确认。系统侧：AIS重启后gov=performance/max2016000/cpuclk2013；重跑autolaunch→ps2（01:44:17）govperformance/max&cur2016000，游戏运行中cpuclk1887/1952/1956、cpu-oc.log无fallback；NGP重启后govperformance/max2016000/cpuclk2081；新UI7e840eb9已加载。前端已同步apps/frontend/z4os-ui=7e840eb9（01:49:27）并开始AIS验证（v103-ais-settings.png）；独立Docker tests/check-private/preflight/diff/sync全过，最终文字回执后补记录。
- **状态**：v0.4.0（462bf00）后第3个system hotfix（v101/v102/v103）；本commit仅2源码+doc+changelog；**不自动bump/tag/Release**；v0.4.0/v0.3.9 tag/assets不动；XF未动。若用户确认补丁版按v0.4.1（需带v101–v103/新rootfs5e84cebf/raw v103/新UI7e840eb9）。

### v0.4.1 内容明细（2026-12-27）— 系统 v102 hotfix：首次进游戏 CPU 跑不满（z4os-cpu-oc 切档 governor race）

- **现象/根因**：用户切2.0后立刻进首个游戏，CPU只跑schedutil（首局跑不满；退出再进正常）。日志同秒`z4os-cpu-oc mode stock`与`launch sys=ps2`；`do_mode stock`原序列 set_high_toggle(1800→sleep1→2016000) 末尾才`set_gov_auto`（写schedutil），把前端`cpu_boost_for_game`刚写的performance覆盖回schedutil。修前复现：schedutil+后台mode stock+0.2s后performance→3s后gov=schedutil/cur1416000。前端CPU设置逻辑无bug。
- **修法（1 system文件）**：`system/board/z4os/scripts/z4os-cpu-oc.sh` 的do_mode stock把`set_gov_auto`移到`set_high_toggle`之前（先写schedutil，再只做max1800→sleep1→2016），saver同样把`set_gov_auto`移到`set_max SAFE_MAX`之前；写完governor后不再覆盖游戏设置的performance；正常切档stock/saver结束仍schedutil。md5 d4c5dd57…→725a4647…（+8/-2）。新增handoff `system/docs/2026-12-27-cpu-oc-governor-race-hotfix.md`。
- **交接/验证**：`z4os-system-20261227-v102.tar.gz` 2,610,516B/407条/SHA-256 `7938708d98890201ca71340e96ff486289463005d68ae7d3f4982e7730960aa8`；相对main0d8f1f6只改脚本+doc；preflight过；工作树md5一致。新rootfs `cb201a87e6022c173f614616461a6546`/318,922,752B/SHA `26346359e551d46a0ffa017d0eb5bf9e68061792f3aa7c509398d8114b614f45`；新raw `out/z4os-20261227-v102.img` 3,959,422,976B/SHA-256 `1dfac94a6741af721a6cbb01914d466b24bb24d716bf37aa77f87d86139f480f`；p2md5==rootfs；已推AIS（01:11:46重启）/NGP（01:16:18重启）；rootfs内脚本md5 725a4647…已独立用unsquashfs确认。系统侧新rootfs验证：AIS重启复跑race→3s后gov=performance/cur=2016000（修前schedutil）；正常mode stock→schedutil/2016000、saver→schedutil/1800000、回stock；NGP同样race→performance保持、正常stock→schedutil；现两机marker=stock/gov=schedutil。前端AIS切2.0立刻进PS2首局已现场启动（v102-current.png）/NGP切档截图v102-ngp-initial/18/20，最终文字回执后补记录。
- **状态**：v0.4.0（462bf00）之后 system hotfix（v101后再一 hotfix）；本commit仅script+doc+changelog；**不自动bump/tag/Release**；v0.4.0/v0.3.9 tag/assets不动；XF未动。若用户确认补丁版按v0.4.1（需带v101+v102及新rootfs/raw）。

### v0.4.1 内容明细（2026-12-27）— 系统 v101 hotfix：CPU 档位重启复位（z4os-cpu-oc.service 移除 ExecStop）

- **现象/根因**：用户设CPU默认1.8GHz（settings cpu_mode0、marker=saver、max1800000）→重启回stock/2016000。`z4os-cpu-oc.service`第12行原为`ExecStop=/usr/bin/z4os-cpu-oc off`；脚本`off`→`do_mode stock`→`write_mode stock`，关机/重启时systemd执行ExecStop把用户marker覆写stock。`systemctl stop z4os-cpu-oc.service`可独立复现（saver→stock/max1800→2016）；前端CPU逻辑无bug。**只修系统unit根因；不加前端启动兜底**（系统marker为权威，避免前端/systemd抢状态）。
- **修法**：`system/board/z4os/overlay/etc/systemd/system/z4os-cpu-oc.service` 删除`ExecStop=/usr/bin/z4os-cpu-oc off`并加3行注释；stop/关机不再写marker/CPU设置，档位以`/data/config/cpu-mode`为权威，boot由`z4os-cpu-oc boot`应用（md5 702c9224…→504ab889…）。新增handoff `system/docs/2026-12-27-cpu-oc-unit-hotfix.md`。
- **交接/验证**：`z4os-system-20261227-v101.tar.gz` 2,608,651B / 406条 / SHA-256 `deb41f44ab5cd3f1cdd516c6b971a2e15f3b44713a1bd50f86ffce8aa0c0dd4d`；相对462bf00只改该unit+doc；preflight过；包/工作树md5一致。新rootfs `8e1b1a5d7eb9a09f7005397ec977073d`/318,922,752B/SHA `515caeef…`；新raw `out/z4os-20261227-v101.img` 3,959,422,976B/SHA-256 `bb4a8edb63b8ea3c13f18c918dc50c405de0cef0611af99b79c21a2e2916a425`；rootfs内unit已独立确认无ExecStop。已推AIS `.203`（00:48:16重启）/NGP `.156`（00:55:11重启）。系统侧真实重启：AIS saver→仍saver/max1800000/schedutil/“省电档1800MHz”；stock→仍stock/max2016000；再设saver→仍saver；NGP saver→saver ✓（后恢复原stock）；两机systemctl show ExecStop空。前端UI0.4.0截图：`cpu-final-18-before`（重启后设置默认1.8GHz）、`cpu-final-set20`（高频2.0GHz）、`cpu-final-20-afterreboot`（真实重启后仍高频2.0GHz）；AIS最终留saver/1.8、fan manual100保留、RGBoff60（前端最终回执另补）。
- **状态**：v0.4.0（462bf00）之后 system hotfix；本commit仅unit+doc+changelog，**不自动bump/tag/Release**；v0.4.0/v0.3.9 tag/assets不动；XF未动。若用户确认发补丁版按v0.4.1。

## v0.4.0（2026-12-27）— 多碟换盘 + gamelist 自动补全 + 充电/风扇硬件体验完善

- **多碟/核心选项**：多碟 `.m3u` 归并扫描/隐藏分盘；z4run 接 libretro Disk Control，SELECT+R1下一张/SELECT+L1上一张、RE2 实测A↔B；PCSX无自动盘末信号，当前一键换盘。FBNeo CPU速度/GB/GBC超长调色板值列表截断修复（Copt.vals3200/line4096/tmp3200/items1024）；热键独立状态不注入L3/R3。
- **游戏库/本地化**：每个核心扫描后自动补全gamelist（只追加缺失条目，不改已有名称/图片/注释；删除ROM不自动删条；改名保留；超大库首次生成有线性去重限制）；同名更换封面因 mtime+size 参与缓存键自动失效重建（需重开UI，无需清缓存）。
- **充电/电源**：顶栏充电时电池内蓝色横向闪电（非充电四格不变）；前端/系统三脚本统一 current_now>0充/<0不充/=0或缺回退status，不再依赖 stale ac/online；系统 v93 电源防回弹/电量计哨兵延续。
- **摇杆死区**：AIS z4os-inputnorm 加216/1800≈12% scaled radial，对齐NGP driver；成对XY/RXRY、clamp±1800、仅输出变化；NGP不变。
- **风扇**：设置左侧独立“风扇”分类（仅AIS present:true；NGP/XF隐藏）；模式auto/off/manual、仅manual显示转速条，范围50–100%、PWM100–200（50%空条/100%满条）；系统v100启用CONFIG_SENSORS_PWM_FAN、pwm-fan热管理只在auto驱动/manual/off不被覆盖/probe默认auto+PWM0；AIS DTS冷却最高255→200；z4os-fan状态/模式/持久化/systemd服务；AIS/NGP真机验证。
- **验证/限制**：AIS/NGP真机按键/UI/RGB/充电/风扇验证；host/cross/test/SAN、Docker tests/check-private/preflight。NGP无风扇 classify隐藏真机验证；XF55H仍暂缓未动；v0.3.9及更早tag/assets未动。详见 docs/release-notes-v0.4.0-short.md。

### v0.4.0 内容明细（2026-12-26）— 风扇手动转速范围收窄为 50%–100%（滑条量程重映射）

- 用户要求风扇转速条只给50–100%、轨道长度不变。5前端M（base6b38d59）：`proto_ui.h` setting_slider原型增`min`；ui_settings.c `setting_slider(value,min,max)`填充改为`(value-min)/(max-min)`（min<0→0；max<=0→100；max<=min→min+1防除零），风扇min50/max100→50%空条左端/75%半条/100%满条，轨道位置长度不变、显示实际50..100%；其他滑条全部min0保持原映射（亮度0–100、gamma0–150 100仍2/3、音量0–100、RGB亮度0–100）。nav.c风扇步进下限50（PWM=pct*2→100..200；>100夹100，同值不写）；settings.c fan_load/fan_mode_apply clamp50..100，旧manual pwm<100按50%显示（不改只读状态）；settings_state.h注释50..100。系统侧 z4os-fan 无需改（仍接受0–200，UI只发100–200）。
- 验证/部署：UI **1c2012db5d09943cb59ae8548f07a88a/523,560B**；catalog729a5fba/266、z4run777f4542/190608B不变；host/cross0warn、make test、Docker tests/check-private/preflight/diff check/sync29全过。AIS .203实测（Z4OS_SETLOCK=16 Z4OS_TRACE_ACT=1，起始manual200=100%）：100%满条PWM200→←×10 manual200→…→manual100/pct50/pwm1=100/空条显示50%→再←cfg仍manual100不再降；→manual110(55%)/pwm1=110/约10%填充；日志fan mode pct50..80 applied/pct50→pwm100/pct55→pwm110；截图fanrange-100/50/55.png。AIS清场ui28309 Home/fan auto enable2 pwm0/RGBoff60/mount0/dropins0/无快照；NGP .156已部署同UI1c2012db（备份.bak.pre-fanrange=14cf0d65）、ui37039 Home/RGBoff20/无快照、catalog/z4run不变、无风扇仍隐藏（上一轮真机验证）。
- **状态**：仅5前端M+changelog；未bump/tag/发布；v0.3.9 tag3fdb6bf/assets未动；XF未动。记录Z4OS-风扇设置UI-20261226.md 23:52段。

### v0.4.0 内容明细（2026-12-26）— 系统 v100：AIS 风扇 PWM 驱动 + z4os-fan 接口（前端风扇分类配套）

- **接口/驱动**（system6）：`kernel/z4os.config` 加 `CONFIG_SENSORS_PWM_FAN=y`（AIS DTS已有pwm-fan pwm4/fan_vcc；NGP/XF无节点）；新 `kernel/patches/0002-pwm-fan-control.patch`：thermal notifier只在pwm1_enable==2(auto)驱动，manual(1)/off(0)不被覆盖；probe默认auto；probe初始set_pwm0替代MAX_PWM+255，消除开机满转一下。新 `kernel/patches/0003-ais-fan-cooling-levels-200.patch`（按src/dts路径）：AIS cooling-levels最高255→200，`<50°C停/50→50/55→100/60→150/65→200/70→200`（src/kernel同名未跟踪DTS也同步，补丁按src/dts生成）。新 `overlay/etc/systemd/system/z4os-fan.service`（oneshot，ExecStart=/usr/bin/z4os-fan boot，After local-fs，Before z4os-frontend，ConditionPathExists=/sys/devices/platform/pwm-fan，WantedBy multi-user）；新 `scripts/z4os-fan.sh`：status→present/mode(auto|off|manual)/enable/pwm1/max/temp_mc一行JSON；mode auto/off/manual<0..200>；auto先按当前温度应用表后交给notifier；manual数字校验≤200；off=enable0；持久化/data/config/fan_mode；boot读取应用。`build/61-rootfs-inject.sh`：z4os-fan加入无.sh软链名单+service wants。**自编GPL代码，无vendor二进制**。
- **交接包/验证**：`z4os-system-20261226-v100.tar.gz` 2,608,056B / 405条 / SHA-256 `39c3029c5fd7274dd2cb55980a30208c091bd2b09c8e496fd3e4c9461de590e4`，preflight6/6；6个system文件md5与包一致，新增handoff `system/docs/2026-12-26-fan-handoff.md`；相对main aaf6de3实际system6+doc（包底e0a60b8前端不影响）。AIS .203：Image1dd7c424/dtbe27a5379/rootfs7dfacd67；hwmon pwmfan出现、z4os-fan.service active、status auto/enable2/pwm1=0(41°C)；manual100保持5s仍100、manual200 ok、300被拒rc2、off enable0/pwm10、auto恢复；manual150+sync后重启恢复manual/1/150（最后恢复auto）。**未在NGP实机验证新U（NGP .157离线；DTB无pwm-fan预期present:false，前端已用Z4OS_FAN_ABSENT模拟）**；sysrq重启不sync可能丢fan_mode。相关前端风扇UI已单独提交aaf6de3（frontend10+changelog）；本commit不含前端。
- **状态**：基于aaf6de3（system v100）；未bump/tag/发布；v0.3.9 tag3fdb6bf/assets未动；XF未动。

### v0.4.0 内容明细（2026-12-26）— 风扇独立设置分类（AIS present only）

- **需求/系统接口**：AIS 风扇接口 `/usr/bin/z4os-fan`（rootfs7dfacd67）：status→present/mode(auto|off|manual)/pwm1/max/temp_mc；无风扇NGP/XF present:false；mode auto|off|manual <0..200>，持久化/data/config/fan_mode。用户要求风扇单开一项，不挤在系统页。
- **前端10M**：`assets/i18n/ui.en-US.txt` +7条（Fan/Fan Mode/Fan Speed/Auto/Manual/当前PWM·温度/提示）；proto_sys.h声明fan_load/fan_mode_apply；settings_state.h加set_fan_present/mode/pct/pwm/temp + SET_LOCK_FAN_SPEED=16/FAN_MODE=17；settings_state.c默认 present0/mode0auto/pct50；settings.c fan_load（调用z4os-fan status，present:false/命令缺失→隐藏；manual时pct=(pwm1+1)/2；temp_mc/1000；Z4OS_FAN_ABSENT debug强制隐藏）；fan_mode_apply（system("z4os-fan mode ...")成功后reload；失败日志+reload）。**不写sysfs、不写settings.json fan字段**。action.c act37模式1 A锁/确认，act10切到风扇idx4时fan_load，B从act37回分类；app.c启动fan_load，调试Z4OS_SETCAT 0..4/SETLOCK16/17→cat4；render.c锁16→act12/idx16、锁17→act37；nav.c模式循环自动→关闭→手动并fan_mode_apply，转速滑条±5%写manual并fan_mode_apply；ui_settings.c设置分类5（仅present:true）显示Fan，系统页恢复原4行/面板420；风扇页状态行当前PWM/温度、模式行、仅手动显示"风扇转速"0..100%滑条（PWM=pct*2，5%步进），非手动显示提示；present=false时整类隐藏。
- **review修复（两轮）**：①nav.c分类自动切换硬编码c<4→改为nmax=(set_fan_present?5:4)，c==4时fan_load；左缘回分类act列表补37；②B从act37也回分类；③真实bug：滑条 y=204 命中区(y-24..+30=180..234)与模式行(150..192)重叠12px→按↓到不了滑条；改 y=230（命中206..260）；加可选Z4OS_TRACE_ACT日志（默认关）辅助。
- **验证/部署**：UI **14cf0d6532158fa71a194203720295e0/523,560B**（前序0fdae49f/0da95b22作废；备份.bak.pre-navfix=0fdae49f）；catalog **729a5fba51356e75c4a2e1375be4426e/266条**（原33afbe83/259+7）；z4run777f4542/190608B不变；host/cross0warn、make test、i18n sync29/266条占位0 mismatch；独立Docker tests/check-private/preflight/diff check全过。AIS .203/rootfs7dfacd67正常按键路径实测（Z4OS_OVERLAY=1 Z4OS_TRACE_ACT=1，起始auto，无SETLOCK/SETCAT）：↓×4不按A右侧自动切风扇+fan_load；→模式行→A锁→→off→→manual100，←? 最终序列：A解锁后←回左侧风扇分类、B也从模式行回分类且cfg仍manual100未改值；→↓焦点到滑条（热区修复）、A锁→→写manual110/PWM110/55%；A解锁←/B均回分类cfg仍110；再→模式行A锁→→回auto cfg auto/enable2/pwm0；截图nav3-fan/mode/manual/backcat-left/backcat-B/slider-focus/speed/backcat-left-slider/backcat-B-slider/auto。Z4OS_FAN_ABSENT=1+overlay↓×4日志只有c1..3 nmax4、无c4；nav3-absent仅显示/声音/网络/系统4类。AIS收尾ui18842 Home/fan auto enable2 pwm0/RGBoff60/mount0/dropins0/无快照；AIS备份UI .bak.pre-fan/.bak.pre-fancat/.bak.pre-navfix。**NGP .157当前离线未部署新U，仅AIS用Z4OS_FAN_ABSENT=1模拟present=false验证隐藏**；待上线后补部署/实测。系统侧4个风扇WIP（kernel/z4os.config、61-rootfs-inject.sh、z4os-fan.service、z4os-fan.sh）不属本commit，等系统侧正式交接。
- **状态**：基于e0a60b8；本commit仅 frontend10 M+changelog；未bump/tag/发布；v0.3.9 tag3fdb6bf/assets未动；XF未动；记录Z4OS-风扇设置UI-20261226.md。

### v0.4.0 内容明细（2026-12-26）— 顶栏充电图标：电池内横向闪电 + current_now 充电判据

- **需求/根因**：用户要顶栏电池充电显示（非充电仍四格比例）。旧 `sysfs.c refresh_status` 只看 `battery/status`含Charging；实测NGP未充电时 status=Charging、ac/online=1均stale，但current_now=-498000；AIS充电 current_now=+1425000。→ 改 `battery_charging_now()`：current_now>0=充电，<0=不充电，=0/读不到才回退 status Charging|Full；refresh_status 日志加 cur。
- **前端6 M**：`vendor/icons.h` 嵌入64×32透明闪电PNG `icon_charge`；`include/z4os.h` 加`ICON_CHARGE=3`；`proto_gfx.h` `draw_battery(...,int charging,Uint32 col)` + `icon_draw_wh`声明；`theme.c` icon_tex支持ICON_CHARGE tint + `icon_draw_wh`；`hud.c` draw_battery充电时保留外框/极柱、内腔70%宽画横向闪电 tint `C_ACC`（蓝色）后返回；非充电四格原逻辑完全不变；hud_top传 `z4s_sys->charging == 1`。`icon_draw_wh`目前按给定w/h绘制（调用方按64:32算bh）。
- **系统配套 v99**（已单独提交a60d941）：`z4os-status.sh`/`z4os-platform.sh`/`z4os-power.sh`同口径 current_now 符号优先，不再用ac/online；driver status/ac stale根因未解（用户态判据修复）。AIS/NGP rootfs64b9ea07、inputnorm死区344da836已推。
- **验证/部署**：UI **1e4a2669fe1b145cf59cec44f2fea055/519,280B**（备份.bak.pre-chargeicon/.bak.pre-chgdetect；旧a03e9695）；z4run777f4542/190608B、catalog33afbe83/259不变；host/cross0warn/make test；独立Docker tests/check-private/preflight/diff check/sync29全过。AIS rootfs64b9ea07充电46% current_now=+1408000 statusCharging→z4os-status charging:true；UI1e4a2669保留，顶栏46%+蓝色横向闪电（charge-ais3-crop.png）；ui1217、RGBoff60。NGP .157 rootfs64b9ea07重启后Discharging92%、current_now=-473000/ac0/usb0；补部署UI1e4a2669后日志`status b=92 c=0 cur=-539000`、z4os-status charging:false、顶栏92%+四格无闪电（charge-ngp-discharge-crop.png）；ui2115、mount0/dropins0、RGBoff20、无快照。两机均UI1e4a2669/z4run777f4542/catalog33afbe83、rootfs64b9ea07、系统3脚本新判据生效、inputnorm344da836 active。AIS/NGP曾因dropbear未认证槽打满SSH reset，暂停后已恢复，不再高频重试。
- **状态**：基于a60d941（系统v99已合入）；本commit仅前端6 M+changelog；未bump/tag/发布；v0.3.9 tag3fdb6bf/assets未动；XF未动。记录Z4OS-充电图标与电流判据-20261226.md。

### v0.4.0 内容明细（2026-12-26）— 系统 v99：AIS 摇杆统一死区 + 充电判据修复（current_now 优先）

- **摇杆统一死区**（`system/board/z4os/src/z4os-inputnorm.c`，仅AIS；NGP driver自带）：原AIS归一化后无死区、小漂移；新增`CANON_ABS_DEADZONE=216`（1800的12%，对齐NGP rocknix-joypad adc_deadzone=0xd8/max1800）；canon_isqrt；X/Y、RX/RY成对计算scaled radial：mag<=216→0，否则按（mag-216）缩放并向±1800拉伸，最后clamp±1800；只在输出值变化时emit（居中噪声不再发事件）；按键/扳机不变；无-lm依赖。AIS实测居中3秒0 ABS事件/移动值在±1800内；NGP无改动。
- **充电判据修复**（`z4os-status.sh`/`z4os-platform.sh`/`z4os-power.sh`）：NGP未充电时rk817 `status=Charging`、`ac/online=1`均stale，但`current_now=-498000`；改为 `current_now>0→充电，<0→不充，=0/缺省/读不到才回退status Charging|Full`，不再用ac/online。三脚本同口径；根因（驱动stale）未解，本次只改用户态判据。
- **交接/验证**：`z4os-system-20261226-v99.tar.gz` 2,603,392B / 400条 / SHA-256 `c6370fba68918ace4cd7a233259fc0d8992ede15cd59ac5f35ba1e6ed1a41d7c`，preflight6/6；相对main ad92727d改4文件+新handoff文档；包内inputnorm.c mode755，已恢复repo原644（无mode变更）。rootfs **64b9ea076306300c1376ab9f7f697569** 已推AIS/NGP（15:22:08/15:25:21）；AIS current_now=+1388000→z4os-status charging:true、platform.json true；NGP重启后current_now=-507000/status Discharging→z4os-status false、platform false，不再误报；inputnorm md5 344da836…两台；XF未动。AIS/NGP SSH曾因sshd penalty reset，暂停后恢复。
- **状态**：基于ad92727d；本commit仅 system4+handoff doc+changelog（不包含同时在工作树的前端充电图标6M；其待NGP回执另commit）。未bump/tag/发布；v0.3.9 tag3fdb6bf/assets未动；XF未动。记录 `system/docs/2026-12-26-deadzone-charging-handoff.md`。

### v0.4.0 内容明细（2026-12-26）— 换封面不生效：缩略图缓存键加入源文件 mtime+size

- 用户反馈 PS1 铁拳封面换新后仍显示旧图。根因：`cover.c::cover_thumb_path()`的磁盘缩略图缓存键只哈希源路径；`cover_get()`优先读 `/data/cache/coverthumb/<hash>.jpg`，不检查源图mtime/size，旧path-only键`d94b0dd4.jpg`（旧PS the Best封面）一直被命中。另 `covc[]` 内存纹理按path缓存，换图后也要重开/重启UI才刷新。
- 修复（1 M `frontend/src/cover.c`）：`cover_thumb_path()`的FNV-1a键在路径后追加源文件`st_mtime`8字节小端+`st_size`8字节小端；stat失败退回path-only旧行为；输出文件名格式仍8hex；裁剪/缓存目录/storage_trim（128MB/4096张）不变；旧键成为孤立文件（本次手动清103张，以后不需手动清）。**限制**：mtime只取秒级，同一秒/FAT同一时间粒度内等长内容覆盖极端情况仍可能命中旧键；运行中covc[]旧纹理仍要重启UI（已注释/record写清）。
- **验证/部署**：UI **a03e96956b368d78f3e03db77b4415b5/519,208B**（备份.bak.pre-covcache=20e8e8b9）；z4run777f4542/190608B、catalog33afbe83/259不变；host/cross0warn、make test通过；独立Docker tests/check-private/preflight/diff check/sync29全过。AIS：清旧thumbs103→0→重启搜索“铁拳”自动重建7张、旧d94b0dd4.jpg不再存在、截图`tekken-cover-fixed.png`显示新标准版Tekken3封面；`touch`源图（mtime变/size/内容不变）→重启 thumbs7→8 新建`7e7e910d.jpg`→证明mtime参与键。AIS收尾ui27765 Home/无快照/RGBoff60/mount0/dropins0；NGP已部署a03e9695（ui11907 Home/off20/mount0/dropins0）；两机UI a03e9695、z4run777f4542；XF未动。记录Z4OS-封面缩略图缓存失效-20261226.md。

### v0.4.0 内容明细（2026-12-26）— gamelist 自动补全（全核心，只追加缺失条目）

- **需求**：用户问 gamelist 能否根据 ROM 自动生成，方便后续改名，其他核心也一样。实现为每次 UI 扫描后自动补全，全机种共用（3 M：proto_data.h 声明、apps_scan.c 每系统 scan_sys_dir 后调用、library.c `xml_escape_text/gl_append/gamelist_auto_add`）。
- **行为**：`scan_library` 对每个 sysdir：`parse_gamelist`→`scan_sys_dir`→`gamelist_auto_add(sysdir,gl,_before,ngames)`；只遍历**本次实际显示**的新增游戏（m3u 隐藏分盘不在内）；按 basename（`glent_find` 大小写不敏感）比对已有条目，缺失则追加 `<game><path>./相对路径</path><name>当前显示名</name></game>`；已有 gamelist 只有最后 `</gameList>` 前插入，中文名/`<image>`/注释/排序/未知标签原样保留；无 gamelist 生成标准骨架；写 `.gamelist-auto.tmp.<pid>` + rename 原子替换；XML文本转义（&<>"'）；找不到闭合/读失败/过大/只读/临时写失败则跳过不破坏原文件；`Z4OS_GAMELIST_AUTO=0` 可关闭；自动名=当前显示名（不翻译英文）；**删除 ROM 不自动删旧条目**（不显示、保护已改名；重命名 ROM 会新增条目、旧条目保留）；Ports 不参与。记录已注明限制：新增条目去重使用线性 `bases` 扫描，超大库首次生成大量条目可能偏慢（AIS 86条正常，未做超大库首次生成压测）。
- **验证/部署**：新UI **20e8e8b95e2a3255e513e9965152c2d2/519,208B**（旧d624357c备份.bak.pre-glauto）；z4run777f4542/190608B、catalog33afbe83/259不变；host/cross0warn、make test通过；独立Docker tests/check-private/preflight/diff check/sync29全过。AIS：部署后19个新gamelist +86条；fbneo原8条md5 `ba9a303f…` 完全不变；20个 XML ElementTree全部通过；`[sys]`93 ROM+1 Ports=94，`library 94 games`一致；PSX gamelist 9条含`./生化危机 2.m3u`、无A/B隐藏盘；第二次重启无任何auto日志（幂等）。FC改`super-mario-bros-cn.nes` `<name>`为`超级马里奥兄弟`→重启1条、无auto、搜索显示中文；复制`新ROM测试.nes`→auto +1条保留已有中文名，library95/FC两条，搜索出现新卡；删测试ROM+手删条目→回94/FC1中文名保留。AIS最终ui23734 Home、mount0/vtcon1=0/dropins0/无快照/RGBoff60、gl_count20；NGP部署20e8e8b9（ui10229 Home、off20、gl_count0无auto），z4run777f4542不变；XF未动。记录Z4OS-gamelist自动补全-20261226.md。

### v0.4.0 内容明细（2026-12-26）— 多碟 m3u 换盘 + FBNeo/GB 核心选项长列表修复

- **多碟 m3u / RE2 换盘**（6M）：`apps_scan.c` 只扫描当前目录 `.m3u`，收集引用文件的 stem（相对路径、`./`、子目录、CRLF/BOM、#注释；忽略绝对路径）→ `md_disc_hidden()` 隐藏被 m3u 引用的同 stem 光盘格式文件（cue/bin/chd/img/iso/mdf/ccd/mds/cdi/gdi/pbp/cso/toc/cbn/sub/sbi/wav），并隐藏被引用子目录整目录；`library.c` `.m3u` 豁免 <4KB 空占位过滤（m3u 自身永不隐藏）。**限制**：只按同 stem 隐藏，支持单 bin+cue（如 RE2）或单 chd；多轨 cue 各自独立 TrackNN.bin 未解析、可能仍单独显示；m3u 放子目录/ES-DE 式目录未支持（注释/记录已写）。
- **z4run Disk Control（env13）**：保存前7字段回调（ext版本env57返回0回退base）；`disc_swap(dir)` 标准 Eject(true)→set_image_index(next)→Eject(false)，循环/日志；**SELECT+R1 下一张 / SELECT+L1 上一张**，F1/F2 键盘调试，`Z4RUN_TEST_DISC`/`Z4RUN_TEST_HOTKEY` 调试钩子。**review修复**：热键改独立 `g_disc_l1_hold/g_disc_r1_hold`，绝不用 `g_joy[14/15]`（libretro id14/15=L3/R3，会向核心注入假按键）；抽 `disc_hotkey_l1r1` 共用；新增 `disc_can_swap()`只有注册Disk Control且盘数≥2才吞L/R，单盘/无接口正常传L/R。旧L2/R2热键g_joy12/13保持并注明历史已知。自动换盘：PCSX-ReARMed不支持核心侧盘末信号/自动回调，当前是一键换盘，不做伪自动。
- **FBNeo CPU 速度/GB 长列表**：`coreopts_step()` items[64]只取前64值→FBNeo cpu-speed-adjust/analog-speed ~104值（25..400%）在第64个88%截断回绕，89%+/100%不可选。扩为 `Copt.vals[3200]`（z4os.h）、`coreopts_load line[4096]`、`coreopts_step tmp[3200]/items[1024]`，同时容纳 gambatte GB/GBC TWB64等最长~560值/~2956字符调色板列表；catalog33afbe83不变。
- **验证/部署**：UI **d624357c6deb3d5e641598c8e0bb233d/514,952B**；z4run **777f45427be763c6ccbde21fe5328288/190,608B**（前序89cef14d/8fab2adc/cdb60afa作废）；host/cross0warn、make test通过；独立Docker tests/check-private/preflight/diff check/sync29全过。AIS真机：RE2 m3u解析后搜索“生化危机”2张→1张`生化危机 2`；原cue GBK长名FILE修正为实际UTF-8短bin（备份），新建m3u42B+封面别名；轨道02 AUDIO载入；`[disc] disk control registered`；热键自测（Z4RUN_TEST_HOTKEY同一disc_hotkey_l1r1）两盘：SELECT+R1 consumed=1 pass_LR=0 g_joy14/15/L/R=0 → swap0→1 B.cue，SELECT+L1 →swap1→0 A.cue；单盘FBNeo1941 consumed=0 pass_LR=1 g_joy14/15=0。物理手柄无法工具注入（uinput≠固定event5），以同函数调试钩子+核心真实swap日志验；钩子默认关。
- **FBNeo选项实测**：AIS `Z4OS_CORE=fbneo`从88%→89→100→150%逐级写fbneo.conf；现设150%（原88%备份）；mslug2 150% env `Z4RUN_OPT_fbneo_cpu_speed_adjust=150%` 生效。MS2原版慢动作需超频模拟CPU（过高可能有NeoGeo红字警告，建议100/125/150/200%按游戏调）；GB抽测宝可梦红启动正常（gambatte colorization auto传入，59.2–59.4fps）。其它核心设置数据审计无长截断，未逐一双跑。
- **NGP事故/恢复**：NGP待机时部署截断→UI172032B/z4run24576B、rc135循环黑屏；用户插卡，物理读p3/p4→loop镜像恢复备份（UI f5eb4f3c/z4run fa26fc4b/catalog33afbe83）→fsck→写回并回读MD5与镜像一致；NGP恢复开机后已补部署最终UI d624357c+z4run777f4542，Home正常、无异常日志。AIS/NGP最终：AIS ui17067 Home、RGB off/60、fbneo.cpu150%；NGP Home off/20、catalog33afbe83/259、mount0/dropins0、无快照；两机均最新UI/z4run。**XF未动**。
- **状态**：基于30e720b（v0.3.9已发布），6 tracked M + changelog；未bump/未tag/未发布；v0.3.9 tag3fdb6bf/assets未动；XF未动。

## v0.3.9（2026-12-26）— 焦点/设置体验修复、RGB 三段与 AIS 三档亮度、FBNeo 旋转/coreopts、退出返回焦点

- **UI/导航**：OSK 上主焦点框隐藏、回机种再右移回第一行、关闭/重启回首页第一、末行不满可下移；设置页右侧统一模式1（音频/RGB/Wi-Fi/SSH/语言）；语言 A 确定自动重启前端（B 不落盘）；gamma 滑条 max150 归一填充仍显示%；电池填充方向+右侧内沿填满；按键音效开关；退出游戏/应用（同一次开机）恢复进入前焦点/筛选/滚动，冷启动仍回首页第一；其他页 16 槽占位（6–15 不显示）。
- **RGB**：系统页总开关 + RGB 设置子页三段（亮度/效果：彩虹流光/呼吸/常亮/颜色）；彩虹流光颜色锁定不可调，呼吸/常亮可选 9 个预设色（/#RRGGBB+色点），默认主题粉 #ff5c7c；系统 v94 颜色契约（breath/static带色，rainbow/off不带）。AIS 三档亮度按机型显示暗/中/亮，切档写5/50/100，NGP保持0..100%；实际灯光颜色用户已真机验收。系统 v95 vcc-led 修复；AIS MCU 呼吸速度暂不可调（等作者）。
- **FBNeo/coreopts**：z4run 实现 SET_ROTATION（软件路径），修正 GET_OVERSCAN/SET_MESSAGE 误读 av_info、env_str缓存key栈指针串值；launch.sh 导出 /data/config/coreopts/<SYS>.conf → Z4RUN_OPT_*。竖屏模式开关真实生效（AIS 1941 enabled/disabled 实机），所有 libretro 核心 coreopts 从此真正生效（正向行为变化）；GET_VARIABLE_UPDATE 仍 false；硬件渲染旋转未处理。
- **系统 v93–v98**：v93 RK817 关机清 POWER_EN_SAVE + 电量计哨兵 GAUGE-ANOMALY；v94 AIS RGB MCU 后端；v95 vcc-led enable_count 累计修复；v97 AIS三档亮度；v98 自写 UART（**删除原厂 mcu_led，无 vendor 二进制**，已并入 main；AIS现场static green→bright5/50/100→breath ff0000→rainbow→off每步status正确、无/usr/bin/mcu_led）。v92同Sway/v91开机震动/DTB选择延续；XF55H仍暂缓未动。
- **产物/验证**：apps **z4os-apps-v0.3.9.tar.zst 422,182,400B / SHA-256 f6758099…0d1d36 / 4,040成员**（完整载荷/新UI0.3.9/z4run/launch/eMMC等）；通用 clean镜像 `z4os-20261226-v98.img.zst` 304,278,235B/SHA c4d15145…（raw a2448697…/rootfs e7338d84…/initramfs c0e4fbef…，v98交接包f1b33583…已并入main）；AIS/NGP UI/功能验证；host/cross/test/SAN/check-private/preflight全过；详见 docs/release-notes-v0.3.9-short.md。v0.3.8及更早 tag/assets未动。

### v0.3.9 内容明细（2026-12-26）— 退出游戏/应用恢复进入前焦点 + 其他页 16 槽占位

- **需求**：保留关机/重启回首页第一项；新增退出游戏/应用回到进入前焦点；其他页预留更多槽位（不显示）便于以后扩展。
- **新 `frontend/src/return_focus.c`**（base 6cefbd6，10路径=9M+新文件）：`return_focus_save()` 在外部启动前写 `/data/config/return_focus.txt`（tmp+rename）：boot=/proc/sys/kernel/random/boot_id（兜底 /proc/stat btime）、tab、焦点身份act/idx、sel_game/sel_chip/sel_emu/sel_tile/sel_core、grid_first、fav_page、soft_top/emu_top、search；无有效焦点不写并删旧。`return_focus_restore()` 在 app.c `scan_library()+scan_softs()` 之后读快照并一次性删除；boot不符/缺失/损坏/字段非法→忽略→保持session_load首页第一；同boot→恢复tab/选中/搜索/滚动/收藏页，refilter()并登记 pending act/idx。`return_focus_apply()` 在 render.c 页面渲染完focus[]后按act+idx身份落位（不按旧focus_idx，recent_push重排不影响Home的act7 idx因为它是games[]全局下标）并page lock。
- **接线**：launch.c launch_game 两个出口（Ports/普通）启动前 save；apps_scan.c launch_script_as（软件/模拟器快捷方式/eMMC）save；app.c扫描后restore；render.c渲染后apply；proto_data.h三原型；recent.c注释冷启动仍session_load；action.c注释。语义：同一次开机从游戏/应用退出→快照恢复进入前页/筛选/搜索/滚动/焦点，一次性；冷启动/关机重启/普通重启前端/语言重启无快照→首页第一；无有效焦点/损坏→首页。
- **损坏快照加固（review退回后加）**：初始版只校验tab/act/idx，sel_chip=-5会被chip_ok误判后ROMSYS[-5]越界→已在assign前整份校验：tab 0..NTABS-1/act>=0/idx>=0；sel_chip 0..NSYS-1；sel_emu 0..NEMUS+core_n-1（core_n=n_copt_sys>0?min(n_copt_sys,32):32，上限38）；sel_tile 0..max(nsofts,1)-1；sel_core 0..31；grid_first 0..max(ceil(ngames/grid_cols()),1)-1；fav_page 0..FAV_PAGES-1；soft_top/emu_top按行数上限；任一非法日志字段+值→删快照return不assign。`favorites.c`双保险：chip_ok(i)=i==0||(i>0&&i<NSYS&&sys_count(i)>0)，refilter/build_index取ROMSYS前同样guard；负/越界→0。日志 `返回焦点快照字段非法（sel_chip=-5）→忽略（回首页第一项）`。
- **其他页**：ui_other.c `OTHER_SLOTS 16`（4×4），0..5现6入口，6..15 `{NULL,NULL}` 占位；循环遇空标题 continue→不渲染/不reg/不聚焦，外观仍6入口。以后填槽+action case19分支，不用重排。
- **验证**：UI **26af914458364ea9ee751ed20d438c2b/510,824B**（old edc2954e作废；备份.bak.pre-rfvalidate=/old edc2954e，.bak.pre-retfocus=1ea4d88a）；catalog8d749273不变259条；z4run fa26fc4b/launch84b9a024未变。host/cross0warn、test+SAN、Docker tests/check-private/preflight/diff check/sync29全过。AIS真机：Home第二格1941启动后退出，recent变1941|啪嗒砰但焦点仍在1941（按act+idx身份，非旧index1）；移到啪嗒砰后systemctl restart→首页第一1941；伪boot=deadbeef-bad→忽略删快照回第一；游戏页FC筛选下1个super-mario启动/退出→仍游戏页、FC高亮、焦点super-mario，截图hash同69e35d…；加固后合法快照Grid滚动grid_first=1：测试游戏火枪英雄（act7 idx9 sel_game9 grid_first1）退出→同页第二行/同视口，日志落位focus_idx15；截图rfv-ais-valid-before/after（时钟差使hash不同）。**17/17损坏快照矩阵**（sel_chip=-5/24,sel_emu38,sel_tile999999,sel_core-1/32,grid_first-1/999999,fav_page-1/4,soft_top-1/999999,emu_top-1/999999,tab9,act-1,idx-1）逐一重启均`字段非法→忽略`+快照删除+Home第一；截图rfv-ais-home-after-invalid.png。其他页占位不显示不聚焦（rf-ais-tab4.png）。**未单独真机验证PortMaster等其它外部应用路径**（与游戏共用同一函数；launch_script_as已接线）。
- **部署/状态**：AIS/NGP已部署26af9144；AIS ui27415/NGP ui11389 Home；mount0/vtcon1=0/dropins0；AIS static60/ff0000（static无rgb进程正常）、NGP rgb4444 breath20/ff0000 running:true；AIS recent_top火枪英雄焦点第一格；无快照。备份.bak.pre-rfvalidate=edc2954e、.bak.pre-retfocus=1ea4d88a。记录Z4OS-退出返回焦点-其他页占位-20261226.md已追加加固章节。未bump/未tag/未发布；v0.3.8 tag/assets未动，XF未动；0.3.9等用户。

### v0.3.9 内容明细（2026-12-26）— AIS RGB 亮度三档按机型显示（系统 v97）

- 系统 v97（rootfs d18ddf39…/z4os-rgb 899fcf92…）：AIS MCU 亮度只有3档（0-33暗/34-66中/67-100亮），接口仍0-100/status返回原值；建议前端AIS显示3档且**不隐藏**，NGP保留0-100%。
- 实现按 platform.json features `ws2812`（7 M）：`z4os.h Platform`加`P.ws2812`，platform.c `features_has(buf,"features")`只在features数组内找`"ws2812"`；proto_sys/settings.c加`rgb_bright_level(v)`（≤33=0暗/≤66=1中/否则2亮）及`rgb_bright_level_name()`暗/中/亮。ui_settings page_rgb_settings亮度段：P.ws2812→原0-100% setting_slider（NGP）；否则setting_row `亮度 暗/中/亮`（AIS，focus_is(30)/act30同lock7，行不隐藏），后续效果/颜色行随y上移。nav.c lock7：!P.ws2812按当前档←→切相邻档（clamp0..2，档变化才写代表值5/50/100 + rgb_bright_apply()+settings_save()，同档不写保留精确值）；P.ws2812保持原±5/0..100%逻辑。颜色仍 #RRGGBB+色点，无颜色名。
- **审查发现并修复**：前端记录称i18n +暗=Dim、亮=Bright，但实际文件漏了`亮=Bright`（英文高档会显示中文）；仓库补上`亮=Bright`并同步apps catalog；`中=Medium`已有。最终ui.en-US **259条（唯一259＝原257条+补暗/亮）md5 8d7492736241121bdf5be9c285c20b80 /11,577B**；占位符0 mismatch。src二进制仍1ea4d88a…（词典运行时加载，无需重编）。
- **验证/部署**：新UI **1ea4d88ac3ed9ff20f4dd4aa30070859/506,128B**；catalog最终8d749273/259条；z4run fa26fc4b/launch84b9a024不变；host/cross0warn、test+SAN、Docker tests/check-private/preflight/diff check/sync29全过。AIS初始bright60→页显示`亮度 中`；中→亮(status bright100)→中50→暗(bright5)；settings同步；恢复bright60。NGP初始breath/20→页显示`亮度 20%`滑条，值未改。AIS最终ui5996/Home/status static/bright60/ff0000；NGP ui3613/Home/breath20/ff0000 running:false；均mount0/vtcon1=0/dropins0；备份.bak.pre-bright3(UI c73891dc/catalog旧54b78479)。记录Z4OS-AIS三档亮度-按机型-20261226.md。
- **状态**：基于31a9876d（post-v0.3.8），7 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动，XF未动；系统v94/v95/v97待系统侧合入。

### v0.3.9 内容明细（2026-12-26）— FBNeo 竖屏模式修复（z4run SET_ROTATION + coreopts 传递 + env 缓存）

- **现象/根因三层**：用户报核心设置“竖屏模式”无效，核心本身没问题。①`frontend/z4run.c env_cb`未实现`RETRO_ENVIRONMENT_SET_ROTATION`(env1)→FBNeo SetRotation被丢；且case2(GET_OVERSCAN)/case6(SET_MESSAGE)误当SET_SYSTEM_AV_INFO读av_info导致垃圾日志。②`launch.sh`从未把`/data/config/coreopts/<SYS>.conf`导出为`Z4RUN_OPT_<key>`→所有libretro核心选项实际未生效。③`env_str()`缓存只存调用方栈指针（GET_VARIABLE用栈`ek`拼Z4RUN_OPT_*）→后续查询全命中同一缓存值，vertical-mode拿垃圾回退0。
- **修复**：z4run.c新增g_rotation；env1写g_rotation=*(unsigned*)data&3返回1/日志`[rot] SET_ROTATION=N`；软件路径按rotation计算rw/rh(90/270宽高对调)，`calc_viewport(ow,oh,rw,rh,g_aspect,...)`，`SDL_RenderCopyEx`角度=(4-rot)%4*90（libretro CCW→SDL CW），90/270 dst宽高对调中心对齐；overlay_build_sdl按rw/rh、overlay铺最终view_r；env2写bool overscan=true返回1，env6只打日志返回1，32 SET_SYSTEM_AV_INFO只用32；env_str把key复制到 `g_envc_names[80][128]`（不再存栈指针）。z4run_min.h补 SET_ROTATION1/GET_OVERSCAN2/SET_MESSAGE6/SET_SYSTEM_AV_INFO32/SET_GEOMETRY37常量。tools/emulators/launch.sh启动前读 `/data/config/coreopts/$SYS.conf`逐行key=value，key非字母数字→_，`export "Z4RUN_OPT_${_ks}=${_v}"`值原样（含空格/%=/=）；空行/注释/无等号/空key跳过。
- **行为变化**：修完 env 缓存+传递后**所有 libretro 核心的 coreopts 才真正生效**（gb/gba/gbc用户覆盖、fbneo全部30项等；原来全默认）；`GET_VARIABLE_UPDATE`仍false→运行中改选项不生效（核心设置只启动前）；硬件渲染核心的SET_ROTATION未处理（FBNeo走软件路径适用）。
- **验证/部署**：z4run **fa26fc4b0919132411ee39f33eaa3c5d/190,424B**（旧bak.pre-rotation=2984f541）；launch **84b9a024cc194e507efa26f0096c59a5/11,365B**（旧bak.pre-coreopts）；apps=build-dev、canonical同步；UI c73891dc/catalog54b78479不变；无新payload行。make dev-z4run 0 warnings、make test+SAN、Docker tests/check-private/preflight/diff check/sync29、sh -n launch.sh全过；独立 coreopts export自测：vertical_mode=disabled/samplerate=44K (44%)/dipswitch=1 Coin, 1 Credit=false/weird_key_name=value=left%20ok。AIS真机1941(Z4OS_AUTOLAUNCH_SYS=fbneo,Z4RUN_TRACE)：enabled→opt-ovr enabled→SET_ROTATION=0→aspect1.3333横躺4:3(TATE)；disabled→opt-ovr disabled→SET_ROTATION=1(90°CCW)+aspect0.7500→转正竖画面；截图rot-1941-enabled/disabled-coreopts-fixed.png。当前AIS fbneo.conf=disabled（原enabled备份/tmp/fbneo.conf.enabled-test）；AIS/NGP部署z4run/launch，AIS ui1202/NGP ui4497、无z4run/mount0/vtcon1=0/dropins0；AIS测试中07:40自动重启一次后持久生效。AIS status static/bright60/ff0000、NGP rainbow/10/ff0000保留；XF未动。记录Z4OS-FBNeo竖屏模式-旋转-coreopts-20261226.md。
- **状态**：基于4681bd5c（post-v0.3.8），3 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动；XF未动；系统v94/v95改动仍待系统侧合入。

### v0.3.9 内容明细（2026-12-26）— RGB 设置三段（亮度/效果/颜色）+ 系统 v94 RGB 契约对接

- **用户需求/系统契约**：RGB 设置页分三部分 ①亮度 ②效果（彩虹流光/呼吸/常亮）③颜色（彩虹流光时锁定不可调）；已与系统侧确认 **v94** 兼容命令：`z4os-rgb set off|on|rainbow|breath [RRGGBB]|static RRGGBB`、bright/status/list 不变；static必须带色/breath可带/rainbow/off不带，status带color；常亮=static；默认#ff5c7c。AIS=MCU后端（颜色按阈值量化/rainbow忽略color），NGP WS2812真彩；前端不分机型。**系统v94改动（z4os-rgb MCU后端/mcu_led/rootfs）系统侧尚未commit，另行合入；本前端颜色契约依赖v94系统。**
- **前端10M**：z4os.h/app.c `RGB_COLOR_DEFAULT 0xff5c7c`、`RGB_COLOR_N 9`、色板主题粉/红/橙/黄/绿/青/蓝/紫/白（ff5c7c,ff0000,ff9500,ffd60a,30d158,32d6d6,0a84ff,af52de,ffffff）；RGB_FX_NAME[3] 静态→常亮（RGB_FX_KEY仍static）。settings_state `set_rgb_color`默认粉、SET_LOCK_RGB_COLOR=15。settings.c load/save rgb_color hex字符串（旧settings无则默认，status.color覆盖）；rgb_apply breath/static带%06x颜色、rainbow/off不带；rgb_load解析status.color。ui_settings page_rgb_settings三段：亮度 slider act30/lock7（max100）；效果 act35/lock9（彩虹→呼吸→常亮循环，非关）；颜色自定义行 act36（呼吸/常亮 #RRGGBB+色点；A锁→←→9预设色→A确定；彩虹cur==1显示“不可调”暗显，A/左右无效）。action act36守卫彩虹不可锁；nav lock15预设色循环+从任意非预设色dx>0落首色/dx<0落末色+rgb_apply/save；render lock15→act36。i18n +效果=Effect/颜色=Color/不可调=Locked/常亮=Steady（亮度复用）；257条（255 keys）、md5 54b78479ae292794ed9279b82a4c0186/11,556B。
- **验证/部署**：新UI **c73891dcbec7bfa10682518acce826f9/506,008B**；catalog54b78479/257条；host/cross0warnings、make test+SAN、Docker tests/check-private/preflight/diff check/sync29、257条占位符0 mismatch全过。AIS v94真机（z4os-rgb status对照）：默认rainbow/15/ff0000显示不可调，A/左右不改/status仍rainbow/ff0000/15/settings无rgb_color；切呼吸→status breath/ff0000→颜色解锁#FF0000→右#FF9500（status breath/ff9500、settings rgb_color ff9500）→B回系统RGB设置 呼吸；切常亮→status static/ff9500→颜色左改红→static/ff0000；恢复rainbow/15/ff0000、settings rgb_fx1/bright15/color ff0000/last1。NGP v94实际 static/5/ff0000 running:false保留，RGB页 亮度5%/常亮/#FF0000正确。截图rgb3-*.png。AIS ui6785/NGP ui4445均c73891dc Home、mount0/vtcon1=0/dropins0；备份.bak.pre-rgb3（UI7378367f/旧catalog22460830）。**未实测AIS MCU实际灯光颜色**（按系统侧说明阈值量化属预期），只用status验证命令/配置生效。
- **状态**：基于67835d1a（post-v0.3.8），10 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动，XF未动；系统v94另行合入。

### v0.3.9 内容明细（2026-12-26）— 电池图标右侧 3px 空隙填满

- 用户反馈最右亮格到内沿空一点：768高时 body inner=25，4格旧 `cell=(inner-3*gap)/4=4` → 4*4+3*2=22，右侧余3px。
- `frontend/src/hud.c draw_battery`：`total=inner-(nkeys-1)*gap; base=total/nkeys; rem=total%nkeys; cw=base+(i<rem?1:0)`，余数分给前几格（25px→5/5/5/4），总宽正好填满内沿；`filled`钳到nkeys（viewer_open用2格时也安全）；填充方向不变（平面侧→凸起侧铺，空电先空凸起侧）。`total<nkeys`回退至少1px/格。
- 验证/部署：新UI **7378367ff72a60e0722b2d378a4b0639 /505,928B**；catalog 22460830…/253条不变。NGP 19%一格最右亮格贴内沿无空隙（bpad-ngp-battery-after.png）；AIS84%四格整宽（bpad-ais-battery.png）。host/cross0warnings、make test+SAN、Docker tests/check-private/preflight/diff check/sync29全过。AIS ui1590/NGP ui6350均7378367f Home、mount0/vtcon1=0/dropins0；AIS settings保留（gamma104/standby2/cpu高频/audio0/rgb0/bright100/last1/sfx_on1/zh），NGP原值；备份.bak.pre-batterypad=b63f2856；XF未动。记录追加至Z4OS-电池-按键音效-RGB设置-20261226.md。
- **状态**：基于88d61ef（post-v0.3.8），1 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动，XF未动。

### v0.3.9 内容明细（2026-12-26）— 电池方向 + 按键音效开关 + RGB 总开关/RGB 设置子页

- **电池图标方向**：`hud.c draw_battery` cap在左，旧`i<filled`从左(凸起侧)填→空平面侧；改`first=nkeys-filled`，填充从右/平面侧向凸起侧铺，空电先空凸起侧。NGP 21%实机旧UI亮左格、新UI亮最右格；截图b3-ngp-battery-{before,after}.png。
- **按键音效开关**：SettingsState加`set_sfx_on`默认1（旧settings缺省1）；settings.c load/save `sfx_on`；`sfx.c::sfx_play`加`!set_sfx_on`全静音门控；Sound页新增`按键音效 开/关` act32，模式1（A锁→←→→A确认，SET_LOCK_SFX_ON=13，render映射32）；AIS实测sfx_on1→0→1、pid不变、落盘（未耳听实际出声）。i18n +`按键音效=Key Sounds`。
- **RGB总开关+设置子页**：系统页只留 `RGB 灯效 开/关` 总开关(act28, SET_LOCK_RGB_POWER=14)+`RGB 设置`入口(act34，值当前效果)+CPU/语言；删除系统页RGB亮度滑条。新增`page_rgb_settings`：`RGB 灯效`(act35, lock9)仅循环非关效果1..RGB_FX_N-1（彩虹/呼吸/静态；选效果即开启并记set_rgb_last）+`RGB 亮度`(act30, lock7,0..100)。新 settings/state字段`set_rgb_last/rgb_last`持久化（旧settings/static缺省1=彩虹）；旧`set_rgb_mode`仍0=关/1彩虹/2呼吸/3静态；RGB_FX_N=4可扩展，未新增效果。nav锁定块：总开关关→记last/mode0，开→恢复last；子页灯效循环并即时rgb_apply/save；总开关也save。go_back B先退出子页并`settings_focus_req=34`回系统页聚焦RGB设置；Tab关浮层清rgb_open/settings_focus_req/setting_lock。UiPagesState加`rgb_open/rgb_focus_req/settings_focus_req`（初始化-1）；render在overlay且rgb_open时画page_rgb_settings并加rgb_open变化page_dirty；映射 lock9→act35,13→32,14→28,7→30、act35/34等导航边界含32/34；proto_ui/z4os声明与`RGB_FX_N`数组长度同步。
- **验证/部署**：新UI **b63f2856e519bbafe1c30d6cf206ada6 /505,928B**；ui.en-US **2246083023a40bc083fe782102db54a9 /11,494B /253条**（+按键音效/RGB 设置）；apps=build-dev/catalog；备份.bak.pre-batch3(UI f30dc730/旧catalog)。host/cross0warnings、make test+SAN、独立Docker tests/check-private/preflight/diff check/sync29全过；253条占位符0 mismatch。AIS/NGP均部署UI+catalog；AIS ui4658/NGP ui4566 Home、mount0/vtcon1=0/dropins0；AIS用户自测设置保留(gamma104/88/80,standby2,cpu高频,audio0,rgb0,bright100,last1,sfx_on1,zh)；NGP原值保留(audio1等，新字段默认last1/sfx_on1)；备份.bak.pre-batch3。AIS实测：电池21%亮最右格；sfx_on落盘1→0→1 pid4050不变；RGB子页进入→灯效右=呼吸rgb_fx2→确认→亮度左=95→确认→B回系统页焦点RGB设置→总开关关rgb_fx0/rgb_last2→开恢复2→恢复rgb_fx0,last1,bright100；pid3119不变。未耳听音效实际出声；RGB实际灯光效果/亮度等系统侧按机型后续适配；未逐一其它设置项回归。
- **状态**：基于d394638（post-v0.3.8），15 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动，XF未动。记录 Z4OS-电池-按键音效-RGB设置-20261226.md。

### v0.3.9 内容明细（2026-12-26）— Gamma 滑条按 max 归一填充（数值仍显示%）

- 用户拍板：gamma 滑条按 **150 为满格、轨道长度不变**，数值仍显示 `%`（150% 方便判断）。
- `frontend/include/proto_ui.h`+`frontend/src/ui_settings.c`：`setting_slider(area,label,value,max,focused,act,idx)` 增max；填充 `track.w*clamp(value,0,max)/max`，max<=0回退100；gamma R/G/B调用max=150，亮度/音量/RGB亮度max=100；显示仍`%d%%`（gamma150%/100%/50%）。内部gamma 50..150校正系数（100中性，LUT指数=100/系数；150→γ0.67提亮、50→γ2.0压暗）未改；settings范围/计算/catalog未改。修复value=150时填充画到1.5倍轨道外；截图gamma-slider-pct-150-100-50.png：150%到末端、100%在2/3、50%在1/3，亮度60%正常。
- **验证/部署**：新UI **f30dc730468a61f16b117af279518725 /501,736B**（两机备份 .bak.pre-gammapct=01b74d68 中间版、.bak.pre-gammaslider=0374aa87；旧4a56e64 UI即0374aa87）；apps=build-dev；host/cross0warnings、make test+SAN、独立Docker tests/check-private/preflight/diff check/sync29全过。AIS ui18931/NGP ui7361均f30dc730 Home、mount0/vtcon1=0/dropins0；AIS settings standby2/cpu_mode0为用户自测所改保留，gamma100/88/80/audio0/rgb0/zh；NGP原gamma100/90/82/audio_out1保留；XF未动。记录Z4OS-Gamma滑条-20261226.md。
- **状态**：基于4a56e645（post-v0.3.8），2 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动，XF未动。

### v0.3.9 内容明细（2026-12-26）— 语言切换自动重启前端 + 设置页右侧统一“模式1”

- **A 语言自动重启**：`action.c` 抽 `restart_frontend_now()`（power_arm=-1 → dirty → sway_splash_bg → SDL_Quit → `_exit(0)`），电源菜单“重启前端”与语言切换共用。语言行（act31）模式1：A进锁定 → ←→ 只改 `set_lang` 挂起值（不保存不重启、界面仍旧语言）→ A确定时若 pending≠`ui_lang_current()` 则 `settings_save()` 后 `restart_frontend_now()`；新进程 `ui_lang_init` 读 settings.lang 即生效。B取消（go_back）恢复 `ui_lang_current()`，不落盘不重启；同语言确定仅解锁。AIS zh→en→zh 真机：pid13818→14231→14555，journal rc=0重启、active en-US/zh-CN entries251，新进程Home第一项；截图ais-langtest-after-*.png。
- **B 设置右侧统一模式1**：新增 `SET_LOCK_AUDIO_OUT=8/RGB_FX=9/WIFI=10/SSH=11/LANG=12`（settings_state.h）。原 A 直接切的 音频输出(29)、RGB灯效(28)、Wi-Fi(26)、SSH(27)、语言(31) 全改 A进入/确认+←→调值。action.c 对 26/27/28/29/31 的 A 只进/退锁定；删除旧直切 case26/27；扫描并连接Wi-Fi(25)仍旧动作按钮A直接打开。nav.c 锁定块新增：音频→翻转+audio_out_apply+settings_save；RGB→+1/-1四态循环+rgb_apply+save+toast；Wi-Fi→翻转+原z4wifi on/off逻辑/toast/等待；SSH→翻转+原dropbear start/stop/ssh-off持久化；语言→仅待确认翻转。render.c 锁定高亮映射8→29,9→28,10→26,11→27,12→31；ui_settings注释更新。原有亮度/音量/伽马/待机/CPU/RGB亮度模式1不变。
- **验证/部署**：新UI **0374aa8728bd33686874e972dc494078 /501,736B**（旧c57ce15 UI ded40509备份.bak.pre-pattern1；中间版618d0722作废），apps=build-dev；catalog未改（移除旧“语言已切换，重启后生效”toast调用但key未删）；payload无新行。host/cross0 warnings、make test+SAN全过；独立Docker tests/check-private/preflight/diff check/sync29全过。AIS/NGP均部署0374aa87；AIS ui16808/NGP ui4919 Home、mount0/vtcon1=0/dropins0；AIS settings恢复audio_out0/rgb_fx0/lang zh-CN；NGP原audio_out1/rgb_fx0/lang zh-CN保留；临时dropin已删。**未完全验证**：音频输出/RGB灯效自动按键未稳定命中行、无确定性前后值对比（用户将自测）；Wi-Fi/SSH真机切换未操作（会断网/断SSH）；语言自动重启已真机验证。XF未动。
- **gamma疑问（无代码改动）**：gamma_r/g/b是50..150校正系数/增益（100=中性），LUT指数=100/系数；>100提亮中间调、<100压暗，UI用%d%%显示成“150% gamma”易误解；AIS100/88/80、NGP100/90/82均未>100；是否改显示/上限待用户决定。
- **状态**：基于c57ce158（post-v0.3.8），6 tracked M + changelog；未bump/未tag/未发布；是否v0.3.9由用户定；v0.3.8 tag/assets未动，XF未动。

### v0.3.9 内容明细（2026-12-26）— 焦点框/导航 4 项回归修复（AIS/NGP 已部署，未 bump）

- **① Games 搜索 OSK 上压着主焦点框**：`render.c` 主焦点框条件漏了 OSK→加 `!z4s_osk->open`；OSK打开时只留键盘自身键焦点框。
- **② 游戏第二行→机种→右移仍回第二行**：`nav.c` 回机种只改focus_idx未清`sel_game`→回机种/`jump_chips`/`tab_focus_sync`进游戏页都重置 `sel_game=0; nav_grid_first_set(0)`并page_dirty；`ui_games.c`消费`NAV_WANT_CHIP`再兜底归零；滚动回顶；右移回第1行第1张。
- **③ 关/重启焦点保持旧状态且卡顿**：`recent.c session_load()`不再读`session.json`，每次前端启动固定重置 `tab=0,focus_idx=0,nfocus=0,sel_*=0` + grid_first/fav_page/fav_focus/page_lock/cat_req/set_first；`session_save`保留写盘兼容。每次启动(含重启前端/游戏返回UI的新进程)都落首页第一焦点；AIS写旧`{"tab":1,"focus":30,"game":20}`重启→首页第一张最近游玩。
- **④ 游戏页4列末行不满不能下移**：新增纯逻辑 `nav_game_move(cur,cols,count,dx,dy)`（`include/nav_logic.h`,`src/nav_logic.c`）：横移不跨行；下移目标行存在但cand≥count→clamp到count-1(最后一项)；越界/非法返-1；`nav.c`改用；`test_nav.c`新增test_game_grid（4列6/7/5，5列宽屏，越界）；原旧逻辑拒绝末行空缺列。
- **验证/部署**：新UI **ded40509ef748ab3f391635959b91893 /501,584B**（旧0.3.8 UI842cc0d1备份.bak.pre-focusfix）；apps=build-dev；无payload新增/其它apps未动。host/cross 0 warnings；make test+SAN全过（独立Docker重试成功）；check-private/preflight/diff check/sync29全过。AIS真机：OSK只键盘q焦点无主框；row0col0→down→left chip→right回row0col0斑鸠；滚动回顶；38games末行2项从col2 down→idx37 K_空洞骑士_丝之歌；stale session→Home第一张（ais-focusfix-*.png）。NGP部署同UI、Home正常（无ROM，导航项AIS验）、当前lang zh-CN系外部切换；AIS settings保留zh-CN；无D/mount0/vtcon1=0/dropins0；XF未动。记录 Z4OS-焦点框回归修复-20261226.md。
- **状态**：基于0495dfa（v0.3.8已发布），7 tracked M+changelog；**未bump/未tag/未发布**；是否v0.3.9由用户决定；v0.3.8 tag/assets未动，XF未动。

## v0.3.8（2026-12-25）— 同 Sway 会话过渡 + English UI/OSD/eMMC + ARMSX2 设置固化 + 电源重启前端

- **系统**：v92 同 Sway 会话复用（UI rc200 保留合成器，游戏结束回 UI 同一会话），消除 UI↔游戏重建 Sway 的约0.85s NOFB空窗；只剩应用窗口自身黑帧（AIS Flycast 0.47s、NGP PortMaster 0.60s）。v91 开机震动 GPIO 由 DTB `z4os-boot-moto-line` 指定（AIS=103，NGP缺省15）及 Windows `dtbselect.exe`；旧 DTS 源同步已解决。eMMC→KMS 仍正常停/恢复 Sway。
- **UI/语言**：英文 UI Batch1/2A/2B、OSD（Sway daemon + KMS z4run PNG + 内嵌音量）、eMMC 工具英文310条全部落地；设置→系统→语言 next-launch。核心项原文英文，不需要 coreopts_en。英文长文为便利草稿（中文原文为准，法务/owner审校尚待）。
- **ARMSX2/电源/过渡**：`system/device/ps2/` 模板+三组overlay+幂等合并器，启动恢复大屏/全屏/手柄；电源菜单加入“重启前端”；Sway过渡图修复（fbcon unbind、清fb0、Sway背景+wrapper首帧splash、launch.sh Sway不写fb0），v92下只余应用窗口自身黑。
- **其它**：XF55H工程机按用户决定暂缓（不逐批推，系统稳定后统一补验）；AIS/NGP45H已部署验收（英文entries251、OSD/eMMC preview/真实界面、ARMSX2 config-only）。host/cross/tests/check-private/preflight全过。产物 `z4os-apps-v0.3.8.tar.zst` 422,233,752B/SHA `58e693e0…7098`/4040成员；`z4os-20261225-v92.img.zst` 304,244,206B/SHA `750443c5…ad0d`；详见 `docs/release-notes-v0.3.8-short.md`。v0.3.7 tag/assets保持不动。

### v0.3.8 内容明细（2026-12-25 凌晨）— 系统 v92：同 Sway 会话复用（消除 UI↔游戏重建的 ~0.85s 空窗）

- **交接包**：`z4os-system-20261225-v92.tar.gz` **2,583,980B / 398条目 / SHA-256 4f25ddcc412d070dc84c4e79283501e2b08baa6d7cecbb1d99dcca4aa3578a2c**，基底 main `7483ca2`；相对 `7483ca2` 的 system/ **仅MOD1** `system/board/z4os/scripts/z4os-frontend-supervisor.sh`；临时preflight6/6、无wpa.conf/无链接。tar内该文件为644，仓库合入时恢复755（内容不变）。
- **改动**：`run_sway` rc=200 不再stop_sway，log `mode=sway 前端让出 rc=200（保留 sway 会话）`；`start_sway` 若SWAY_PID存活直接复用（已清SWAY_PID/WL才重建）；`play_in_stack sway` 结束不stop_sway、已有Sway时跳过wait_card0_free；目标栈非sway（eMMC kms）且Sway保留→先stop_sway；主循环 MODE≠sway / fallback UI →先stop_sway。RC0正常退出/异常仍按原逻辑stop并重启。docs/display-stack同步（含wrapper首帧bg说明）。
- **真机证据（前端30fps z4grab2）**：AIS v92 DC/Flycast：Sway PIDs1674/1683全程不变、`前端让出 rc=200（保留 sway 会话）`、nofb=0；UI→splash连续1.43–7.17s，原0.85s NOFB空窗消失→0.47s Flycast窗口自身黑（plane59 FB黑非NOFB）→SEGA内容；回UI同Sway无黑/PIDs不变。NGP45H v92 PortMaster同Sway：PIDs1802/1793不变、nofb=0；APPS→splash1.53–7.13s连续→0.60s PortMaster窗口自身黑（FB黑非NOFB）→PortMaster；回UI同Sway。eMMC→kms：日志`目标栈 kms：停止保留的 sway 会话`→KMS正常→SIGTERM rc130退出→新Sway/UI恢复、OSD存活、无DRM抢占（B键物理返回已知次要待验）。设备：AIS eMMC、NGP TF均已推v92 rootfs md5 ea83f2e4…→supervisor6af27099…、mode sway；XF未动；无整包镜像。
- **剩余/状态**：应用窗口自身黑0.47s/0.60s（非Sway，系统侧先接受）；游戏内splash回跳（应用窗口unmap）；eMMC B键物理返回次要。v92为未发布WIP，合入main后未bump/tag；v0.3.7 cf12748/6资产未动；XF暂缓。

### v0.3.8 内容明细（2026-12-25 凌晨）— Sway 过渡图第三轮（30fps录屏定位·最小过渡最终版）

- **录屏定位**：设备ffmpeg仅kmsgrab跨DRM plane重建会断，自写30fps `z4grab2`（workspace emmc-work，逐帧短开card0、动态active plane→PRIME mmap→NOFB，open后drmDropMaster避免抢master制造假黑帧）。视频 `ais-clean-baseline-30fps.mp4` / `ais-minimal-transition-30fps.mp4`，联系表 ais-clean2/min2。
- **clean基线**：去掉全部过渡机制+umount wrapper回无bg原版+清fb0→UI f1–45→黑f47–235→UI，**0 splash帧**（用户“干净了”）；清fb0前仍见splash f51–75=旧z4splash在/dev/fb0的残留，并非当前写入 → **UI启动必须清fb0**。
- **最小过渡**：旧Sway背景→splash（`sway_bg_sh`用`ls -t`最新socket快选）；新Sway由已bind的wrapper配置首帧bg splash；**彻底去掉生成launch.sh的sway preamble**（launch.c/apps_scan.c恢复纯`#!/bin/sh
exec...`）；paint_splash仅sway_splash_bg，不写fb0/z4splash；`vt_set_graphics(1)` fbcon unbind+`vt_clear_fb0`（`/dev/fb0` O_WRONLY写64KB零块至16MB，失败忽略）；保留bind wrapper（cf614883）与launch.sh Sway跳过z4splash（a09e6659，未变）。
- **30fps结果（min2）**：UI f1–49 → splash f50–54 → **NOFB黑 f55–80约0.85s（无active plane）** → splash f81–223 → **游戏内容f224**；其它黑帧0（早先Flycast f97-98/f240-253黑帧经查是录制器抢DRM master的伪影，drmDropMaster后消失）。clean长黑是加载；最小过渡把黑缩为仅新Sway启动空窗，其余全程splash。尝试z4splash写一次/后台循环40次fb0也无法覆盖NOFB（仍黑0.83–0.87s）。
- **系统侧待办**：此~0.85s是新Sway启动空窗（旧Sway已停、新Sway首帧未现），前端/fb背景/fb0均无法覆盖；**要彻底0黑需supervisor让UI↔游戏复用同一Sway会话（不stop/start）或等价预热**，需系统侧配合。否则选项：保留最小过渡（仅0.85s黑，其余splash连续到游戏）或回clean基线（无过渡图，加载期黑）；代码当前=最小过渡。
- **验证/部署**：host/cross0warnings、make test+SAN、sync29/check-private/preflight/diff check全过。UI **0e7276aa5453edbbfcf51d486b65fc60/501,552B**（catalog b0ecb29f/251不变；wrapper cf614883/launch a09e6659不变；无payload新行）；apps=build-dev。AIS ui50485/NGP ui48828，en-US/251、vtcon1=0、dropin0、mount0（下次launch再bind）、无D；AIS APPS恢复Moonlight wiliwili，settings保留；XF未动。
- **状态/限制**：基于ae68eda，3 tracked M；不bump/tag/hotfix，v0.3.7 cf12748/6资产未动。仍未逐一测所有模拟器；KMS/eMMC过渡未单独录屏（本最小版不再由前端paint_splash写fb0/z4splash：普通KMS模拟器靠公共launch.sh的z4splash；eMMC工具路径不经过它，可能无前端过渡图/黑到工具首帧，待用户/后续确认是否可接受）。用户可能更喜欢clean观感；若明确要clean，可再移除旧Sway背景+wrapper bg保留fb0清理。

### v0.3.8 内容明细（2026-12-25 凌晨）— Sway 过渡图第二轮：新 Sway 首帧带 splash + 公共 launch.sh 去 z4splash

- **反馈/根因**：用户“还是会闪两下”，序列 splash→黑→splash→黑→splash→应用。a6516ac只改前端，还有两处真实游戏路径残留：① 新Sway启动默认黑底，直到launch.sh才设splash→黑1；② `/apps/emulators/launch.sh` 仍Sway下调用 `z4splash`写fb0（DC/GBA等真实游戏走它，PortMaster/APPS不走，之前无窗口APPS测不到）→黑2/重画splash。AIS DC和NGP PortMaster日志复现。
- **修复**：`frontend/src/vt.c` `sway_splash_bg()` 在Sway时若 `/apps/emulators/z4os-sway` 可执行则 `grep -q ' /usr/bin/z4os-sway ' /proc/mounts || mount --bind /apps/emulators/z4os-sway /usr/bin/z4os-sway`（rootfs只读；仅本次开机；失败不影响旧逻辑），让下一次Sway用tracked wrapper。M `system/board/z4os/overlay/usr/bin/z4os-sway`（md5 `cf614883ae2388700695c369557dfd7f`/1,574B）在rotation后追加 `output * bg /apps/emulators/splash.png fit`（保留transform）→新Sway第一帧就有splash。**新 tracked** `tools/emulators/launch.sh`（canonical，`a09e66592f1ea6757db17be2f3eaba15`/10,601B）+README：`if Z4OS_STACK != sway` 才调用z4splash；Sway跳过旧fb0铺帧，KMS回退保留。apps/emulators/launch.sh同步；M payload +`apps/emulators/z4os-sway`（line3925；launch.sh原已有line440）。README Layout/SOURCE-OFFER注明tools/emulators。**未改frontend paint_splash/sway背景逻辑本身，supervisor/rootfs未改**。
- **验证**：host/cross0 warnings、make test+SAN全过；sh -n wrapper/launch、sync --check29、check-private/preflight/diff check绿。新UI **604a5ed4a9edc6b570fe84b304857b52/501,496B**（catalog b0ecb29f不变251条）；wrapper cf614883；launch a09e6659；apps=build-dev/源同步。NGP PortMaster真机：swaybg已是 `-o * -i /apps/emulators/splash.png -m fit`；before+15延迟并发快照 D0.05–0.50 UI→D0.65–2.60连续splash(11点mean1.6)→PortMaster Loading 36.5，**0纯黑帧/无回跳**（ngp-pmseq-contact.png）。AIS DC/Flycast真机经新launch.sh→dc-flycast/run.sh→z4watch→Flycast：采样仅UI(40.4)或splash(1.6)，**0黑帧**；6s+加载仍splash，~28s到Flycast首画面（ais-dc-late.png）；ais-dc2seq-contact.png。最终AIS/NGP active English entries251、vtcon1=0、dropin0、无D/无ARMSX2；`/usr/bin/z4os-sway`均bind到apps wrapper；临时APPS/dropin全清；XF未动。
- **限制**：设备ffmpeg只有kmsgrab（跨DRM plane重建会中断）无法60fps连续视频，用多延迟并发单帧采样（16采样点无黑帧）+两处源头修复；未逐一测所有模拟器/Ports；请用户再测（应只剩一段连续Now Loading直到游戏/应用画面）。eMMC KMS过渡仍未帧抓；过渡图仍splash.png。
- **状态**：基于a6516ac，3 tracked M+新tools/emulators 2文件；不bump/tag/hotfix；v0.3.7 cf12748/6资产未动；下次正常版本收录。

### v0.3.8 内容明细（2026-12-25 凌晨）— 电源菜单“重启前端” + Sway 过渡图修复（去 fbcon 闪字）

- **电源菜单**：`POWERS[]` 5项，顺序按用户：**关机、重启、待机、重启前端、取消**；`ui_power.c` acts `{20,21,22,24,23}`，取消idx4，高380；`action.c` 二段确认后act24：`sway_splash_bg()`→`SDL_Quit()`→`_exit(0)`→supervisor rc0立即重启UI+sway（不重启机器，语言等下次启动生效）；原20/21/22逻辑不变。`ui.en-US.txt`+`重启前端=Restart frontend`→**251条/11,444B/md5 b0ecb29fa9bc6934de80b92651739e8f**。
- **过渡图**：根因 Sway下旧z4splash写fb0不可见，且Sway/wlroots绕过KD_GRAPHICS致fbcon把dmesg画到屏幕盖住splash。新增 `frontend/src/vt.c`：`vt_unbind_fbcon()`仅对name含`frame buffer`的vtconsole写bind=0（每次UI启动`vt_set_graphics(1)`调用，串口日志不受影响，重启恢复）；`sway_bg_sh()`仅Z4OS_STACK=sway时逐socket试当前Sway `swaymsg output '*' bg /apps/emulators/splash.png fit`；`sway_splash_bg()`执行+80ms。`paint_splash()` Sway普通游戏/APP只设背景、**去掉旧z4splash/fb0**（仅eMMC/kms目标额外写fb0；KMS回退仍z4splash）。`launch.c`/`apps_scan.c` 三条launch.sh开头插入同一 `sway_bg_sh` preamble，sh缓存2600→4096。proto_sys.h声明。**未改 run.sh/supervisor/z4os-sway/rootfs/payload路径**。
- **验证**：host/cross0 warnings、make test+SAN通过；251条词典占位符0 mismatch；sync--check29files/check-private/preflight/diff check绿。UI **fb7fc89eec98eed82f27b321e14f9ecf/501,496B**（旧26960a6b）、catalog b0ecb29f；apps=build-dev同步。NGP真机：`ngp-power5-en.png`电源5项；Act重启前端：旧UI21128→新21465，frontend.log rc0→正常退出重启，active en-US entries251，settings不变、uptime连续。过渡图：修复前ngp-tr-contact有dmesg；解绑后ngp-tr2纯splash；最终UI高频32帧ngp-trf-contact：UI f01→Now Loading f02-f10无黑帧无文字→回UI；launch.sh.done preamble确认、rc200/栈sway/游戏结束；临时测试APPS/dropin清理。AIS/NGP自动vtcon1 bind 1→0、dropins0、无D、无ARMSX2；XF未SSH未改（暂缓）。旧UI备份.bak.pre-power/.bak.pre-fbcon/.bak.pre-nosplash。
- **未实测/限制**：真实游戏/应用窗口首帧遮罩未实测（用无窗口APPS sleep3，splash持续到退出；标准全屏窗口首帧应盖住）；eMMC工具KMS过渡未帧抓（仅eMMC保留fb0+旧Sway背景+fbcon unbind）；过渡图仍是现有splash.png（Now Loading），不是前端最后一帧截图。待用户实机确认游戏/应用/eMMC过渡。
- **状态**：基于f6dab7f，8 tracked M；不bump/tag/hotfix；v0.3.7 cf12748/6资产未动；下次正常版本收录。XF暂缓统一补验。

### v0.3.8 内容明细（2026-12-24 深夜）— NGP45H 部署验收；XF55H 暂缓（工程机）

- **范围政策**：用户决定“55H暂时不动、每次推三台太慢、等系统差不多再一并推55测试”；后续每批只以 **AIS+NGP45H** 部署验收，**XF55H 本轮未SSH/未改动，暂缓后续统一补验**（工程机、无用户）。
- **NGP45H 部署（23:48–23:49，在AIS已验之后）**：UI `26960a6be0bd6b633fcb3e0a00745c6f`/501,312B；z4run `3e6d325bdef20f8d0a4c5f826f1ea275`/190,304B；z4os-osd `8d6742d9d6b47572595371d70ac5debb`/49,992B；i18n `ui 728a6a41ed6db1ec6d534e8c12a7eb95`/250条 + about `a0969e75…` + dirs `b8678c69…`；26张英文OSD PNG→`/apps/frontend/ui/en/`；eMMC `62c69d31f19fdf359e0f090ca0febdb0`/124,856B + catalog `4ea41757…`/28,137B；PS2固化 run.sh `93f257b0…` + 模板`3464144c…`+overlay`3cbfa150…`+helper`f6c90e10…`（PCSX2.ini保持3464144c，already applied）；settings新增lang=en-US，原brightness80/volume50/standby4/gamma/audio等全保留。旧UI/OSD/z4run/eMMC/run.sh/settings/PCSX2.ini均`.bak.*`。
- **NGP验证**：ui=15535/osd=15625 active、mode=sway；`ui-lang: active=en-US entries=250`、en_pngs=26、12项md5全OK；eMMC真机字体`--preview`23张、entries=310、0 miss/0 overflow（dummy只写/tmp，不进KMS/不写eMMC）；OSD `State saved`/`Volume 50%`真机截图+log；Home英文截图`ngp-i18n-home-en.png`；PS2 config-only changed=0 added=0（未启动ARMSX2）；无D。AIS继续English active已验；NGP English生效。
- **未做/后续**：本轮无tracked代码变更（仅docs）；未实际跑ARMSX2、未做eMMC实际KMS交互/写入备份还原（用户已确认AIS英文界面）；KMS z4run英文PNG仍未单独真机触发；XF全未动。剩余：cardinit中文README/文件名、C fallback仅缺英文文件时、英文长文审校、XF统一补验。v0.3.7 cf12748/6资产未动，不bump。

### v0.3.8 内容明细（2026-12-24 深夜）— eMMC 工具英文（310条 + TAB词典 + 自检/格式安全）

- **范围**：`tools/emmc-install/src/z4os_emmc_install.c` 全量英文310条（302条 `T("中文源串")` +8阶段名显示处T(names[idx])），含UI/预检错误/确认/进度/结果/帮助/日志；`T()`缺词典/缺词回退中文；语言 `Z4OS_EMMC_LANG` > `Z4OS_LANG` > `/data/config/settings.json lang`（en-US/en_US/en），启动读一次；`Z4OS_EMMC_I18N`覆盖词典路径、`Z4OS_EMMC_I18N_DEBUG` 打entries/MISS、`Z4OS_EMMC_CHECK_OVERFLOW` 检查56..968单行溢出（诊断）。
- **词典**：新 `tools/emmc-install/emmc.en-US.txt` **310条+1注释=311行 / 28,137B / md5 4ea417576e96f2fbde3ee5de238b9911**；**TAB分隔 Key<TAB>Value**（9个key含`=`：root=%s、errno=%d、`备份文件大小 = …` 等不能按=切）；C解析TAB优先、无TAB兼容`=`、key不trim；UTF-8无BOM、占位符顺序/类型0 mismatch。M README English UI节；M apps-payload +`apps/emmc-install/emmc.en-US.txt`（binary路径已有）。**run.sh/KMS/旋转/锁/预检/写入/备份/还原/GPT/校验逻辑与emmc_gpt.c/emmc_sha256.c未动**；无i18n/UI/OSD改动。
- **版式/格式安全**：英文text_wrap按最后空格断行（不拆eMMC/ROM等单词），中文仍逐字原版不变；英文文案精简但保留安全语义；`preview_logpath`改现行 `/run/z4os/emmc-install.log`；`snprintf(...,T("..."))`无参35处改`"%s",T(...)`，`FAIL(T("..."))`无参30处改`FAIL("%s",T(...))`（跨gcc -Werror=format-security）。修text_wrap调用时tail由snprintf复制，复查无未初始化。
- **验证**：独立 `OUT=/tmp/... tools/emmc-install/build.sh` 0 warning，md5 **62c69d31f19fdf359e0f090ca0febdb0 /124,856B**与apps一致；host cc 0 warning，emmc_sha256_test OK；仓库侧校验310条/keys引用唯一302条全部命中；`--help`中英正常；host `--preview`23状态en-US 0 miss/0 overflow，zh-CN23张（仅日志路径改变11张，其余12张逐像素一致）；AIS真机字体`--preview`（dummy视频只写/tmp，不进KMS/不碰eMMC）23张0 miss/0 overflow，日志en=1 entries=310 path…；回传23张+contact总览。diff check/check-private/preflight绿。AIS已部署新binary+catalog+README（旧binary备份.bak.i18n-pre；emmc进程无、无D、lang=en-US、UI/OSD/PS2未动）。
- **用户实测确认**：用户确认 eMMC 工具英文验过、没问题（Other→eMMC工具实际英文界面）；本批未执行实际写入/备份/还原（破坏性；AIS当前eMMC启动态会被预检拒绝），preview全23状态+真机字体预览0 miss/0 overflow之外，现已有用户实际界面验收。
- **状态**：基于bb27339，不bump/tag/hotfix；v0.3.7 cf12748/6资产未动；下次正常版本收录。剩余 cardinit 中文README/中文文件名、`ui_about/ui_dirs` C fallback（仅英文文件缺失时）、英文长文审校等；**不建 coreopts_en**——用户确认核心项原文本来就是英文，Batch2A 的 en-US 旁路显示原始英文即可（`i18n.c/coreopts_zh.txt/coreopts.txt` 不改）。

### v0.3.8 内容明细（2026-12-24 深夜）— ARMSX2（PS2）大屏/全屏/手柄设置固化（通用，AIS已恢复配置；实际启动待用户）

- **背景**：`/data` 快照回退使 AIS `PCSX2.ini` 回到首次向导默认（窗口化、无BigPicture、Pad1键盘、Bios=bios）；NGP好配置仍在。用户要求只固化**大屏/全屏/手柄**三项、其它设置不强制，通用非AIS专属。
- **新增 tracked `system/device/ps2/`**：`PCSX2.ini.template`14,710B/md5`3464144c9c19eec696634c3bbfcf9f24`（=NGP好配置逐字节；Bios到卡、存档/media/roms/SAVES/ps2、zh-CN、SDL-0手柄等；无机器专属密钥）；`ps2-fixed-settings.ini`881B/`3cbfa150…`（只三组：UI StartBigPictureMode/StartFullscreen、EmuCore/GS FullscreenMode、Pad1 Type=DualShock2+全套SDL-0映射）；`ps2-apply-fixed-settings.sh`3,754B/`f6c90e10…`（POSIX sh+awk，只覆盖overlay键，其余键/注释/顺序保留，缺键插对应section、缺段追加、幂等，BusyBox实测）；README.md。**M** `system/device/launchers/run_ps2.sh`→`93f257b0…`/5,856B：每次启动调合并器；ini缺失/`SetupWizardIncomplete=true`/无`StartBigPictureMode`→模板重建；新增`Z4OS_PS2_CONFIG_ONLY=1`仅恢复写回exit0不启动；原Renderer/无卡回退/Vulkan逻辑不变。**M** `tools/release/apps-payload.txt` +3行；apps/emulators/ps2四文件已同步（system==apps；755 helper/run、644 template/overlay）。
- **验证**：host四场景（AIS默认→changed25 added2其它键保留、NGP无变、StandardVolume55保留三组修复、缺Pad1段追加）；修awk cur跨文件残留在目标首行导致Pad1冲到开头的问题（FNR==1清cur）。AIS真机BusyBox `Z4OS_PS2_CONFIG_ONLY=1`（**未启动ARMSX2**）：默认`dcb17256…`→模板重建`3464144c…`/14,710B，重复幂等；模拟/data回退再恢复成功；自定义StandardVolume55保留；最终AIS ini=3464144c…，armsx2-qt无进程，UI/OSD未动（lang=en-US）。仓库独立验证：模板副本合并changed0 added0 md5不变；强改StartFullscreen=false→恢复模板md5；tracked launcher==apps run.sh；sh -n/check-private/preflight/diff check绿。
- **未验证/后续**：**未实际启动 ARMSX2**，大屏/全屏画面与真实手柄按键待用户下次开PS2确认；若AIS SDL手柄不是0/映射不同则改overlay。XF/其它机下次payload/部署带三文件。**未bump/未tag**，v0.3.7 cf12748/6资产未动，下次正常版本收录。

### v0.3.8 内容明细（2026-12-24 深夜）— UI English OSD（Sway daemon + z4run PNG + 内嵌音量；AIS 已验）

- **范围**：`z4os-osd.c` osd_en()（env测试>settings.json lang；每次绘制现读→daemon常驻跨UI重启即时切）5 toast→State saved/State loaded/No save state/Save failed/Load failed，音量/亮度→Volume N%/Brightness N%；`z4run.c` run_lang_en() + KMS英文PNG优先 `/apps/frontend/ui/en/<name>.png`（access存在才用，缺则回退中文原图；缓存/尺寸/位置/时长不变）；`input.c`内嵌音量兜底 ui_fmt("Volume %d%%")（正常Sway仍daemon）。新 `frontend/assets/osd-en/` **26 PNG**（5 toast420×84+21音量300×72，样式配色同中文；全644）+README；新 `tools/i18n/gen-osd-en.py` Pillow可复现生成器；M `ui.en-US.txt` +3→**250条/11,414B/md5 728a6a41ed6db1ec6d534e8c12a7eb95**；M i18n README；sync现同步`*.txt`3 + `osd-en/*.png`26=29files；M payload +26 `apps/frontend/ui/en/*.png`。
- **验证**：250条printf占位符0 mismatch；PNG26张尺寸/权限检查通过；host/cross 0 warnings；Docker host tests（含test_ui_lang）全过；sync--check 29 files OK、check-private/preflight/diff check绿。新二进制：UI `26960a6be0bd6b633fcb3e0a00745c6f`/501,312B、z4run `3e6d325bdef20f8d0a4c5f826f1ea275`/190,304B、z4os-osd `8d6742d9d6b47572595371d70ac5debb`/49,992B；apps三二进制=build-dev、3i18n+26PNG=源。AIS真机English active entries250：z4os-osd --send toast save_ok→日志State saved+截图，no_state→No save state，vol50→Volume50%（settings音量仍30）；host内嵌voltest-en `Volume 50%`；旧中文回退保留，无dropin无D。**用户确认OSD英文显示正常（AIS Sway）**；**KMS回退z4run英文PNG路径未在KMS游戏内实测**（AIS当前Sway，仅代码/交叉编译/资源/路径/strings验证）；建议之后KMS游戏时验一次。NGP/XF未部署。
- **状态**：基于9c6d0fe，不bump/不tag/不hotfix，v0.3.7 cf12748/6资产未动；下次正常版本前仍有英文长文法务审校等独立项。

### v0.3.8 内容明细（2026-12-24 深夜）— UI English 多语言 Batch2B（Files / Wi-Fi / About+Dirs 长文；AIS 已验）

- **范围**：`ui_files.c` 41条文件管理字符串、`ui_wifi.c`+`wifi.c`+`action.c` Wi-Fi弹窗/扫描/连接/密码/离线提示、`ui_about.c`/`ui_dirs.c` 英文长文加载+标题hint；M `ui.en-US.txt` **249条/11,264B/md5 6396504ebb4043ac30562832c67c027d**；M README/sync脚本（现在同步 `*.txt` 3文件）/payload（+about、dirs 两个路径）；**新** `about.en-US.txt` 60行/2,892B/`a0969e75…`、`dirs.en-US.txt` 50行/1,875B/`b8678c69…`。**未做**：OSD（后来已由aeeff82补齐）、eMMC内部（后来已由c48a017补齐）、cardinit中文README/文件名等；NGP/XF未部署。
- **安全/语义**：文件管理只译显示，`items[]`/`FM_DIRS`/路径不改；Wi-Fi SSID/密码不译，协议 token `开关`/`开` 未动，`wifi_msg` 128B截断安全；`ui_fmt` 249条占位符顺序0 mismatch；about/dirs英文UTF-8无BOM/LF/无tab、最大92B/行≤110B，about60行(5页)/dirs50行(4页)与中文页数同；en优先读 `/apps/assets/i18n/{about,dirs}.en-US.txt`，缺则回退中文源文件；C fallback仍中文。
- **法务/owner 审校未完成（重点）**：英文长文为便利译文草稿，about文末加 `English translation for convenience; the Chinese original prevails.`，中文原文为准。需审校项目包括 non-commercial “and others”、发行载荷/distribution payload、Trademark/Asset Notice 措辞、字体名 WenQuanYi Zen Hei、免责声明可访问性、about “项目代码”与README“代码与原创素材”口径差异，dirs的 `Emulator firmware`/`Ports Games`/`Same name as the ROM` 等。法务/owner 定稿前不应把这些英文长文当成最终法律文本发布。
- **验证**：host/cross0 warning；Docker host tests（含SAN）全过；sync--check OK 3files；check-private/preflight/diff check绿；AIS English active entries=249、UI **4516d42258f39bab7b326a441464e457/501,312B**（旧2A5775347c）；payload apps三文件=源：ui6396504e/abouta0969e75/dirsb8678c69；AIS截图 Files/Wi-Fi真扫(Networks found:3、SSID原文、Encrypted)/About/Dirs English。无dropin无D，AIS English；未打新包。
- **状态**：基于8f67265（v91已入）；不bump/不tag/不hotfix；v0.3.7 cf12748/6资产未动；下次正常版本前仍需法务审校英文长文。

### v0.3.8 内容明细（2026-12-24 夜）— 系统 v91：AIS 开机震动 GPIO 修复 + Windows dtbselect.exe

- **交接包**：`z4os-system-20261224-v91.tar.gz` **2,578,748B / 397条目 / SHA-256 1655b9d341933e9285097e994bad9bac18ba69fb0adc78befef79dc8da352a95**，基底 `1c24eb9`，preflight全过、不碰未提交i18n WIP、无wpa.conf仅wpa.conf.example。相对1c24eb9的system/精确MOD2+ADD2；包外层另含kernel-dts-v91参考文件3个（不入repo system）。
- **initramfs init**：开机震动GPIO缺省15（NGP45H原行为）；读DT属性 `/proc/device-tree/z4os-boot-moto-line`（大端cell：`od -An -tx1`→`00000067`→`$((0x67))=103`），有则用103（AIS/XF55H，gpio3_7）；`trap`改用运行期`$GPIO`，避免退出震动不停。AIS真机实测震动下（DTB→103），NGP45H实测（新initramfs无属性→15）；两者均已推/boot。initramfs md5 `c0e4fbefc5882d5692c22cc18d1df4b2`；DTB md5 AIS `f2df8e77…`、XF `04ec2e01…`（XF未推，用户暂缓）；v90 rootfs未改（只动initramfs/dtb/文件）。
- **Windows dtbselect.exe**：ADD `system/board/z4os/boot-extras/dtbselect.exe`（PE32/.NET Framework4，6,656B，md5 `d36c9743353937eca07edc53e00d8f68`）与源码 `system/board/z4os/src/dtbselect-win.cs`（C#，写extlinux.conf DEFAULT，同ps1行为）；`boot-extras/README.txt`第5节加“双击 dtbselect.exe（推荐，免PowerShell）或ps1”。已推AIS+NGP /boot。属项目自编小工具且源码tracked（main此前无.exe；非第三方）。
- **内核DTS（外部源，不在repo system）**：AIS/XF55H DTS根节点加 `z4os-boot-moto-line = <103>;`，NGP45H不加。**重建注意/后续已解决**：系统侧后续将内核树新 DTS 同步回独立仓库 `src/dts`（commit `56f3e02`，next分支；AIS/XF55H/NGP45H三份，cmp与内核树一致），`20-kernel.sh` 的拷贝已变 no-op，不会再丢 `z4os-boot-moto-line`/OPP/音频/XF DSI修复。该独立仓库不在本repo内；repo只跟踪`system/dts/fix-board-dts.py`，不跟踪kernel DTS源。
- **状态**：本批独立于前端i18n Batch2B WIP；只合system/ + docs。未bump/未tag/未上传，v0.3.7 cf12748/6资产未动；v91是否发布待后续正常版本/用户决定。

### v0.3.8 内容明细（2026-12-24 深夜）— UI English 多语言 Batch2A（模拟器/核心设置壳、OSK、Viewer、InputTest；AIS 已验）

- **范围**：在 Batch1 基线上补 UI 英文：`display.c` 32个宿主显示标签/值（@scale/@filter/@overlay/@alpha/@afill/@asamp/@asave/@state/@swapab/@swapxy/@stick/@hotkey；**仅展示层 ui_tr，存储 token/JSON不变**）；`ui_emu.c` 模拟器页头（Emulator Settings/Arcade）、核心设置壳（`%s Settings`、`%d items · Common/Core settings`、hint、空态、toasts）；**en-US 时 zh_key()/zh_val() 旁路→核心项显示英文原文**（`fbneo-allow-patched-romsets enabled`），zh-CN保持原行为，`i18n.c/coreopts_zh`未动；`input.c`核心视图X切换/长按电源toast（内嵌音量OSD未动仍中文）；`ui_inputtest.c`7条（Controller Test等）；`ui_viewer.c`9条（Reading/Image/Line/像素/提示，用户文本不译）；`osk.c`键名 Del/Done/Space（数组/out token未改）。**2B未做**：Files、Wi-Fi弹窗、About/Dirs长文、OSD（z4os-osd/z4run PNG/内嵌音量）、eMMC内部（后来均已补齐）；不需要 coreopts_en（核心项原文英文，本批仅旁路zh词典）；NGP/XF未部署。
- **文件**：7 tracked M：display.c/input.c/osk.c/ui_emu.c/ui_inputtest.c/ui_viewer.c/assets/i18n/ui.en-US.txt；词典 **185条/8,134B/md5 13d126db41e3b365fb7e4260ae0149bc**（+69行）。ignored payload 已同步：apps/frontend/z4os-ui `5775347c0860d8e39584c11518776ad7`/501,312B（旧Batch1 fc7898同大小，代码替换）；apps/assets/i18n/ui.en-US.txt `13d126db…`；cmp=YES；未打新包。
- **验证**：host/cross 0 warnings；Docker host build/unit全部通过；catalog185条 printf占位符顺序/类型0 mismatch；sync--check/check-private/preflight/diff check绿。AIS真机 English（ui3713, lang=en-US, active=en-US entries=185）截图 `ais-i18n-b2a-{home,emu,osk,core}-en.png`：Emulators/OSK(Del/Done/Space,38 total,游戏名保留)/Core视图 `Arcade Settings`、`30 items · Core settings`、`fbneo-allow-patched-romsets enabled` 原文；dropin已撤，无D；两次整机重启是系统侧推新底层+用户手动重启（此前中文是旧设置态非持久化bug）。
- **未发布**：基于 d65b760，仅提交 main；**v0.3.7 tag cf12748/6资产未动，不bump/不hotfix**；下次正常版本收录。Batch2B待用户反馈继续。

### v0.3.8 内容明细（2026-12-24 深夜）— UI English 多语言 Batch1（AIS 已上线；其它机后续）

- **范围**：用户“开搞，先以 AIS 为主，其他机子后面再说”；Batch1 纵向切片：独立 UI 词典 `ui_lang`、设置→系统→语言 next-launch、HUD/设置/其他/系统信息/电源/空卡/空态/toast/首页/游戏/搜索基础/软件标题英文化；**不包含**核心设置/模拟器页、文件管理、Wi-Fi 弹窗、关于/目录帮助长文、OSD、eMMC内部、输入测试等 Batch2。与 `i18n.c/coreopts_zh` 独立，未改 `display.c`/`ui_emu.c`。
- **新增 tracked**：`frontend/include/ui_lang.h`、`frontend/src/ui_lang.c`、`frontend/assets/i18n/ui.en-US.txt`（128条/5,714B/md5 `45edebf6bef15580efacd1a6200dd9a6`）、`frontend/assets/i18n/README.md`、`frontend/tests/unit/test_ui_lang.c`、`tools/i18n/sync-to-apps.sh`。改24文件（Makefile/state/lang settings/action/app/ui_*等），payload加 `apps/assets/i18n/ui.en-US.txt`。`Z4OS_SETCAT` 调试仅配合 `Z4OS_OVERLAY`。
- **行为**：`settings.json "lang"` 白名单 zh-CN/en-US（旧JSON/非法→zh-CN）；`Z4OS_LANG` 有效env>saved>默认，不写回；`Z4OS_I18N_DIR` 测试；加载UTF-8 flat key=value、ctx|source、BOM/CRLF/坏行/重复/上限512；缺文件/缺条目回退中文源。设置页语言行 act31：A切换保存+toast，**重启后生效**；其它设置保留。字典缺/错不改保存值。`--check`/`--preview`/服务路径无影响。
- **验证**：host Docker build/tests+SAN全过（含 test_ui_lang）；catalog 128条 printf 占位符顺序/类型核对0 mismatch；sync--check OK；check-private/preflight/diff check全绿；cross `make dev` 0 warnings，新UI **fc7898f4778c77e5e15d1f20f28d527b / 501,312B**（旧v0.3.7 UI89bde26e…/492,544B）；AIS真机默认中文→临时uinput真实A切英文→lang="en-US"重启active=en-US→往返切回再切英正常（Home真实38游戏/Other/Sysinfo/Settings english截图）；AIS当前English。NGP/XF未部署（用户后续）。
- **未发布状态**：本批仅工作树→提交 main，**v0.3.7 tag cf12748/6资产未动，不bump/不hotfix**；下部工作树 `apps/frontend/z4os-ui` 尚为旧89bde（AIS从build-dev部署fc7898），下次正常版本打包前必须同步新UI+catalog/README。Batch2待用户反馈继续。

### v0.3.8 内容明细（2026-12-24 晚）— eMMC 工具 KMS 旋转修复（XF55H）

- **背景**：eMMC 工具是当前唯一的真 KMS 独占路径（`system=emmc && needs=kms`）；KMSDRM 无 sway transform，XF55H native 720×1280、rotation=90 时工具界面侧倒。SDL2 kmsdrm 无 rotation、RK3562 VOP2 无 ROTATE_90/270、ST7703 无 MV → 应用层旋转。
- **改动**：`tools/emmc-install/src/z4os_emmc_install.c`（仅显示层，+125/−4）：读 `/run/z4os/platform.json` 的 `screen.rotation/native_w/native_h`；90/270 时窗口用 native 尺寸（XF 720×1280），UI 仍按1024×768绘入 render-target texture，`present` 以 `SDL_RenderCopyEx(angle=rotation)` 输出；0/180 支持，0=旧直绘，缺/非法→0；`--check/--preview/--help` 不旋转；`Z4OS_EMMC_SHOT` 仍读未旋转target；evdev手柄输入不受影响。README补KMS旋转章节。写入/回读/GPT/备份/还原逻辑未动。`run.sh 04ab7067…` 未变。
- **关键坑**：`SDL_RenderCopyEx` 的 dstrect 是旋转前矩形；第一版旋转90°传720×1280导致裁切/放大（首版6b95c47f…作废）。改为90/270时 dst 宽高对调并居中：XF `dst_pre=(-280,280,1280,720)`，日志 `ROTATE: target 1024x768 -> window 720x1280 angle=90 dst_pre=(-280,280,1280,720)`。
- **产物**：apps `z4os-emmc-install` **37b6d2fb411477378ccd0dc73f5ff63f / 120,672B**（旧 a0ec6cd9…/116,136B 为 v0.3.7 发布资产内版本；首版6b95c47f…作废）；README **939cf44cc204345e78661127836f77b6**/33,395B；run.sh04ab7067…未动。三台设备均已部署新二进制；AIS/NGP rotation=0 走原1024×768路径；XF55H rotation=90新路径。
- **验证**：交叉 `-Werror` OK；host `--preview` 23 BMP通过；假platform rotation90 offscreen UI日志/`SHOT saved` OK；rotation0→`DISPLAY: rotation=0 window=1024x768 (legacy direct render)`无ROTATE。XF55H真机(kmsdrm, 新进程 pid13329)原始720×1280→旋正1280×720截图 `xf-emmc-rot2-raw.png`/`xf-emmc-rot2-rot.png`：标题/三选项/备份区/底部提示完整正确、无裁切；用户确认方向。4:3→16:9轻微横向拉伸为全屏方案（未加黑边），观感可接受。系统侧无改动。
- **发布状态**：这是 **v0.3.7 发布后的 tracked 修复，不在 tag v0.3.7 或 Release 资产内**；v0.3.7 tag仍`cf12748…`、六资产未动。是否切 v0.3.8/hotfix 待用户决定；在本条被正式版本收录前，已发 v0.3.7 assets 的 eMMC 工具仍是旧版（XF55H KMS 场景会侧倒）。

## v0.3.7（2026-12-24）— 新刷默认 Sway（连败自动回退 KMS）、TF 空卡初始化/目录帮助、系统内 eMMC 工具、gamma sway、Moonlight 按机型配置与共享栈库

- **系统 v83–v90**：data seed/缺省 `frontend.mode=sway`（新刷不再手工echo）；supervisor快速异常3次（稳定≥60s清零；rc0/200与信号129/130/143不计）持久回退kmsdrm+`frontend-fallback.json`/日志+立即KMS重试（写失败`force_kms`内存回退）；v89 `system=emmc&&needs=kms`特例；XF inputnorm profile；idle去game_pending/resume重置、audio/wifi sleep hook修正、splash充电屏；romcard非z4os不写卡；gamma sway helper。
- **前端/应用**：TF空卡确认后建Z4OS标准目录（有内容不动、失败回滚、marker/README、不用记忆）；目录帮助；硬件键真正modal；`rom_mounted`布尔解析修复；gamma sway helper；其他→eMMC工具入口（真实按A走KMS通过）与GPT扩展卡放宽；eMMC GPL源码迁入tracked `tools/emmc-install/`。
- **launchers/Moonlight**：`tools/launchers/` tracked 16文件（7自有launcher canonical共享`z4os-stack.sh`）；模板去掉width/height，用户配置`/data/moonlight/moonlight.conf`首次迁移/seed后不改，每次按`platform.json screen.w/h`派生`/run/z4os/moonlight.conf`（AIS/NGP 1024×768；XF55H 1280×720，晚补验）；内置Moonlight入口仅跳过旧卡同名项；helper/tests/同步工具。
- **验证/发布**：AIS+NGP实机空卡v87全链路、gamma helper、v90连败回退/重试、Moonlight真实启动正常；用户OSD按键通过；AIS eMMC真实写入从冻结到COPY/回读校验/GPT/INSTALL_SUCCESS/退出恢复全链路通过（发布前发现并修复run.sh冻结日志死锁）；XF55H晚补验完成（v90+UI0.3.7+Moonlight 1280×720真实串流成功）。v0.3.7 UI/legal全部bump；apps最终payload见release notes。前版 v0.3.6 tag/assets保持不动。详见 `docs/release-notes-v0.3.7-short.md`。
### v0.3.7 发布前阻断修复与补充验证（2026-12-24）— eMMC run.sh FIFREEZE 日志死锁、真实写入成功

- **发现**：用户 AIS 真实点「写入系统到 eMMC」后停在 `PHASE=1 冻结源数据`（D状态 `vfs_write→percpu_rwsem_wait`），未进 COPY/eMMC未写。根因：run.sh 本批把 `Z4OS_EMMC_LOG=/data/logs/emmc-install.log`，且工具 stdout/stderr 被 supervisor 导入 `/data/logs/game.log`；工具 `FIFREEZE /data /apps` 后再写这些日志自锁。此前只测菜单/预检/--check（不冻结）未暴露；历史 ROM 卡日志在卡上不被冻结所以旧版未暴露。
- **修复**：tracked+apps同步 `tools/emmc-install/run.sh` 重写为 `RUNDIR=/run/z4os`（tmpfs）：`Z4OS_EMMC_LOG=/run/z4os/emmc-install.log`；启动工具前 `exec >>/run/z4os/emmc-install.console.log 2>&1` 切走stdout/stderr；cleanup（EXIT trap，先 `trap - EXIT INT TERM HUP`防重入，捕获`_rc=$?`）先 unfreeze `/data`+`/apps`→`mount -o remount,rw /boot`→`sync`→**之后**才 mkdir/cp `/data/logs/{emmc-install.log,emmc-install.console.log}`并cat console追加game.log→启动z4os-idle→exit原码；tool_exit先写RUN_LOG。冻结期间不写任何/data；README同步更新到 `1c55297ad65aa014972a97678e194157`/31,208B。最终run.sh `04ab70676c7af9568189b23e550a223a`/3,194B（旧21240685作废）；emmc二进制a0ec6cd9…未动；apps副本一致。
- **验证**：修复后 AIS `run.sh --check` READY；安全 freeze harness（停frontend、假工具冻结/data+/apps后只写/run 2s）rc0无D、boot回rw、解冻后回拷日志正常。用户真实重试 03:11:05→03:22:07：PHASE1顺利→`COPY_DONE bytes=3959422976 elapsed_ms=356448`→`VERIFY_DONE bytes=3959422976 elapsed_ms=64527`整盘一致→PHASE5 GPT通过→`INSTALL_SUCCESS`03:18:45→成功页→用户B返回主菜单/B退出→`tool_exit=0`、supervisor `游戏结束 rc=0（栈=kms）`→mode=sway恢复→`/data/logs/emmc-install.log`192,645B + console129B回拷、game.log追加console+退出rc0→last-game id=emmc rc0 duration_s=662；AIS UI0.3.7 active、osd ppid1、gamma helper 100 88 80、/boot rw、/data可写、D状态空、无emmc残留；eMMC刷新为当前TF（0.3.7/v90）兜底快照。
- **对发布影响**：HOLD期间生成的旧apps草稿（422,013,026B/e921b231…，含旧run.sh）作废并隔离于HOLD-v0.3.7-pre-release；修复后最终apps **421,912,911B/SHA ea0afa878419caae1741d561b7ee79056b164b1a75da9d764bd587d25b7e4695/4006成员**（run.sh04ab7067…、README1c55297a…、UI89bde26e…）。release notes已更新。HOLD解除。
- **发布后补充验证（2026-12-24）**：用户拔TF从新eMMC冷启动成功（`switch_root /dev/mmcblk0p2`，`/boot=p1,/apps=p3,/data=p4`；UI89bde26e/0.3.7 active、About0.3.7、run.sh04ab7067、gamma100 88 80；`/data/moonlight/moonlight.conf`608B随快照保留；eMMC快照不含回拷前的emmc日志，符合README）；随后插TF启动PS2(`栈=sway`)正常。AIS真实ROM卡APPS含Moonlight/Z4OS-EMMC-Install/wiliwili时仅旧Moonlight被skip，旧eMMC工具/wiliwili保留、内置唯一。tag v0.3.7后仅做此文档补记，不改tag/资产。
- **发布后补充验证②（2026-12-24 晚，XF55H 补验完成，三机型闭环）**：系统侧推 v90 rootfs+initramfs `9d52f33d…`；部署最终 UI `89bde26e…`/about `adb0b057…`、gamma helper `100 100 100`（journal wayland helper mode）、软件页 PortMaster+Moonlight内置；emmc-install（a0ec6cd9…+run.sh04ab7067…）。platform `screen w1280 h720 hz60 native720×1280 rotation90`；旧 XF 人工1280×720 conf 634B `c65c22f0…`→`.legacy.bak`原样；`/data/moonlight/moonlight.conf`608B `ffc29a4e…`保留自定义去width/height；`/run/z4os/moonlight.conf`734B `e931485a…` width=1280 height=720、幂等、迁移成功后才删旧conf。用户19:57实机启动串流成功：`启动游戏: app 栈=sway`→`moonlight-config: unchanged /run/z4os/moonlight.conf (1280x720)`→`z4watch: 已启动 .../moonlight (pid 6464)`。三机型 Moonlight 全闭环：AIS 1024×768、NGP45H 1024×768、XF55H 1280×720。tag v0.3.7/资产未动，本补记仅 docs。

## v0.3.6（2026-12-23）— 统一 OSD（常驻 daemon + IPC）+ v0.3.6 UI + 系统 v82（AIS 待机漂移死区、恢复音频修复）

- **统一 OSD**：一个常驻 `z4os-osd` daemon + Unix socket IPC，UI/z4run/z4watch 共用；自动监听音量、手动 `bright N`（自动亮度关联按用户要求暂移除）、即时存/读档 toast；300×58 紧凑卡、字号绝对像素+墨迹居中、flock 单实例、UI 动态回退、调试路径去双显。用户已实机按键确认 OSD（含 z4run 实体 SELECT+L2/R2 存/读档 toast）正常。
- **系统 v82**：`z4os-idle` EV_ABS 死区 `|value|<=100`（hat 轴非0仍算、EV_KEY/REL语义保留）修 AIS 摇杆微漂移导致待机不关屏；新增 `z4os-audio` sleep hook，resume 后重启 PipeWire/WirePlumber/z4os-audio.service 并重放 audio/volume，修挂起恢复后无声。
- **版本/验证**：0.3.6 UI/about/legal/manifest 全 bump；UI 470,488B MD5 `e05139de2adc441f21b7448199a80d8e`（aarch64，三台部署确认关于页显示0.3.6）；apps载荷421,963,606B（含z4os-osd49,896B、z4run186,176B、z4watch18,664B）；v82 clean镜像304,129,950B紧凑（raw sha `090e1f7f…`、boot无wpa.conf）。Docker host 0 warnings/普通+SAN全过；前台三机验证+用户按键实测通过；系统 preflight6/6。`v0.3.5` tag/Release未动。
- 详见 `docs/release-notes-v0.3.6-short.md`；OSD/系统v82逐项明细见下文。

## v0.3.5（2026-12-23）— 全机型 sway + PPSSPP 2.0.2（SDL3/Wayland）+ 系统 v72–v78 + 源码/制品分离发行

- **多机型显示栈**：v74–v78 合入 sway 三机支持（buildroot `sway`、supervisor sway 栈、platform.json 逻辑屏/native/rotation/video_modes、`z4os-sway` 按 DT rotation 设 transform、`z4os-splash` 启动图按 DT rotation 绘制）。XF55H 横屏 1280×720/transform 90；AIS、NGP45H 1024×768/normal，三台 UI 均 wayland/opengles2。
- **系统修复**：AIS/XF55H CPU/GPU OPP 档位对齐；cpu-oc 运行期切档首切修复；idle 配置热加载与游戏/工具不关屏；WiFi MAC 持久化；XF55H rk817 音频 DTB 修复；新版启动图旋转。
- **前端/应用**：PPSSPP 升至 2.0.2（自编 SDL3 3.4.22 Wayland-only + SDL3_ttf 3.2.2，GLES+Vulkan），修复 wayland-egl 加载与文泉驿中文 fallback；KMS 组 7 个 launcher 按 `Z4OS_STACK=sway` 条件用 wayland；Moonlight sway 修复（XF55H配置1280×720、AIS/NGP1024×768）；z4watch 改读 platform.json gamepad，修复 AIS Select+Start 退出；三台实机验证（GBA 59.1–59.6fps/drop0/underrun0、PSP 2.0.2、KMS组、Moonlight 等，详见 release notes）。
- **发行方式**：`main` 改为纯源码跟踪；首次以独立载荷附件 `z4os-apps-v0.3.5.tar.zst` + 紧凑通用镜像 `z4os-20261223-v78.img.zst` 发布；新增 Docker 主机开发入口、复现构建脚本/补丁与仓库迁移说明。v0.3.4 及更早 tag 仍为历史完整快照。
- **已知限制**：AIS/NGP45H Moonlight 软入口尚未实测；NGP45H 本轮无 ROM 卡/插卡游戏待验；AIS 无 PS2 大屏配置；全局 layer-shell 音量/亮度 OSD 未实现；KrKr2 商业加密/DLL 插件、DC 斑鸠 CDI REIOS、Wii 日文字体等已知兼容限制详见 release notes；`v78-xf55h-frontend.img` hybrid 含旧 apps/data，不作为发布资产。
- 详见 `docs/release-notes-v0.3.5-short.md`。

## v0.3.4（2026-12-22）— 多机型 Pocket AIS + XF55H 基础支持 + 大 ROM 卡扫描修复 + 系统侧 v69–v71

- **多机型 Pocket AIS**：z4run/z4os-volkeyd/eMMC 工具/4 个 z4vmouse launcher 改读 platform.json input.*（不再写死 eventN）；eMMC 工具兼容 V67 紧凑 3.77GiB TF GPT；AIS 音频 DTB 修复（rk817 声卡注册、双扬声器 stereo）；AIS 输入归一化 v71（隐藏物理 event/js → SDL 单手柄；17 键+4 轴实机验证）；data seed frontend.cmd/mode；dtbselect/三 LABEL；XF55H DTB/zt9101/wifimod。
- **XF55H 大 ROM 卡扫描**：parse_gamelist 全量+动态 GLent+排序二分；cover_index 目录索引替代 16× FAT access；d_type 免 stat/gamelist 命中零 stat；xml_tag 有界；games 动态（上限 65536，BSS 2.19MB）→ 真 55 卡 19,413 games 冷 3.78s / 热 1.44s，无截断（旧 ~2m47s）。
- **系统侧 2026-12-22 交接包（v69–v71）**：合入 system/（inputnorm、platform.sh joystick、dtbselect、xf55h、zt9101、wifimod、data seed、latediag、audio DTS 源等）；修复 .gitignore `build/` 误吞 `system/build/`，补回全部系统构建脚本。
- **版本/产物**：`z4os-ui` md5 `6b90e6f4eeee677fdd1594865ec1d9d9`（470,200B）；`z4run` `ec2e25d7…`；`z4os-volkeyd` `98584780…`；eMMC 工具 `46e6740d…`；`make test`+SAN 全过。
- **未实现/已知**：XF55H 旋转（竖屏横用，待定 Weston/labwc/SDL KMSDRM 方案）；全局音量 OSD 仅前端/z4run；AIS 虚拟手柄无 FF、WiFi MAC 随机/IP 每次变；PortMaster 无 ROM 卡报错；AIS 单卡槽无 ROM 卡（真游戏内按键待验）。
- 详见 `docs/release-notes-v0.3.4-short.md`。

## v0.3.3（2026-12-20）— 音量键统一 + 显示/UTF-8 修复 + DC/Saturn 修复 + eMMC 工具 + V56 挂载修复

- **新功能：ROM 卡 APPS「eMMC 工具」**（`apps/emmc-install/`，入口 label=eMMC 工具；纯 C + SDL2 KMSDRM；生产 md5 `8551f16a…`）：主界面三选项——写入系统到 EMMC（TF Z4OS 全量克隆 + 整盘回读 + GPT 重建；eMMC ≥3776MiB，大容量按实际 GPT 适配/多余空间不分区；真机写入 331,980ms + 冷启动成功）、备份 EMMC 系统到 ROM 卡（通用整盘 raw 镜像，任意原 EMMC 系统/布局，不解析 GPT；`/media/roms/EMMC-BACKUP/emmc-system.img` + `.info` v2；tmp→回读 SHA-256→元数据→成功才替换旧备份）、还原备份系统（先校验 SHA-256；要求容量==备份；整盘 raw 写回；回读整盘 SHA-256==备份）。保护：TF 身份/GPT 校验、eMMC 未占用 + O_EXCL、AC 三处检查+监控、双确认+按住 A 1.5s、锁、冻结/解冻、父子 PDEATHSIG、失败绝不报成功。实测：备份 PASS（445,824ms，sha `acdb4dd1…`）、还原 PASS（写 338,263ms，`RESTORE_SUCCESS`，独立 sha256 eMMC==备份，GPT 4 分区不变）。限制：单槽/同容量还原/不含 boot0,1/备份大小=eMMC 容量/须 TF 启动。
- **音量键统一**：`z4os-volkeyd`（`frontend/z4os-volkeyd.c`，md5 `a3412256…`）全局唯一读音量键（event2，按住 400ms 后 120ms ±5，写 `/data/config/volume`）；前端/z4run 观察文件弹 OSD；独立模拟器/串流由 daemon 改 PipeWire sink 生效；`z4os-volkeyd.service` 加入 system overlay；真机 50→20。
- **显示/JSON 修复**：`aa_circle()` 走 `gcol()`（软件亮度/伽马回退）；`zu_json_escape()` 严格 UTF-8 + GBK 路径 `utf8_display()`；单测新增。
- **DC/Saturn 退出黑屏**：4 份 run.sh 起 pipewire-pulse 改嵌套 `sh -c` 关闭 fd>2 再 exec；`kill_leftovers` /proc 可读；验证 cage 1.25s 退出 rc=0。
- **系统侧 V56**：fstab 去 `LABEL=BOOT/APPS/DATA` + systemd generator `z4os-follow-root`（按 root 设备生成 boot/apps/data.mount）；TF/eMMC 各挂各盘；交付包 `z4os-system-20261213.tar.gz`（sha256 `f69be0e9…`）；源码同步进仓库（`system/board/z4os/overlay/...` + `system/build/90-selfcheck.sh`）。
- 版本号 `0.3.2 → 0.3.3`（关于页/系统信息/设置页/about/legal/manifest）；`z4os-ui` md5 `4d57d48d9847ba9b1223e2b5480a70c3`（465,616B）、`z4run` `cf24b59f…`、`z4os-volkeyd` `a3412256…`；`make dev` 零警告，`make test` + SAN 全过；发布说明 `docs/release-notes-v0.3.3-short.md`。
- 工具 v3 详细设计/实测/23 预览见 `apps/emmc-install/README.md`、`validation/` 与下方原「未发布」段。

---

## v0.3.2（2026-12-19）— Moonlight 串流 + KRKR2 启动修复 + 兼容宏清零

- **新功能：Moonlight 串流**（`apps/emulators/moonlight/` + 软件页入口 `z4os-app`）：moonlight-embedded 2.7.1（官方源码 + ROCKNIX rkmpp 补丁 + Z4OS 修改：去 avahi/固定 IP、SDL 音频主线程初始化、默认软件 H.264、解码出错 flush+IDR 恢复、音频缓冲 1024 + 120ms 队列上限）；静态 OpenSSL/Opus/curl；1024×768@30 / 2500kbps / FEC / packetsize=1024（弱 2.4G 调优）。提交 `835ea9d` → `36a114a` → `a77a1a1` → `9aa7361`；文档 `Z4OS-Moonlight串流接入.md`。
- **KRKR2 启动链修复**（提交 `75c02ec`）：有 `data.xp3` 时直接传 xp3；补 cp932 gconv（20MB，Debian glibc 2.41 arm64，GCONV_PATH）；`HOME=/data/krkr2` + 字体种子（wqy-zenhei → fonts/NotoSansCJK-Regular.ttc）+ `cd $HOME`。商业加密/补丁脚本（9-nine- 中文补丁）仍 `corrupted execution file`（游戏兼容问题，需 Wine+box64），纯文本 startup.tjs 测试正常。
- **质量**（提交 `4644cd7`）：删除 `z4os.h` 124 个兼容宏 + `prewarm_done`（11935→4905 字节）；39 文件 1503 处改函数内局部状态指针（193 个 `z4s_*`）；移除 5 处 `Z4OS_NO_COMPAT_MACROS`；`z4run_ring` drop 统计按 `frames - i` 计未入队帧并补多帧丢弃单测；顺手消 `library.c` -Wrestrict。`make dev` 零警告；`make test` + SAN 全过。
- 版本号：`0.3.1 → 0.3.2`（关于页/系统信息/设置页）；发布说明 `docs/release-notes-v0.3.2-short.md`。


---

## v0.3.3 内容明细（2026-12-19~20；原「未发布」段）

- **软件调色回退：`aa_circle()` 走 `gcol()`**：入口先 `color = gcol(color)`（与 `setc`/`card_border` 一致），缓存 key 用映射后颜色；`gfx_cache_reset()` 同步清 `circs`。纯软件亮度/伽马回退时圆点（首页分页点、机种色点、HUD 键位点）随全局变暗。
- **JSON 严格 UTF-8**：`zu_json_escape()` 严格校验 UTF-8 序列（拒绝超长/代理区/越界/截断），非法字节 → U+FFFD（`EF BF BD`），合法 UTF-8 原样；`launch.c`/`apps_scan.c` 写 `launch.json` 的 `rom` 字段前用 `utf8_display()` 把 GBK 路径转 UTF-8（可读），`launch.sh` 仍用 `zu_sh_quote()` 的原始字节路径（启动不受影响）。
- 单测 `test_util` 新增 GBK/混合/截断/超长/代理区/越界/合法 4 字节/缓冲边界用例；`make dev` 零警告；`make test` + `SAN=1` 全过。
- 二进制：`z4os-ui` md5 `fbd85b51e5f2439ca692f42c98a9f847`（465640B，版本号仍 0.3.2）；已部署设备 + 仓库 `apps/frontend/z4os-ui` 同步；截图烟测 OK。


### 音量键统一（2026-12-19，v0.3.2 之后）

- **新增 `frontend/z4os-volkeyd.c` → `/apps/frontend/z4os-volkeyd`**：全局音量键**唯一**处理者。读 `/dev/input/event2`（adc-keys，KEY_VOLUMEDOWN/UP=114/115），按住 400ms 后每 120ms ±5（不依赖驱动 EV_REP，忽略 value==2 防双计），调 `z4os-volume set`（PipeWire 默认 sink；mono 时是 `z4os_mono_sink`）并写 `/data/config/volume`。pidfile `/run/z4os/z4os-volkeyd.pid` 单实例。
- **前端 `input.c`**：去掉 vol_fd/按键处理/连发；`vol_read()` 改为只观察 `/data/config/volume`：值变 → 更新 `set_volume` + `settings_save()` + 弹现有 OSD（`vol_osd_until`/`draw_volume_osd`）。`vol_daemon_spawn()` 在前端启动时拉起 daemon；启动时从 `/data/config/volume` 同步 `set_volume`（防旧 settings.json 覆盖）；移除 `volume.txt` 交接。
- **`z4run.c`**：不再读音量键/写 `volume.txt`；`vol_poll()` 改为观察 `/data/config/volume` → 值变弹自带 `vol_XX.png` OSD；`read_settings_volume()` 优先读 `/data/config/volume`。
- **独立模拟器（PPSSPP/Flycast/Ymir/Azahar/PS2…）与 Moonlight 串流**：由 daemon 直接改 PipeWire sink → 音量键生效；它们**不显示 OSD**（app 不配合画不了；全局 OSD 要抢 DRM/Wayland 图层，不可靠）。
- **systemd**：新增 `system/board/z4os/overlay/etc/systemd/system/z4os-volkeyd.service`（下次镜像可系统侧 enable 开机常驻，pidfile 与前端拉起不冲突）；当前镜像 rootfs 只读，由前端 `vol_daemon_spawn` 拉起（实测生效）。
- 验证：`make dev` 零警告；`make test` + SAN 全过；FIFO 模拟：按住音量+ 1.05s → 50→55/60/65/70/75/80，松开停；按住音量- 0.7s → 80→75/70/65，松开稳定；`wpctl`/`/data/config/volume`/settings.json 同步；用户真机按键实测 50→20 生效。二进制：`z4os-ui` `2474d0004ddf78c30ab141823dce0c3c`、`z4run` `cf24b59f15e5c1ad3b024e57634343a0`、`z4os-volkeyd` `a3412256be0308cba691a6d86445f95c`。


### 2026-12-19 22:37 DC/Saturn 退出黑屏修复（pipewire-pulse 继承 cage 管道）

- **现象**：DC（Flycast，wayland/cage）按 SELECT+START 后 Flycast/`z4watch`/`z4os-run-game` 都正常退出（rc=0），但屏幕黑屏；`cage` 残留、supervisor 没打印「游戏结束」，前端没重启。
- **根因**：cage 0.2.0 靠 primary-client 管道 HANGUP 判定「应用树全部退出」。DC 的 `run.sh`（及 Saturn 的 `saturn-ymir/run.sh`）在 cage 应用树里 `nohup /usr/bin/pipewire-pulse &` 起常驻 Pulse 兼容层；它继承了 cage 的管道写端，游戏退出后 daemon 仍活着 → cage 永远收不到 HANGUP。现场验证：kill `pipewire-pulse` 后 cage 立刻退出、supervisor 打出「游戏结束 rc=0」并重启前端。
- **修复**：`dc-flycast/run.sh`、`saturn-ymir/run.sh`（+ `system/device/launchers/run_flycast.sh`/`run_ymir.sh` 副本）起 `pipewire-pulse` 时改用**嵌套 `sh -c`**，先 `exec N>&-` 关闭所有 fd>2（只留 0/1/2 并重定向）再 `exec nohup pipewire-pulse` → 彻底脱离应用树 fd；socket `/run/z4os/pulse/native` 仍复用，daemon 仍常驻。
  - 坑：不能在被 sh 读着的当前脚本子 shell 里关 fd（会把脚本 fd 一起关掉，后面的 export/exec 不执行 → pulse 起不来）。
  - 顺手：`kill_leftovers` 加 `[ -r /proc/$p/cmdline ] || continue`，消掉退出时 `/proc/.../cmdline: no such file` 噪音。
- **验证**：真机同款 cage 命令启动 DC「鸦-Karous」；`pipewire-pulse` 存活且 fd 无 cage 管道；结束游戏后 **cage 1.25s 退出、rc=0**，无残留 cage；`pipewire-pulse` 仍存活、socket 在；重启前端 `active`；`sh -n` 通过；game.log 干净。MD5：`dc-flycast/run.sh a84ce7c017da5eb35300ebce3c8ce6bc`、`saturn-ymir/run.sh 15271fe0a87aff414873f79a2b9c05f6`。
- 备注：这是「cage 应用树里有常驻 daemon」这一类问题的首个实例；根治应让 supervisor 在 `z4os-run-game` 退出后收尾 cage（当前 rootfs 只读，属系统侧后续项）。


### 2026-12-19 23:00 新增 ROM 卡 APPS 工具：写入 eMMC（TF→eMMC 全量克隆，纯 C + KMSDRM UI）

- 位置：ROM 卡 `APPS/Z4OS-EMMC-Install/`（`config.json`/`icon.jpg`/`run.sh`/`z4os-emmc-install`/`README.md`/`emmc-install.log`）；**删掉整个文件夹即可移除**，不改系统、不装服务。
- 源码：`apps/emmc-install/src/{z4os_emmc_install.c,emmc_gpt.c,emmc_gpt.h,emmc_gpt_test.c}`；`build.sh`；`validation/`。
- 功能：把当前 TF 系统卡 `/dev/mmcblk1`（4 分区 boot/system/apps/data，含 apps/data）完整克隆到内置 eMMC `/dev/mmcblk0`（7,733,248 扇区 = 3776MiB，覆盖原 ROCKNIX 兜底），整盘回读校验并重建 eMMC 尺寸 GPT；写完可关机拔 TF 从 eMMC 启动。参考 `rf45-emmc-full-install-20261117`（RF45/EmuELEC 同类工具），按 Z4OS 布局重写、无 Python。
- 保护：源必须是当前 TF 标准 Z4OS 布局（已从 eMMC 启动则拒绝）；目标 eMMC 精确 7,733,248 扇区/boot0/非只读/未挂载/无 swap/无 holder/无进程打开 + `O_RDWR|O_EXCL`；源 GPT 主/备 CRC+entries 逐字节一致+恰好 4 分区校验；AC/USB 外部电源三处检查（预检每 300ms 刷新、上膛后、子进程写前）+ 写入中持续监控告警；双确认 + 按住 A 1.5s；`/tmp/z4os-emmc-install.lock` 单实例/死锁恢复；`sync`+`FIFREEZE` /data、/apps + `/boot` remount ro；父 UI + 子安装进程（`PR_SET_PDEATHSIG`），任何退出/信号/父死都 thaw + remount rw（run.sh trap 兜底）；`fsync`+`BLKFLSBUF` 后整盘 3,959,422,976 字节逐字节回读比对（报偏移/扇区）；GPT 重建保留 entries/GUID/磁盘 GUID/MBR 引导区与磁盘签名，只改 target 尺寸字段，再回读校验 MBR/双 GPT/CRC；全部通过才显示成功。
- 验证（未写 eMMC）：GPT host 测试 `GPT_TEST_PASS` + `sgdisk -v` No problems found（含篡改负例）；真机保护原语（O_EXCL/BLKGETSIZE64/BLKROGET/BLKFLSBUF/FIFREEZE/FITHAW/boot remount）全过；`--check` READY（AC 30% Charging）；真实 KMS 冒烟 + `kms-preflight-live.png`；10 张状态预览；initramfs `/init` 找根含 `mmcblk0p2`、boot 候选含 `mmcblk0p1` → eMMC 克隆可独立启动。
- **真实写 eMMC 尚未执行**（会覆盖 ROCKNIX 兜底；等用户确认/实操）。当前设备 AC 已接、预检 READY。
- 二进制：`apps/emmc-install/z4os-emmc-install` md5 `542be8732fbadb29d858e056f4cda5bd`（设备 ROM 卡同）。


### 2026-12-19 23:07 写入 eMMC 工具泛化：eMMC 容量放宽 + 覆盖提示去 ROCKNIX 化（反馈调整）

- **容量检测放宽**：不再要求 eMMC 恰好 7,733,248 扇区（3776MiB）；改为 **≥ Z4OS 标准布局范围（7,733,248 扇区）即可**。更大 eMMC（8G/16G/32G/64G…）也支持：
  - 分区**大小保持现状**（boot 128MiB / system 1152MiB / apps 1792MiB / data 691MiB），**不扩容、不调整**；
  - 克隆/整盘回读仍为固定 3,959,422,976 字节（标准布局范围）；多余 eMMC 空间**不分区、不动**；
  - GPT 的备份表/尺寸字段按**实际 eMMC 容量**重建到实际盘尾（否则 GPT 不合法）；MBR size/last_usable 同步实际容量；entries/GUID 不变；
  - 源 TF 也只需 ≥ 布局范围，不再要求"源比目标大"（目标比源大也允许）；过小目标（如 7,000,000 扇区）仍拒绝并明确提示最小 3776MiB；>2TiB 拒绝。
- **提示去 ROCKNIX 化**：预检警告改为「eMMC 内现有系统与全部数据将被替换，无法恢复。」；成功页/失败提示同步改为通用措辞（不再假设兜底系统是 ROCKNIX）。README/validation 文档同步。
- UI 动态显示实际 eMMC 容量（如 `内置 eMMC /dev/mmcblk0 · 59.48 GiB`、`124735488 扇区 · 59.48 GiB（≥ 最小 3776 MiB，GPT 按实际容量适配）`）；新增 `01b-preflight-ok-large-emmc` 预览。
- 验证：host GPT 测试新增 **59.5GiB 目标（比源 TF 大）** → 重建/回读/负例 PASS、`sgdisk -v` 无问题、4 分区不变、55.8GiB 空闲；过小目标 7,000,000 扇区正确拒绝；当前机 `--check` READY（7733248 扇区、AC 35% Charging）；新二进制 KMS 冒烟 rc=0、前端恢复 active。二进制 md5 `beea18ee3c8f757e285642d93130eac0`（ROM 卡 + 仓库）。


### 2026-12-19 23:25 写入 eMMC 工具真机验收成功（TF→eMMC 全量克隆 + 冷启动）

- 实机操作：从 TF 启动 → ROM 卡 APPS「写入 eMMC」→ 确认 + 按住 A → 写入/校验 → A 关机 → 拔 TF 系统卡 → 开机。
- 日志（`apps/emmc-install/validation/acceptance-emmc-install.log`）：23:16:59 `INSTALL_CHILD` → 23:22:31 `COPY_DONE`（331,980 ms，3,959,422,976 字节）→ 23:24:12 `VERIFY_DONE`（72,827 ms，整盘回读一致）→ `INSTALL_SUCCESS`（eMMC GPT 回读校验通过）→ 23:24:16 关机。
- 冷启动成功：`/boot/z4os-boot.log`：`boot=/dev/mmcblk0p1 → 挂载 /dev/mmcblk0p2 → switch_root -> /dev/mmcblk0p2`；`/`=`mmcblk0p2`、/boot=p1、/apps=p3、/data=p4；TF 系统卡已拔，ROM 卡 `mmcblk2p1`；前端 active、volkeyd 在。
- eMMC GPT：4 分区（boot 24576..286719 / system 286720..2646015 / apps 2646016..6316031 / data 6316032..7733214）与源一致，磁盘 GUID `6363bc3d-f89c-4b1c-8d95-aed95f2916be` 保留，标签/UUID 保留。
- 安全复核：从 eMMC 启动时运行工具 `--check` → 正确拒绝「当前系统是从内置 eMMC 启动的…」，`check_rc=1`；确认不会 eMMC→eMMC 误刷。
- 日志位置：完整安装日志在 ROM 卡 `APPS/Z4OS-EMMC-Install/emmc-install.log`；本次验收后已复制到 eMMC `/data/logs/emmc-install.log`（A 关机流程不会自动把本次日志带进克隆后的 eMMC `/data`，README 已说明）。
- 验收证据：`apps/emmc-install/validation/{acceptance-emmc-install.log,acceptance-summary.txt,check-from-emmc.txt}`。


### 2026-12-19 23:30 eMMC 定位明确：TF 为日常系统，eMMC 仅作兜底快照（用户确认）

- **以后所有修改仍在 TF 系统卡上进行；eMMC 不再作为开发/更新目标，只作兜底快照**。当前 eMMC（2026-12-19 23:24 验收成功的 TF 快照）能启动即已满足兜底需求。
- 日常从 TF 启动（插着 TF 自动优先 TF）；只有验收/兜底才拔 TF 从 eMMC 启动。**TF 后续修改不会自动同步 eMMC**；需要刷新兜底时插 TF 启动再跑一次 APPS「写入 eMMC」。
- 工具成功页/README 同步此定位（成功页：eMMC 已写入并校验，可作为 TF 系统的兜底快照；日常仍在 TF 启动和修改；TF 后续修改不会自动同步 eMMC，改完可再次运行本工具刷新兜底）。
- 新二进制 md5 `4d058d1dc8a6c006214b7072f8434001` + README md5 `b526e986…` 已更新到 ROM 卡 `APPS/Z4OS-EMMC-Install/`；成功页预览 `validation/10-success.png` 更新；**eMMC 未再写入**（仍为 23:24 快照）。


### 2026-12-20 00:31 eMMC 工具 v3：主界面三选项 + 备份原 EMMC 系统到 ROM 卡 + 还原备份（通用整盘镜像）

- **主界面 3 选项**：写入系统到 EMMC / 备份 EMMC 系统到 ROM 卡 / 还原备份系统；十字键选择、A 进入、B 返回；APPS 入口 label 改为「eMMC 工具」。
- **备份（②）**：通用整盘镜像（任意原 EMMC 系统/分区布局，不解析/不要求 GPT）：TF 启动且 eMMC 离线 → 读 `/dev/mmcblk0` 全部容量（本机 3,959,422,976B）→ 写 ROM 卡 `/media/roms/EMMC-BACKUP/emmc-system.img`（+ `.info` v2：bytes/emmc_sectors/sha256/created）→ 回读 SHA-256 → 元数据 → 才替换旧备份（失败保留旧备份、清理 tmp）；ROM 空间/AC/锁/确认/按住 A 1.5s 保护；单备份槽。
- **还原（③）**：先校验备份元数据/大小/SHA-256（不通过绝不写）→ 要求 eMMC 容量扇区==备份 → `O_RDWR|O_EXCL` → 整盘 raw 写回（不重建 GPT）→ `fsync`+`BLKFLSBUF` → 回读整盘 SHA-256 == 备份 → 成功；失败提示勿从 eMMC 启动、保持 TF 可重试。
- **SHA-256**：新增 `emmc_sha256.c/h`（host 测试 OK）；新增备份/还原子进程、元数据、通用预检、主菜单/确认/运行/结果界面、D-pad 输入、预览 23 张。
- **实测**（`-DEMC_AUTO_TEST` 测试构建，生产二进制不含钩子）：备份 PASS 00:05:26–00:14:55（COPY_DONE 445,824ms；BACKUP_SUCCESS；sha `acdb4dd1…`）；还原 PASS 00:18:41–00:28:06（备份 SHA 校验 104s；写 eMMC 338,263ms；RESTORE_SUCCESS；独立 `sha256sum /dev/mmcblk0`==备份 SHA；GPT 4 分区不变；UI exit 0；前端恢复 active）。
- **限制**：还原要求 eMMC 容量与备份完全一致；单备份槽；镜像不含 `mmcblk0boot0/1` 硬件分区；备份大小=eMMC 实际容量，大 eMMC 需 ROM 卡空间足够；备份/还原须从 TF 启动（eMMC 离线）。
- 生产二进制 md5 `1c59ca0156318974ca1aca26fe4eaf68`、README `d5133763…`、config label=eMMC 工具，均已部署 ROM 卡；证据 `apps/emmc-install/validation/`。


### 2026-12-20 00:38 eMMC 工具主菜单文案简化（用户反馈）

- 主菜单去掉标题下说明「TF 系统卡为日常系统，eMMC 作为兜底快照」（有些用户就是想刷到 eMMC 用，不预设"只是兜底"）。
- ①「写入系统到 EMMC」描述去掉「，作为兜底快照」→「把当前 TF 系统写入 eMMC（全量写入 + 整盘校验）」。
- 底部 B 按钮「返回前端」→「退出」，与 A「进入」呼应；提示行同步；右上角统一「Z4OS · eMMC 工具」。
- 新二进制 md5 `8551f16a03770f3d7d710024a96609ab`，部署 ROM 卡；23 张预览更新（`validation/00-menu.png` 等）。


### 2026-12-20 00:40 收工记录：eMMC 工具三功能验收完成 + V56 同步 + 最终状态

- **eMMC 工具 v3 验收完成**：主界面三选项（写入 / 备份原 EMMC 系统 / 还原备份）；备份 PASS（00:05:26–00:14:55，COPY 445,824ms，sha `acdb4dd1…`）、还原 PASS（00:18:41–00:28:06，写 338,263ms，`RESTORE_SUCCESS`，独立 `sha256sum /dev/mmcblk0`==备份，GPT 4 分区不变，前端恢复）；主菜单简化（commit `819a5ed`，生产二进制 md5 `8551f16a…`、README `065bd8df…`、config label `eMMC 工具`）。
- **系统侧 V56 同步**：交付包 `z4os-system-20261213.tar.gz`（23:47，2,500,792B，sha256 `f69be0e9ce8ffba9f2a1de9…`）含 fstab 去 `LABEL=BOOT/Z4OS-APPS/Z4OS-DATA` + systemd generator `z4os-follow-root`；设备 TF 根 v56（raw p2 md5 `4658d56a…`），TF 启动 `/`=mmcblk1p2、/boot=p1、/apps=p3、/data=p4；eMMC 仍 v55 快照（p2 md5 `31497873…`，整盘 SHA `acdb4dd1…` == ROM 卡备份）。
- **当前**：ROM 卡 `APPS/Z4OS-EMMC-Install/` 工具 md5 `8551f16a…`；备份 `/media/roms/EMMC-BACKUP/emmc-system.img` 3,959,422,976B（00:14:54）+ `.info`；frontend active；工作区文档/改动日志/工作日记/待办已补全；快照 `20261220_eMMC工具v3_收工归档`。
- **约定**：以后修改继续在 TF；eMMC 只作兜底快照，不自动同步；需要刷新兜底时插 TF 启动再跑「写入 eMMC」。备份/还原为通用整盘 raw（任意原 EMMC 系统；还原要求同容量；单槽；不含 boot0/boot1；须 TF 启动）。
- **未尽**：v0.3.3 未发版（等用户）；还原后未重复拔 TF 冷启动（SHA 一致，冷启动已 12-19 23:24 验证）。


## v0.3.4 内容明细（2026-12-22；原「未发布」段）

- **系统侧 V67**（v64 起）：`z4os-inputnorm.service` 按 DT model 把 Pocket AIS 的 `rk3562-joystick` 归一化成规范虚拟手柄 `retrogame_joypad`（与 NGP45H 同键码/17 键/id/轴；AIS 上 event3）+ `z4os-keys`（KEY_ESC 返回键，event4）；ABS_Z/RZ→BTN_TL2/TR2（60%/40% 迟滞）；704→KEY_ESC；NGP45H 不匹配 profile → idle。`z4os-platform.sh` 已加 `joystick` 匹配；AIS `platform.json`：gamepad=event3、power=event0、volume=event1。**`z4os-ui` 无需改代码**（返回键经 SDL SDLK_ESCAPE→go_back；L2/R2 归一化为 312/313；路径读 platform.json）。
- **前端侧适配**（按 `Z4OS-给前端-Pocket AIS与多机型-20261222.md` / 平台接口约定 §25 "直读 evdev 的工具也用 platform.json 路径，不要写死 eventN"）：
  - `z4run`：手柄路径改为读 `/run/z4os/platform.json input.gamepad`（fallback event3）→ md5 `ec2e25d7…`（185,584B）
  - `z4os-volkeyd`：优先读 `input.volume`（等待 platform.json 最多 15s；fallback argv/event2）；`z4os-volkeyd.service` 去掉写死的 `/dev/input/event2` → md5 `98584780…`（18,576B）
  - `run_azahar.sh`/`run_ymir.sh`/`apps/emulators/{3ds,saturn-ymir}/run.sh`：`z4vmouse -d` 改为 platform.json gamepad（fallback event3）
  - eMMC 工具：输入路径读 platform.json `input.gamepad`；**新增 V67 紧凑 TF GPT 兼容**（源 GPT 整卡布局失败时按 3.77GiB 布局校验：backup_lba=7,733,247/last_usable=7,733,214）→ md5 `46e6740d…`（116,136B）
- 验证：V67 NGP45H 实机 `--check` 识别 compact GPT（源/分区/目标全过；AC 未接→NEED_POWER）；host 紧凑 GPT→3.77GiB/59.5GiB 目标 `GPT_TEST_PASS` + sgdisk 无问题；`make test` + SAN 全过；volkeyd `dev=/dev/input/event2 (platform.json=yes)`；launcher `Z4PAD=[/dev/input/event3]`。设备已部署（z4run `ec2e25d7…`、volkeyd `98584780…`、eMMC 工具 `46e6740d…`）。
- 未做/注意：仓库 `system/` 仍是 V56（V67 的 inputnorm/platform.sh/wifi/dtbselect 等系统侧改动未同步进本仓库；待系统侧同步）；AIS 真机尚未实测本侧（当前只有 NGP45H V67）；SDL 同时枚举物理 grabbed + 虚拟手柄需 AIS 实测；AIS 虚拟手柄无 FF（震动缺失，已知缺口）。**未发版**（待后续 v0.3.4 / 系统侧一起）。


### 2026-12-22 03:28）— XF55H 大 ROM 卡扫描修复（FAT32 / 19k games）

- **现象**：55 的 EEROMS vfat(FAT32) 卡启动扫描 ~2m47s、FC 看似没扫完；`MAX_GAMES=16384` 时截断。
- **根因**：`parse_gamelist` 256 条/1MB 上限；`add_game_ex` 每游戏 16 次 FAT `access()`；`GLent[256]`；`xml_tag` 对缺失 `<image>` 无界 `strstr`（O(N²)）；`scan_sys_dir`+`add_game_ex` 双 `stat`；`MAX_GAMES` 太小；`cover_index` 空索引缓存 bug。
- **修复**：
  - `parse_gamelist` 全量读（64MB 上限）+ 动态 `GLent`（realloc；32768/系统）+ `qsort`/二分匹配
  - 新增 `cover_index.[ch]`：封面目录一次性 `readdir` 索引（media>images>covers>根；png>jpg；32 目录 LRU；空索引也缓存）；`add_game_ex`/`add_disc_dir`/`cover_find` 全走索引
  - `scan_sys_dir` 用 `d_type` 免 stat；新增 `add_game_scan`：gamelist 命中的 ROM 零 stat，未命中的才 stat 一次做 4KB 空占位过滤
  - `xml_tag` 改 `bounded_strstr`（限定当前 `</game>` 范围）
  - `games` 改动态 `realloc`（`library_games_ensure`，初始 16384，绝对上限 **MAX_GAMES=65536**；BSS 12.9MB→2.19MB）；ports/扫描写入前 ensure；更新 `test_state_defaults`
  - 新单测 `tests/unit/test_cover_index.c`
- **验证**：真 55 卡（NGP45H）：**19,413 games**，冷扫 **3,777ms**（gamelist 310ms/目录 3162ms），热扫 1,442ms，无截断；FC 4177 全扫到（SFC 4732/MD 3815/GBC 2122/街机 2120/GBA 2019/…）。合成 FAT32 3404 ROM+4500 条 1.27MB gamelist：旧版 >25s 未完成 → 最终 377–534ms；无 image 场景 115ms。`make test` + SAN 全过。
- **产物**：`apps/frontend/z4os-ui` md5 `79f175d64fc814e23a92781806cd59bc`（470,200B）；已部署 NGP45H(.156) & AIS(.143)（旧版 `.bak.0322`/.bak.0325`）。未发版。
- 详见 `其他工作区/Z4OS-XF55H-ROM扫描修复-20261222.md`。


### 2026-12-22 04:35）— 系统侧 2026-12-22 交接包合入（v69–v71）+ 修复 system/build 未入库

- 来源：`Z4OS-给前端-系统侧已就绪-2026-12-13.md` 末尾 04:20 新交接包 `z4os-system-20261222.tar.gz`（2,546,176B / 379 条目，sha256 `48b98522f70ca29392d119bced2caada6e0494ff516822d9c3427ee829288e73`；preflight 6/6 全过）。
- 合入内容（v69–v71）：
  - `system/board/z4os/src/z4os-inputnorm.c` + `.service`（AIS 输入归一化；v71 grab 后 unlink 物理 event/js、退出/重启 mknod 恢复；与系统侧 WSL 源 md5 `959be6e9…` 一致）；`z4os-platform.sh` 加 joystick 匹配（md5 `7a9df436…`）；`z4os-frontend.service` After/Wants inputnorm
  - `z4os-dtbselect` + `dtbselect.ps1`；extlinux 三 LABEL（ngp45h / pocket-ais / xf55h）
  - XF55H 支持：`10-z4os-zt9101.link`、`z4os-wifimod.sh`（按机型 USB/SDIO/zt9101）、wifi sleep hook 改 `nowait`
  - `z4os-latediag`、`30-image.sh` data seed（frontend.cmd/frontend.mode）、`61-rootfs-inject.sh`、`88/89` 构建脚本、`env.sh` 等
  - AIS 音频 DTS 修复已在系统侧源树（v69 起），本仓库 system/ 仅含板级脚本/文档（内核源在 sources.lock 固定）；无 99-z4os-inputnorm.rules（v71 已撤）
- **修复 `.gitignore`**：根 `build/` 规则把 `system/build/` 整个吞了（旧仓库一直没有跟踪系统构建脚本，含 30-image/61/88/89 等；系统侧 preflight 也没发现）。加 `!system/build/` + `!system/build/**` → 包内文件 0 个被忽略；本次一并补入 `system/build/` 全部脚本（共 59 文件变更/新增，+4063/-13）。
- 未改 frontend/；README/THIRD-PARTY/CONTRIBUTING/LICENSE/.github 与仓库一致（无 diff）。**未发版**（v0.3.3 tag 仍 `d2618f5`）。


### v0.3.5 内容明细（2026-12-22 04:50）— z4os-idle 配置热加载 + 游戏/工具运行时不关屏

- **现象**：AIS 设置待机 30 分钟（`/data/config/idle_screen=1800`）后仍 5 分钟关背光；eMMC 写盘中途黑屏（写入其实正常）。
- **根因**：`system/tools/z4os-idle.c` 只在 main 启动时读一次 `idle_screen/idle_suspend/suspend_on_ac`（AIS 开机时是旧 300/600，改设置未重启 idle）；且关背光分支未判断"游戏/工具运行时前端不在跑"，5 分钟无输入直接关屏（`game_pending` 只保护 suspend）。
- **修复**：`z4os-idle.c` 每 2s 热加载三项配置（变更写日志；已关屏时改长/改禁用会立即恢复背光）；关屏前 `!frontend_running() || game_pending()` 则重新计时不关屏；`apps/emmc-install/run.sh` 运行工具前 `systemctl stop z4os-idle`、cleanup 里 `start`（老镜像也避免写盘黑屏）。
- host 编译通过（既有 warning 未动）、`sh -n` 通过；**需系统侧 rebuild rootfs/镜像后生效**；当前 v0.3.4 镜像未含。临时 workaround：改待机后 `systemctl restart z4os-idle`。


### v0.3.5 内容明细（2026-12-23）— 系统侧 v72 交接包合入（AIS/XF55H OPP 修正 + cpu-oc do_mode toggle）

- **来源与验包**：`z4os-system-20261223.tar.gz`，2,545,116 B / 379 条目（288 个常规文件），SHA-256 `72721dadfcfcc8e6c1461f4be5c8775325d5add968b60447bff341845961c444`，与本交接值及旁置 `.sha256` 一致。归档无链接/特殊文件、无绝对或 `..` 路径，不含 `frontend/`、`apps/`。
- **合入范围**：在 `6b68eba`（含 v0.3.4 文档勘误）上解包；与合入前逐文件比较，287 个文件相同，唯一差异为 `system/board/z4os/scripts/z4os-cpu-oc.sh`（+4/−2）。`do_mode stock/oc` 两处由单步 `set_max` 改为 `set_high_toggle`（1800→2016 两步），修运行期切档首切掉频；`set_high_toggle` 标记由 3 处增至 6 处。新脚本 MD5 `d4c5dd57e67100fa404af0b433bb0cd9`。
- **仓库预检**：`preflight.sh` 6/6 全过；`bash -n z4os-cpu-oc.sh` 通过；包内 `.gitignore` 与仓库一致，`!system/build/`、`!system/build/**` 例外仍在，`system/build/30-image.sh` 未被忽略，44 个构建脚本仍被跟踪；无未跟踪/被忽略新文件，无 frontend/apps 改动。
- **v72 镜像与基线（系统侧产物，独立复核哈希）**：`z4os-20261223-v72.img` 3,959,422,976 B / SHA-256 `97036d63601608e9840a203681e5d08a543def4008c113d5f24a88a99fe5132f`；`rootfs.squashfs` 313,368,576 B / MD5 `10953e08b4096f8d61569393f363be80`（含已提交的 `9197d58` idle 修复及本次 cpu-oc 修正）；DTB MD5：pocket-ais `f13bb973e2b222bc7d675f4058835d33`、xf55h `3d02d8d14bbf4d498a2263ea069b92af`、ngp45h `805ea542e4aa3edec8c37e1a499825ff`。`docs/镜像基线说明.md`、`docs/平台接口约定.md` §25 已由系统侧更新。
- **状态**：仅合入系统交接包并记录；前端二进制/镜像未由仓库会话改动；尚未发下一版 tag/Release（等用户确认）。


### v0.3.5 内容明细（2026-12-23）— 仓库治理：main 切换为纯源码，设备载荷改走发行制品

- `.gitattributes` 修正 GitHub 语言统计：`apps/**`、`frontend/vendor/**` = vendored；`frontend/src/*_table.c` = generated。`.gitignore` 忽略 `__pycache__/`、`*.py[cod]`，从索引移除 412 个可再生缓存，保留 1,396 个无源码运行时/有意字节码。
- 新增 `docker/dev/` 主机开发容器，`./docker/dev/run.sh` 实测构建 0 warnings、普通与 ASan/UBSan 单测全过；README/CONTRIBUTING 修正过时的 MAX_GAMES、扫描时间与模块数描述，并补快速入口。
- `main` 不再跟踪 `apps/`：设备 `/apps` 载荷（第三方模拟器/核心/运行库/资源）改由带 SHA-256/manifest 的 Release 制品交付；维护者共享工作树保留 ignored 的 `apps/` 供前端继续构建、部署和打包。历史 tag `v0.3.0`–`v0.3.4` 暂保留旧完整树，v0.3.4 tag/资产未动。
- 新增 `tools/release/pack-apps.sh`（按 `tools/release/apps-payload.txt` 4,010 路径白名单打包）、`pack-image.sh`（zstd + 回读 SHA-256）与 `docs/repository-migration.md`。
- 实测：v72 raw 逻辑 3,959,422,976B（含空白块）→ `img.zst` 297,496,397B（283.7MiB，7.5%），回读 SHA-256 与 raw `97036d63…132f` 相等；apps 归档 430,623,111B。`main` 主历史体积清理/旧 tag 迁移留待专门维护窗口，当前正常 clone 仍包含旧对象。未发新版本。


### v0.3.5 内容明细（2026-12-23）— 系统侧 v73 交接包合入（AIS WiFi MAC 固定）

- **来源与验包**：`z4os-system-20261223-v73.tar.gz`，2,547,687 B / 379 条目（288 个常规文件），SHA-256 `50382127a54f8c1f6e1865d89ced064f894eff9f24464899c32e8de3b5d453c4`，与系统侧交接及旁置 `.sha256` 一致；无链接/特殊文件、无绝对或 `..` 路径，不含 frontend/apps/docker/tools。
- **合入范围**：在当前 `8f45601` 上隔离逐文件比较，287 个文件一致，唯一差异 `system/board/z4os/scripts/z4os-wifi.sh`（+22 行，4,137→5,242B；MD5 `c2d6ba0d01725386782fec58e6b49842`）。在 wpa 前新增 `/data/config/wifi_mac`：首次保存当前 MAC，后续用 `ip link set wlan0 address` 恢复；若网卡 up 导致 busy 则 down→设 MAC→up。解决 AIS aic8800 MAC 每次开机随机、IP 变化。
- **仓库验证**：`preflight.sh` 6/6；`bash -n z4os-wifi.sh` 通过；`.gitignore` 与仓库一致（`/apps/` 忽略、`system/build` 例外保留、44 个构建脚本仍跟踪）；无未跟踪非忽略文件；仅预期脚本+changelog，不改前端二进制/版本号/tag。
- **v73 镜像/rootfs 独立复核**：v73 raw 镜像 3,959,422,976B / SHA-256 `a00f5dfccf821d20fc4d43b832d383a8170b6d471924d227983dab0d6c173f70`，与旁置 sha 一致；rootfs 313,368,576B / MD5 `03996a2d706fc0d74d7191b9a0b24f56`；DTB 仍 pocket-ais `f13bb973…` / xf55h `3d02d8d1…` / ngp45h `805ea542…`。系统侧报告 AIS 重启后固定 MAC 生效、IP 稳定；TF/eMMC p2 均 v73 rootfs。具体设备硬件地址、IP 与构建机绝对路径不入库。
- **状态**：尚未发下一版 tag/Release（等用户确认）；仓库治理后的新制品流程仍适用，未上传任何新附件。


### v0.3.5 内容明细（2026-12-23）— fix(z4watch)：动态读 platform.json gamepad，修复多机型 Select+Start 退出

- **根因**：旧设备二进制 `apps/frontend/z4watch` 写死 `/dev/input/event3`；AIS 的 gamepad 是 `event5`（event3 为音量键），导致走 z4watch 的独立模拟器收不到 SELECT(314)+START(315)；NGP45H gamepad=event3 不受影响。
- **源码**：新增 tracked `frontend/z4watch.c`（从本地备份恢复并修改）；`frontend/Makefile` 的 `all` 加入 `z4watch`，新增 `z4watch` host 目标与 `dev-z4watch`（`-Werror`）。读 `/run/z4os/platform.json input.gamepad`，`Z4WATCH_DEVICE`/`Z4WATCH_PLATFORM_JSON` 可覆盖调试，失败回退 event3；314+315 → SIGTERM 子进程，3s 后 SIGKILL，并透传退出码。
- **验证**：Docker host 干净重编译 `z4watch` 且 **0 warnings**，`make test` 与 `make test SAN=1` 全过；前端侧 host 合成 `input_event` 314 down+315 down 触发退出、平台路径解析选 event5、缺失回退 event3；AIS 部署后 `/proc/pid/fd` 确认监听 event5，合成事件验证 SIGTERM、frontend active 无残留；用户已实测确认实体 Select+Start 退出恢复（GBA 等走 z4run 的路径本来就正常，未受影响）。NGP45H 当前离线未部署新 z4watch，旧 event3 版本本来可退，新二进制兼容待上线补部署。
- **apps 产物（ignored，独立制品）**：`apps/frontend/z4watch` 新二进制 MD5 `e199b5abe71319f9bc9d918ca0d1cd02`（14,168B；旧 `a2adf1bf…` 备份 `.bak.0135`）；随下一次 `pack-apps` 发行制品携带，不提交进 Git。未发版。


### v0.3.5 内容明细（2026-12-23）— PPSSPP 2.0.2（SDL3/Wayland）可复现构建 + sway 全量设备载荷

- **源码**：新增 `frontend/build-ppsspp2-gles.sh`（默认输出/工具链路径使用 `$HOME`，支持参数覆盖）：固定 SDL3 `release-3.4.22` Wayland-only、SDL3_ttf `release-3.2.2`、PPSSPP `v2.0.2`（GLES+Vulkan/no-X11）；内嵌 SDL3 wayland-egl 动态库名修复（用真 `libwayland-egl.so.1` 而非 sysroot 中指向 libmali 的软链）与 TextDrawerSDL 文泉驿 fallback/去 weight-slant 过滤修复。新增参考补丁 `frontend/patches/ppsspp2-sdl3-wayland-egl.patch`、`frontend/patches/ppsspp2-wqy-font.patch`，与缓存上游源码实际差异一致；构建产物 `PPSSPPSDL.v2.0.2.gles` MD5 `91510f55e68d064be2e7041b7560a3c1`（23,118,096B）。
- **sway 适配**：KMS 组 7 个 launcher（`apps/emulators/{ons/run.sh,ons.sh,krkr2/run.sh,nds2/run.sh,moonlight/run.sh,moonlight/z4os-app/run.sh,renpy/run.sh}`，apps 载荷内）在 `Z4OS_STACK=sway` 时使用 `SDL_VIDEODRIVER=wayland`，否则维持 kmsdrm；renpy 保留 `Z4OS_RENPY_VIDEO` 调试覆盖。PPSSPP `run.sh` 切至 `/apps/libs/sdl3/lib` 与 SDL3 wayland/alsa 环境。旧 1.20.4/SDL2 备份与 `.bak.kms-sway`、`z4watch.bak*` 不入载荷。
- **白名单**：`tools/release/apps-payload.txt` 4,010→4,003 项（移除 21 个已不存在的旧 PPSSPP assets；新增 14 = 7 个 2.0.2 assets + 7 个 SDL3 库/软链条目）；排序、无重复、无缺失。载荷关键 MD5：`ppsspp-gles=91510f55…`（23,118,096B）、`psp/run.sh=a66b2d20…`、`libSDL3.so.0.4.22=3a6935e4…`、`libSDL3_ttf.so.0.2.2=04ffdbd5…`、`libwayland-egl.so.1=f1b55319…`（真库8,128B）。本地 `moonlight.conf` 为 1024×768（AIS/NGP45H）；XF55H 设备按机型单独调 1280×720，不将此全局值覆盖到其它机型。
- **验证**：`bash -n`/`check-private --strict`/diff check通过；候选制品由工具验证过哈希/成员/无备份泄漏，提交后以新 HEAD 重打正式命名的本地候选（见队列回执）。前端报告三台设备（XF55H/AIS/NGP45H）均已部署 sway 全套并完成/确认 GBA、PSP 2.0.2、KMS 组、Moonlight等实测（前端口述，仓库侧未直接操作设备）；仍待补 AIS/NGP Moonlight 软入口、AIS PS2 config、NGP 插卡等。
- **状态**：仅源码/清单/文档入库；apps 二进制走独立制品，未发版，未改版本号/tag/Release。


### v0.3.5 内容明细（2026-12-23）— 系统侧 v78 交接包合入（sway 全三机 + 启动图旋转 + 音频）

- **来源与验包**：`z4os-system-20261223-v78.tar.gz`，2,553,891 B / 383 条目（290 个常规文件），SHA-256 `d38b7e411f4b9142f6c714114dbe98c9bd2149bbaa02959ff2d6e87793dedc18`，与系统侧交接及旁置 `.sha256` 一致；无链接/特殊文件、无绝对或 `..` 路径，不含 frontend/apps/docker/tools。与合入前 `2abd304` 逐文件比较：284 相同、2 新增、4 修改，无其它差异；`.gitignore` 与仓库一致。
- **合入范围（6 个 system 文件）**：
  - 修改 `system/board/z4os/scripts/z4os-platform.sh`（+35 行级）：支持 `sway` 模式/`video_modes +sway`；逻辑屏宽高与 `native_w/native_h`；rotation 优先 DT fallback。
  - 修改 `system/board/z4os/scripts/z4os-frontend-supervisor.sh`（+89 行级）：新增 `read_mode/needs` sway 支持、`start_sway/stop_sway/run_sway/play_in_stack sway`；前端 patch 89322cb8。
  - 修改 `system/board/z4os/buildroot/configs/z4os_defconfig`（+2）：启用 `BR2_PACKAGE_SWAY=y`。
  - 修改 `system/tools/z4os-splash.c`（+56 行级）：启动图按 DT rotation 旋转绘制（XF55H 90/270→1280×720；无 rotation 机型不转）。
  - 新增 `system/board/z4os/overlay/etc/sway/z4os.conf`：最小 kiosk 配置，不写死 transform。
  - 新增 `system/board/z4os/overlay/usr/bin/z4os-sway`（755）：读 DT rotation 生成 `/run/z4os/sway-z4os.conf` 并追加 transform；`WLR_NO_HARDWARE_CURSORS=1`。
- **仓库验证**：`preflight.sh` **6/6**；三个 shell 文件 `bash -n`/`sh -n` 通过；`git diff --check` 与 `check-private --strict` 通过；当前 `.gitignore` `/apps/`忽略、system/build例外与44个构建脚本仍保留；tracked apps0、无未跟踪非忽略文件。`z4os-splash.c` 补上既有生成头 `out/splash/splash_assets.h` 后经 `gcc -Wall -Wextra` 主机编译成功。以前端/系统侧三机实测为准（XF55H transform90/1280×720，AIS/NGP45H 1024×768 normal）。
- **v78 镜像/rootfs 独立复核**：通用 `z4os-20261223-v78.img` 3,959,422,976 B / SHA-256 `91e838005bd304bbff62111bd27456b115f39b09bfaa01b5b27e60cba13a2493`；XF55H hybrid `v78-xf55h-frontend.img` 3,959,422,976 B / SHA-256 `327ca458db319d178f953b9ef82301ce416c33288fca5c9ae9f5bfc100d9d594`；两者与旁置sha一致。rootfs 318,853,120 B / MD5 `dd8e30017baf8929a0a5b4d5818ea71c`；initramfs 6,032,421 B / MD5 `967e358054b808c0241cbddd522eabba`；XF55H DTB MD5 `ef4637116bb1e1f66cdc5945b6c5d6a9`（AIS/NGP45H DTB未变）。
- **重要限制**：`v78-xf55h-frontend.img` 内 `/apps`+`/data` 是旧快照（含旧UI/z4watch/PPSSPP等），**不要直接拿该 hybrid 再刷**；XF55H 已由前端重部署当前 apps。新 apps 独立制品 `z4os-apps-20261223-2abd304.tar.zst`（421,954,890B）为当前源码/载荷记录。未来若需新 hybrid 必须重新取设备当前 apps/data；v78 镜像附件尚未公开发布。
- **状态**：未发下一版 tag/Release（等用户确认）；未改版本号；未上传附件。
- **发布镜像修正（2026-12-23 05:04）**：开发期 v78 通用/hybrid 镜像的 boot 分区带入测试 `wpa.conf`（含 WiFi SSID/PSK），严禁发布；系统侧已删除两者并重打 clean `z4os-20261223-v79.img`（3,959,422,976B，SHA-256 `20f407894094a9f815db0fa9ed60db11698377b9cc246eab9430a865c9691436`，rootfs/initramfs/DTB不变，boot仅 `wpa.conf.example`、无 `wpa.conf`）。此前本地 v78 紧凑候选（2faa87f5…）已作废并从WSL/G artifacts彻底删除；v0.3.5只发布 clean v79 的紧凑镜像（`z4os-20261223-v79.img.zst` 304,128,210B，SHA-256 `bdc4fbd22856b45467968ee187a678dd11423997c70a43bda7294190d2df599e`）。v78交接包/源码仍有效，无需重交。

### v0.3.6 内容明细（2026-12-23）— 统一 OSD 最终版：常驻 daemon + IPC、紧凑字号/墨迹居中、flock 与动态回退

- **统一方案/提交历史**：按用户要求把四套 OSD 收敛为一个全局 `z4os-osd` 守护。`ea6dee2` 是 per-session 初版（只作历史保留）；`2b02302` 重写为常驻 daemon + IPC（统一初稿）；本 follow-up 按用户实机反馈修正字号/排版，并完成仓库 review 的 flock 单实例、UI 动态回退、调试路径去双显。最终树无 per-session fork/kill，覆盖 UI 音量、z4run 音量与即时存/读档提示、z4watch 独立模拟器/Moonlight/Port 等会话；KMS 回退仍用 UI/z4run 原 OSD。
- **`frontend/z4os-osd.c`（699行）**：`--daemon` 常驻，Unix SOCK_STREAM `/run/z4os/osd.sock`（0666）。`listen_open()` 先 `flock(/run/z4os/osd.lock, LOCK_EX|LOCK_NB)` 再检查旧 socket，持锁至进程退出；第二实例打印 `another instance is already running (lock)` 并 rc=0 退出，不破坏原 daemon。**只自动监听 `/data/config/volume`**（volkeyd仍是唯一按键处理者）；**亮度 OSD 自动关联按用户 2026-12-23 要求暂移除**：不再轮询背光 sysfs 或 `/data/config/brightness`，调节亮度/idle 息屏亮屏不再自动弹亮度卡；保留手动 IPC `bright N`（`--send "bright 70"`）与 `--render-png --kind bright`，需要时再恢复关联。IPC 一行 `toast save_ok|load_ok|no_state|save_fail|load_fail` / `vol N` / `bright N`，toast 与音量卡可同屏；sway 断开/切换每200–250ms重试并扫描 `wayland-*` 重连。全屏透明 overlay layer（四边 anchors、exclusive_zone0、空 input region、keyboard none），不抢焦点/不挡输入。
- **统一视觉（最终修正）**：Pango 改用 `set_absolute_size`（15px 音量/亮度、20px toast，与 UI 原 TTF 字号一致）；`get_pixel_extents` 取 **ink extents** 按墨迹居中，避免 line box 留白导致字偏下。音量/亮度卡 **300×58**、圆角14、文字墨迹 top y+10、进度条 y+36..44（8px），底边距屏底78px；2秒隐藏。存读档 toast 顶部居中420×84、1.5秒隐藏，文案沿用原 PNG。调试 `--send "toast …"`、`--render-png FILE [--kind …] [--value N] [--size WxH]`。
- **`frontend/include/osd_client.h`（新，static inline）**：`osd_available()`、`osd_send(cmd)`、`osd_ensure_daemon()`；仅 `Z4OS_STACK=sway` 且 `/apps/frontend/z4os-osd` 可执行时双 fork 拉起并等待 socket（最多1s），已可连接复用，非sway返回0用原OSD。UI/z4run/z4watch/z4os-osd 共用。
- **UI（`src/input.c`、`src/app.c`、`include/proto_sys.h`）**：启动 `vol_daemon_spawn()` 后 `osd_daemon_start()` ensure。`draw_volume_osd()` 仅当 `g_osd_global && osd_available()` 才不画；**daemon 中途退出时动态回退内嵌 OSD**（每帧 socket 探测开销很小），KMS 保留原内嵌 OSD；UI 其它内嵌 toast（`toast_set`）不在本统一范围。
- **z4run**：启动 ensure并记 `g_osd_daemon`；`vol_poll()` 在 daemon 可用时不再画旧PNG；`state_feedback()` 把五种状态发 `toast <name>`，发送失败回退原PNG；原PNG资源/KMS路径保留。`Z4RUN_VOL_TEST` 调试路径也改为仅 `!(g_osd_daemon && osd_available())` 才 `vol_osd_show()`，不再双显。
- **z4watch**：在 v0.3.5 基线只加 `osd_ensure_daemon()`；无 per-session osd_start/osd_stop/信号回收/每游戏子进程。daemon 由 UI/游戏会话 ensure，跨切换存活或由新会话重新 ensure。
- **构建/协议/环境**：`frontend/Makefile` 的 `osd`/`dev-osd`/`dev-z4watch` 加 `-Iinclude`（`osd` 仍不进`all`）；`frontend/osd/*` 7文件协议不变（wlr-layer-shell v1 / xdg-shell1.39，MIT，`.gitattributes` vendored）。CI apt 增 `libwayland-dev libcairo2-dev libpango1.0-dev` 并显式 `make -C frontend osd` 纳入同一0警告门禁；Dockerfile/默认run同依赖/构建，docker README/CONTRIBUTING同步；legal manifest 有协议来源行及本项目 `z4os-osd` 组件。
- **载荷（v0.3.6发布apps，ignored，三台已部署，均aarch64）**：`apps/frontend/z4os-ui` 470,488B MD5 `e05139de2adc441f21b7448199a80d8e`（0.3.6重建版）；`z4run` 186,176B MD5 `dcba1a4104a678c5897dcc0a30b449e1`；`z4watch` 18,664B MD5 `5ffc3fbf5037a80080375451717918a7`；`z4os-osd` 49,896B MD5 `ba82254b6f08c6321bb6eefbeb8e1783`；about MD5 `3a7c4146de9980a5bc5a3a94556be88a`。`apps-payload.txt` 仅增 `apps/frontend/z4os-osd`（4,004项，missing0）；白名单无新备份泄漏；被取代的初版/旧字号二进制（e30d2e21/addf0641/fc2d9b3d/9fbeef11/ad385005…）不进入最终候选。
- **验证**：前端 host make/make osd 0 warnings、普通+SAN单测通过；交叉 `make dev`/`dev-z4run`/`dev-z4watch`/`dev-osd` 0 warnings且md5与部署一致；三台第二daemon实例均lock退出0、原daemon存活ppid1。XF55H：UI音量58紧凑单卡300×58、字15px墨迹居中不压蓝条不碰动作条，`--send toast load_ok`顶部正常；PSP z4watch toast/vol正常；GBA z4run音量58仅统一卡且toast save_ok正常、旧PNG不双显。AIS/NGP1024×768 UI紧凑单卡正常（NGP无卡未跑游戏）。仓库侧独立Docker重建最终版0编译警告/普通+SAN全过、host `--render-png`音量58与save_ok成功；移除自动亮度后前端三台背光变化osd.log不变、手动`--send "bright 70"`仍显示亮度卡、音量自动58正常，仓库再次独立Docker编译/单测通过。移除自动亮度后前端候选已核；v0.3.6正式apps为421,963,606B/4,004成员（含重建0.3.6 UI/about），预打包解包核验四aarch64二进制与共享apps一致。
- **已知限制/未验**：用户2026-12-23反馈“OSD我按键实测过了，没问题”：音量/亮度 OSD 与 **z4run 实体 SELECT+L2/R2 即时存/读档 toast** 已经用户实机按键确认通过（自动测试未注入实体按键；此前 `--send` 已验 daemon 渲染、state_feedback 已接 osd_send；volkeyd未改）；NGP45H无卡未跑游戏会话；KMS/非sway保留UI/z4run旧OSD、z4watch无OSD；UI其它内嵌toast未统一；无淡入淡出/静音图标；亮度 OSD 自动关联暂移除，保留手动 `bright N`/预览；音量自动监听正常。代码review的flock竞态、UI动态回退、调试路径双显均已解决。
- **发布**：统一 OSD 已作为 **v0.3.6** 的正式内容发布（UI/about/legal已 bump0.3.6，三台确认）；v0.3.5 tag/Release 保持不动。


### v0.3.6 内容明细（2026-12-23）— 系统侧 v82 交接包（AIS 待机 EV_ABS 死区 + resume 音频恢复）

- **包核验**：`z4os-system-20261223-v82.tar.gz` **2,553,304B / 384条目（291普通文件+93目录）**，SHA-256 `517f6f6379c497640153f606b3fb610fc72be5b5e382f7ee3adec043c4e8d8f9`，sidecar一致、无链接/越界。归档含 README/CONTRIBUTING/LICENSE/.github 等元数据副本，逐文件与 main 相同；真实变化仅：M `system/tools/z4os-idle.c`（100755→100644，+14/−1）、A `system/board/z4os/overlay/usr/lib/systemd/system-sleep/z4os-audio`（888B mode755）。v80/v81是中间态不发布。
- **AIS 待机修复**：`z4os-idle` 仅对 `EV_ABS` 加摇杆死区 `|value|<=100`（值>100或<-100才active）；`ABS_HAT0X/Y` 非0仍算活动；EV_KEY算活动、EV_REL非0算、EV_SYN/MSC不算。修复 retrogame_joypad 偶发 ABS_RY=-108 等微小漂移被当 activity → AIS 待机不关屏/不挂起；用户实测漂移0~30最大50，死区100有裕量。
- **待机恢复音频**：新增 `/usr/lib/systemd/system-sleep/z4os-audio`（/bin/sh）仅在 post 阶段：sleep1→`systemctl restart pipewire.service`→`restart wireplumber.service`→sleep1→`restart z4os-audio.service`→`/usr/bin/z4os-audio apply`→`/usr/bin/z4os-volume apply`；日志 `/data/logs/sleep-hook.log`；修 suspend 恢复后 PCM 仍 RUNNING、pipewire xrun 但无声。
- **验证**：仓库侧 `preflight.sh` 6/6、sh -n/bash -n通过；host gcc旧/新仅原有两个告警（system返回/format-truncation，仅行号变化无新增），抑制旧告警后-Werror通过；`check-private --strict`/diff check通过。`system/scripts/preflight.sh`确认all。v82 raw3,959,422,976B SHA `090e1f7f24351d849da54140925edf8237d699c58f471a9c1db6be841dea882d`（WSL out）；rootfs MD5 f0880522cc6bbb2fa7e8dc37fab8ce6a、initramfs967e3580…、splashcc174a57…、DTB xf55h ef463711…/AIS f13bb973…/NGP805ea542…均与交接一致。独立mdir boot仅有wpa.conf.example，无wpa.conf。打包紧凑 `z4os-20261223-v82.img.zst` **304,129,950B SHA `5e06b08950731677fec20ff03327436ecc4ecc762ea7591676ec4cf4cd67059e`**，回读SHA与raw一致。仅发布通用v82，无hybrid/XF55H专属。
- **已知**：充电时默认不挂起（suspend_on_ac=0设计）；XF55H按键归一化（摇杆±32767、L2/R2）是用户新交代后续项，不在本包。系统侧称v82正SSH推三台（AIS此前疑似挂起，唤醒后补推）；此部署动态不写入公开发布说明。


### v0.3.7 内容明细（2026-12-24）— TF 空卡初始化/目录帮助、gamma sway、系统内 eMMC 工具+GPT 放宽与源码归位

- **TF 空卡初始化**：`frontend/src/cardinit.c` 读 `/run/z4os/romcard.info`+真实卡根，仅 `DEV`非空且 `LAYOUT=empty` 时启动弹「检测到新TF卡，是否创建Z4OS标准目录？」；FS噪声、旧脚本空小写 saves/states/ports 占位视为空；有内容（含空目录/marker/非空占位）、z4os/EE/Rocknix/无卡不提示不写。确认后建22 ROM子目录+BIOS/SAVES/STATES/MEDIA/APPS/ports(autoinstall)/portmaster-libs×4，共36目录+`.z4os-card`/`README-放ROM说明.txt`（模板来自dirs.txt）；先O_EXCL写marker/README，再建目录并记录本次新建；写/建失败逆序回滚本次新建+清marker/README并toast失败可重试；先建marker失败0目录、README失败删marker；旧小写占位成功后才改标准大写。`CI_CREATED_MAX48`+`_Static_assert`；overlay成功 `restart romcard`后检查rc==0且重读LAYOUT=z4os，失败保留目录/toast重启提示不把P.rom_layout标z4os。用户选不用/B记 `/data/config/tfcard_declined`（UUID或dev|label|size），不写卡不再问；调试AUTO必须配Z4OS_CARDINIT_ROOT。硬件键真正modal（只放行A/B/方向键，X/Y/L1/R1/L2/R2/GUIDE/SELECT等忽略；方向不连发）。`rom_mounted`布尔解析改`json_bool`修既有bug；有卡空库文案改引导。`dirs.txt`与ui_dirs fallback补全目录帮助（47行）。
- **gamma sway**：`frontend/src/gamma.c` 在wayland且 `/usr/bin/z4os-gamma-wl`+`z4os-gamma.sh`可执行时`g_wl=1`保持P.gamma_size=1024不叠软件gamma，`gamma_apply`调`z4os-gamma.sh apply`（读settings.json）；失败回退软件gamma；旧DRM/KMS逻辑保留。nav gamma调整先`settings_save`再apply。系统v88 helper已由v90批次合入。
- **系统内 eMMC 工具**：`ui_other.c`/`action.c` 其他页第6项「eMMC 工具 / 写入/备份系统」→ `launch_script_as(...,"kms","emmc","emmc")`写 `id/system=emmc, needs=kms`→v89 supervisor特例从sway停后切KMS；普通`launch_script`行为未变。AIS真实按A验证02:45:50进菜单/预检→`栈=kms`→rc0无pageflip→回UI；仅菜单/预检未写盘；NGP v89已核对（未按A）。GPT `emmc_gpt.c` 放宽：4系统分区仍严格，允许布局区外附加分区（如AIS扩展TF p5 Z4OS-ROM）但目标只保留4分区，重新计算entries CRC过滤；布局区内未知仍拒，V67/旧整卡兼容。AIS `--check`结果为READY、源扩展GPT通过；host扩展源/4分区/负例/小目标测试过。
- **eMMC GPL源归位**：新增 tracked `tools/emmc-install/`（src7文件+README/build.sh/run.sh/config/icon共12）：规范源码GPL-3.0；`build.sh`用`$HOME`默认（去硬编码）、OUT可覆盖，编译输出apps/emmc-install/z4os-emmc-install；apps为运行时/发布副本并字节一致；README全篇改系统内入口/tools路径。README/legal/COMPONENT-MANIFEST/SOURCE-OFFER已注明；check-private --strict通过。
- **版本/验证**：该批提交 `f3d8dac`；前端UI当时 aarch64 4a9a6ed4…/492,480B（0.3.6版本），apps emmc a0ec6cd9…/116,136B，run.sh21240685…，dirs f3540e72…；host/cross0 warnings、test+SAN全过，AIS/NGP实机、用户OSD按键此前通过。本批后来作为 **v0.3.7** 正式内容发布。

### v0.3.7 内容明细（2026-12-24）— 系统侧 v83–v90 交接包：默认 sway + 连败自动回退、XF inputnorm/待机音频/gamma sway/eMMC路由

- **交接包**：`z4os-system-20261224-v90.tar.gz` 最终有效包 **2,549,528B / 386条目 / SHA-256 `9d9df5f71d7cfb066a5fd638af22989335bd7203e2bfd27fff0032bdf7f0e170`**；相对提交前基线（e0c2ec5）MOD15+ADD4，临时preflight6/6、shell语法通过、无链接越界/wpa.conf。最终包 `force_kms` 2命中（此前02ae…/62f24…旧包缺补丁作废，仓库未合入）。系统侧AIS真机验证：连续3次rc=1快速退出→mode持久kmsdrm+`/data/logs/frontend-fallback.json`、KMS继续；写回sway可回；rc=0不计数；测试后恢复frontend.cmd/mode；稳定>60s清零/信号守卫逻辑审查通过但未逐项构造真机。
- **v90 默认/回退**：`build/30-image.sh` data seed `frontend.mode=sway`；supervisor `read_mode`、`z4os-platform`、`z4os-start-frontend` 缺省 sway，`z4os-video-mode` 用法默认 sway。保留KMSDRM/Wayland/XWayland多栈；新刷无需人工echo sway，旧v0.3.5/v0.3.6镜像seed仍kmsdrm，已有kmsdrm不改。supervisor自动回退：sway下异常退出且运行<60s累计，stable≥60s清零，rc0/200及信号129/130/143不计；fail≥3原子写 `/data/config/frontend.mode=kmsdrm`并落JSON/log、立即KMS重试；若写mode失败则`force_kms=1`本进程内存回退，JSON写失败有日志。用户写回sway可重试。AIS真机①②③通过（④信号由UI自行rc0走不计分支；⑤稳定窗口未单独真机构造）。
- **v83–v88 系统累积**：v83 XF55H inputnorm profile；v84/85 idle去game_pending+resume重置、audio sleep hook不再重启pipewire、wifi hook仅kmsdrm重启frontend、audio.service Resume Path=1；v86 splash `--charge` + initramfs充电屏3s→DEV_OFF；v87 romcard非z4os不写卡+pmbind try-restart（配合空卡初始化）；v88 gamma sway：新增 `z4os-gamma-wl.c`+gamma-wl协议、`z4os-gamma.sh`、supervisor gamma apply×2并补装gamma-apply；UI gamma helper已于本WIP接入。其它改动详见交接包/系统日志。rootfs md5 7ae723243f4a678c23a308a14ff8d329；initramfs md5 9d52f33d8012735cc3ada7048c2f41d8；v90通用镜像sha256 d844a95704a6afe749dd59c6b0b0e1b486bd66c8eade7fcfc46acc5144081a97（3,959,422,976B；clean）。本批后来已随 **v0.3.7** 正式发布（compact SHA `73d0a04f…`）；v0.3.6 tag/assets未动。
- **配合变更**：v89 supervisor `read_needs()` sway分支对 `system=="emmc" && needs=="kms"` 特例放行kms，其它仍sway；前批已提交 f3d8dac 的 UI `launch_script_as`/系统内eMMC入口/README等与之匹配。AIS真按A日志 `栈=kms`、rc0无pageflip，退出恢复sway；v90保留该特例。


### v0.3.7 内容明细（2026-12-24）— Moonlight 配置按 platform 派生 + 7 launcher 共享栈库 + 内置 Moonlight 入口

- **canonical 源码**：新增 tracked `tools/launchers/` 16 文件：README/sync-to-apps.sh、lib/z4os-stack.sh、moonlight/{moonlight-config.sh、etc/moonlight.conf.in、run.sh、z4os-app/run.sh}、ons/run.sh、ons.sh、krkr2/run.sh、nds2/run.sh、renpy/run.sh、tests/{test-stack,test-moonlight-config,test-launchers,test-soft-entry}.sh。apps/emulators 是同步运行副本；`sync-to-apps.sh --check` OK（10 files identical；retired moonlight/etc/moonlight.conf absent）。README/legal清单/SOURCE-OFFER已注明。
- **共享栈库**：`z4os_stack_name` 以 supervisor 传入 `Z4OS_STACK` 为权威：sway/wayland/wayland-input/cage→SDL wayland；kms/kmsdrm/weston/其它→kmsdrm；未设置才读 platform.json 的归一化 video_mode 兜底（sway下它也是wayland）。7自有launcher共用；renpy保留 Z4OS_RENPY_VIDEO覆盖优先；moonlight/z4os-app/run.sh 改 stub→canonical moonlight run.sh。
- **Moonlight per-model 配置**：载荷移除旧全局 `apps/emulators/moonlight/etc/moonlight.conf`，改为无 width/height 模板 `moonlight.conf.in`；首次运行 `moonlight-config.sh --ensure` 若旧 `/apps/.../etc/moonlight.conf` 尚存则迁移到 `/data/moonlight/moonlight.conf` 并保原样 `.legacy.bak`，否则模板 seed；之后绝不改用户配置。每次启动用 `platform.json screen.w/h` 生成 `/run/z4os/moonlight.conf`（用户键+托管width/height，原子/幂等/字节mtime稳定，换机型重派生）；缺/非法platform明确告警并回退使用用户配置原样，不静默1024。模板用RFC5737 `203.0.113.10` 占位地址，旧设备迁移保留真实 address；用户地址/bitrate/fps等保留。
- **内置 Moonlight 软入口**：`frontend/src/apps_scan.c` `scan_softs` 增内置 Moonlight（label Moonlight/PC串流，script `/apps/emulators/moonlight/run.sh` needs kms，icon z4os-app/icon.jpg；并补NGP icon/config）。仅当内置 Moonlight 注册成功置 `g_builtin_moonlight=1`；`scan_apps_dir` 仅对 **精确 label `"Moonlight"`** 跳过旧卡APPS项并log，目录不删、旧脚本永不执行；PortMaster/OldBits等其它内置同名旧卡项保持原并存，不误伤其它APPS。仓库review发现初版用全部内置计数会连PortMaster一起抑制，已修为仅Moonlight并新增 `test-soft-entry.sh` 9/9（旧Moonlight skip、旧PortMaster留、Foo留、每扫描唯一）。
- **验证**：host launcher tests stack17/config50/launchers23/soft-entry9=99 PASS；sync --check OK；`sh -n`/check-private --strict通过；前端 host/cross0 warnings、make test+SAN过。AIS旧634B `06f6edc6…` 迁移备份、user608B `ffc29a4e…`（去width/height自定义保留）、/run734B `b0ac15c2…` width1024 height768、再ensure unchanged且md5不变、删旧conf后继续unchanged；NGP旧283B `ad2ea5ca…` → bak、user257B `e107c7c9…`、/run383B `a5278403…` 1024×768幂等；软件页 AIS/NGP软入口 PortMaster+Moonlight(内置唯一)正常。新UI `79805200e2140afc63b7bf314798c307`/492,544B aarch64，AIS/NGP已装active、gamma helper正常。
- **验证状态/限制**：用户实按 A 启动 Moonlight 验收通过——AIS 02:58、NGP45H 03:00 实际由软件页启动，日志 `启动游戏: app 栈=sway`→`moonlight-config: unchanged /run/z4os/moonlight.conf (1024x768)`→z4watch 起 moonlight，正常退出回 UI；`/data` 用户配置与 `/run` 生效配置 MD5 未被改写。AIS、NGP45H 其它功能正常；XF55H 后续补验通过（v90 rootfs+UI0.3.7、platform 1280×720派生、旧配置迁移保留自定义、用户19:57真实启动串流成功；详见下方“发布后补充验证②”）。其它6launcher未逐个真启动（sh -n+库单测+现场source映射已验）。本批已作为 v0.3.7 一部分合入 e77cf9e。
