# Z4OS 待办清单（Living Backlog）

> 建立：2026-12-05 ｜ 用途：把"以后要做但今天不做"的事集中记录，避免散落在接续点里被翻过去。
> 规则：完成一项就划掉并写入改动日志；新想法先加到这里，再决定优先级。

---

## P0 · 系统侧（影响"能不能用"）

| # | 事项 | 状态 | 备注 |
|---|---|---|---|
| 1 | **整机性能劣化**（偶发掉帧/卡顿） | 抓现场中 | `sysrq-t` 工具已就绪，等系统侧复现；见《Z4OS-整机性能劣化-交接系统侧.md》 |
| 2 | **其他页**（前端第 5 个标签） | 未设计 | 需要先和用户对需求（文件管理器？系统信息？关机/重启？） |

## P1 · 功能补全

| # | 事项 | 状态 | 备注 |
|---|---|---|---|
| 3 | ~~gba/gbc/saturn/wii 的核心选项导出~~ | ✅ **2026-12-05 完成（wii 除外）** | GBA 17 / GBC 32 / Saturn 34 项已接入，核心设置扩到 11 机种；wii 是 `KIND=exec` 走 Dolphin 独立版，无 libretro 选项 |
| 4 | **NDS 暂停菜单热键验证** | 待用户确认 | 需在 DS 菜单画面按 L1+START，看能否唤出 DSperate 暂停菜单（A 能 / B 不能 / C 进不去） |
| 5 | **每游戏独立核心设置** | **已搁置（2026-12-12 决策）** | 与其它系统作者讨论后决定：玩家以小白为主，按游戏设置容易造成混乱、设置不当还会导致游戏跑不动。**不做**，保持"机种级设置 + 默认值足够好"的路线 |
| 6 | **z4run 选项合法性普查** | 可选 | 对其它核心跑 `Z4RUN_TRACE`，防止 `flycast_auto_skip_frame=enabled` 那类非法值静默失效 |

## P2 · 后期美化 / 体验

| # | 事项 | 状态 | 备注 |
|---|---|---|---|
| 7 | **DSperate 设置界面复刻** | **已排期（后期）** | DSperate **没有独立设置界面**，设置全在游戏中的暂停菜单里（画面布局/缩放/滤镜/音频/手柄/存档/金手指）。计划：前端读/写 `dsperate.ini`，把暂停菜单关键项做成 UI（类似于"核心设置"页）。用户 2026-12-05 决策：**先复刻，不改上游源码**（改上游要交叉编译整个 DSperate，且每次更新要重打补丁） |
| 15 | ~~设置页交互重新设计（A 锁定 + 高亮）~~ | ✅ **2026-12-05 22:22 完成** | 最终方案：**按 A 锁定后该行提亮**（半透明卡片 + 细边框），锁定后焦点移走仍保持；未锁定只有淡提示。用户确认"看不出问题" |
| 8 | **独立模拟器 UI 里的关键项搬进前端** | 可选 | PPSSPP/ARMSX2 已有自己的界面，可考虑把常用项（分辨率/渲染器/跳帧）也放进我们的 UI |
| 9 | **中文化 DC / PortMaster** | 待做 | 前端已中文，这两个移植/模拟器内部仍是英文 |
| 10 | **图标式文件管理器** | 想法 | 用于 ROM/存档管理 |
| 11 | **N64 / SS / mkxp-z 跳帧评估** | 待做 | 按"保逻辑速度"原则评估各自的核心是否支持跳帧 |

| 16 | **准备模拟器/机种图标** | 用户在处理 | 放 `/apps/assets/icons/<名字>.png`（见《Ports与APPS入口规范》）；建议 256×256、可带透明边（会自动裁） |
| 17 | **图标非方形时的处理** | 可选 | 目前拉伸铺满会变形；如需"保持比例裁切（cover-crop）"需改缩放逻辑 |

## P3 · 社区 / 开源（系统和前端本来就要开源）

| # | 事项 | 状态 | 备注 |
|---|---|---|---|
| 12 | **反向贡献核心选项中文词典到上游** | 待做 | 我们的 357 条词典质量优于上游现状（上游大部分核心 `local` 为 NULL）。目标项目：**flycast / mgba / gambatte / beetle_saturn / snes9x / pcsx_rearmed / fbneo**，它们大多有 Crowdin 入口。做法：把 `frontend/coreopts_zh_src.txt` 按 Crowdin 的 key 结构提交 PR / 上传。代价：维护两条线（我们本地词典仍是主用） |
| 13 | **开源发布准备（系统 + 前端）** | 进行中 | 素材/许可证清单已完成 →《Z4OS-开源素材与许可证清单.md》；剩余：定项目许可证、LICENSE、THIRD-PARTY-NOTICES、字体许可证全文、.gitignore 排除 ROM/BIOS、截图自查 | ①许可证盘点（我们自己的代码 + 第三方：SDL2(zlib)、stb(public domain)、flycast/mgba 等核心 GPL）②**不得包含 ROM/BIOS/固件**（`/media/roms/BIOS/*` 是用户自己的 dump，不进仓库）③构建脚本可复现（`build-z4os-ui.sh`、`build-tools.sh`、`build-ppsspp-gles.sh`）④README/截图/文档索引整理 |
| 14 | **公开前清理** | 待做 | 设备 IP、SSH key 路径、用户名等硬编码信息（散落在脚本和文档里）建议参数化或移除 |

## 暂不做（有结论的）

| 事项 | 原因 |
|---|---|
| **3DS 模拟** | 无 Linux aarch64 构建；Mali +15% 是 Android ADPF 专属；预计 5~15fps |
| **ARMSX2 Vulkan** | 应用侧崩溃（Mali v29 缺扩展），等上游；DSperate 已证明 Mali Vulkan 本身可用 |
| **DSperate 上游改造（--menu）** | 需要完整交叉编译 + 维护补丁；先用"复刻 UI"替代 |

---

## 参考

- 接续点（含五条工程纪律）：`Z4OS-前端-接续点.md`
- 改动日志（逐条变更 + 教训）：`Z4OS-前端改动日志.md`
- 文档索引：`文档索引.md`

| # | 事项 | 状态 |
|---|---|---|
| 18 | **软件页 PM 磁贴偶发显示错误名称（Patapon/DQ 路径）** | **✅ 已解决**（2026-12-07 21:34）：根因是封面缓存 `covc[24]` 与上限 64 不一致导致越界写坏 `softs[0].label`；已统一为 `COV_CACHE` 并复验通过。以下为原观察记录。首次出现在开机首页显示"最近游玩 Patapon3"时快速切到软件页；重启前端即恢复。已排除：图标越位写入（已修）。推测与开机 prewarm 渲染交错有关。**若复现频率升高**再实施：切页显式 `page_dirty`、入口名含 `/` 时告警日志。2026-12-07 00:47 插卡复验：软件页 3 项（PortMaster/OldBits Hub/wiliwili）图标与名称均正确 |

| # | 事项 | 状态 |
|---|---|---|
| 19 | **评估 Azahar（3DS 模拟器）在本机的可行性** | **✅ 已成功（2026-12-08 23:55）**：Azahar 可玩（Pokemon OR 实测）；加密 ROM 已用 PC 解密；手柄用 gptokeyb 映射；GPU 需用 800MHz（900 档 OPP 错位，已反馈系统侧 P0-13）。**接入前端模拟器页已完成（2026-12-09 21:35）**：游戏页 3DS 分类 + 模拟器页 Azahar 磁贴 + 启动链路实测通过。原记录：：模拟器本体+wayland 启动验证通过；**阻塞在加密 ROM**（Azahar 不支持加密 ROM，需解密版）。基础设施已就绪（AppImage/run.sh/conf/ROM 目录）。原说明：（2026-12-07 提出）。线索：Azahar（Citra 社区衍生版）近期有 **Mali GPU 相关更新**，我们 Mali-G52（GLES 3.2 / Vulkan 1.3）或许能跑部分 3DS 游戏。做法：①查上游 changelog 里 Mali/GLES 相关修复与最低要求 ②aarch64 构建（依赖同 PSP/PS2 的 SDL2/GLES 环境）③先测轻量 2D 游戏（如《精灵宝可梦》系列 2D 作品）④记录帧率与 GPU 负载，和我方性能预算对齐。**注意**：3DS 模拟器普遍吃 CPU/GPU，Mali-G52 预期只能跑轻量作品，先做可行性结论再决定是否接入模拟器页 |

| # | 事项 | 状态 |
|---|---|---|
| 20 | **CPU 档位 UI（三档：省电/高频/超频）** | **✅ 已实装（2026-12-08 20:54）**：三档、默认省电、异步切档、读 platform.json、UI 跟随系统档位。待用户实机确认切换手感；`限频原因 freq_fallback 残留` 已反馈系统侧（2026-12-07 21:30）。现状：劣化已修（ATF 频率表 2016 档与内核报告值不一致），当前只有 **1800 / 2016** 两个频点；系统侧明天加 **2206 OC** 档后交接。**今日不动 CPU 档位**；交接后做：①前端档位表与真实频点对齐（现在 4 档会落到同一频点，用户困惑）②「均衡 1.8GHz」是否并入「标准」③OC 档的安全提示与默认值 |

| # | 事项 | 状态 |
|---|---|---|
| 21 | **PortMaster 兼容收尾** | **✅ 已完成（2026-12-08 20:02）**：v23 软链+bind 生效；运行时库移至 `portmaster-libs/libs`（bind 之外）；`Celeste.sh` 已还原原版并实测可跑（GAME DISPLAYED 5422ms）。剩：Silksong（Unity）待单独调 |
| 22 | **PortMaster 游戏多实例清理经验** | 已记录（接续点）：测试前按 `/proc/*/cmdline` 清理残留，否则抢 DRM 造成假闪退 |

| # | 事项 | 状态 |
|---|---|---|
| 23 | **N64：RMG** | **查证完成（2026-12-09）**：GitHub Releases 只有 x86_64 AppImage；aarch64 只有 **Flathub flatpak**（v0.9.1，活跃维护）。m64p（最后 release 2021）与 simple64（已归档停更）排除。**暂缓**：需要 flatpak+runtime（约 1GB，可放卡），或交叉编译 Qt6（极重）。当前继续用 `mupen64plus_next` 核心 |
| 24 | **SS 土星：试 YMIR** | **✅ 已完成（2026-12-09 23:40）**：Ymir 独立版（Vulkan）已接入，`saturn.conf` → `saturn-ymir/run.sh`，旧 mednafen_saturn 核心停用。用户评价「比核心强」。遗留：负载重，2.0G 时 74–75°C 触发热降频 |
| 25 | **DC：Flycast 独立版** | **✅ 已完成（2026-12-09 22:50）**：切 `backend=vulkan`（系统 Mali 驱动）后稳定，彻底解决自带 Mesa zink/panvk 的 SIGSEGV；`dc.conf` → `dc-flycast/run.sh`，旧核心停用，中文名 ROM 可用。遗留：中文 UI（待查）、设置继续调优 |
| 26 | **PS1：pcsx_rearmed** | **无需动作（2026-12-09 确认）**：`psx.conf` 现用核心**就是** `pcsx_rearmed`，用户确认「已经是了那就不管了」 |

---

## P3 · 发布前准备（2026-12-10 记录，明确留到成熟后）

| # | 事项 | 说明 |
|---|---|---|
| 27 | **LICENSE** | 自研代码（z4os-shell / z4run / z4watch / z4vmouse 等）选 MIT 或 Apache-2.0 |
| 28 | **THIRD-PARTY-NOTICES.md** | SDL2 / SDL2_ttf / stb / libretro 核心（多为 GPL，需附源码获取方式）/ Ren'Py SDK（MIT，lib/ 内含其他许可证需逐项核对）/ 系统字体 / 图标与封面池（AI 生成，注明） |
| 29 | **.gitignore** | 排除 ROM、covers 实际图片、backups、build-out、测试产物 |
| 30 | 素材来源说明 | 封面池 20 张 + 图标均为 AI 生成，刻意避开厂商外形/商标 |
| 31 | 仓库结构整理 | 代码 / 文档 / 脚本 / 素材分目录，README 写构建与部署步骤 |

---

## P2 · 代码结构（2026-12-11 讨论）

| # | 事项 | 说明 |
|---|---|---|
| 32 | **z4os-shell.c 拆分（v3.2 方案已定）** | 现状：**6,135 行 / 33 段 / 208 个 static 函数 + main / 0 警告**。执行框架采纳分析侧 v3 手册，修订见 `frontend-源码研究/z4os-shell-拆分执行手册-v3.2-我方修订.md`。<br>顺序：**批 0**（git + Makefile + `z4os.h`/`theme.h` + **新增 `Z4OS_SHOT_EXIT`**（设备没有 `timeout`）+ 截图矩阵 + 像素 diff 基线）→ **批 1** 叶子模块（sysfs/json/platform/gfx/text/theme/i18n/coreopts/display）→ **批 2** 数据服务（library/ports/apps_scan/cover/hud/favorites/recent/input/settings/gamma/sfx/toast/osk/wifi）→ **批 3** 12 个 `ui_*.c` → **批 4a~4c** nav/action/launch → render → app。<br>**不做** 4d（抽 debug_hooks，属重构）与批 5（Shell ctx，延后）。<br>每批验收：编译 0 warning → 设备冒烟 13/13 → 截图 diff（设备容差 0.05%，打印 bbox）→ `git diff --stat` 仅含移动与声明。 |

---

## P1 · z4run（2026-12-11 核实后的建议，可选）

| # | 事项 | 说明 |
|---|---|---|
| 33 | **vendor `libretro.h` + `_Static_assert`** | z4run 手写 20+ 个 libretro 结构体（无断言、无版本记录），当前布局正确但无保护。加 `vendor/libretro.h`，为核心选项/av_info/hw_render_callback 加 `sizeof`/`offsetof` 断言，启动时校验 `p_api_version()` 并打日志 |
| 34 | **Z4RUN_GLCHECK=1** | 在 `hw_present()` 末尾做一次 `glGetError()`，非 0 打印；成本极低，抓 GL 误用 |
| 35 | **绝对时间节拍** | 固定节拍改 `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME)`；欠账策略改"最多补 2 帧，超 3 帧才重置" |
| 36 | AUTO_DISP 扫描收敛 | 稳定后停扫或降到 5 秒一次（默认关，仅影响 SwanStation 类） |
| 37 | 音量 system() 改 fork+execv | 免 shell，按键路径少掉 1 帧（低优先） |
