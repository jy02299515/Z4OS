#!/bin/bash
# build-ppsspp2-gles.sh — PPSSPP 2.0.2 (GLES+Vulkan) for Z4OS / RK3562, SDL3 Wayland-only
#
# 背景（2026-12-23）：
#   * PPSSPP 2.0 的 Linux 端改用 SDL3（不再 SDL2）、Qt frontend 移除、可 Wayland-only。
#   * 官方通用 ARM64 构建仍不含 GLES（Mali 只有 GLES，桌面 GL 不可用），必须自编
#     USING_GLES2+USING_EGL；2.0.1/2.0.2 还专门优化了 OpenGL on Mali。
#   * 本脚本编 SDL3（Wayland-only、ALSA、无 X11/KMSDRM）→ SDL3_ttf → PPSSPP 2.0.2。
#
# SDL3 wayland-egl 修复（必须）：
#   buildroot sysroot 的 wayland-egl.pc 是 Libs: -lMali，libwayland-egl.so.1 是指向
#   libmali.so.1 的软链；SDL3 会据此把 SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_EGL 写成
#   libmali.so.1，但 libmali 没有 wl_egl_window_create → 运行时报 wayland not available。
#   所以把动态库名固定为真库 libwayland-egl.so.1，并把真库带进 /apps/libs/sdl3/lib。
#
# 用法：bash build-ppsspp2-gles.sh [输出目录]
#   默认 OUT=$HOME/z4os/build/ppsspp202（可复用本机缓存源码）
set -eu

VERSION=v2.0.2
SDL_VER=release-3.4.22
SDLTTF_VER=release-3.2.2
OUT="${1:-${HOME}/z4os/build/ppsspp202}"
BR="${BR:-${HOME}/z4os/src/buildroot/output}"
TC="$BR/host/share/buildroot/toolchainfile.cmake"
SYS="$BR/host/aarch64-buildroot-linux-gnu/sysroot"
PREFIX="$OUT/install"
export PATH="$BR/host/bin:$PATH"
JOBS="${JOBS:-12}"

[ -f "$TC" ] || { echo "找不到 buildroot toolchainfile: $TC" >&2; exit 1; }
mkdir -p "$OUT" "$PREFIX"

echo "== 1) 源码 =="
[ -d "$OUT/sdl3/.git" ] || git clone --depth 1 --branch "$SDL_VER" https://github.com/libsdl-org/SDL.git "$OUT/sdl3"
[ -d "$OUT/sdl3ttf/.git" ] || git clone --depth 1 --branch "$SDLTTF_VER" https://github.com/libsdl-org/SDL_ttf.git "$OUT/sdl3ttf"
[ -d "$OUT/ppsspp/.git" ] || git clone --depth 1 --branch "$VERSION" --recurse-submodules --shallow-submodules https://github.com/hrydgard/ppsspp.git "$OUT/ppsspp"

echo "== 2) SDL3 wayland-egl 动态库名修复 =="
python3 - "$OUT/sdl3/cmake/sdlchecks.cmake" <<'PY'
import sys
p = sys.argv[1]
lines = open(p, encoding="utf-8").read().splitlines(True)
out = []
fixed = '        set(SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_EGL "\\"libwayland-egl.so.1\\"") # Z4OS: real libwayland-egl, not libmali\n'
for l in lines:
    if "SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_EGL" in l and "set(" in l:
        l = fixed
    out.append(l)
open(p, "w", encoding="utf-8").writelines(out)
print("patched SDL_VIDEO_DRIVER_WAYLAND_DYNAMIC_EGL")
PY

echo "== 3) SDL3 $SDL_VER Wayland-only =="
rm -rf "$OUT/sdl3/build"
cmake -S "$OUT/sdl3" -B "$OUT/sdl3/build" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DSDL_SHARED=ON -DSDL_STATIC=OFF \
  -DSDL_WAYLAND=ON -DSDL_WAYLAND_LIBDECOR=OFF -DSDL_X11=OFF -DSDL_KMSDRM=OFF \
  -DSDL_RPI=OFF -DSDL_ROCKCHIP=OFF -DSDL_VIVANTE=OFF \
  -DSDL_ALSA=ON -DSDL_PIPEWIRE=OFF -DSDL_PULSEAUDIO=OFF -DSDL_JACK=OFF -DSDL_SNDIO=OFF -DSDL_OSS=OFF \
  -DSDL_OPENGL=ON -DSDL_OPENGLES=ON -DSDL_VULKAN=ON \
  -DSDL_TESTS=OFF -DSDL_EXAMPLES=OFF -DSDL_INSTALL_TESTS=OFF -DSDL_INSTALL_DOCS=OFF \
  -DSDL_DBUS=OFF -DSDL_IBUS=OFF -DSDL_LIBURING=OFF -DSDL_HIDAPI=OFF
cmake --build "$OUT/sdl3/build" --parallel "$JOBS"
cmake --install "$OUT/sdl3/build"

echo "== 4) SDL3_ttf $SDLTTF_VER (harfbuzz+freetype 用 sysroot) =="
rm -rf "$OUT/sdl3ttf/build"
cmake -S "$OUT/sdl3ttf" -B "$OUT/sdl3ttf/build" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release -DCMAKE_INSTALL_PREFIX="$PREFIX" \
  -DCMAKE_PREFIX_PATH="$PREFIX;$SYS/usr" -DCMAKE_FIND_ROOT_PATH="$SYS;$PREFIX" \
  -DSDL3_DIR="$PREFIX/lib/cmake/SDL3" \
  -DSDLTTF_VENDORED=OFF -DSDLTTF_HARFBUZZ=ON -DSDLTTF_PLUTOSVG=OFF \
  -DSDLTTF_SAMPLES=OFF -DSDLTTF_WERROR=OFF -DSDLTTF_STRICT=OFF
cmake --build "$OUT/sdl3ttf/build" --parallel "$JOBS"
cmake --install "$OUT/sdl3ttf/build"

echo "== 4.5) PPSSPP UI 中文 fallback：把文泉驿加入 hardcodedNames =="
# PPSSPP 2.0 TextDrawerSDL 只按写死的字体家族名（Noto Sans CJK/Droid Sans Fallback/DejaVu…）查 Fontconfig；
# 本机 rootfs 只有 wqy-zenhei → 不加入名单则中文 UI 全是方块（2026-12-23 实机确认/修复）
python3 - "$OUT/ppsspp/Common/Render/Text/draw_text_sdl.cpp" <<'PY'
import sys
p = sys.argv[1]
s = open(p, encoding="utf-8").read()
if '"WenQuanYi Zen Hei"' not in s:
    old = '\t\t"Noto Sans CJK",\n'
    new = '\t\t"Noto Sans CJK",\n\t\t"WenQuanYi Zen Hei",\n\t\t"WenQuanYi Micro Hei",\n'
    if old not in s:
        raise SystemExit("hardcodedNames anchor not found")
    s = s.replace(old, new, 1)
    print("patched WenQuanYi fallback")
# wqy-zenhei 在 Fontconfig 里 weight=100（FC_WEIGHT_MEDIUM, style 却叫 Regular）。
# PPSSPP 的 family 查询额外加了 FC_WEIGHT_NORMAL(80)+FC_SLANT_ROMAN → FcFontList 返回 0；
# 实测 fcprobe: wqy style=1 count=0 / style=0 count=1。去掉这两个过滤，fallback 才找得到 wqy。
old2 = ('\t\tFcPattern *name = FcNameParse((const FcChar8 *)names[i]);\n'
        '\t\tFcPatternAddInteger(name, FC_WEIGHT, FC_WEIGHT_NORMAL);\n'
        '\t\tFcPatternAddInteger(name, FC_SLANT, FC_SLANT_ROMAN);\n'
        '\t\tFcFontSet *foundFonts = FcFontList(config, name, os);\n')
new2 = ('\t\tFcPattern *name = FcNameParse((const FcChar8 *)names[i]);\n'
        '\t\t// Z4OS: no weight/slant filter (wqy reports weight=100, style Regular)\n'
        '\t\tFcFontSet *foundFonts = FcFontList(config, name, os);\n')
if old2 in s:
    s = s.replace(old2, new2, 1)
    print("patched fallback weight/slant filter")
open(p, "w", encoding="utf-8").write(s)
PY

echo "== 5) PPSSPP $VERSION GLES+Vulkan (no X11) =="
rm -rf "$OUT/ppsspp/build"
cmake -S "$OUT/ppsspp" -B "$OUT/ppsspp/build" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$TC" -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_PREFIX_PATH="$PREFIX;$SYS/usr" -DCMAKE_FIND_ROOT_PATH="$SYS;$PREFIX" \
  -DSDL3_DIR="$PREFIX/lib/cmake/SDL3" -DSDL3_ttf_DIR="$PREFIX/lib/cmake/SDL3_ttf" \
  -DUSING_GLES2=ON -DUSING_EGL=ON \
  -DUSING_X11_VULKAN=OFF -DPPSSPP_NO_X11=ON -DUSE_WAYLAND_WSI=ON \
  -DUSE_SYSTEM_LIBPNG=OFF -DUSE_SYSTEM_FREETYPE=OFF -DUSE_SYSTEM_FFMPEG=OFF \
  -DUSE_SYSTEM_LIBCHDR=OFF -DUSE_SYSTEM_ZSTD=OFF \
  -DUSE_DISCORD=OFF -DHEADLESS=OFF -DUNITTEST=OFF
cmake --build "$OUT/ppsspp/build" --parallel "$JOBS"

echo "== 6) 产物 =="
cp "$OUT/ppsspp/build/PPSSPPSDL" "$OUT/PPSSPPSDL.v$VERSION.gles"
if [ -x "$BR/host/bin/aarch64-buildroot-linux-gnu-strip" ]; then
  "$BR/host/bin/aarch64-buildroot-linux-gnu-strip" "$OUT/PPSSPPSDL.v$VERSION.gles"
fi
cp -L "$SYS/usr/lib/libwayland-egl.so.1.23.1" "$PREFIX/lib/libwayland-egl.so.1" 2>/dev/null || true
ls -l "$OUT/PPSSPPSDL.v$VERSION.gles"
echo "部署（在设备上）："
echo "  /apps/libs/sdl3/lib ← install/lib/{libSDL3.so*,libSDL3_ttf.so*,libwayland-egl.so.1}"
echo "  /apps/emulators/psp/ppsspp-gles ← PPSSPPSDL.v$VERSION.gles"
echo "  /apps/emulators/psp/assets ← ppsspp/build/assets"
echo "  run.sh: LD_LIBRARY_PATH=/apps/libs/sdl3/lib:/usr/lib:/lib; SDL_VIDEO_DRIVER=wayland; SDL_AUDIO_DRIVER=alsa"
echo "验证：日志 Info: SDL video driver: wayland；窗口 app_id=ppsspp-gles；旧 1.20.4 可留 .bak.1.20.4 回滚"
