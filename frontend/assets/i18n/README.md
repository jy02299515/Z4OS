# Z4OS UI 多语言（i18n）— English (en-US)

> 与现有核心选项中文词典 **分开**：`frontend/src/i18n.c` / `include/i18n_state.h` / `apps/emulators/conf/coreopts_zh.txt` 保持独立，本目录只放 UI 语言包，不混入核心选项/用户数据/日志。

## 文件
- `ui.en-US.txt` — 英文 UI 词典（tracked 源）；**改这里**，然后 `sh tools/i18n/sync-to-apps.sh` 同步到 `apps/assets/i18n/`。
- 运行时读取 `${Z4OS_I18N_DIR:-/apps/assets/i18n}/ui.en-US.txt`；`zh-CN` 直接使用源码中文，**不建** `ui.zh-CN.txt`（避免两份中文漂移）。
- 缺失/损坏/缺条目 → 回退中文源串（不改写已保存的 `lang`）。

## 词典格式（flat UTF-8）
- 一行一条 `key=value`；按**第一个 `=`** 分割；值可含 `=`/`#`，加载时去首尾空白。
- `#` 行首注释、空行忽略；容忍 CRLF/BOM；**不支持转义/多行**（长文另文件）。
- `key` = UI 源中文串的**精确文本**（标点/空格/全角符号/`%` 一致）；源中文改动时须同步改 key，否则回退中文。
- 上下文歧义用 `ctx|source=value`，调用点 `ui_tr_ctx("home.favorites","收藏")`；`ui_tr()` 只查无 ctx 条目。
- 带 `%` 的是 printf 模板：`%s`/`%d`/`%%` 的**顺序、类型、数量**必须与中文模板完全一致（C printf 不可重排）；需要不同语序时改写句式。
- 重复 key 保留第一条并警告；坏行/空值跳过并警告；文件上限 64KiB、条目上限 512；单条 key ≤256B、value ≤512B。

## 用法（调用点显式，不在 text 层自动查表）
```c
const char *label = ui_tr("收藏");            /* 测量与绘制用同一个译文指针 */
text_b(label, x, y, 20, C_TXT);
int dots_x = x0 + text_w(ui_tr_ctx("home.favorites", "收藏"), 20) + px(16);

char cnt[96];
ui_fmt(cnt, sizeof cnt, "共 %d 个", z4s_lib->nfilt);   /* 翻译模板后 printf，不要翻译成品 */
text(cnt, x, y, 13, C_DIM);
```
- 禁止在 `text_tex_b/text_w/text_w_b/text_hh` 内全局自动查表：会误译游戏名/文件名/SSID/阅读器内容/核心选项，且宽度/图标首字不一致。
- 不要原地改写 `TABS/SYS/POWERS/CPU_MODE_NAME/RGB_FX_NAME` 等数组（还用于匹配/token）；只在显示点 `ui_tr()`。
- `ui_emu.c` 的 `zh_key()/zh_val()` 是核心选项词典，**不经过 UI 包**；英文模式何时绕过它由核心选项阶段单独决定。
- 不用 `ui_tr()` 的：ROM/游戏/软件/文件名/路径、SSID/密码、阅读器文本、技术 token（`开/关` 若作为协议值也不可译；当前 `wifi.c` 的开关 token 在协议解析中，不在 UI 调用点翻译）、核心项名/值、日志。

## 语言设置 / 生效
- `settings.json` 字段 `"lang":"zh-CN"|"en-US"`（默认 `zh-CN`，旧 JSON 无字段 → 中文）。
- 入口：**设置 → 系统 → 语言 / Language**（`简体中文` / `English`）；A 切换即保存，**下次启动生效**（toast 提示）。
- `Z4OS_LANG=en-US`（或 `en`）仅调试覆盖：优先级 有效 env > 已保存 `lang` > 默认 zh-CN；不写回设置。
- `Z4OS_I18N_DIR` 仅测试/离屏用，覆盖词典目录。
- 首期（Batch 1）范围：壳层/HUD、设置、其他、系统信息、电源、空卡、eMMC 入口、空态、toast、首页/游戏/搜索基础；文件管理/Wi-Fi 弹窗/关于/目录帮助/核心设置/OSD/eMMC 工具内部留后续阶段。

## 维护/验收
- 改词：只改 `ui.en-US.txt` → `sh tools/i18n/sync-to-apps.sh` → 提交 tracked 源；`apps/assets/i18n/` 是载荷（被 gitignore，勿手改）。
- `apps-payload.txt` 必须含 `apps/assets/i18n/ui.en-US.txt`（漏了 → 设备静默回退中文）。
- 测试：`frontend/tests/unit/test_ui_lang.c`（加载/ctx/format/回退/非法 env/重复/坏行）；`make test`；`make` clean `-Werror`；host/设备截图对比 zh/en（1024×768、1280×720）。
- 新增条目时建议跑 `python3`/grep 对账：所有 `ui_tr("…")` / `ui_fmt("…"` 的第一参数都应出现在词典（除有意回退的）。


## 长文（Batch 2B-B）
- `about.en-US.txt` — 关于页英文长文（独立 RFC；运行时 `/apps/assets/i18n/about.en-US.txt` 优先，缺则回退 `/apps/assets/legal/about.txt` 中文）
- `dirs.en-US.txt` — 目录帮助英文长文（运行时 `/apps/assets/i18n/dirs.en-US.txt` 优先，缺则回退 `/apps/assets/help/dirs.txt` 中文）
- 长文不进短 UI 词典；每行 ≤110 字节（页缓冲 128B/行；about 12 行/页、dirs 13 行/页）；中文原文优先/法务审校待做（英文仅供便利，中文为准）。
- `tools/i18n/sync-to-apps.sh` 同步目录下所有 `*.txt`（ui/about/dirs）；`apps-payload.txt` 已含三文件。


## OSD（Batch 2B-OSD，2026-12-24）
- **Sway OSD daemon**（`frontend/z4os-osd.c`）：`osd_en()` 每次按 `Z4OS_OSD_LANG`/`Z4OS_LANG`（测试）> `/data/config/settings.json` 的 `lang` 选文案；5 条 toast + `Volume`/`Brightness` 标签；daemon 常驻跨 UI 重启，读 settings 实时生效。
- **KMS 回退**（`frontend/z4run.c`）：`run_lang_en()` 同样读 settings；英文时优先 `/apps/frontend/ui/en/<name>.png`（缺则回退中文 `/apps/frontend/ui/<name>.png`）；资源源 `frontend/assets/osd-en/`（26 PNG；生成器 `tools/i18n/gen-osd-en.py`；README 在其目录）。
- **主 UI 内嵌音量兜底**：`input.c draw_volume_osd()` 用 `ui_fmt("音量 %d%%")` → `Volume %d%%`（catalog）；正常 Sway 由 daemon 绘制。
- 同步：`tools/i18n/sync-to-apps.sh` 同步 `*.txt`（3）+ `osd-en/*.png`（26）=29 files；`apps-payload.txt` 含 26 个 `apps/frontend/ui/en/*.png`。
- KMS z4run 路径尚未在 KMS 游戏内实测（AIS 当前 Sway）；Sway OSD 已真机验证（`ais-i18n-osd-*`）。
