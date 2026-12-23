# 契约 v2 + 速查 确认（前端视角）

> [!NOTE]
> **历史评审记录（2026-11-23）**：文中具体检查/建议保持当时日期语境。Z4OS 显示栈是多支持的：**KMSDRM 直连、Wayland、XWayland 均可用**；当前 v0.3.6 三台日常配置是 **Sway/Wayland（XWayland 启用）**。请以 [display-stack.md](display-stack.md) 为当前架构说明；文中“兜底 UI 用 kmsdrm”仍是回退说明。

> 2026-11-23 00:28 ｜ 对象：`docs/平台接口约定.md`（23:40）、`docs/前端开发速查.md`（00:18）
> 结论：**可执行，无阻塞项**。3 处过时/矛盾要改，1 条建议补，依赖清单 4 处要修订。

---

## 一、必须改的 3 处

### 1. 契约 §7 的 `time` 示例还是 UTC

```json
"time":"2026-11-22T13:48:10+00:00"
```

但 §12.5 已经写明「已设 Asia/Shanghai，`z4os-status.time` 带 `+08:00`」。示例应改成 `+08:00`，否则前端照示例写解析会误判时区。

### 2. 速查 §9 第一行还没更新（与 §12.2 直接矛盾）

现文：

> `CreateWindow 失败: Could not get EGL display` ｜ 用 Wayland 视频驱动走 GL（libmali 的 wayland 平台 EGL 不可用）｜ 改 `kmsdrm` 模式

§12.2 已经确认「三种模式都支持 GLES」，这条坑的成因也换了（SDL2 `platform=0` + `libwayland-egl` 软链）。建议改成：

> `Could not get EGL display` ｜ SDL2 未打 wayland 平台补丁，或 `libwayland-egl.so.1` 指向了 libmali ｜ 确认镜像含 `0001-wayland-pass-egl-platform.patch`，且 `ls -l /usr/lib/libwayland-egl.so.1` 指向 wayland 包

### 3. 契约 §11：HOME 组合键归属写错了

现文：`HOME 组合键 ｜ 前端 ｜ 建议 L+R+START 强制退出游戏`

**游戏运行时前端已经 exit(200) 让出 DRM，没有任何进程在读手柄**。这个组合只能由游戏包装脚本读 evdev 或 supervisor 转发。建议改为：

> HOME 组合键 ｜ **游戏包装脚本** ｜ L+R+START → `kill -TERM $PPID` 或退出，由 supervisor 回收

---

## 二、建议补 1 条

契约 §3 或 §12 增：

> **wayland/weston 模式不保证 vsync 节流**。合成器不限制客户端提交节奏，前端必须自行限帧（事件驱动 + 脏重绘 + 动画按 `SDL_GetTicks` 补 `SDL_Delay`），否则空闲也会烧满一个核（实测 wayland+software 可跑到 149fps / CPU 107%）。

---

## 三、依赖清单 4 处修订

`Z4OS-前端依赖清单.json` 当前内容与实际需求有出入：

| # | 现文 | 建议 | 原因 |
|---|---|---|---|
| 1 | `writes` 只有 `frontend.cmd`、`session.json` | 加 `/data/config/launch.sh`、`/data/config/launch.json` | 启动游戏必写这两个 |
| 2 | `requires.libs` 含 `libmali.so.1` | 改成 `libEGL.so.1` + `libGLESv2.so.2`（或两者都列） | SDL2 是 dlopen 这两个名字再进 libmali，清单写 libmali 会漏掉软链被删的情况 |
| 3 | 未列图像库 | 二选一：a) 系统侧加 `BR2_PACKAGE_SDL2_IMAGE`（+libjpeg）；b) 前端 vendored `stb_image.h` | **实测 staging 里没有 `libSDL2_image`，只有 `libpng`**；封面要解码 PNG/JPG。我倾向 b（单头文件、零系统依赖），先不占系统侧 |
| 4 | `reads` 只有 `platform.json`、`last-game.json` | 加 `/data/logs/frontend.exit.json`；`features` 加 `weston` | 前端要做「上次崩溃」提示；weston 模式会用到 |

---

## 四、改动日志的一个小问题

`Z4OS-前端改动日志.md` 的日志表里已经有 4 行，时间是 **00:30 / 00:45 / 01:10 / 01:20**——都在当前时间之后，应是**格式示例**。建议给这 4 行加个「（示例）」标记，否则以后回看会误以为真发生过。我第一条真实改动会追加在它们下面。

---

## 五、其余一致性检查（全部 OK）

| 项 | 状态 |
|---|---|
| `/apps` 路径 + 四分区 | ✅ 与实现一致 |
| `launch.sh` 不带参、`.done` 一次性 | ✅ |
| `exit(200)` / 500ms 落盘 / `last-game.json` | ✅ |
| `null` 语义、`apps_root`/`rom_mounted` 空值 | ✅ |
| 三模式 GLES + 两个系统侧修复 | ✅（§12.2 写得清楚） |
| `font_ui` + `.ttc`、无 `aspect`、无背光 | ✅ |
| weston headless 已开、wqy conf 已删 | ✅ |
| 兜底 UI 永远 kmsdrm | ✅（这个决定很对，避免它自己崩循环） |

---

## 六、我这边下一步

按契约开工写 `z4os-shell`：

1. 读 `platform.json` → 选模式与渲染器（三种模式都先试 accelerated）
2. 纹理缓存 + 脏重绘（性能第一原则，避免重演 18fps）
3. `session.json` 变更即写、SIGTERM 500ms 落盘
4. 启动游戏写 `launch.sh`（原子写）→ `exit(200)`
5. 空卡引导页（`rom_mounted:false`）、无背光隐藏滑杆

第一条真实改动落地后会按流程记进改动日志和依赖清单。
