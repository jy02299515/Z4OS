Z4OS 自检工具（刷机后 / 改完系统后跑一遍）
  sdlglstep   逐步测试 SDL + GLES；期望 RENDERER=Mali-G52
  sdlhello    SDL2 + GLES 渐变画面（15 秒）
  wlhello     纯 Wayland 客户端（验证合成器/wlroots）

kmsdrm（默认）：
  SDL_VIDEODRIVER=kmsdrm /apps/selftest/sdlglstep
wayland/weston：
  z4os-video-mode weston; sleep 8
  XDG_RUNTIME_DIR=/run/z4os WAYLAND_DISPLAY=wayland-0 SDL_VIDEODRIVER=wayland /apps/selftest/sdlglstep
