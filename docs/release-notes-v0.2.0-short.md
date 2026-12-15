# Z4OS v0.2.0（短版 Release Notes）

## 中文

v0.2：易用性大更新——文件管理、搜索、查看器、封面与存储优化。

- **文件管理器**（其他页）：ROM 卡浏览/复制/移动/删除/重命名/新建文件夹；进度条 + B 取消
- **搜索**：虚拟键盘输入子串，支持拼音首字母（`sed`→塞尔达）；焦点落在结果
- **查看器**：文件管理器 A 打开 txt/md/log（UTF-8/GBK）与 png/jpg/bmp 图片
- **GBK 文件名**：EE 卡中文名称正常显示（自带映射表）
- **封面缩略图 JPEG**：165KB→27KB/张，翻页命中 ~60ms
- **/data 配额**：日志 ≤32MB 自动裁到 16MB、缩略图 ≤4096 张/128MB
- **存档全部在 ROM 卡**：PS2 memcard/savestate、Dolphin GC/Wii NAND/GCI
- **长按连发**：方向键 400ms 触发、180ms/步，到边静音，带音效
- **系统侧**：FFmpeg 6.1.5 + rkmpp 硬解（H.264/HEVC/VP8/VP9）与 H.264 硬编；低电量保护、cpuclk PMU 版

已知：Wii/PS2 个别模拟器 Vulkan 偶发卡死（系统侧）；ROM 卡 12 个隐藏 `.z4os-old-*` 空目录待 fsck。详见仓库 `docs/`。

## English

v0.2: usability update — file manager, search, viewers, cover & storage optimizations.

- **File manager** (Other tab): browse/copy/move/delete/rename/mkdir on the ROM card; progress bar + B to cancel
- **Search**: OSK text input + pinyin initials (`sed` → 塞尔达); focus lands on results
- **Viewers**: open txt/md/log (UTF-8/GBK) and png/jpg/bmp from the file manager (A)
- **GBK filenames** on EmuELEC cards; **JPEG cover thumbnails** (165KB → ~27KB)
- **/data quotas**: logs auto-trim 32MB→16MB; thumbnails capped at 4096 files / 128MB
- **All saves on the ROM card**: PS2 memcards/savestates, Dolphin GC/Wii NAND/GCI
- **Long-press repeat**: 400ms delay, 180ms/step, silent at edges, with sfx
- **System**: FFmpeg 6.1.5 + rkmpp hardware decode (H.264/HEVC/VP8/VP9) and H.264 encode; low-battery guard; cpuclk PMU

Known: occasional emulator Vulkan hangs on some titles; 12 hidden empty `.z4os-old-*` dirs on the ROM card (fsck recommended).
