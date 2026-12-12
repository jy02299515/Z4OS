# z4run 加固记录（2026-12-12）

> 依据：`frontend-源码研究/z4run-分析评估-2026-12-11.md`（8.0/10）与我方核实报告
> 方式：保守方案、六阶段、每阶段单独验证 + 单独 commit
> 结论：6 个阶段全部通过；顺带被 GLCHECK 抓到一个初始化期 GL 错误

---

## 一、最终状态

| 项 | 值 |
|---|---|
| `frontend/z4run.c` | **2,292 行** / 二进制 **165,032 字节** |
| `frontend/z4run_min.h` | **179 行**（手抄 ABI + **16 个 `_Static_assert`** + 版本说明） |
| getenv | 直接调用 **1** 处（在缓存 helper 内），其余 **74** 处走 `env_str()` |
| 编译 | `make dev-z4run` **0 警告 0 错误**（首次纳入 `-Wall -Wextra`） |
| 冒烟 | 13/13 |
| 实机 | GBA **59.3~59.5 fps / underrun 0**；N64（hw 核心）39 fps 正常 |

## 二、六个阶段

| 阶段 | 内容 | 验证 | commit |
|---|---|---|---|
| 1 | `frontend/z4run_min.h`：手抄结构体集中 + 16 个 `_Static_assert` + ABI 版本记录；运行期 `retro_api_version` 校验；修掉 9 条历史警告 | GBA 59.1fps；日志 `core API version=1 (OK)` | `7982429` |
| 2 | `env_str()` 环境变量缓存：71 处 getenv → 一次缓存（`hw_present` 每帧 15 次 environ 扫描消失） | 59.1~59.4fps / underrun 0；调试开关（SHOT/TEST_STATE/TRACE）仍生效 | `a0feb48` |
| 3 | `AUTO_DISP` 改为早期扫描（60~300 帧、每 30 帧）+ 几何变化重扫；新增 `Z4RUN_AUTO_DISP_ALWAYS=1` 恢复旧行为 | N64 hw 路径 38~40fps 正常 | `378ce3f` |
| 4 | `Z4RUN_GLCHECK`：present 后 + 核心 `retro_run` 后双点检查，错误只打前 10 条；含历史残留归因 | **抓到初始化期一次性 0x0506**（GL_INVALID_FRAMEBUFFER_OPERATION），稳态 0 错误 | `a87af91` |
| 5 | 固定节拍改 `clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME)` 绝对 deadline | 59.1fps / underrun 0 | `6f536c3` |
| 6 | 删除 `Z4RUN_AUDIO_CLOCK` 分支（一直"默认关、注释有问题"）；underrun 口径注释；几何变化强制清 2 帧 | GBA 59.3~59.5 / underrun 0；N64+CLEAR_FBO 正常 | `7bd3a5d` |

## 三、被新工具抓到的问题

**GLCHECK 首跑就报 `0x0506`**。加"present 前清空 + 核心侧检查"做归因后确认：
- 属**初始化阶段一次性遗留错误**（多为 FBO 建立/首次上下文切换），不是每帧；
- 稳态（retro_run 后、present 后）都是 0 错误；
- 现在 `Z4RUN_GLCHECK=1` 会打印一次 "present 前存在历史 GL 错误 0x0506（多为初始化一次性）"，之后不再刷。

> 这条印证了评估报告的说法：**这类错误就该被一行 glGetError 抓住**。

## 四、保留的调试开关（更新后）

| 开关 | 用途 | 备注 |
|---|---|---|
| `Z4RUN_TRACE` | viewport/scissor/FBO 状态 + 9 点采样 | 仍可用 |
| `Z4RUN_TRACE_INPUT` | 输入 ID 去重打印 | |
| `Z4RUN_FBO_SCAN` | 非黑包围盒扫描 + dump raw | |
| `Z4RUN_DUMP_FBO=path` | 一次性 dump FBO 为 BMP | |
| `Z4RUN_SHOT=path` + `Z4RUN_SHOT_FRAME=N` | 截图 | |
| `Z4RUN_GLCHECK=1` | **新增**：present/核心双点 GL 错误检查 | 建议排查 GL 问题时开 |
| `Z4RUN_AUTO_DISP` / `Z4RUN_AUTO_DISP_ALWAYS` | 子区域自动检测 / 恢复每秒扫描 | 后者是旧行为 |
| `Z4RUN_CLEAR_FBO` | 每帧清 FBO | 几何变化已自动清 2 帧 |
| `Z4RUN_VOL_TEST` / `Z4RUN_TEST_STATE` | 音量/存档测试 | 仅调试 |
| `Z4RUN_AUDIO_CLOCK` | **已删除** | 固定节拍更可预测 |

## 五、还没做的（可选，非必须）

| 项 | 价值 | 成本 |
|---|---|---|
| `debug.c` 抽取（把 6 个探针从 `hw_present` 热路径搬走，present 282 → ~120 行） | 中（可读性） | 1~2h + 日志逐行对比 |
| `audio.c` 抽取（环形缓冲 + 回调 + 统计） | 低 | 1h |
| `hw.c` 抽取（hw_init/resize/present） | 低（与 SDL 上下文强耦合） | 2h，风险最高 |

> 按评估报告的建议：**z4run 不需要"拆 15 个文件"，需要"减负"**——本轮的 6 项已经减掉了
> 周期性同步点、每帧 getenv、透明开关和误导性 pacing 分支。剩下的三个抽取属于"更易读"而非"更正确"。


---

# 附：抽取进展（2026-12-12 20:15）

| 块 | 状态 | 说明 |
|---|---|---|
| `frontend/z4run.h` | ✅ 完成（阶段 7a） | 84 个文件级 static → extern；`EnvEnt` 命名结构体；行为不变（59.1fps / underrun 0 / 冒烟 13/13） |
| `frontend/z4run_audio.c` | ✅ 完成（阶段 7b） | `audio_cb` / `audio_batch` / `audio_sample` 纯搬；59.0fps / underrun 0 / 冒烟 13/13 |
| `frontend/z4run_debug.c` | ⏸ 延后 | `dump_fbo_bmp` 等函数用括号匹配抽取时会被字符串/注释干扰导致截断；且 `hw_present` 里的 TRACE 块与 `du/dv/v0` 等局部变量耦合，必须连逻辑一起改。适合单独一轮"先手改块、再搬" |
| `frontend/z4run_hw.c` | ⏸ 延后 | `hw_present` 309 行，内嵌 auto_disp/TRACE/SHOT/FBO_SCAN 四个探针；整函数搬动风险最高，建议放在 debug 块拆干净之后 |

## 当前结构

```
z4run.c        2,266 行（main/env/input/save/display/hw/overlay/toast/vol）
z4run_audio.c     34 行（环缓冲 + 回调 + 统计）
z4run.h           99 行（全局 extern + 音频/调试原型预留）
z4run_min.h      179 行（手抄 ABI + 16 个 static assert）
```

MD5（本地 = 设备）：`da753730480ea21813dd20725fe6220b`，前端 active。

## 下次做 debug/hw 的建议顺序

1. **先改逻辑再搬**：把 `hw_present` 里的 TRACE 块改为调用 `debug_trace_uv(du, dv, v0)` 等带参函数（这一步是改代码，单独提交、单独验证）；
2. 探针全部变成函数后，再把 `debug_*` / `dump_fbo_bmp` / `signal_backtrace` 搬进 `frontend/z4run_debug.c`（纯搬，用 `Z4RUN_TRACE=1` 日志逐行对比）；
3. 最后搬 `hw.c`（`hw_init/hw_resize/hw_present/hw_context_destroy` + `calc_viewport` 等），用 N64（hw 核心）+ GBA（软件核心）双路验证 + `Z4RUN_GLCHECK=1`。


---

# 附二：三块抽取完成（2026-12-12 19:50）

## 最终结构

| 文件 | 行数 | 内容 |
|---|---|---|
| `frontend/z4run.c` | **1,521** | main / env 回调 / 输入 / 存档 / 设置 / 显示选项 / toast / 音量 OSD |
| `frontend/z4run_hw.c` | 493 | GLES 上下文、FBO、着色器、叠加层、`hw_init/resize/present/context_destroy`、`calc_viewport` |
| `frontend/z4run_debug.c` | 319 | 7 个探针（fbo_scan/auto_disp/dump/trace×3/shot）+ `dump_fbo_bmp` + `glcheck_*` + 信号回溯 |
| `frontend/z4run_audio.c` | 37 | 环形缓冲 + SDL 回调 + 欠载/丢弃统计 |
| `frontend/z4run.h` | 164 | 全局 extern + 各模块原型 |
| `frontend/z4run_min.h` | 178 | 手抄 ABI + 16 个 `_Static_assert` |

二进制 178,720 字节；`make dev-z4run` **0 警告**。

## 抽取步骤（7a~7d，每步单独 commit + 验证）

| 阶段 | 内容 | 验证 |
|---|---|---|
| 7a | `frontend/z4run.h` + 84 个全局 extern | 59.1fps / underrun 0 / 冒烟 13/13 |
| 7b | `frontend/z4run_audio.c` 纯搬 | 59.0fps / underrun 0 / 冒烟 13/13 |
| 7c-1 | 把 `hw_present` 里 7 个探针抽成函数（**逻辑改动**，单独提交） | N64：TRACE 5/5/5、SHOT 2.3MB、GLCHECK 1 |
| 7c-2 | `frontend/z4run_debug.c` 纯搬 12 个调试函数 | 同上 + GBA 59.1fps + 冒烟 13/13 |
| 7d | `frontend/z4run_hw.c` 纯搬 12 个渲染函数 | GBA 59.1fps；N64 TRACE/SHOT/GLCHECK 正常、38.4fps；冒烟 13/13 |

## 这次踩的坑

1. **朴素括号匹配会被字符串/字符干扰**（`'B'`、格式串里的 `{}`）→ 写了识别字符串/注释的匹配器，`dump_fbo_bmp` 才没被截断
2. **跨文件的静态函数/宏都要显式暴露**：`env_str`、`HW_VS/HW_FS`、`GL_DRAW_BUFFER0`、`GL_DEPTH_STENCIL_ATTACHMENT`
3. **多行函数声明生成原型会截断**（`calc_viewport`、`hw_get_fbo_cb`）→ 原型必须按参数表配对生成
4. **`_GNU_SOURCE` 必须写在 include 前**（`dladdr/Dl_info`）；每个使用它的 .c 都要单独定义
5. **`hw_present` 里的 TRACE 块与局部变量耦合**（`du/dv/v0`、`ow/oh`）→ 必须先改成带参函数再搬，不能纯搬

## 验收（现状）

```
make dev-z4run     0 警告 0 错误
GBA（软件核心）     59.1 fps / underrun 0
N64（硬件核心）     38.4 fps / TRACE 5+5+5 / SHOT 2.3MB / GLCHECK 1（初始化期）
冒烟               13/13
部署               MD5 本地=设备 a31753ab…（注：最终 7d 为 178,720 字节）
```
