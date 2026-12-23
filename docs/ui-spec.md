# Z4OS 前端 · 当前 UI 规格

> 2026-12-03 ｜ 以**代码为准**（`frontend/z4os-shell.c`），替代早期的 `前端设计-v0.1` / `前端结构-v0.2`。
> 用途：后续所有 UI 改动都在这份规格上做增量，改完同步更新本文件。

> **2026-12-24 显示栈更新**：Z4OS 显示栈多支持（**KMSDRM 直连、Wayland、XWayland 均可用**）；v0.3.6 三台当前日常配置是 **Sway/Wayland**（supervisor 以 `frontend.mode=sway` 拉起 sway，客户端 `SDL_VIDEODRIVER=wayland`）。下文旧“DRM/KMS 独占”及 KMS 调试命令对应 KMSDRM 可选模式或旧版本，不是当前日常；当前架构见 [display-stack.md](display-stack.md)。

---

## 1. 技术栈与产物

| 项 | 值 |
|---|---|
| 语言/图形 | C + SDL2 + OpenGL ES 2；源码已按模块拆分在 `frontend/src/*.c`、`frontend/include/*.h` |
| 构建 | `make -C frontend dev`（交叉 sysroot）→ `build-dev/z4os-ui`；主机 Docker 用 `./docker/dev/run.sh` |
| 部署 | `/apps/frontend/z4os-ui`（`systemctl restart z4os-frontend` 生效） |
| 运行环境 | supervisor 拉起；当前日常 `frontend.mode=sway`：Sway/Wayland 会话内 `SDL_VIDEODRIVER=wayland`、`wayland/opengles2`；也支持 `kmsdrm` 直连等可选模式（多栈） |
| 目标 | AIS/NGP45H 1024×768（4:3），XF55H 逻辑 1280×720（DTB rotation=90/transform90），60fps |

---

## 2. 坐标与缩放

```c
S = P.h / 720.0f;          // P = 实际显示高度
static int px(int dp) { return (int)(dp * S + 0.5f); }
```

- 所有尺寸、间距、字号都写 **dp**，经 `px()` 转换 → 换分辨率自动等比
- 1024×768 下 `S = 1.0667`，即 `px(56) ≈ 60` 像素
- **不要写死像素值**（除了 1px 描边这类）

---

## 3. 屏幕结构

```
┌──────────────────────────────────────────────────────────┐
│ 顶部 HUD（y=10, h=56）                                     │
│ ┌───────────────────────────────┐   ┌──────────────────┐  │
│ │ L1 │ 首页 游戏 模拟器 软件 其他 │ R1 │ 时间 WiFi 电池 % │  │
│ └───────────────────────────────┘   └──────────────────┘  │
├──────────────────────────────────────────────────────────┤
│                                                          │
│  内容区（top..bottom，各页自己画）                          │
│                                                          │
├──────────────────────────────────────────────────────────┤
│ 底部 HUD（h=46，距底 10）                                  │
│  ●A 确认  ●B 返回  ●Y 搜索  ●X 收藏        ⚙ SELECT 设置   │
└──────────────────────────────────────────────────────────┘
```

### 顶部 HUD（`hud_top()`）

| 段 | 布局 |
|---|---|
| 左面板 | `{x=px(14), y=px(10), w=pl+l1w+12+Σ标签+R1+pr, h=px(56)}`，圆角 18，底色 `C_PANEL` |
| L1 徽标 | `px(42)×px(26)` 圆角 8，底色 `0x2c3550` |
| 标签 | 5 个，字重 bold 字号 18；选中白色 + 底部 3dp 强调条（`C_ACC`），未选中 `0x8e99ae` |
| R1 徽标 | 同 L1 |
| 右面板 | 时钟（16 bold）+ WiFi 格 + 电池图标 + 百分比（13） |

### 底部 HUD（`hud_bottom()`）

| 段 | 布局 |
|---|---|
| 条 | `{x=px(14), y=P.h-px(10)-px(46), w=P.w-2*14dp, h=px(46)}`，圆角 18，`C_PANEL` |
| 左段 | 4 组「圆形按键徽标（r=12）+ 文字（14 bold）」：A 确认（绿 `0x54c07a`）/ B 返回（红 `0xe0605f`）/ Y 搜索（橙 `0xe0a94f`）/ X 收藏（蓝 `0x5aa8e0`） |
| 右段 | 齿轮图标 + `SELECT` 文字 |
| Toast | 显示在条上方 52dp 处，居中，`C_CARD2` 圆角 10 |

---

## 4. 页面清单

顶部 5 个标签对应（`tab` 0..4）：

| tab | 页面函数 | 内容 |
|---|---|---|
| 0 首页 | `page_home()` | 「继续游玩」大卡 + 本周统计 + 最近游玩 |
| 1 游戏 | `page_games()` | **左侧机种栏**（`px(104)` 宽）+ 封面网格（4 列 × 2 行）+ 右上「共 N 个」；含 **Ports** 分类（`/media/roms/ports`），**空分类自动隐藏** |
| 3 模拟器 | `page_emu()` / `page_coreopts()` | **两块**：①独立模拟器（PPSSPP / ARMSX2 / DSperate，无参数启动 → 它们自己的界面）②**核心设置**（11 机种，模态窗口 760×512 / 11 行；`A` 选中后才可 `←→` 改值（防误触）、`X` 常用/全部、`Y` 恢复默认） |
| 3 软件 | `page_apps()` | **动态列表**：PortMaster / OldBits Hub + `/media/roms/APPS/*` 自动扫描 |
| 4 其他 | `page_other()` | 2 列 × 4 行磁贴（存档/金手指/主题/网络/显示声音/手柄/系统信息/关于） |

### 覆盖层（不切 tab）

| 层 | 触发 | 函数 |
|---|---|---|
| 设置浮层 | `SELECT`（evdev 314） | `page_settings()`，`setting_lock` 控制"进入某项编辑" |
| 电源菜单 | 长按电源键 | `page_power()`（关机/重启/休眠，需二次确认 `power_arm`） |
| 搜索 | `Y`（307） | `page_search()` + 屏幕键盘 `osk_*` |

### 封面查找（**5 级**，按顺序命中即停）

| 级 | 来源 | 说明 |
|---|---|---|
| 1 | `game.img` | 游戏自带封面：ROM 目录下 `media/` `images/` `covers/` 或同目录同名图（png/jpg） |
| 2 | `/apps/assets/covers/fallback/<sys>.png` | 按机种兜底（扩展名 png/jpg 大小写均可） |
| 3 | `/apps/assets/covers/fallback/_default.png` | 通用兜底（**当前故意不存在**，否则会盖住封面池） |
| 4 | `/apps/assets/covers/pool/<hash>.png` | **封面池**：rom 路径 FNV-1a 哈希取模，同一游戏永远同一张 |
| 5 | 纯色卡 `0x232a38` | 上面都没命中时的占位 |

> 游戏名（`cover_title`）**无论走哪一级都会叠加**在封面底部。

**当前生效链**：① 自带封面 → ④ 封面池 → ⑤ 纯色卡（②③ 目录空着，随时可放图启用）。

- 尺寸标准：**228×304（3:4）**，前端自动裁 3:4 + 圆角；大于此尺寸白占内存
- 图片会做圆角遮罩，**内容别贴边**

### 游戏页细节（最复杂的一页）

```
侧栏 side = {x=px(14), y=gy, w=px(104), h=grid_h}
  箭头带 ab = px(16)（上下各一条，箭头居中、距边 px(8)）
  列表起点 y0s = side.y + ab + px(6)（下移 6dp）
  pitch = px(46)；可见项数 slots = (side.h - ab*2 - px(6)) / pitch
  每项：色点（r=4, SYSC[i]）+ 文字（15）
  选中：C_CARD2 圆角 14 + 左侧 3dp 强调条（C_ACC）
网格 gap = px(20)，cols = 4，rows_vis = 2，封面 3:4
```

---

## 5. 焦点系统（改 UI 必读）

### 注册

```c
reg(R rect, int act, int idx);   // 每个可聚焦元素注册一次
nfocus / focus[] / focus_idx     // 每帧重建（page_* 里调用）
```

### act 码表

| act | 含义 | 注册位置 |
|---|---|---|
| 2 | 机种项 | `page_games()` 侧栏 |
| 7 | 游戏封面格 | `page_games()` 网格 |
| 9 | 软件/其他磁贴 | `page_apps()` / `page_other()` |
| 10 | 设置分类 | `page_settings()` |
| 11 | 搜索候选项 | `page_search()` |
| 13 / 14 | 待机 / CPU 模式（可左右调） | `page_settings()` |
| 20/21/22 | 电源菜单：关机/重启/休眠 | `page_power()` |
| 23 | 电源菜单取消 | `page_power()` |

> 顶部标签**不注册焦点**（只能用 L1/R1 切），这是刻意设计，避免和内容区抢焦点。

### 导航 `nav(dx, dy)`

| 场景 | 行为 |
|---|---|
| 机种栏（act 2） | `dy` → 机种上下循环（`(idx+dy+NSYS)%NSYS`）；`dx>0` → 跳到网格首个；`dx<0` → 通用几何 |
| 网格（act 7） | `dx` 走到行首/行尾时**不跨行**；`dx<0` 且已在最左 → 跳回机种栏 |
| 其他 | **几何最近邻**：按中心点距离加权，横向优先 |

### 返回 `go_back()` 的优先级链

```
搜索 > OSK > 电源菜单 > 设置编辑锁 > 设置浮层 > 非首页标签(回首页) > 其他
```

---

## 6. 按键映射（evdev code，**2026-12-05 实测确认**）

> 权威表见 `Z4OS-全按键键值表.md`。**按键分散在 3 个 input 设备**，A/B、X/Y 与标准 Linux 手柄相反。

| code | 物理键 | 设备 | 动作 |
|---|---|---|---|
| 305 | **A** | joypad | `activate()` |
| 304 | **B** | joypad | `go_back()` |
| 307 | **X** | joypad | 收藏 |
| 308 | **Y** | joypad | 搜索 |
| 310 / 311 | **L1 / R1** | joypad | 上/下一标签（循环） |
| 312 / 313 | **L2 / R2** | joypad | 机种栏跳转 / 下一机种 |
| 314 | **SELECT** | joypad | 设置浮层 |
| 315 | START | joypad | 未用 |
| 316 | HOME | joypad | 未用 |
| 317 / 318 | **L3 / R3** | joypad | 未用 |
| 544/545/546/547 | **十字 上/下/左/右** | joypad | `nav()`（是按键事件，非 HAT 轴） |
| 116 | **电源键** | rk809 pwrkey | 长按 2 秒 → 电源菜单 |
| **1** | **返回键** | adc-keys | `go_back()` —— **走 SDL 键盘层**（KEY_ESC→SDLK_ESCAPE），前端 `case SDLK_ESCAPE` 已处理；**不要再加裸 evdev 处理，会双触发** |
| 115 / 114 | **音量+ / −**（波轮） | adc-keys | 音量 ±5 |

**调试用键盘**（设备 USB 键盘）：方向键 / Enter / Esc / Tab / `q`·`e` / `y` / `x` / `[`·`]`。

## 7. 状态与持久化

| 文件 | 内容 |
|---|---|
| `/data/config/settings.json` | `tab`、亮度、音量、gamma R/G/B、待机时间档、CPU 模式、分类等 |
| `/data/config/session.json` | 退出时的位置（tab / 机种 / 网格行）→ 下次开机恢复 |
| `/data/config/recent` | 最近游玩（`recent_push()`） |
| 收藏 | 按 rom 路径记录 |

**CPU 模式**（2026-12-03 重构为 4 档，频率控制权在系统侧）：

| 档 | 频段控制 | governor |
|---|---|---|
| 0 动态 | 不干预（系统按 OPP 自动） | `schedutil` |
| 1 标准 2.0GHz | `z4os-cpu-oc off` | `performance` |
| 2 超频 2.2GHz | `z4os-cpu-oc on` | `performance` |
| 3 省电 | 不干预 | `powersave` |

> **注意（用户决定，2026-12-04）**：「超频 2.2GHz」档**故意**用 `performance` governor，
> 不用 `schedutil`。原因：本机瓶颈是单核，schedutil 的升频延迟会造成帧率抖动
> （历史上 PPSSPP / Patapon 出现过类似卡顿）。**掌机上"稳频"优先于"省电"**，
> 空闲时 CPU 占用 ~0% 但频率钉在 2.2GHz，这是预期行为，**不要"优化"成 schedutil**。

- **前端绝不写 `scaling_max_freq`**（契约，见 `Z4OS-系统侧变更` §13）
- 启动游戏：只把 governor 提到 `performance`（`cpu_boost_for_game()`）
- 前端启动/游戏退出：`z4os-cpu-oc boot`（按 `/data/config/cpu-oc` 标记恢复，避免不一致）
- `platform.json`：`cpu.max_khz`=当前生效上限（结果）、`cpu.oc_max_khz`=OPP 能力上限、`cpu.oc`=是否开启

**待机**：5 档（`NSTANDBY`），空闲触发熄屏/挂起。

---

## 8. 启动契约（前端 → supervisor）

```c
1. 写 /data/config/launch.json   {"id","system","needs","gpu","rom"}
2. 写 /data/config/launch.sh     #!/bin/sh
                                 exec /apps/emulators/launch.sh <sys> "<rom>"
3. recent_push() + session_save()
4. paint_splash()        // 先铺过渡帧，显示切换瞬间看到的就是它（KMS 回退仍释放 DRM）
5. SDL_Quit(); _exit(200) // supervisor 捕获 200 → 执行 launch.sh
```

- 引擎/sys 来自 `conf/<sys>.conf`（`KIND=libretro|exec`、`CORE=`/`EXEC=`、`NEEDS=kms|wayland`、`GPU=`）；`NEEDS` 是引擎/回退意图字段：当前 `frontend.mode=sway` 下 supervisor 对常规 launch 统一返回 `sway`（唯一特例：`system=emmc && needs=kms` 的 eMMC 工具放行 KMS）；v90起新/空seed默认sway，连续快速失败3次自动回退kmsdrm并留日志；其它模式仍按 NEEDS/模式分派（见 display-stack.md）
- 界面分类用**所在目录**，实际启动用**识别出的引擎**（两者可不同）

---

## 9. 视觉规范（token）

| token | 值 | 用途 |
|---|---|---|
| `C_BG` | `0x0a0d14` | 背景（深海军蓝） |
| `C_PANEL` | `0x1c2231` | HUD 面板 |
| `C_CARD` | `0x1d2333` | 卡片 |
| `C_CARD2` | `0x252b3d` | 次级卡片/选中 |
| `C_LINE` | `0x323a50` | 描边 |
| `C_TXT` | `0xeaeef5` | 主文字 |
| `C_DIM` | `0x8a94a6` | 次文字 |
| `C_ACC` | `0xc45cf0` | **紫色强调**（选中条/高亮） |
| `C_GREEN` / `C_AMBER` | `0x6ecd87` / `0xf0b850` | 状态色 |

**圆角**：HUD 18 / 卡片 14~20 / 徽标 8（统一走 `card(r, radius, color)`）。
**阴影**：`shadow()`（居中）/ `shadow_side()`（偏移），alpha 110~135。
**字号档**：12（小徽标）/ 13 / 14 / 15 / 16 / 18（标签）/ 20（页标题）。
**机种色点**：`SYSC[NSYS]`，与 `SYS[]`/`ROMSYS[]` **三表必须同步增删改**。

---

## 9.5 KMSDRM 直连模式调试：远程截 UI 图

> 下面命令适用于受支持的 `frontend.mode=kmsdrm` 直连/无合成器调试，不是 v0.3.6 当前 Sway 日常配置。Sway 运行时不要同时强行用 `SDL_VIDEODRIVER=kmsdrm` 启动前端（会和 sway 抢 DRM）；Sway 模式下截图/调试按系统侧最新平台文档与 `frontend.mode=sway` 流程。

```sh
systemctl stop z4os-frontend
export XDG_RUNTIME_DIR=/run/z4os SDL_VIDEODRIVER=kmsdrm LD_LIBRARY_PATH=/usr/lib/mali/g29p1
Z4OS_SHOT=/data/ui_shot.png /apps/frontend/z4os-ui &
sleep 8 && kill %1
# /data/ui_shot.png 即当前画面（1024x768 PNG）
```

> `Z4OS_SHOT` 是我们为游戏冒烟测试（`/data/smoke_*.bmp`）加的实现，截 UI 同样适用。
> ⚠️ 别用"每帧截图"的钩子：UI 空闲时主循环只有 5~8Hz 且**不脏不重绘**，钩子跑不到。

## 10. 性能规则（改 UI 时遵守）

1. **只在 `dirty` 时重绘**；页面内容变化用 `page_dirty`（重建焦点与布局）
2. 文字尺寸**缓存**（`text_w()` 每次都要算，热路径慎用；网格标题已有缓存）
3. 封面纹理**按需加载 + 缓存**（`draw_cover()`，别每帧读盘）
4. 阴影用**预生成纹理**（`shadow_tex()` 缓存 64 个）
5. 目标 60fps；单帧预算 ~16ms（实测 idle 约 2ms）

---

## 11. 扩展指南

### 加一个"软件"磁贴（例如 OldBits Hub）

```c
// page_apps() 的 names[]/subs[] 里加一项，count 从 8 改 9
{"OldBits Hub", "静态重编译"},
// activate() 的 case 9 里按 idx 分发：
case 9:
  if (f.idx == 0) launch_app("/apps/emulators/portmaster/launch.sh");   // 需新写 launch_app()
  ...
```

### 加一个新页面（第 6 个标签）

1. `TABS[]` 加字符串、`NTABS` 自动变（用到 `NTABS` 的地方都已参数化）
2. 写 `page_xxx()`，末尾 `reg()` 注册焦点
3. 主循环 `if (tab == N) page_xxx();`
4. `activate()` 加对应 act 分支
5. 本文件 §4 表格同步更新

### 加一个焦点区域

`reg()` 时选一个未占用的 act 码，在 `nav()`（如需特殊导航）和 `activate()`（点击行为）里处理。

---

## 12. 已知限制 / 待办

| 项 | 状态 |
|---|---|
| 软件页 8 个磁贴 | **占位**，实际接法待定（用户 12-03 确认） |
| 文件管理器 | 已自编 DinguxCommander，入口未接 |
| 图标式文件管理器 | 用户偏好，未做 |
| 中文界面 | PM/DC 未中文化 |
| 首页数据 | 「本周统计」目前是占位数字 |
| 模拟器页 | 只显示状态，不能配置 |


## 磁贴网格规格（模拟器页 / 软件页，2026-12-05）

| 项 | 值 |
|---|---|
| 磁贴 | **177 × 177** 正方形、圆角 20、阴影 `px(8)/110` |
| 布局 | 5 列 × 3 行（最多 15 个），列距 16 / 行距 22 |
| 起始 | 顶部单行提示 y=78，网格 y=112 |
| 滚动 | 超过 15 项按行滚动；右侧 3px 细滚动条（同游戏页），滑块按可见/总行数比例、最小 24px |
| 文字 | 两行在底部：机种 `-52`（13px）/ 名称 `-30`（14px）；单行时 `-30` |
| 图标 | 有图标 → 裁透明边后铺满 + 底部渐变遮罩；无图标 → 文字卡 + `gradient_scrim(120)` |
| 导航 | 左右不跨行、上下跳 5；切页回来恢复选中项 |


## 无封面占位图规范（2026-12-06）

**位置**：`/apps/assets/covers/pool/`（20 张，按 ROM 路径 FNV-1a 哈希分配，同一游戏永远同一张）

**设计元素**（全部原创，刻意规避版权/授权风险）：

| 元素 | 说明 |
|---|---|
| 顶部 `Zero4 OS` 标 | 系统标识，统一视觉语言 |
| 中部角色插画 | 自家原创角色，风格分 `cool-*`（写实）与 `pixel-*`（像素）两套，各 5 种表情 × 2 张 |
| `NO COVER` 字样 | 明确告知"这是占位图，不是真封面" |
| 右下 `ALL` 角标 | **模仿分级制度标识的通用角标**（类似 ESRB 的 E），避免使用真实分级标识 |

**注意**：`ALL` 角标是**有意为之**的设计，不是错误值；修改占位图时请保留这套元素结构。

**尺寸**：192×256（3:4，与游戏/首页封面卡比例一致）；原始素材 288×384 可留存。
**兜底顺序**：单游戏封面 → 机种兜底 `fallback/<sys>.png` → 封面池 `pool/`（哈希） → 纯色卡。


## 模态页统一规格（2026-12-06）

| 项 | 值 |
|---|---|
| 尺寸 | **760 × 512**（核心设置、关于 共用） |
| 背景 | 全屏黑 170 透明遮罩 |
| 面板 | 圆角 18、色 `0x151922`、边框 `C_LINE` 2px、阴影 `px(10)/120` |
| 标题 | `px(20)` 号粗体，位于 `+22`；`+62` 处一条 1px 分隔线 |
| 内容区 | 顶部 `+78`，底部 `-54`；行高按行数均分 |
| 底部 | 左侧按键提示（13px 灰）、右侧页码（12px 灰），位于 `-34 / -30` |
| 焦点框 | **模态页打开时全局焦点框一律不画**（`!core_open && !about_open`）—— 新加模态页务必记得加条件 |


## 其他页内容（2026-12-06 起）

| 磁贴 | 行为 | 状态 |
|---|---|---|
| 系统信息 | 模态窗口 | ✅ |
| 目录帮助 | 模态窗口：ROM / 封面 / Ports / 软件 / 图标 目录约定（内容读 `/apps/assets/help/dirs.txt`，↑↓ 滚动） | ✅ |
| 按键测试 | 模态窗口：17 键 + 4 摇杆轴，独享输入，SELECT+START 退出 | ✅ |
| 关于 | 模态窗口：开源协议与声明 | ✅ |
| 系统信息 | 模态窗口：版本/内核/运行时长/内存/三分区/屏幕/CPU 频率+档位/温度/游戏库 | ✅ |
| 关于 | 模态窗口：开源协议与声明（文案读 `/apps/assets/legal/about.txt`） | ✅ |
| 按键测试 | 模态窗口：17 个按键方块实时点亮 + 4 条摇杆轴（5 列 4 行）；**独享输入**（不驱动前端），**SELECT+START 退出** | ✅ |

> 已删除与其他页重复的「显示与声音」「网络」（设置页为准）；「存档管理/金手指/主题」暂不做。

**模态页规格**：760×512、暗背景、圆角面板；**每加一个模态页都要在 `render()` 的焦点框条件里加 `!xxx_open`**。


## Wi-Fi 界面（2026-12-06）

| 部分 | 规格 |
|---|---|
| 入口 | 设置（SELECT）→ 网络 → 「扫描并连接 Wi-Fi …」 |
| 网络分类 | 当前 SSID（绿）+ IP；3 秒缓存刷新 |
| 列表 | 模态 760×512；每行 SSID + 4 格信号 + 加密/开放；↑↓ 选择、A 连接、B 关闭 |
| 密码 | 复用虚拟键盘，明文显示；`Y 完成 · START 取消 · B 退格 · X 大小写` |
| 连接方式 | 写 `/boot/wpa.conf`（SSID/PSK）→ 后台执行 `z4os-wifi.sh`（复用开机同一条链路） |
| 虚拟键盘 | 面板高度 300px（5 行），边距 12 / 间隙 4；底部提示在面板内 |

> 连接新网络会覆盖 `/boot/wpa.conf`（即"记住该网络"），切回原网络需要再连一次。


## 虚拟键盘（OSK）定版（2026-12-06）

| 项 | 规格 |
|---|---|
| 行数 | **4 行**：数字行 / qwerty+`\\` / asdf+`;'`+完成 / zxcv+`,./`+空格+Shift |
| 键宽 | 统一 **1u**；错位 `0 / 0.25 / 0.5 / 0.75 u`（标准键盘式） |
| 特殊键 | 退格（数字行末，1.2u）、`\`（1.95u）、完成（asdf 行末，2.7u，等同回车）、空格（2.4u）、Shift（1.05u）；**四行右边缘统一在 14.2u** |
| Shift 层 | 大写字母 + 符号：``~ ! @ # $ % ^ & * ( ) _ + { } \| : " < > ?``，键位几何不变 |
| 面板 | 高度 272px、边距 12、键隙 4；无底部提示条 |
| 输入框 | 面板上方 44px，明文 + 闪烁光标 |
| 按键逻辑 | `↑↓←→` 移动、`A` 输入、`X`/Shift 切层、`B` 退格、`Y` 或「完成」提交、`START` 取消 |
| 焦点 | **`osk_open` 必须在 `nav()` / `activate()` / `go_back()` 三处最前面判断**，否则输入与返回键都会作用到下层页面（今天为此修了两次） |


## 网络开关（设置 → 网络，2026-12-06 定版）

| 开关 | 实现 | 持久化 |
|---|---|---|
| **Wi-Fi** | `z4wifi off` / `z4wifi on` | 系统写 `/data/config/wifi.disabled`（v16+），重启保持 |
| **SSH** | `systemctl stop/start dropbear` | 前端写 `/data/config/ssh-off` 标记，启动时按标记恢复（因为 `/etc/systemd/system` **只读**，不能用 enable/disable） |

- 两个开关都做**乐观更新**（按 A 立即变色），失败由 2 秒后的状态刷新纠正
- Wi-Fi 关闭后 **8 秒内暂停状态轮询**，避免 `z4wifi status` 在网卡 down 时超时卡界面
- 状态显示：Wi-Fi 读 `z4wifi status` 的「开关」行；SSH 读 `systemctl is-active dropbear`
