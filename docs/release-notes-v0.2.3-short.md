# Z4OS v0.2.3（短版 Release Notes）

## 中文

v0.2.3：设置页与整体体验更新 + 系统 v55 对接。

**设置页**
- 分类改为 显示 / 声音 / 网络 / 系统 4 类，焦点移到分类即切换（无需按 A）；去掉没用的“手柄”页
- 声音页新增 **音频输出：立体声 / 单声道**（默认单声道；对接 `z4os-audio get/set`，启动读状态不再覆盖用户设置）
- 系统页新增 **RGB 灯效**（关 / 彩虹流光 / 呼吸 / 静态，A 循环）+ **RGB 亮度**（0–100）
- 网络页 SSH 开启时明文显示登录信息（账号/密码一行）；去掉“A 切换”提示
- 焦点框、滑块、设置值、选项卡统一为浅蓝 **#6EC0E6**；焦点框与滑块间距/行距调整
- 右侧选项按左直接回到当前分类标签；待机时间焦点框居中对齐

**画面**
- 封面圆角统一：边框/阴影/标题渐变用同一半径；封面焦点框圆角同心、外扩 2px 不再夹黑线
- 16:9（1280×720）宽屏：网格高度封顶、多一列（游戏 5 列 / 首页 6 列 / 方块 6 列）

**修复**
- 游戏页翻页顺序错乱 / 无法下滚（`grid_fr` 列数）
- 偶发触发两次导航音（`focus_idx` 旧逻辑）

**系统 v55（随 `system/` 同步）**
- `z4os-audio`（单声道下混）、`z4os-rgb` v2（多灯效/亮度/持久化）、`power:red` 红灯（充电中/≤10% 亮）
- FFmpeg 6.1.5 + rkmpp 硬解/硬编、cpuclk PMU、低电量保护（沿自 v0.2.2）

## English

v0.2.3: settings & UX refresh, plus system v55 integration.

- Settings: four categories (Display/Audio/Network/System) switch on focus (no A press); gamepad page removed
- Audio output: Stereo / Mono (default Mono; `z4os-audio get/set`; startup reads state, never overwrites user choice)
- RGB effect: Off / Rainbow / Breath / Static (A cycles) + RGB brightness 0–100 (`z4os-rgb` v2)
- Network: plaintext SSH login info on one line when SSH is on; removed the “A switch” hint
- Accent color switched to light blue **#6EC0E6**; tighter slider label/track gap and spacing; focus ring aligned
- Left on a right-side option returns to the current category tab; standby focus ring centred
- Cover corners unified (border/shadow/title scrim share the cover radius); cover focus ring concentric with 2px expansion
- 16:9 (1280×720): height-capped grids and one extra column (games 5, home 6, tiles 6)
- Fixes: games page scroll/order (`grid_fr` columns); occasional double navigation sound
- System v55: `z4os-audio` mono downmix, `z4os-rgb` v2 (effects/brightness/persistence), `power:red` LED (charging or ≤10%); FFmpeg 6.1.5 + rkmpp
