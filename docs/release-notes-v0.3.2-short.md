# Z4OS v0.3.2（短版 Release Notes）

> 2026-12-19 · Moonlight 串流 + KRKR2 启动修复 + 兼容宏清零 + 音频 drop 统计

## 中文

v0.3.1 之后的功能 + 质量版本（无破坏性变更）。

### 新功能：Moonlight 串流（PC → 掌机）

- **软件页新增「Moonlight」入口**：`/media/roms/APPS/Moonlight/`（`config.json` + `icon.jpg` + `run.sh`；图标为用户提供）；客户端在 `apps/emulators/moonlight/`
- 客户端：**moonlight-embedded 2.7.1** 官方源码 + ROCKNIX rkmpp 补丁（`h264_rkmpp` 硬解 / NV12 渲染）+ Z4OS 修改：
  - 去掉 avahi/mDNS（固定 IP）；SDL 音频在主线程初始化
  - **默认软件 H.264 解码**（`MOONLIGHT_FORCE_SW=1`）：rkmpp 遇到 errinfo 帧会返回 `AVERROR_UNKNOWN` 且永久不出帧（冻屏），软解 1024×768@30 稳定；另加解码出错 `flush + LiRequestIdrFrame()` 恢复补丁（0.8s 限频）
  - 音频低延迟：SDL `want.samples` 4096→1024（≈21ms），`SDL_QueueAudio` 队列上限 120ms（超限丢积压保实时）
  - 静态链 OpenSSL 3.6.5 / Opus 1.6.1 / curl 8.11.1；依赖系统 SDL2 / FFmpeg 6.1.5(+rkmpp) / ALSA / libevdev / libudev / expat / uuid
  - 许可：GPL-3.0（`apps/emulators/moonlight/licenses/`，含 OpenSSL/Opus/curl 版权）；补丁与构建记录 `apps/emulators/moonlight/{README.md,BUILD.md,patches/}`
- 默认参数（2.4GHz 弱 Wi-Fi 调优）：**1024×768 @ 30fps / 2500kbps / h264 / FEC(`remote=yes`) / packetsize=1024**；4:3 面板防拉伸（1280×720 会被拉宽）
- 主机侧（不随仓库分发）：Sunshine 便携版 + 防火墙 + ViGEmBus 1.22.0 + 配对；掌机密钥在 `/data/moonlight/.cache/moonlight`
- 已知：弱 2.4G 环境下不要调回 60fps/12Mbps；其它游戏串流无声多为 Windows per-app 音频绑定（把该游戏输出设为“默认”）；商业 KRKR 游戏仍见下

### KRKR2 启动链修复

- `run.sh`：有 `data.xp3` 时直接传 **data.xp3**（传目录会 `Cannot find storage startup.tjs`）
- 补 **cp932 gconv**：设备 `/usr/lib/gconv` 为空 → `Invalid or unsupported charset: cp932`；随包 Debian glibc 2.41 arm64 gconv（256 文件/20MB，`GCONV_PATH`）
- 字体：`HOME=/data/krkr2` + 自动种子 `fonts/NotoSansCJK-Regular.ttc`（来自 wqy-zenhei）+ `cd $HOME` → 消除 `Could not found any font`
- 验证：最小纯文本 `startup.tjs` 可正常加载执行；**商业加密/补丁脚本**（如 9-nine- 新章中文补丁）仍 `startup failed: corrupted execution file` → 属游戏兼容（依赖 Windows DLL/补丁 exe），需 Wine+box64；不是前端/引擎启动链问题
- 许可：`legal/licenses/glibc-gconv.copyright.txt`；manifest 已记

### 代码质量

- **兼容宏清零**（测试反馈）：删除 `z4os.h` 末尾 124 个访问器宏 + `prewarm_done` 特殊宏（11935→4905 字节）；39 个 `.c` 共 1503 处改为函数内局部状态指针（如 `NavState *z4s_nav = nav_state(); z4s_nav->tab`），共 193 个 `z4s_*` 声明；移除 5 处 `Z4OS_NO_COMPAT_MACROS` 开关；`module-boundaries.md`/state 头注释同步
- **`z4run_ring` drop 统计修正**：缓冲满/只够半帧时由 `drop += 1` 改为 `drop += frames - i`（未入队帧数全计入）；`test_ring` 新增多帧丢弃用例（空环推 10 帧收 3 帧 → drop=7；部分满 → drop=6）
- 顺手消 `library.c` 两条 `-Wrestrict`
- 验证：`make dev` 零警告；`make test` + `make test SAN=1` 9 组全过；`z4os-ui` 465568B（md5 `e0306a25583221ce1474944a4e5746d3`）、`z4run` 185544B（md5 `d2e97bbdc5418c0fd16e4db7bec821fc`）

### 升级方式

- 源码 / 完整版仓库：main 到 **`v0.3.2`**（含 `apps/` + `legal/`，同 v0.3.0 完整版结构）；Release 资产 `z4os-v0.3.2.tar.gz` / `z4os-v0.3.2.zip`
- 只升级现有设备：
  1. 替换 `/apps/frontend/z4os-ui`（md5 `e0306a25…`）与 `/apps/frontend/z4run`（md5 `d2e97bbd…`）
  2. 新增 `/apps/emulators/moonlight/`（`bin/ lib/ etc/ share/ run.sh`，约 14.3MB）
  3. 新增 `/media/roms/APPS/Moonlight/`（`config.json`、`icon.jpg`、`run.sh`；或从 `apps/emulators/moonlight/z4os-app/` 拷贝）
  4. 更新 `/apps/assets/legal/about.txt`（0.3.2）
  5. `systemctl restart z4os-frontend`
- 版本号：`0.3.1 → 0.3.2`（设置页 / 系统信息 / 关于页）

---

## English

v0.3.2 (2026-12-19) — Moonlight game streaming, KRKR2 launch fixes, compatibility-macro cleanup, audio-drop accounting:

- **Moonlight streaming (new)**: software-page entry `/media/roms/APPS/Moonlight`; `moonlight-embedded 2.7.1` (official + ROCKNIX rkmpp patches + Z4OS changes: no avahi/fixed IP, SDL audio init on main thread, **software H.264 decode by default** to avoid rkmpp errinfo deadlock (video freeze), decoder-error flush+IDR recovery, audio buffer 1024 samples + 120ms queue cap); static OpenSSL/Opus/curl; tuned for weak 2.4GHz Wi-Fi: 1024×768@30 / 2500 kbps / h264 / FEC / packetsize=1024. Host side (Sunshine portable + ViGEmBus 1.22.0 + firewall + pairing) is user-side, not bundled.
- **KRKR2 launch fixes**: pass `data.xp3` (not directory); add cp932 gconv (Debian glibc 2.41 arm64, GCONV_PATH, 20MB); `HOME=/data/krkr2` + font seed + `cd $HOME`. Commercial encrypted/patched scripts (9-nine- Chinese patch) still hit `corrupted execution file` → game compatibility; Wine+box64 needed. Plain `startup.tjs` runs fine.
- **Quality**: removed all 124 compatibility macros + `prewarm_done` (39 files, 1503 call sites → local state pointers, 193 `z4s_*` locals); removed `Z4OS_NO_COMPAT_MACROS`; `z4run_ring` drop counter now adds `frames - i` (accurate for multi-frame drops) with new unit tests; 0 warnings, `make test` + SAN all pass.
- Upgrade: full repo via tag `v0.3.2` / Release assets; device: replace `z4os-ui` (`e0306a25…`), `z4run` (`d2e97bbd…`), add `apps/emulators/moonlight/` + `/media/roms/APPS/Moonlight/`, update `about.txt`, restart frontend.
