# Z4OS v0.2.1（短版 Release Notes）

## 中文

v0.2.1 修复版（在 v0.2.0 基础上）：

- **修复偶尔触发两次导航音效**：删除 `focus_idx` 变化自动播音效的旧逻辑（与手柄方向键显式播放重复），慢帧时不再双响
- 键盘方向键改为与手柄一致：`nav_moved` 才播音效
- 版本号 0.2.1（关于页 / 系统信息 / 设置页）

包含 v0.2.0 全部内容：文件管理器、搜索+拼音、查看器、GBK 文件名、JPEG 封面缩略图、/data 配额、存档迁卡、长按连发、FFmpeg 6.1.5 + rkmpp。

## English

v0.2.1 patch release on top of v0.2.0:

- **Fix occasional double navigation sound**: removed the legacy "play sfx when focus_idx changes" block that duplicated the gamepad d-pad sfx (only leaked on slow frames past the 45ms dedupe)
- Keyboard arrows now use the same `nav_moved` rule as the gamepad
- Version bumped to 0.2.1

Includes everything from v0.2.0: file manager, search + pinyin initials, text/image viewers, GBK filenames, JPEG cover thumbnails, /data quotas, saves on ROM card, long-press repeat, FFmpeg 6.1.5 + rkmpp.
