#!/usr/bin/env bash
# 往 Buildroot 生成的 rootfs 里注入 Z4OS 专有内容，并重新生成镜像。
#
# 注入内容：
#   /lib/modules/<ver>/extra/*.ko   外挂模块（joypad / aic8800）
#   /lib/firmware/aic8800DC/        Wi-Fi 固件
#   /etc/modules-load.d/z4os.conf   开机自动加载
#   /usr/bin/usb-gadget.sh          USB 反向网卡脚本
#   /etc/systemd/system/z4os-usb-gadget.service
set -euo pipefail
source "$(dirname "$0")/env.sh"

export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin
BR="$SRC/buildroot"
T="$BR/output/target"

# 不做 ROM 卡热插拔：早期加过的 udev 规则已废弃，target 里可能残留，清掉
rm -f "$T/etc/udev/rules.d/90-z4os-rom.rules"
KREL=6.1.172

# rootfs 压缩算法（单一来源：90-selfcheck 也读这一行）
# 锁 lzo：zstd 只省 ~43MB（TF HS 25MB/s 下约 1.7 秒），但内核不支持就会无法开机。
SQUASH_COMP=lzo

[ -d "$T" ] || { echo "没有 $T，先跑 60-buildroot.sh" >&2; exit 1; }

echo "==> 外挂模块 -> /lib/modules/$KREL/extra（joypad 等 depmod 可索引的）"
mkdir -p "$T/lib/modules/$KREL/extra"
# aic8800 的 USB 和 SDIO 两套驱动导出同名符号 → 同进 depmod 会生成错依赖
# （ait8800_fdrv_usb 被写成依赖 aic8800_bsp → modprobe 拉错驱动 → duplicate symbol）。
# 所以两套驱动按机型分目录放 /usr/lib/z4os/（不在 depmod 扫描区），由 z4os-wifimod 用 insmod 选。
rm -f "$T/lib/modules/$KREL/extra"/aic*.ko
cp -fv "$OUT"/modules-ext/rocknix-joypad.ko "$OUT"/modules-ext/rk3562-joystick.ko "$T/lib/modules/$KREL/extra/" 2>/dev/null | tail -2
mkdir -p "$T/usr/lib/z4os/wifi-usb" "$T/usr/lib/z4os/wifi-sdio"
cp -f "$OUT"/modules-ext/aic_load_fw_usb.ko "$OUT"/modules-ext/aic8800_fdrv_usb.ko "$T/usr/lib/z4os/wifi-usb/"
cp -f "$OUT"/modules-ext/aic8800_bsp.ko "$OUT"/modules-ext/aic8800_fdrv.ko "$OUT"/modules-ext/aic8800_btlpm.ko "$T/usr/lib/z4os/wifi-sdio/"
mkdir -p "$T/usr/lib/z4os/wifi-zt9101"
cp -f "$OUT"/modules-ext/zt9101_ztopmac_usb.ko "$T/usr/lib/z4os/wifi-zt9101/"
echo "    wifi-usb: $(ls "$T/usr/lib/z4os/wifi-usb" | tr '\n' ' ')"
echo "    wifi-sdio: $(ls "$T/usr/lib/z4os/wifi-sdio" | tr '\n' ' ')"

echo "==> Wi-Fi 固件"
mkdir -p "$T/lib/firmware"
if [ -d "$OUT/firmware/aic8800DC" ]; then
  cp -rf "$OUT/firmware/aic8800DC" "$T/lib/firmware/"
  echo "    $(ls "$T/lib/firmware/aic8800DC" | wc -l) 个文件"
fi
if [ -d "$OUT/firmware/aic8800_fw" ]; then
  cp -rf "$OUT/firmware/aic8800_fw" "$T/lib/firmware/"
  echo "    SDIO 固件 aic8800_fw: $(du -sh "$T/lib/firmware/aic8800_fw" | cut -f1)"
fi
if [ -d "$OUT/firmware/zt9101" ]; then
  mkdir -p "$T/lib/firmware/zt9101"
  cp -f "$OUT/firmware/zt9101"/* "$T/lib/firmware/zt9101/"
  echo "    ZT9101 固件: $(ls "$T/lib/firmware/zt9101" | tr '\n' ' ')"
fi

echo "==> 板级 overlay"
if [ -d "$BOARD/overlay" ]; then
  cp -rf "$BOARD/overlay/." "$T/"
  # 2026-12-22: udev 清 ID_INPUT_JOYSTICK 对 SDL 无效 → inputnorm 改 unlink 物理节点
  rm -f "$T/etc/udev/rules.d/99-z4os-inputnorm.rules"
fi
# 板级脚本：整目录装到 /usr/bin（z4os-* 契约命令 + 内部脚本）
mkdir -p "$T/usr/bin"
for f in "$BOARD"/scripts/*.sh; do
  [ -f "$f" ] || continue
  cp -f "$f" "$T/usr/bin/$(basename "$f")"
done
chmod +x "$T"/usr/bin/*.sh 2>/dev/null || true
# 兜底 UI（前端缺失/崩溃时显示，保证不黑屏）
# 注意：没有它 = 前端异常时 exec 不存在的路径 → 127 → 黑屏循环。
# 所以这里必须硬失败，不能静默跳过（先跑 build/84-fallback-ui.sh）。
if [ ! -x "$OUT/tools/z4os-fallback-ui" ]; then
  echo "!! 缺 $OUT/tools/z4os-fallback-ui（兜底 UI 不会进镜像，前端缺失时会黑屏）" >&2
  echo "!! 先执行: bash build/84-fallback-ui.sh" >&2
  exit 1
fi
cp -f "$OUT/tools/z4os-fallback-ui" "$T/usr/bin/z4os-fallback-ui"
chmod +x "$T/usr/bin/z4os-fallback-ui"
# 契约命令去掉 .sh 后缀（/usr/bin/z4os-status 这种更好敲）
for n in z4os-status z4os-platform z4os-brightness z4os-volume z4os-audio z4os-power z4os-video-mode z4os-run-game z4os-format-romcard z4os-gpu z4os-zram z4os-cpu-oc z4os-fan z4os-bt z4os-perfw z4os-degraded-check z4os-irqpin z4wifi z4os-pmbind z4os-romcard; do
  [ -f "$T/usr/bin/$n.sh" ] && ln -sf "$n.sh" "$T/usr/bin/$n"
done

# 清掉已下线/已合并的脚本软链（增量构建会残留悬空链接）
for stale in z4os-power-guard z4os-power-guard.sh; do
    if [ -L "$T/usr/bin/$stale" ] || [ -f "$T/usr/bin/$stale" ]; then
        rm -f "$T/usr/bin/$stale"
        echo "   清理残留: /usr/bin/$stale"
    fi
done

# ?? REMOVED-COMPONENTS????????????????????? ??
# z4os-cpu-guard?2026-12-10 ???"???????"???? 63Hz bug?????????
rm -f "$T/usr/bin/z4os-cpu-guard" 2>/dev/null
rm -f "$T/etc/systemd/system/multi-user.target.wants/z4os-cpu-guard.service" 2>/dev/null
rm -f "$T/etc/systemd/system/z4os-cpu-guard.service" 2>/dev/null


# ── 时区：前端 HUD 时钟（Buildroot 的 BR2_TARGET_LOCALTIME 不会重做已存在的软链，
#    所以这里强制设置，保证每次注入都对）──
if [ -e "$T/usr/share/zoneinfo/Asia/Shanghai" ]; then
    rm -f "$T/etc/localtime"
    ln -sf ../usr/share/zoneinfo/Asia/Shanghai "$T/etc/localtime"
    echo "Asia/Shanghai" > "$T/etc/timezone"
    echo "    时区: Asia/Shanghai"
fi
# 开机自动校时（RTC 保持，断网也能用上次时间）
if [ -f "$T/usr/lib/systemd/system/systemd-timesyncd.service" ]; then
    SYSW="$T/etc/systemd/system/sysinit.target.wants"
    mkdir -p "$SYSW"
    ln -sf /usr/lib/systemd/system/systemd-timesyncd.service "$SYSW/systemd-timesyncd.service"
    echo "    systemd-timesyncd 已启用"
fi

# fontconfig：wqy-zenhei 自带的 43/44-*.conf 有语法问题
#   "44-wqy-zenhei.conf line 11: Having multiple values in <test> isn't supported"
# 字体本身仍会被 fontconfig 扫描到（/usr/share/fonts 下的 .ttc），删掉这两个 conf 即可消音。
for c in "$T"/usr/share/fontconfig/conf.avail/4[34]-wqy-zenhei*.conf; do
  [ -f "$c" ] && rm -f "$c"
done
rm -f "$T"/etc/fonts/conf.d/*wqy-zenhei*.conf 2>/dev/null || true

# libwayland-egl 必须用 wayland 包的真库：
#   libmali 不导出 wl_egl_window_create，若把该名字指向 libmali，
#   SDL 的 wayland GL 路径会拿到 NULL 函数指针 → 段错误。
REAL_WLEGL=$(ls "$T"/usr/lib/libwayland-egl.so.1.* 2>/dev/null | head -1)
if [ -n "$REAL_WLEGL" ]; then
    rm -f "$T/usr/lib/libwayland-egl.so.1" "$T/usr/lib/libwayland-egl.so"
    ln -sf "$(basename "$REAL_WLEGL")" "$T/usr/lib/libwayland-egl.so.1"
    ln -sf "$(basename "$REAL_WLEGL")" "$T/usr/lib/libwayland-egl.so"
    echo "    libwayland-egl → $(basename "$REAL_WLEGL")（真实实现，不是 libmali）"
fi

# getty 全部关闭：这是掌机，屏幕上不该出现登录提示（前台是兜底 UI/前端）
# 串口 getty：systemd-getty-generator 会根据 console=ttyFIQ0 自动生成一个
# serial-getty@ttyFIQ0.service，必须把模板 mask 掉才彻底（删 wants 不够）。
ln -sf /dev/null "$T/etc/systemd/system/serial-getty@.service"
rm -rf "$T"/etc/systemd/system/getty.target.wants
rm -f  "$T"/etc/systemd/system/serial-getty@*.service.d/* 2>/dev/null || true
mkdir -p "$T/etc/systemd/system/getty.target.wants"
touch "$T/etc/systemd/system/getty.target.wants/.keep"

echo "==> sleep/shutdown hook 可执行位"
mkdir -p "$T/usr/lib/systemd/system-sleep" "$T/usr/lib/systemd/system-shutdown"
chmod 0755 "$T"/usr/lib/systemd/system-sleep/* 2>/dev/null || true
chmod 0755 "$T"/usr/lib/systemd/system-shutdown/* 2>/dev/null || true

echo "==> 启用开机服务"
WANTS="$T/etc/systemd/system/multi-user.target.wants"
mkdir -p "$WANTS"
rm -f "$WANTS/z4os-compositor.service"
ln -sf /etc/systemd/system/z4os-usb-gadget.service "$WANTS/z4os-usb-gadget.service"
ln -sf /etc/systemd/system/z4os-wifi.service       "$WANTS/z4os-wifi.service"
ln -sf /etc/systemd/system/z4os-wifimod.service    "$WANTS/z4os-wifimod.service"
ln -sf /etc/systemd/system/z4os-inputnorm.service  "$WANTS/z4os-inputnorm.service"
ln -sf /etc/systemd/system/z4os-latediag.service  "$WANTS/z4os-latediag.service"
ln -sf /etc/systemd/system/z4os-heartbeat.service  "$WANTS/z4os-heartbeat.service"
ln -sf /etc/systemd/system/z4os-diag.service       "$WANTS/z4os-diag.service"
ln -sf /etc/systemd/system/z4os-frontend.service   "$WANTS/z4os-frontend.service"
ln -sf /etc/systemd/system/z4os-idle.service       "$WANTS/z4os-idle.service"
ln -sf /etc/systemd/system/z4os-splash.service     "$WANTS/z4os-splash.service"
ln -sf /etc/systemd/system/z4os-zram.service       "$WANTS/z4os-zram.service"
ln -sf /etc/systemd/system/z4os-cpu-oc.service    "$WANTS/z4os-cpu-oc.service"
ln -sf /etc/systemd/system/z4os-fan.service     "$WANTS/z4os-fan.service"
ln -sf /etc/systemd/system/z4os-rgb.service      "$WANTS/z4os-rgb.service"
# P0-12?PortMaster ??????? + ??????
ln -sf /etc/systemd/system/z4os-pmbind.service "$WANTS/z4os-pmbind.service"
ln -sf /etc/systemd/system/z4os-romcard.service "$WANTS/z4os-romcard.service"
ln -sf /etc/systemd/system/z4os-power-guard.service "$WANTS/z4os-power-guard.service"
mkdir -p "$T/storage"
ln -sfn /media/roms "$T/roms"
ln -sfn /media/roms "$T/storage/roms"
# 稳定的 platform.json 路径（真实文件在 /run/z4os，前端可读 /etc/z4os/platform.json）
mkdir -p "$T/etc/z4os"
ln -sfn /run/z4os/platform.json "$T/etc/z4os/platform.json"
ln -sf /etc/systemd/system/z4os-bt-persist.service "$WANTS/z4os-bt-persist.service"
ln -sf /etc/systemd/system/z4os-bt.service         "$WANTS/z4os-bt.service"
ln -sf /etc/systemd/system/wireplumber.service	"$WANTS/wireplumber.service"
ln -sf /etc/systemd/system/z4os-audio-init.service     "$WANTS/z4os-audio-init.service"
install -m 755 "$BOARD/bin/memlat" "$T/usr/bin/memlat"
install -m 755 "$BOARD/bin/cpuclk" "$T/usr/bin/cpuclk"
install -m 755 "$BOARD/bin/z4os-rgb" "$T/usr/bin/z4os-rgb"   # 摇杆 WS2812 RGB
# 按机型输入归一化（Pocket AIS: play_joystick -> NGP45H 规范键码）
if [ -x "$OUT/tools/z4os-inputnorm" ]; then
  install -m 755 "$OUT/tools/z4os-inputnorm" "$T/usr/bin/z4os-inputnorm"
install -m 755 "$OUT/tools/z4os-dtbselect" "$T/usr/bin/z4os-dtbselect"
else
  echo "!! 缺 $OUT/tools/z4os-inputnorm（先跑 build/88-inputnorm.sh）" >&2
  exit 1
fi
install -m 755 "$BOARD/bin/cpufreq-probe" "$T/usr/bin/cpufreq-probe"
# CPU ???????? 2016 + ? vdd???? AVS ???????
mkdir -p "$T/usr/lib/z4os"
[ -f "$BOARD/../../kmod/z4os-cpu-ocvol.ko" ] && install -m 644 "$BOARD/../../kmod/z4os-cpu-ocvol.ko" "$T/usr/lib/z4os/z4os-cpu-ocvol.ko"
mkdir -p "$T/etc/systemd/system/timers.target.wants"
ln -sf /etc/systemd/system/z4os-rtc-sync.timer    "$T/etc/systemd/system/timers.target.wants/z4os-rtc-sync.timer"
ln -sf /etc/systemd/system/z4os-perfw.service  "$WANTS/z4os-perfw.service"
ln -sf /etc/systemd/system/pipewire.service	"$WANTS/pipewire.service"
# dropbear 必须显式 enable：Buildroot 只把它装到 /usr/lib/systemd/system，
# 并不会在 /etc/systemd/system/multi-user.target.wants 下建软链，
# 结果就是"systemd 到 multi-user 了但 22 端口始终不开"。
ln -sf /usr/lib/systemd/system/dropbear.service       "$WANTS/dropbear.service"
ln -sf /etc/systemd/system/z4os-audio.service        "$WANTS/z4os-audio.service"
# WiFi 只由 z4os-wifi.sh 管：Buildroot 自带的 wpa_supplicant.service 也会起一份，
# 两份 supplicant 抢同一控制接口（实测 ps 里有 2 个进程），必须禁掉。
rm -f "$WANTS/wpa_supplicant.service"
rm -f "$WANTS"/dbus-fi.w1.wpa_supplicant1.service

# BlueZ（Buildroot 装在 /usr/lib/systemd/system/）
if [ -f "$T/usr/lib/systemd/system/bluetooth.service" ]; then
  ln -sf /usr/lib/systemd/system/bluetooth.service "$WANTS/bluetooth.service"
  echo "    bluetooth.service 已启用"
fi

# getty：装了合成器就先不挂 getty，避免和 cage 抢 DRM/VT
# （没有合成器时保留 getty 便于本地调试）
if [ ! -x "$T/usr/bin/cage" ]; then
    GW="$T/etc/systemd/system/getty.target.wants"
    mkdir -p "$GW"
    rm -f "$GW"/getty@tty1.service
    ln -sf /usr/lib/systemd/system/getty@.service "$GW/getty@tty0.service"
    echo "    getty 已挂到 tty0（屏幕上可见）"
else
    rm -f "$T/etc/systemd/system/getty.target.wants/getty@tty"*.service
    echo "    有 cage：不挂 getty（屏幕交给合成器）"
fi

echo "==> SSH 公钥（rootfs 侧，切根后 dropbear 要读这里）"
mkdir -p "$T/root/.ssh"
if [ -f "$OUT/ssh/z4os_key.pub" ]; then
    cp -f "$OUT/ssh/z4os_key.pub" "$T/root/.ssh/authorized_keys"
    chmod 700 "$T/root/.ssh"; chmod 600 "$T/root/.ssh/authorized_keys"
    echo "    authorized_keys -> $T/root/.ssh/"
fi

echo "==> dropbear 主机密钥（rootfs 只读，不能让 dropbear 自己生成）"
# Buildroot 把 /etc/dropbear 做成了指向 /var/run/dropbear 的软链，
# 而 rootfs 是只读 squashfs → dropbear -R 生成密钥会失败。
# 这里换成真实目录并预置主机密钥。
rm -rf "$T/etc/dropbear"
mkdir -p "$T/etc/dropbear"
if [ -f "$OUT/ssh/dropbear_ed25519_host_key" ]; then
    cp -f "$OUT/ssh/dropbear_ed25519_host_key" "$T/etc/dropbear/"
    chmod 600 "$T/etc/dropbear/dropbear_ed25519_host_key"
    echo "    ed25519 主机密钥已内置"
fi
if [ -f "$OUT/ssh/dropbear_rsa_host_key" ]; then
    cp -f "$OUT/ssh/dropbear_rsa_host_key" "$T/etc/dropbear/"
    chmod 600 "$T/etc/dropbear/dropbear_rsa_host_key"
    echo "    rsa 主机密钥已内置"
fi

if [ -f "$OUT/ssh/dropbear_ecdsa_host_key" ]; then
    cp -f "$OUT/ssh/dropbear_ecdsa_host_key" "$T/etc/dropbear/"
    chmod 600 "$T/etc/dropbear/dropbear_ecdsa_host_key"
    echo "    ecdsa 主机密钥已内置"
fi

# ── Z4OS_USERS_MARK：补目录和系统用户 ───────────────────────
# 1) fstab 的挂载点必须先存在，否则 systemd 的 *.mount 单元直接失败
mkdir -p "$T/boot" "$T/data" "$T/apps" "$T/media/roms" "$T/data/logs" "$T/var/lib/bluetooth" "$T/var/lib/systemd/timesync" \
         "$T/var/tmp" "$T/var/log" "$T/var/cache" "$T/var/spool" "$T/var/lib/private"
# 2) dbus 守护进程需要 "dbus" 用户；systemd 的网络/解析/时间同步服务
#    也需要各自的用户（Buildroot 只装 unit 不建用户时会这样）
add_user() {
    u="$1"; uid="$2"
    grep -q "^$u:" "$T/etc/passwd" ||         echo "$u:x:$uid:$uid:$u:/run/$u:/bin/false" >> "$T/etc/passwd"
    grep -q "^$u:" "$T/etc/group"  || echo "$u:x:$uid:" >> "$T/etc/group"
    grep -q "^$u:" "$T/etc/shadow" || echo "$u:*:::::::" >> "$T/etc/shadow"
}
add_user dbus 81
add_user systemd-network 102
add_user systemd-resolve 103
add_user systemd-timesync 104
# 3) 运行时目录（/run 是 tmpfs，开机由 tmpfiles 创建）
mkdir -p "$T/etc/tmpfiles.d"
cat > "$T/etc/tmpfiles.d/z4os.conf" <<'TMPEOF'
d /run/dbus 0755 dbus dbus -
d /run/systemd/resolve 0755 systemd-resolve systemd-resolve -
TMPEOF
echo "    目录与系统用户已补齐"


# ── xkb 数据（cage/wlroots 必需）────────────────────────────
# 不从 Buildroot 编 xkeyboard-config（会拖进整条 X11 依赖链），
# 直接使用与 ROCKNIX 同源的预编译数据包。
if [ -f "$BOARD/rootfs-extras/xkb-data.tar.gz" ]; then
    mkdir -p "$T/usr/share"
    tar xzf "$BOARD/rootfs-extras/xkb-data.tar.gz" -C "$T/usr/share"
    mkdir -p "$T/usr/share/X11"
    ln -sfn /usr/share/xkeyboard-config-2 "$T/usr/share/X11/xkb"
    echo "    xkb 数据已安装（$(du -sh "$T/usr/share/xkeyboard-config-2" | cut -f1)）"
fi
echo "==> 开机模块列表"
mkdir -p "$T/etc/modules-load.d"
cat > "$T/etc/modules-load.d/z4os.conf" <<'EOF'
# Z4OS 外挂模块（顺序重要：先加载固件加载器）
# Wi-Fi 的 aic8800 模块按设备在 z4os-wifimod.service 里选（USB/SDIO 符号重名不能同时加载）
rocknix-joypad
rk3562-joystick
EOF

echo "==> 内核模块索引（modules.builtin 等，modprobe 需要）"
KMOD_SRC="$OUT/kernel/modules/lib/modules/$KREL"
for f in modules.builtin modules.builtin.modinfo modules.order; do
  [ -f "$KMOD_SRC/$f" ] && cp -f "$KMOD_SRC/$f" "$T/lib/modules/$KREL/" && echo "    $f"
done

echo "==> depmod"
# 优先用 Buildroot 编出来的 host depmod（与目标 kmod 版本一致）
if [ -x "$BR/output/host/bin/depmod" ]; then
  "$BR/output/host/bin/depmod" -b "$T" "$KREL" && echo "    host depmod OK"
else
  depmod -b "$T" "$KREL" 2>&1 | tail -1 || echo "   depmod 失败（不致命）"
fi

# ── 空闲管理 daemon（关屏 → 挂起）──────────────────────────────
# 背景：系统原本没有空闲策略，忘记关机就亮屏跑一夜（实测耗光电池）。
# 开机画面：静态二进制 + systemd 服务（动画从 initramfs 交接到前端启动）
if [ -x "$OUT/splash/z4os-splash" ]; then
    install -D -m 0755 "$OUT/splash/z4os-splash" "$T/usr/bin/z4os-splash"
    echo "    z4os-splash 已安装（$(du -h "$T/usr/bin/z4os-splash" | cut -f1)）"
fi

# ── Vulkan 1.1 降级档：ICD 包装层（上报真降级到 1.1，避免应用误判 1.3）──
if [ -f "$OUT/tools/libMaliVulkan-clamp.so" ] && [ -f "$T/usr/lib/mali/g29p1/libmali.so.1" ]; then
    V11="$T/usr/lib/mali/g29p1-11"
    mkdir -p "$V11"
    install -m 0755 "$OUT/tools/libMaliVulkan-clamp.so" "$V11/libMaliVulkan.so.1"
    ln -sfn ../g29p1/libmali.so.1 "$V11/libmali.so.1"
    for s_ in libEGL.so libEGL.so.1 libGLESv1_CM.so libGLESv1_CM.so.1 \
              libGLESv2.so libGLESv2.so.2 libgbm.so libgbm.so.1 libMali.so; do
        ln -sfn libmali.so.1 "$V11/$s_"
    done
    cat > "$V11/icd.json" <<'ICDEOF'
{
  "file_format_version": "1.0.0",
  "ICD": {
    "library_path": "/usr/lib/mali/g29p1-11/libMaliVulkan.so.1",
    "api_version": "1.1.0"
  }
}
ICDEOF
    echo "    g29p1-11（Vulkan 上报 1.1）已安装"
else
    echo "    !! 缺 libMaliVulkan-clamp.so 或 g29p1 blob，跳过 g29p1-11" >&2
fi

# Vulkan 能力探测（platform.json 的 vulkan_safe / push_descriptor 依赖它）
if [ -x "$OUT/tools/z4os-vkcheck" ]; then
    install -D -m 0755 "$OUT/tools/z4os-vkcheck" "$T/usr/bin/z4os-vkcheck"
    echo "    z4os-vkcheck 已安装"
elif [ -f "$ROOT/tools/z4os-vkcheck.c" ]; then
    echo "    !! 缺 out/tools/z4os-vkcheck（先跑 build/26-vkcheck.sh）" >&2
fi

if [ -x "$OUT/tools/z4os-gamma-wl" ]; then
    install -D -m 0755 "$OUT/tools/z4os-gamma-wl" "$T/usr/bin/z4os-gamma-wl"
    echo "    z4os-gamma-wl ???"
fi
if [ -x "$OUT/tools/z4os-gamma-apply" ]; then
    install -D -m 0755 "$OUT/tools/z4os-gamma-apply" "$T/usr/bin/z4os-gamma-apply"
    echo "    z4os-gamma-apply ???"
fi
if [ -x "$OUT/tools/z4os-idle" ]; then
    install -D -m 0755 "$OUT/tools/z4os-idle" "$T/usr/bin/z4os-idle"
    echo "    z4os-idle 已安装"
else
    echo "!! 缺 out/tools/z4os-idle（先编译 tools/z4os-idle.c）" >&2
    exit 1
fi

# ── 守卫：rootfs 必须包含基础挂载点 ─────────────────────────────
# 教训（2026-11-29）：清理 Qt 试编残留时误删了空目录（/proc /sys /mnt /home /srv 等），
# 打包后开机 systemd 报 "Failed to mount early API filesystems"，设备起不来。
for _d in dev proc sys tmp run mnt media boot root home srv opt var etc usr; do
    if [ ! -d "$T/$_d" ]; then
        echo "!! target 缺 /$_d（rootfs 不完整，打包会导致无法开机），已中止" >&2
        exit 1
    fi
done

# ── 防呆：压缩算法必须被内核支持 ────────────────────────────────
# 事故（2026-11-26）：rootfs 换成 zstd 压缩，但内核没开 CONFIG_SQUASHFS_ZSTD，
# 结果设备无法挂载根分区 → 黑屏，只能整盘重刷（还丢了 /apps）。
COMP="$SQUASH_COMP"
case "$COMP" in
  lzo)  KOPT=CONFIG_SQUASHFS_LZO ;;
  zstd) KOPT=CONFIG_SQUASHFS_ZSTD ;;
  xz)   KOPT=CONFIG_SQUASHFS_XZ ;;
  gzip) KOPT=CONFIG_SQUASHFS_ZLIB ;;
  *)    KOPT="" ;;
esac
if [ -n "$KOPT" ] && ! grep -q "^$KOPT=y" "$SRC/kernel/.config"; then
  echo "!! 内核没有 $KOPT，不能用 -comp $COMP 打包 rootfs（会导致无法挂载根分区）" >&2
  exit 1
fi

# ── NW.js 运行时（build/87-nwjs.sh 产出 out/nwjs）──────────────
# 放 P2 的 /opt/nwjs：系统级运行时，随镜像锁版本；数据仍写 /data。
if [ ! -f "$OUT/nwjs/lib/libnw.so" ]; then
  echo "!! 缺 $OUT/nwjs/lib/libnw.so（NW.js 不会进镜像，RPG Maker 类游戏会 command not found）" >&2
  echo "!! 先执行: bash build/87-nwjs.sh" >&2
  exit 1
fi
rm -rf "$T/opt/nwjs"
mkdir -p "$T/opt"
cp -a "$OUT/nwjs" "$T/opt/nwjs"
chmod +x "$T/opt/nwjs/nw" "$T/opt/nwjs/z4os-nw" 2>/dev/null
ln -sf /opt/nwjs/z4os-nw "$T/usr/bin/nwjs"
echo "    NW.js: $(du -sh "$T/opt/nwjs" | cut -f1)（/usr/bin/nwjs → /opt/nwjs/z4os-nw）"

# ── Vulkan WSI 层：给 Mali blob 补 wayland/xcb surface ──────────────
# 背景：Mali g29p1 的 blob 只有 VK_KHR_surface + VK_KHR_display，
# 没有 VK_KHR_wayland_surface / VK_KHR_xcb_surface（厂商镜像里的同版本也没有），
# 导致所有需要在窗口里呈现的 Vulkan 应用（PPSSPP/DuckStation/Dolphin/Flycast）
# 拿不到 surface。Khronos 的 WSI 层（MIT，Arm 2019）可以补上这三个扩展。
if [ -f "$BOARD/rootfs-extras/vulkan-wsi/libVkLayer_window_system_integration.so" ]; then
    install -D -m 0755 "$BOARD/rootfs-extras/vulkan-wsi/libVkLayer_window_system_integration.so" \
        "$T/usr/lib/libVkLayer_window_system_integration.so"
    install -D -m 0644 "$BOARD/rootfs-extras/vulkan-wsi/VkLayer_window_system_integration.json" \
        "$T/usr/share/vulkan/implicit_layer.d/VkLayer_window_system_integration.json"
    install -D -m 0644 "$BOARD/rootfs-extras/vulkan-wsi/LICENSE-MIT.txt" \
        "$T/usr/share/licenses/vulkan-wsi-layer/LICENSE-MIT.txt"
    echo "    Vulkan WSI 层已安装（提供 wayland/xcb/xlib surface；DISABLE_WSI_LAYER=1 可关）"
else
    echo "    (没有 rootfs-extras/vulkan-wsi，跳过 WSI 层)"
fi

echo "==> 重新生成 squashfs（直接从 target 打包，绕开 Buildroot 的整链 make）"
rm -f "$OUT/rootfs.squashfs"
mksquashfs "$T" "$OUT/rootfs.squashfs" -comp "$SQUASH_COMP" -noappend -all-root -no-progress
ls -lh "$OUT/rootfs.squashfs"
