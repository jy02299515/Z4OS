# Moonlight 串流（moonlight-embedded 2.7.1 + RK MPP 硬解）

Z4OS 的 PC 串流入口：在掌机上以 **moonlight-embedded 2.7.1** 连接 PC 上运行的 **Sunshine**，视频经 **RK MPP 硬解（h264_rkmpp）** → DRM PRIME 下载 NV12 → SDL2（KMSDRM/GLES）全屏显示；音频经 SDL2 ALSA（设备 `default` → PipeWire）。

## 来源与修改

- 上游：**moonlight-stream/moonlight-embedded v2.7.1**（官方 tag）
  - 源码：https://github.com/moonlight-stream/moonlight-embedded/releases/tag/v2.7.1
  - 子模块（tarball 不含，需自行补）：`moonlight-common-c` @ `b126e481a195fdc7152d211def17190e3434bcce`；其 `enet` @ `dea6fb5414b180908b58c0293c831105b5d124dd`（cgutman/enet）；`SDL_GameControllerDB` 的 `gamecontrollerdb.txt`
- **ROCKNIX 补丁**（`patches/moonlight-0001..0004`，2026-10-16，sunshineinabox；ROCKNIX GPL-2.0-or-later）：
  - 0001 触摸屏无原生触摸修复（未使用）
  - 0002 FFmpeg 探测到第一个能打开的解码器即停（否则硬件解码器会被软件解码覆盖）
  - 0003 SDL 渲染 NV12/NV21 帧（rkmpp 输出格式）
  - 0004 FFmpeg 在 Rockchip 上硬解：尝试 `h264_rkmpp`/`hevc_rkmpp`，DRM PRIME → NV12 下载
  - 来源：https://github.com/ROCKNIX/distribution/tree/dev/projects/ROCKNIX/packages/apps/moonlight
- **Z4OS 修改**（`patches/z4os-changes-on-v2.7.1.patch`）：
  - 去掉 avahi/mDNS 依赖（`libgamestream/discover.c` 打桩，固定 IP 配置）
  - SDL 音频在主线程 `SDL_Init(...| SDL_INIT_AUDIO)` 时初始化（否则音频线程里 `SDL_OpenAudioDevice` 报 "Audio subsystem is not initialized"）
  - `MOONLIGHT_FFDEBUG=1` 打开 FFmpeg 调试日志；`MOONLIGHT_FORCE_SW=1` 跳过 rkmpp 做软件解码对照

## 依赖（静态/系统）

- **静态链入**（不进 NEEDED，许可文件在 `licenses/`）：
  - OpenSSL 3.6.5（Debian `libssl-dev` 3.6.5-2 arm64，`libssl.a`/`libcrypto.a`；Apache-2.0）
  - Opus 1.6.1（Debian `libopus-dev` 1.6.1-1+b1 arm64，`libopus.a`；BSD）
  - curl 8.11.1（自编静态，`--with-openssl`；curl license）
  - 另需 zstd 静态（Debian `libzstd-dev` 1.6.0，libcrypto.a 依赖）
- **系统动态库**：SDL2 2.30.12、FFmpeg 6.1.5（**带 `--enable-rkmpp`**，`h264_rkmpp`/`hevc_rkmpp`）、ALSA、libevdev、libudev、expat、uuid、z、atomic、libmali g29p1
- 运行环境：RK3562 / Linux 6.1.172 / Buildroot 2025.02（Z4OS）；内核 `/dev/mpp_service`、`/dev/dri/card0`

## 构建（WSL 交叉，摘要）

工具链：`/home/jy022/z4os/src/buildroot/output/host/bin/aarch64-buildroot-linux-gnu-gcc`，sysroot 同目录 `aarch64-buildroot-linux-gnu/sysroot`。

1. 官方 v2.7.1 源码 + 子模块 → 打 `patches/moonlight-0002..0004` → 再打 `patches/z4os-changes-on-v2.7.1.patch`
2. 依赖解包到 `debs/{ssl,opus,zstd}`；编 curl 8.11.1 静态（`--with-openssl --disable-shared --enable-static --without-libidn2 --without-nghttp2 --without-brotli --without-zstd --without-libpsl --without-librtmp --without-libssh2`；补 `-lzstd`）
3. cmake 关键参数：`-DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 -DCMAKE_C_COMPILER=<cross gcc> -DCMAKE_SYSROOT=<sysroot> -DCMAKE_DISABLE_FIND_PACKAGE_Rockchip=TRUE -DENABLE_X11=OFF -DENABLE_CEC=OFF -DENABLE_PULSE=OFF -DENABLE_SDL=ON -DENABLE_FFMPEG=ON`，显式指定 `OPUS_LIBRARY/OPENSSL_*_LIBRARY/CURL_LIBRARY` 为 `.a`，`CMAKE_C_STANDARD_LIBRARIES="-L<ssl/lib> -lzstd -lz -ldl -lpthread -latomic -lssl -lcrypto"`；`PKG_CONFIG_LIBDIR` 用改写为 sysroot 绝对前缀的 `.pc` 目录
4. `cmake --install` → `bin/moonlight`、`lib/libgamestream.so.*`、`lib/libmoonlight-common.so.*`、`etc/moonlight.conf`、`share/moonlight/gamecontrollerdb.txt`

## 部署（设备）

```
/apps/emulators/moonlight/
  bin/moonlight
  lib/libgamestream.so* libmoonlight-common.so*
  etc/moonlight.conf
  share/moonlight/gamecontrollerdb.txt
  run.sh
/media/roms/APPS/Moonlight/          # 软件页入口（z4os-app/ 拷过去）
  config.json  icon.jpg  run.sh
```

- 配对密钥：`/data/moonlight/.cache/moonlight/{key.pem,client.pem,client.p12,uniqueid.dat}`（换 PC 重新 `moonlight pair <IP>`）
- `run.sh`：`HOME=/data/moonlight`、`XDG_RUNTIME_DIR=/run/z4os`、`LD_LIBRARY_PATH=/apps/emulators/moonlight/lib:/usr/lib/mali/g29p1`、`SDL_VIDEODRIVER=kmsdrm`、`SDL_AUDIODRIVER=alsa`，经 `/apps/frontend/z4watch` 启动并记录 `/data/logs/game.log`
- `etc/moonlight.conf`（2026-12-19 弱 WiFi 调优版）：`width=1024 height=768 fps=30 bitrate=2500 codec=h264 platform=sdl app=Desktop address=192.168.31.148`、`packetsize=1024`、`remote=yes`（FEC）
  - **面板是 1024×768（4:3）**：串流分辨率必须同为 4:3（如 1024×768）；用 1280×720 会被拉伸
  - **2.4GHz 弱 Wi-Fi 调优**（设备仅 2.4G：ch4/40MHz，-60~-67dBm，TX 11~34Mbps；PC 侧 ping 最大 ~515ms）：原 60fps/12Mbps 在 ~37s 时因严重丢包（`Unrecoverable frame` 刷屏、`Network dropped audio`、PC `Ping Timeout`、`Connection terminated with error: -1`）退出；改为上述 30fps/2500kbps/FEC/1024 后 4 组 20s 实测均 0 丢帧 0 丢音频、可稳定使用（`Receive failed`/`Decode failed` 行是 rkmpp 噪声，不影响）。**网络变好后可回调 fps/bitrate（如 60/6000~12000、去掉 remote/packetsize）**；要彻底解决建议 USB-C 有线网卡或 5GHz（本机网卡/路由当前没有 5G）
  - SDL 平台**不能**写 `audio = ...`（main.c 会直接退出）；音频走 `SDL_AUDIODRIVER=alsa`
- 注意：`-config FILE` 已含 `address` 时**不要再在命令行传 host**（会 "Too many options"）；`moonlight -verbose stream -config /apps/emulators/moonlight/etc/moonlight.conf`

## PC 端（Sunshine）

- 便携版：`C:\Users\jy022\Desktop\Sunshine\sunshine.exe`（2026.914.233613）；Web UI：`https://localhost:47990`（首次设用户名/密码；本机已设置，用户名 `sunshine`）
- 配对：设备 `moonlight pair 192.168.31.148` → 得 4 位 PIN → `https://localhost:47990/pin` 输入（新版需先选 pending pairing；API：`GET /api/pin` → `POST /api/pin {pairing_id, pin, name}`，Basic Auth）
- 防火墙：入站 TCP 47984/47989/47990/48010、UDP 47998–48010；启动文件夹快捷方式 `Sunshine.lnk`
- 手柄：**ViGEmBus 1.22.0** 已装（`ViGEm.ViGEmBus`；Sunshine 通过它给游戏提供虚拟 Xbox 手柄）
- 应用列表：默认 `Desktop`（`app = Desktop`）；要直接启动老游戏可在 Sunshine Web UI 添加应用（`cmd` 指向游戏 exe）

## 排查记录（2026-12-19）

- 曾用 Moonlight-VPlus 6.6.0 aarch64 AppImage（Qt6）：设备缺桌面 `libGL/GLX`（Mali 只有 GLES）、缺 bash/fusermount、缺 host 库 → 放弃，改 moonlight-embedded（原生 EGL/GLES + rkmpp）
- SDL 音频：系统 SDL2 无 pulseaudio 驱动 → `SDL_AUDIODRIVER=alsa`；并把 `SDL_INIT_AUDIO` 提前到主线程 `SDL_Init`
- 硬解验证：日志 `Using FFmpeg decoder: h264_rkmpp`；`MOONLIGHT_FFDEBUG=1` 时可见 `mpp[...]` 及 `[h264_rkmpp]`
- 首次串流（1024×768）：正常显示 PC 桌面；第二次（1280×720）：4:3 面板被拉伸 → 已改回 1024×768


## 2026-12-19 20:36 冻屏修复：默认软件 H.264 解码 + 解码错误恢复补丁

### 现象
- 用户跑到 `1024×768@30 2500kbps remote=yes packetsize=1024` 时，过一会儿**画面冻住**（进程还在、音频/控制流正常，无 `Unrecoverable frame`/`Network dropped audio`/`Ping Timeout`）
- 日志：`Receive failed - -1313558101/Unknown error occurred` 每帧刷（3347 次/105s），`Decode failed - Unknown error occurred` 571 次
- `-1313558101` = `AVERROR_UNKNOWN`（`FFERRTAG('U','N','K','N')`）；`rkmppdec.c:395` 对 `mpp_frame_get_errinfo()` 的帧返回 `AVERROR_UNKNOWN`（FFmpeg 日志 `Received a errinfo frame.`），**moonlight 只打印 `Receive failed`，不请求 IDR/不重置 → 解码器永久处 errinfo 状态、不再出帧 → 冻屏**（软解路径会走 depacketizer 的 missing-frame → IDR 恢复，故至少会恢复）

### 修复
1. **`run.sh` 默认 `export MOONLIGHT_FORCE_SW=1`**：用软件 H.264 解码（`Using FFmpeg decoder: h264`；0 次 Receive/Decode failed；1024×768@30 实测稳定 35s+；CPU 占用低）。想试硬解可删掉该行（但 2.4G 丢包触发 rkmpp errinfo 会冻屏）。
2. **`src/video/ffmpeg.c` 恢复补丁**：`avcodec_receive_frame`/`avcodec_send_packet` 返回非 EAGAIN 错误时：`avcodec_flush_buffers()` + `LiRequestIdrFrame()`（0.8s 限频），日志 `decoder error -> flush + IDR request (...)`；软/硬解都生效，硬解 errinfo 时尝试恢复（实测 rkmpp 仍难以自愈，所以默认软解）。
3. 之前实验可复现：软解 35s 干净（0 错误）；硬解 40s 出现 `recover=32`、`Decode failed` 392 次 → 硬解不可靠，故默认软解。

### 备注
- 若日志出现 `Server notified termination reason: 0x80030023`（`NVST_DISCONN_SERVER_TERMINATED_CLOSED`）→ **Sunshine 侧应用/会话结束**（例如 PC 上应用关闭/切换），不是解码冻屏；`quitappafter` 会跟着发 quit。
- Sunshine 新增了应用 `YS8`（`E:\Ys VIII Lacrimosa of Dana\ys8.exe`）；当前 `app = Desktop`，要直启 YS8 可把 config 的 `app` 改成 `YS8` 或改回 Desktop。


## 2026-12-19 21:00 音频延迟优化（视频正常、音频延迟重）

- **音频码率不能/不必降**：Moonlight 音频固定为 **Opus 48 kHz 立体声 96 kbps LOWDELAY**（Sunshine 日志 `Opus initialized: 48 kHz, 2 channels, 96 kbps (total), LOWDELAY`），moonlight-embedded 没有音频码率配置项；降码率也不会降延迟。
- 延迟来源：`src/audio/sdl.c` 原来 `want.samples = 4096`（48k ≈85ms 设备缓冲）+ `SDL_QueueAudio` **无上限**（WiFi 抖动/FEC 突发 → 队列越积越长 → 延迟越来越重）+ PipeWire/ALSA 缓冲。
- 修改（`src/audio/sdl.c`）：
  - `want.samples 4096 → 1024`（≈21ms）
  - 队列上限 **120ms**：`SDL_GetQueuedAudioSize(dev) > audioQueueCap` → `SDL_ClearQueuedAudio(dev)` 丢积压、保留当前帧（stderr 日志 `audio backlog > 120ms -> cleared`）
  - 启动时打印 `SDL audio: <rate> Hz, <ch> ch, want.samples=..., have.samples=..., queue cap=...`
- 生效：需**退出 Moonlight 再重进**（新二进制 `c9f5357d…`；已部署 `/apps/emulators/moonlight/bin/moonlight` 并同步仓库）。
- 若仍偏重：可继续降 `want.samples` 到 512（≈11ms）/队列上限 60ms，或调 PipeWire 缓冲（`PIPEWIRE_LATENCY`），或改有线网络减少抖动；过小缓冲在弱网下可能爆音/断续，需权衡。
