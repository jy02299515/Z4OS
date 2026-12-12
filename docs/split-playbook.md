# z4os-shell 拆分执行手册 v3.4 · 增补（2026-12-12）

> 在 v3.3 基础上补三条（分析侧新提 + 我方核实）：
> ① 截图被 `/data` 状态污染 → 门禁范围要分级
> ② 批 0 拆成 0a / 0b 两个 commit
> ③ 拉图时同时拉 stderr 日志；PC 侧 Pillow 已确认可用

---

## 一、/data 与运行时状态对截图的污染（核实：成立）

哪些图会随时间/使用变化：

| 截图 | 依赖 | 会变的原因 |
|---|---|---|
| `tab0` 首页 | `recent.txt` / `session.json` | 每玩一个游戏「最近游玩」就变 |
| `tab1` 游戏页 | ROM 卡 + `favorites.txt` | 加游戏/收藏会变 |
| `tab2` 软件页 | ROM 卡 `APPS/` + PortMaster | 装/删软件会变 |
| `settings` / `setlock_*` | `settings.json`（音量/亮度/待机） | 用户调过音量就变 |
| `coreview` / `core` | `emulators/<sys>.json` | 改过显示设置就变 |
| `wifi` / `net` | 当前网络 | 连的 SSID / IP 不同 |
| `sysinfo` | sysfs | 温度、电量、运行时间**每次都不一样** |
| `about` / `dirs` / `osk` / `inputtest`（空闲） | 无 | **真正静态** |

### 采纳方案：分级门禁（不引入 `Z4OS_DATA_DIR` 代码改动）

| 级别 | 页面 | 判定 |
|---|---|---|
| **A 像素门禁** | `about`、`dirs`、`osk`、`osk_shift`、`inputtest`（空闲）、`core*`（用假机种 `ztest`，无 json → 全默认） | diff 失败即批次失败 |
| **B 快照门禁** | `settings`、`setlock_*`、`tab0`、`tab1` | 跑图前用**固定 profile 覆盖** `/data/config`（recent/favorites/session/settings），跑完 `trap` 还原；diff 容差 0.05% |
| **C 仅存档不判定** | `tab2` 软件页、`tab3/tab4`、`wifi`、`net`、`sysinfo` | 保存截图与日志人工看，不作为门禁 |

固定 profile 只覆盖 4 个小文件（放 `frontend/tools/profile/`）：
```
tools/profile/settings.json     {"brightness":100,"volume":50,"standby":1,...,"sfx_style":0}
tools/profile/recent.txt        （空）
tools/profile/favorites.txt     （空）
tools/profile/session.json      （空）
```
`shots.sh` 逻辑：
```sh
BACKUP=/data/config.shotbak.$$
cp -a /data/config "$BACKUP"            # 备份
trap 'rm -rf /data/config; mv "$BACKUP" /data/config' EXIT INT TERM
cp tools/profile/* /data/config/        # 覆盖
... 拍照 ...
```
> 中断风险由 `trap` 覆盖 EXIT/INT/TERM；即使断电，`/data/config.shotbak.*` 还在，可手工恢复。

---

## 二、批 0 拆成 0a / 0b（采纳）

| 子批 | 内容 | 性质 | 验收 |
|---|---|---|---|
| **0a** | 只加 `Z4OS_SHOT_EXIT`（截图后 `running = 0`，**不裸 exit**，保留 session_save/DRM 收尾）；部署 + 拍 1 张图验证进程能自己退出 | 测试钩子，2 行 | 截图生成 + 进程退出码 0 + 前端能重启 |
| **0b** | `git init` + `frontend/src/app.c` + `frontend/include/z4os.h`/`theme.h` + Makefile + tools/ + baseline | 结构移动 | 编译 0 新警告 + 截图矩阵全绿（按上表分级） |

> 0a 单独 commit 的价值：0b 出问题时可干净回到"已知可用的 0a"。

**当前状态**：0a 代码已完成（`running = 0` + 0 警告编译通过，二进制 312,320 字节），**等设备上线后部署验证**。

---

## 三、拉图同时拉日志（采纳）

`shots.sh` 每张图：设备端 stderr 重定向到 `/tmp/<name>.log`，图与日志一起拉回：

```sh
shot() {
  _n=$1; shift
  ssh -i "$KEY" "$HOST" "cd $BINDIR && env $* Z4OS_SHOT=/tmp/$_n.png Z4OS_SHOT_EXIT=1 ./app 2>/tmp/$_n.log"
  ssh -i "$KEY" "$HOST" "cat /tmp/$_n.png" > "$OUT/$_n.png"
  ssh -i "$KEY" "$HOST" "cat /tmp/$_n.log"  > "$OUT/$_n.log"   # 崩溃/警告只有日志里有
}
```
批次结束扫一遍 `*.log` 里的 `slow render`、`GL`、`error`、`Segmentation`。

---

## 四、PC 侧依赖（已确认）

```
python3 3.14.4 · PIL + numpy OK   → diff.py 可用
gcc 15.2 · git 2.53              → 可做 host 语法/编译检查
SDL2 有 / SDL2_ttf 缺            → host 完整构建暂不可用（需 apt install libsdl2-ttf-dev）
```
设备上没有 python3 —— diff.py 只在 PC 跑，没问题。

---

## 五、今天开工顺序（更新）

1. **0a**（已完成代码）：设备上线 → 部署 → 单张截图验证 → commit
2. **0b**：git init + 目录 + 头文件 + Makefile + shots.sh/diff.py/profile → 拍基线（分级门禁）
3. 批 1 起按 v3.3 手执行

---

## 六、2026-12-12 执行进度

### 批 0a（已完成）

- 代码：`Z4OS_SHOT_EXIT=1` → 截图后 `running = 0`（走正常收尾，不裸 exit）
- 设备验证：进程 **2.25s 自行退出，退出码 0**，截图 138KB，日志 `shot ->`，前端恢复 active
- commit：`9a97292 0a: 加 Z4OS_SHOT_EXIT 测试钩子`

### 批 0b（已完成）

- 结构：`frontend/src/app.c` + `frontend/include/z4os.h` + `frontend/include/theme.h` + `Makefile`（host / dev 双目标）
- **二进制与 baseline 逐字节一致**（MD5 `a6df2682…`），证明是纯结构移动
  - 技巧：`-ffile-prefix-map=src/app.c=z4os-shell.c` + 绝对 vendor include，消除 `__FILE__` 差异后 md5 相等
- git：`git` 目录放 WSL 原生盘 `$HOME/z4os/frontend-git.git`（`/mnt/g` 上 `git init` 会因 chmod 失败）；包装脚本 `frontend/tools/git.sh`
- commits：`fd4c165 0b`、`f397b9c 0b-2`

### 截图工具与门禁（已完成并实测）

- `frontend/tools/shots.sh`：22 张矩阵、固定 profile、`trap` 还原 `/data/config`、图+日志一起拉回
- `frontend/tools/gate.sh`：A 级容差 0 / B 级 0.05% / C 级仅报告
- `frontend/tools/diff.py`：裁 HUD、打印 bbox
- 实测（同一二进制跑两遍）：**A 级 7 张全部 0 像素差，B 级 5 张全部 0 像素差**，`sysinfo` 仅 0.02%、`wifi` 0.2%（C 级，符合预期）
- 修正：`Z4OS_SETLOCK=12` 无效（锁定索引只有 0..6）→ 改 `setlock_5`；去掉看不出差异的 `focus3`；所有截图统一注入 `XDG_RUNTIME_DIR/SDL_VIDEODRIVER/LD_LIBRARY_PATH`

### 下一步

批 1（叶子模块：sysfs/json/platform/gfx/text/theme/i18n/coreopts/display）开始前，先确认新基线已重拍完成。


---

# 拆分完成报告（2026-12-12 19:05）

## 最终结构

```
src/  43 个 .c，共约 6,100 行
include/  z4os.h（497 行：类型/宏/全局 extern/原型）、theme.h、stb_common.h
app.c  687 行：main / on_term / check_stack_error / ccpy
Makefile  host（make）+ 设备交叉（make dev，自动收集 src/*.c）
tools/  split_batch.py（分批拆分器）、shots.sh、gate.sh、diff.py、profile/、git.sh
```

模块清单（43）：app、action、apps_scan、coreopts、cover、cpu、display、favorites、gamma、gfx、gpu、hud、i18n、input、json、launch、library、nav、osk、platform、ports、recent、render、settings、sfx、sysfs、text、theme、toast、ui_about、ui_apps、ui_dirs、ui_emu、ui_games、ui_home、ui_inputtest、ui_other、ui_power、ui_settings、ui_sysinfo、ui_wifi、vt、wifi

## 分批验证结果（每批都过四关）

| 批次 | 内容 | 二进制 | 警告 | 冒烟 | 截图门禁 |
|---|---|---|---|---|---|
| 批 1 | 叶子模块 9 个（sysfs/json/platform/gfx/text/theme/i18n/coreopts/display） | 315,056 | 0 | 13/13 | A/A2/B 全过 |
| 批 2 | 数据服务 17 个（library/ports/apps_scan/cover/hud/favorites/recent/input/settings/gamma/sfx/toast/osk/wifi/vt/cpu/gpu） | 331,128 | 0 | 13/13 | 全过 |
| 批 3 | 页面 12 个（ui_*） | 333,192 | 0 | 13/13 | 全过 |
| 批 4a | 状态机（nav/action/launch） | 333,616 | 0 | 13/13 | 全过 |
| 批 4b | 渲染（render/bg_build/prewarm_*） | 333,864 | 0 | 13/13 | 全过 |

最终：`make dev` **0 警告 0 错误**；部署二进制与本地 MD5 一致（`398217978f68…`）；设备前端 active。

## 工具与流程

- `frontend/tools/split_batch.py`：按 JSON 批次规约搬函数（生成模块 `.c`、迁移原型、更新 app.c）
- `frontend/tools/shots.sh` + `gate.sh`：A 级 0 容差 / A2 OSK 0.01% / B 级 0.05% / C 级只报告；固定 profile 隔离 `/data`
- `frontend/tools/git.sh`：git 目录在 WSL 原生盘（`/mnt/g` 不支持 chmod）
- 跨模块符号：`tools` 里没有自动导出时，用"编译错误 → 去 static + 补原型"的循环处理（本次共导出 reg/focus_find 等 9 个函数）

## 本次拆分踩过的坑（都已修）

1. **NEMUS/NSYS 字面量算错**：EMUS 实际 6、SYS 24；错写成 7/23 导致模拟器磁贴整体错位 → 截图门禁抓到
2. **extern 数组不能一律去维度**：模块里 `sizeof()` 需要完整类型，显式维度必须保留
3. **static 原型会“传染”内部链接**：定义处去掉 `static` 后，若前面还有 `static void f();` 原型，符号仍是 local → 链接 undefined
4. **头文件注释被字符串替换拆断**：`/* ---- 标题 ---- */` 里插入原型导致后续原型被注释掉 → 隐式声明
5. **STB 实现只能一个 TU**：`stb_common.h` 只提供声明，实现固定在 app.c；`icons.h` 仅 theme.c 需要
6. **拉图要按图片完整性重试**：设备 SSH 偶发 reset，PIL 解码校验 + 最多 4 次重试 + ssh 存活探测
7. **dev target 必须收集 src/*.c**：只写 app.c 会链接不到模块符号

## 下一步

- 拆分本身已完成，后续新功能直接加模块
- 可选清理：把仍留在 app.c 的 `check_stack_error` 归类到 platform/自检模块；把 `z4os.h` 里的全局 extern 按模块拆成小头文件（v3.3 批 5 的 ctx 收口）
- z4run 的 P0/P1（libretro.h 断言、GLCHECK、绝对节拍）仍未做


---

# 拆分后整理（2026-12-12 19:20）

| 项 | 处理 | 结果 |
|---|---|---|
| app.c 独占全局 | 17 个（O0~P3、got_term、ev_count…）改回 `static`，从 z4os.h extern 列表移除 | 封装回收 |
| 头文件拆分 | 原型按域拆成 `proto_gfx.h`(54) / `proto_data.h`(63) / `proto_sys.h`(44) / `proto_ui.h`(31) / `proto_core.h`(16)，z4os.h 只 include 它们 | z4os.h 497 → **271 行** |
| check_stack_error | 从 app.c 移到 `platform.c`（平台自检层） | app.c **658 行**（只剩 main/on_term/ccpy） |

验证：`make dev` **0 警告 0 错误**；冒烟 **13/13**；截图门禁 A/A2/B 全过（本次 OSK 也 0 像素差）；部署 MD5 `1edcd12c5963…`。
