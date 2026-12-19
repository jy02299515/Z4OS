# 构建记录（Z4OS Moonlight 2.7.1）

详细来源/依赖/部署见 `README.md`。本文件记录本机（2026-12-19）实际用到的命令与版本，便于重建。

## 工具链与 sysroot

```
BR=/home/jy022/z4os/src/buildroot/output/host
S=$BR/aarch64-buildroot-linux-gnu/sysroot
CC=$BR/bin/aarch64-buildroot-linux-gnu-gcc
```

## 依赖包（Debian arm64，仅取头/静态库）

- `libssl-dev_3.6.5-2_arm64.deb`（openssl.org / Apache-2.0）
- `libopus-dev_1.6.1-1+b1_arm64.deb`（opus-codec.org / BSD）
- `libzstd-dev_1.6.0+dfsg-1_arm64.deb`（libcrypto.a 的 zstd 依赖）
- curl 8.11.1 源码静态编（https://curl.se/download/curl-8.11.1.tar.gz）；configure 摘要：
  `--host=aarch64-buildroot-linux-gnu --prefix=.../deps --with-openssl --disable-shared --enable-static --disable-ldap --disable-ldaps --without-libidn2 --without-nghttp2 --without-brotli --without-zstd --without-libpsl --without-librtmp --without-libssh2 --disable-manual --disable-docs`，`CPPFLAGS` 需含 `debs/ssl/usr/include` 与 `.../include/aarch64-linux-gnu`，`LIBS="-lzstd -ldl -lpthread -latomic"`

## 源码 & 补丁

- 官方 v2.7.1：`https://github.com/moonlight-stream/moonlight-embedded/archive/refs/tags/v2.7.1.tar.gz`
- 补子模块：`moonlight-common-c` @ b126e481a195fdc7152d211def17190e3434bcce；`enet` @ dea6fb5414b180908b58c0293c831105b5d124dd（https://github.com/cgutman/enet）；`third_party/SDL_GameControllerDB/gamecontrollerdb.txt`（gabomdq/SDL_GameControllerDB）
- 补丁顺序：`moonlight-0002..0004`（ROCKNIX）→ `z4os-changes-on-v2.7.1.patch`
- 注意：`0001` 触摸屏补丁未应用（不需要）；`0002` 后 `ffmpeg.c` 的 ROCKNIX 改动 + Z4OS 改动在 `z4os-changes-on-v2.7.1.patch` 中与 ROCKNIX 合并 diff（基于 pristine v2.7.1）

## CMake（关键参数）

```
cmake -S me271 -B build \
 -DCMAKE_SYSTEM_NAME=Linux -DCMAKE_SYSTEM_PROCESSOR=aarch64 \
 -DCMAKE_C_COMPILER=$CC -DCMAKE_SYSROOT=$S -DCMAKE_FIND_ROOT_PATH=$S \
 -DCMAKE_BUILD_TYPE=Release \
 -DENABLE_X11=OFF -DENABLE_CEC=OFF -DENABLE_PULSE=OFF -DENABLE_SDL=ON -DENABLE_FFMPEG=ON \
 -DCMAKE_DISABLE_FIND_PACKAGE_Rockchip=TRUE \
 -DCMAKE_C_FLAGS="-I.../deps/include -I.../debs/ssl/usr/include -I.../debs/ssl/usr/include/aarch64-linux-gnu -I.../debs/opus/usr/include" \
 -DOPUS_INCLUDE_DIR=.../debs/opus/usr/include -DOPUS_LIBRARY=.../libopus.a \
 -DOPENSSL_INCLUDE_DIR=.../debs/ssl/usr/include -DOPENSSL_SSL_LIBRARY=.../libssl.a -DOPENSSL_CRYPTO_LIBRARY=.../libcrypto.a \
 -DCURL_INCLUDE_DIR=.../deps/include -DCURL_LIBRARY=.../deps/lib/libcurl.a \
 -DALSA_INCLUDE_DIR=$S/usr/include -DALSA_LIBRARY=$S/usr/lib/libasound.so \
 -DCMAKE_C_STANDARD_LIBRARIES="-L.../debs/ssl/usr/lib -lzstd -lz -ldl -lpthread -latomic -lssl -lcrypto" \
 -DCMAKE_EXE_LINKER_FLAGS="-L.../debs/ssl/usr/lib -L$S/usr/lib"
```

`PKG_CONFIG_LIBDIR` 指向由 sysroot `.pc`（前缀改写为 `$S/usr`）+ Debian openssl `.pc`（前缀指向 `debs/ssl/usr`）合并的目录；`PKG_CONFIG_SYSROOT_DIR` 不要设。

## 产物

```
install/bin/moonlight                         4.1MB  (调试符号保留；-O2)
install/lib/libgamestream.so.2.7.1            3.0MB
install/lib/libmoonlight-common.so.2.7.1      7.1MB
install/etc/moonlight.conf
install/share/moonlight/gamecontrollerdb.txt
```

`NEEDED`：libm, libgamestream.so.4, libavcodec.so.60, libavutil.so.58, libSDL2-2.0.so.0, libasound.so.2, libevdev.so.2, libudev.so.1, libmoonlight-common.so.4, libexpat.so.1, libuuid.so.1, libz.so.1, libatomic.so.1, libc.so.6（OpenSSL/Opus/curl 已静态链入）。
