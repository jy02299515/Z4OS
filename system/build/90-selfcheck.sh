#!/usr/bin/env bash
# 构建期自检：把"以为改了、其实没改/被删了"变成构建失败
#
# 历史教训（都发生在 2026-11-26~27）：
#   1. 给 61-inject 加的 NW.js 接线被后续编辑误删，构建照常通过
#   2. gamma 撤回后脚本删了，速查里还写着 z4os-gamma set
#   3. 73 用 stat、74 用 tar czf —— 设备是 busybox，两样都没有
#   4. platform.json 文档写了 nwjs 字段，platform.sh 其实不输出
#
# 用法: bash build/90-selfcheck.sh   （62-full-build.sh 会先跑它）
set -uo pipefail
source "$(dirname "$0")/env.sh"
export PATH=/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin

ROOT="$Z4OS_ROOT"
# docs 只在 G: 交付树里（tree-sync 不同步 docs），两个位置都支持
DOCS="$ROOT/docs"
[ -d "$DOCS" ] || DOCS="/mnt/g/DSH工作区/Z4OS/docs"

fail=0
ok()  { echo "  ✓ $*"; }
bad() { echo "  ✗ $*"; fail=$((fail + 1)); }

echo "===== 1. 关键脚本接线 ====="
# NW.js 段必须在 mksquashfs 之前（只看 grep 会漏"挪到后面"这种）
if awk '/nwjs/{n=NR} /mksquashfs/{m=NR} END{exit !(n>0 && m>0 && n<m)}' "$ROOT/build/61-rootfs-inject.sh"; then
    ok "61-inject: NW.js 段在 mksquashfs 之前（结构断言）"
else
    bad "61-inject: NW.js 段缺失或位于 mksquashfs 之后（NW.js 不会进镜像）"
fi
grep -q 'ln -sf /opt/nwjs/z4os-nw' "$ROOT/build/61-rootfs-inject.sh" \
    && ok "61-inject: 有 /usr/bin/nwjs 软链" || bad "61-inject: 缺 /usr/bin/nwjs 软链"
grep -q 'libnw.so' "$ROOT/build/61-rootfs-inject.sh" \
    && ok "61-inject: NW.js 缺失时硬失败" || bad "61-inject: 缺 NW.js 硬失败检查"
grep -q 'SZSZ' "$ROOT/build/30-image.sh" \
    && ok "30-image: rootfs 大小守卫" || bad "30-image: 缺 rootfs 大小守卫"
grep -q 'SQUASH_COMP=' "$ROOT/build/61-rootfs-inject.sh" \
    && ok "61-inject: 压缩算法单一来源 SQUASH_COMP" || bad "61-inject: 缺 SQUASH_COMP"

echo "===== 2. busybox 兼容（设备无 stat / tar 无 -z） ====="
if grep -q 'tar czf' "$ROOT/build/74-backup-apps.sh" 2>/dev/null; then
    bad "74-backup-apps.sh 用了 tar czf（busybox 不支持 -z）"
else
    ok "74-backup-apps.sh 未用 tar czf"
fi
if grep -q 'stat -c %s /tmp' "$ROOT/build/73-deploy-chunked.sh" 2>/dev/null; then
    bad "73-deploy-chunked.sh 用了 stat（设备没有 stat，应用 wc -c）"
else
    ok "73-deploy-chunked.sh 未用 stat"
fi

echo "===== 3. Vulkan / 空闲管理 ====="
[ -f "$ROOT/board/z4os/rootfs-extras/vulkan-wsi/libVkLayer_window_system_integration.so" ] \
    && ok "Vulkan WSI 层文件就绪" || bad "缺 Vulkan WSI 层文件（Vulkan 模拟器无法出窗口）"
grep -q 'VkLayer_window_system_integration' "$ROOT/build/61-rootfs-inject.sh" \
    && ok "61-inject: 会安装 WSI 层" || bad "61-inject: 没装 WSI 层"
echo "===== 16. CPU ??? ====="
# ???? dump?set -o pipefail ? dtc ?????????????????
DTS_DUMP=""
[ -f "$ROOT/out/kernel/rk3562-ngp45h.dtb" ] && \
    DTS_DUMP=$(dtc -I dtb -O dts "$ROOT/out/kernel/rk3562-ngp45h.dtb" 2>/dev/null || true)
case "$DTS_DUMP" in
    *opp-2016000063*) ok "DTB ? 2208MHz OPP ?" ;;
    *) bad "DTB ? 2208MHz OPP" ;;
esac
[ -x "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" ] && ok "z4os-cpu-oc ????" || bad "? z4os-cpu-oc.sh"
[ -f "$ROOT/src/buildroot/output/target/usr/bin/z4os-cpu-oc" ] \
    && ok "rootfs ? /usr/bin/z4os-cpu-oc" || bad "rootfs ? z4os-cpu-oc"
[ -L "$ROOT/src/buildroot/output/target/etc/systemd/system/multi-user.target.wants/z4os-cpu-oc.service" ] \
    && ok "cpu-oc ??? enable" || bad "cpu-oc ??? enable"
grep -q "CPU_OC" "$ROOT/board/z4os/scripts/z4os-platform.sh" \
    && ok "platform.json ?? cpu.oc" || bad "platform.json ? cpu.oc"

T="$ROOT/src/buildroot/output/target"
echo "===== 25. 电池保护与探测工具（v18）====="
[ -x "$T/usr/bin/z4os-cpu-guard" ] && bad "cpu-guard 不应再安装（2026-12-10 已移除）" || ok "cpu-guard 已移除（v29）"
grep -q "MAX_STOCK=2016000" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" 2>/dev/null \
    && ok "cpu-oc 标准档 1992（替代坏档 2016）" || bad "cpu-oc 标准档异常"
grep -q "2016000063" "$ROOT/board/z4os/dts/fix-board-dts.py" 2>/dev/null \
    && ok "DTB 脚本含 1992 档替换逻辑" || bad "DTB 缺 1992 替换"
[ -x "$T/usr/bin/cpufreq-probe" ] && ok "cpufreq-probe 已安装" || bad "缺 cpufreq-probe"

echo "===== 26. CPU overclock voltage module (v21) ====="
[ -f "$T/usr/lib/z4os/z4os-cpu-ocvol.ko" ] && ok "ocvol module installed" || bad "missing z4os-cpu-ocvol.ko"
grep -q "OC_UV=1300000" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" 2>/dev/null && ok "cpu-oc has OC voltage 1.30V" || bad "cpu-oc missing OC voltage"
grep -q "oc_apply_uv" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" 2>/dev/null && ok "cpu-oc applies/restores OC voltage" || bad "cpu-oc lacks oc_apply_uv"

echo "===== 27. PortMaster path compat (P0-12, v23) ====="
[ -L "$T/roms" ] && ok "/roms -> /media/roms" || bad "missing /roms symlink"
[ -L "$T/storage/roms" ] && ok "/storage/roms -> /media/roms" || bad "missing /storage/roms symlink"
[ -x "$T/usr/bin/z4os-pmbind" ] && ok "pmbind script installed" || bad "missing z4os-pmbind"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-pmbind.service" ] && ok "pmbind unit enabled" || bad "pmbind unit not enabled"
grep -q "z4os-pmbind.sh" "$ROOT/board/z4os/overlay/etc/systemd/system/z4os-frontend.service" && ok "frontend reruns pmbind on restart" || bad "frontend lacks pmbind hook"

echo "===== 28. CPU mode interface (v24) ====="
grep -q "mode saver|stock|oc" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" && ok "cpu-oc supports mode saver/stock/oc" || bad "cpu-oc lacks mode command"
grep -q "MODE_FILE=/data/config/cpu-mode" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" && ok "cpu mode persisted" || bad "cpu mode not persisted"
grep -q "CAP_STATE=/run/z4os/cpu-cap" "$ROOT/board/z4os/scripts/z4os-cpu-guard.sh.disabled" && ok "guard writes cap reason" || bad "guard lacks cap state"
grep -q "CPU_GUARD_REASON" "$ROOT/board/z4os/scripts/z4os-platform.sh" && ok "platform.json exposes guard" || bad "platform.json lacks guard"
[ -L "$T/etc/z4os/platform.json" ] && ok "/etc/z4os/platform.json symlink" || bad "missing stable platform.json path"

echo "===== 29. OC availability gate (v27) ====="
grep -q "OC_AVAILABLE_FILE=/etc/z4os/oc-available" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" && ok "cpu-oc has OC availability gate" || bad "cpu-oc lacks OC gate"
[ -f "$T/etc/z4os/oc-available" ] && bad "this board should NOT ship oc-available" || ok "OC disabled on this board (thermal)"

echo "===== 30. GPU 900MHz exact OPP (v28) ====="
DTS_GPU=$(dtc -I dtb -O dts "$ROOT/out/kernel/rk3562-ngp45h.dtb" 2>/dev/null || true)
case "$DTS_GPU" in *opp-900000063*) ok "GPU 900 gear uses firmware exact value" ;; *) bad "GPU 900 gear missing 900000063" ;; esac
case "$DTS_GPU" in *"opp-900000000 { "*) bad "GPU 900000000 still present" ;; *) ok "GPU plain 900000000 removed" ;; esac
grep -q "GPU OPP" "$ROOT/board/z4os/dts/fix-board-dts.py" && ok "dts script patches GPU OPP" || bad "dts script lacks GPU OPP patch"

echo "===== 31. ROM card compatibility (v31) ====="
[ -x "$T/usr/bin/z4os-romcard" ] && ok "romcard script installed" || bad "missing z4os-romcard"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-romcard.service" ] && ok "romcard unit enabled" || bad "romcard unit not enabled"
grep -q "Before=z4os-pmbind.service z4os-frontend.service" "$ROOT/board/z4os/overlay/etc/systemd/system/z4os-romcard.service" && ok "romcard ordered before pmbind/frontend" || bad "romcard ordering wrong"
grep -q "Requires=z4os-romcard.service" "$ROOT/board/z4os/overlay/etc/systemd/system/z4os-pmbind.service" && ok "pmbind requires romcard" || bad "pmbind order wrong"
grep -q "bind_ports" "$ROOT/board/z4os/scripts/z4os-romcard.sh" && ok "romcard binds ports dir" || bad "romcard lacks ports bind"
grep -q "rom_layout" "$ROOT/board/z4os/scripts/z4os-platform.sh" && ok "platform.json exposes rom_layout" || bad "platform.json lacks rom_layout"

echo "===== 32. Power policy: low-battery guard (v37) ====="
[ -x "$T/usr/bin/z4os-power" ] && ok "z4os-power installed" || bad "missing z4os-power"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-power-guard.service" ] && ok "power-guard enabled" || bad "power-guard not enabled"
grep -q "z4os-power.sh guard" "$ROOT/board/z4os/overlay/etc/systemd/system/z4os-power-guard.service" && ok "unit calls unified z4os-power guard" || bad "unit not using z4os-power guard"
grep -q "CAP_CRIT=1" "$ROOT/board/z4os/scripts/z4os-power.sh" && ok "guard threshold 1%" || bad "guard threshold wrong"
grep -q "V_LOW=0" "$ROOT/board/z4os/scripts/z4os-power.sh" && ok "voltage warn disabled (load sag)" || bad "voltage warn still enabled"
grep -q "systemctl poweroff" "$ROOT/board/z4os/scripts/z4os-power.sh" && ok "guard powers off gracefully" || bad "guard does not poweroff"

echo "===== 24. wpa_supplicant 独立单元（v17）====="
[ -f "$T/etc/systemd/system/z4os-wpa.service" ] && ok "z4os-wpa.service 存在" || bad "缺 z4os-wpa.service"
grep -q "systemctl start z4os-wpa.service" "$T/usr/bin/z4wifi" 2>/dev/null \
    && ok "z4wifi 通过单元启动 supplicant" || bad "z4wifi 未走单元"
grep -q "systemctl start z4os-wpa.service" "$T/usr/bin/z4os-wifi.sh" 2>/dev/null \
    && ok "开机脚本通过单元启动 supplicant" || bad "开机脚本未走单元"

echo "===== 23. 时间与契约版本（v15）====="
[ -f "$T/etc/z4os/contract.version" ] && ok "contract.version 存在（$(cat "$T/etc/z4os/contract.version" 2>/dev/null)）" || bad "缺 contract.version"
[ -f "$T/etc/systemd/timesyncd.conf.d/10-z4os.conf" ] && ok "NTP 国内源配置存在" || bad "缺 timesyncd drop-in"
[ -f "$T/etc/systemd/system/z4os-rtc-sync.timer" ] && ok "RTC 定时回写服务存在" || bad "缺 rtc-sync"
[ -L "$T/etc/systemd/system/timers.target.wants/z4os-rtc-sync.timer" ] && ok "rtc-sync.timer 已 enable" || bad "rtc-sync.timer 未 enable"
grep -q '"contract"' "$ROOT/board/z4os/scripts/z4os-platform.sh" && ok "platform.json 有 contract 字段" || bad "platform.json 缺 contract"

echo "===== 22. 发布卫生（凭据/个人数据）====="
[ -f "$ROOT/board/z4os/boot-extras/wpa.conf" ] \
    && bad "boot-extras 里含 wpa.conf（个人 WiFi 凭据）" || ok "boot-extras 无 wpa.conf（只有模板）"
grep -q "发布守卫：boot 分区不允许带真实 WiFi 凭据" "$ROOT/build/30-image.sh" 2>/dev/null \
    && ok "30-image 有凭据泄露守卫" || bad "30-image 缺凭据守卫"
grep -q "wpa.conf.example" "$ROOT/board/z4os/boot-extras/README.txt" 2>/dev/null \
    && ok "boot README 说明了 wpa.conf 用法" || ok "boot README 未提及（可接受）"

echo "===== 21. WiFi 接口（v14）====="
[ -x "$T/usr/bin/z4wifi" ] && ok "z4wifi 已安装" || bad "缺 z4wifi"
grep -q "/data/config/wpa.conf" "$T/usr/bin/z4os-wifi.sh" 2>/dev/null \
    && ok "开机脚本支持 /data/config/wpa.conf" || bad "开机脚本未支持 /data"
grep -q "try_connect" "$T/usr/bin/z4os-wifi.sh" 2>/dev/null \
    && ok "开机脚本有 /boot 回退逻辑" || bad "开机脚本缺 /boot 回退"
grep -q "pidof wpa_supplicant" "$T/usr/bin/z4os-wifi.sh" 2>/dev/null \
    && ok "开机脚本用 pidof（镜像无 pkill）" || bad "开机脚本仍依赖 pkill"

echo "===== 20. CPU 高频兜底（v12）====="
[ -x "$T/usr/bin/cpuclk" ] && ok "cpuclk 已安装" || bad "缺 cpuclk"
[ -x "$T/usr/bin/z4os-rgb" ] && ok "z4os-rgb 已安装" || bad "缺 z4os-rgb"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-rgb.service" ] \
    && ok "z4os-rgb service enabled" || bad "z4os-rgb service not enabled"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-cpu-guard.service" ] \
    && bad "cpu-guard 服务仍被 enable" || ok "cpu-guard 服务未 enable（已移除）"
grep -q "SAFE_MAX=1800000" "$ROOT/board/z4os/scripts/z4os-cpu-oc.sh" 2>/dev/null \
    && ok "cpu-oc 含 1800 兜底逻辑" || bad "cpu-oc 缺兜底"

echo "===== 19. 诊断/加固（v11）====="
[ -x "$T/usr/bin/memlat" ] && ok "memlat 已安装" || bad "缺 memlat"
[ -x "$T/usr/bin/z4os-perfw" ] && ok "z4os-perfw 已安装" || bad "缺 z4os-perfw"
[ -x "$T/usr/bin/z4os-degraded-check" ] && ok "一键取证脚本已安装" || bad "缺 z4os-degraded-check"
[ -x "$T/usr/bin/z4os-irqpin" ] && ok "irqpin 脚本已安装（默认不启用）" || bad "缺 z4os-irqpin"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-perfw.service" ] \
    && ok "perfw 服务已 enable" || bad "perfw 服务未 enable"
[ -f "$T/etc/sysctl.d/90-z4os-debug.conf" ] \
    && ok "阻塞检测 sysctl 配置存在" || bad "缺 90-z4os-debug.conf"
grep -q "CONFIG_DETECT_HUNG_TASK=y" "$ROOT/src/kernel/.config" 2>/dev/null \
    && ok "内核 hung_task 检测已启用" || bad "内核未启用 hung_task"
grep -q "CONFIG_SOFTLOCKUP_DETECTOR=y" "$ROOT/src/kernel/.config" 2>/dev/null \
    && ok "内核 softlockup 检测已启用" || bad "内核未启用 softlockup"

echo "===== 18. PipeWire（音频服务器）====="
T="$ROOT/src/buildroot/output/target"
[ -x "$T/usr/bin/pipewire" ] && ok "pipewire 已安装" || bad "缺 pipewire"
[ -x "$T/usr/bin/wireplumber" ] && ok "wireplumber 已安装" || bad "缺 wireplumber"
[ -L "$T/etc/systemd/system/multi-user.target.wants/pipewire.service" ] \
    && ok "pipewire.service 已 enable" || bad "pipewire.service 未 enable"
[ -L "$T/etc/systemd/system/multi-user.target.wants/wireplumber.service" ] \
    && ok "wireplumber.service 已 enable" || bad "wireplumber.service 未 enable"
find "$T" -name "libspa-bluez5.so" 2>/dev/null | grep -q . \
    && ok "bluez5 SPA 插件存在（蓝牙音频）" || bad "缺 bluez5 SPA 插件（蓝牙音频不可用）"
find "$T" -name "libasound_module_pcm_pipewire.so" 2>/dev/null | grep -q . \
    && ok "pipewire ALSA 插件存在（SDL→PipeWire）" || bad "缺 pipewire ALSA 插件"
[ -f "$T/etc/systemd/system.conf.d/z4os-env.conf" ] \
    && ok "?? XDG_RUNTIME_DIR?PipeWire socket ???" || bad "? system.conf.d/z4os-env.conf"
[ -f "$T/etc/alsa/conf.d/99-pipewire-default.conf" ] \
    && ok "ALSA default ? PipeWire?/etc/alsa/conf.d?" || bad "? /etc/alsa/conf.d ? pipewire ????"
[ -f "$T/etc/pipewire/pipewire.conf.d/10-z4os.conf" ] \
    && ok "PipeWire 参数配置（48k/1024）" || bad "缺 pipewire 参数配置"

echo "===== 17. 蓝牙开关 ====="
[ -x "$ROOT/board/z4os/scripts/z4os-bt.sh" ] && ok "z4os-bt 脚本存在" || bad "缺 z4os-bt.sh"
[ -f "$ROOT/src/buildroot/output/target/usr/bin/z4os-bt" ] \
    && ok "rootfs 有 /usr/bin/z4os-bt" || bad "rootfs 缺 z4os-bt"
[ -L "$ROOT/src/buildroot/output/target/etc/systemd/system/multi-user.target.wants/z4os-bt.service" ] \
    && ok "z4os-bt 服务已 enable" || bad "z4os-bt 服务未 enable"
[ -L "$ROOT/src/buildroot/output/target/etc/systemd/system/multi-user.target.wants/z4os-bt-persist.service" ] \
    && ok "bt-persist 服务已 enable" || bad "bt-persist 服务未 enable"
[ -f "$ROOT/board/z4os/overlay/etc/bluetooth/main.conf" ] \
    && ok "bluetooth main.conf 在 overlay" || bad "缺 bluetooth main.conf"
grep -q 'BLUETOOTH_PRESENT' "$ROOT/board/z4os/scripts/z4os-platform.sh" \
    && ok "platform.json 报告 bluetooth" || bad "platform.json 缺 bluetooth"

echo "===== 15. USB OTG host ====="
DTS_DUMP=""
[ -f "$ROOT/out/kernel/rk3562-ngp45h.dtb" ] && \
    DTS_DUMP=$(dtc -I dtb -O dts "$ROOT/out/kernel/rk3562-ngp45h.dtb" 2>/dev/null || true)
grep -q "^CONFIG_USB_DWC3_DUAL_ROLE=y" "$ROOT/src/kernel/.config" 2>/dev/null \
    && ok "?? DWC3 ????host ???" || bad "??? CONFIG_USB_DWC3_DUAL_ROLE=y"
grep -q "^CONFIG_USB_DWC3_GADGET=y" "$ROOT/src/kernel/.config" 2>/dev/null \
    && bad "???? gadget-only?host ????" || ok "???? gadget-only"
USB_NODE=$(printf "%s\n" "$DTS_DUMP" | sed -n "/usb@fe500000 {/,/};/p")
case "$USB_NODE" in
    *'dr_mode = "host"'*) ok "DTB: OTG ? dr_mode=host" ;;
    *) bad "DTB: OTG ??? host" ;;
esac
case "$USB_NODE" in
    *quirk-skip-phy-init*) bad "DTB: ?? quirk-skip-phy-init?host ? EPROTO?" ;;
    *) ok "DTB: ??? quirk-skip-phy-init" ;;
esac
grep -q "Z4OS_OTG_MODE" "$ROOT/board/z4os/dts/fix-board-dts.py" 2>/dev/null \
    && ok "fix-board-dts.py ?? Z4OS_OTG_MODE" || bad "fix-board-dts.py ? OTG ????"

echo "===== 14. zram swap ====="
[ -x "$ROOT/board/z4os/scripts/z4os-zram.sh" ] && ok "z4os-zram 脚本存在" || bad "缺 z4os-zram.sh"
[ -f "$ROOT/src/buildroot/output/target/usr/bin/z4os-zram" ] \
    && ok "rootfs 有 /usr/bin/z4os-zram" || bad "rootfs 缺 z4os-zram"
[ -L "$ROOT/src/buildroot/output/target/etc/systemd/system/multi-user.target.wants/z4os-zram.service" ] \
    && ok "zram 服务已 enable" || bad "zram 服务未 enable"
grep -q 'ZRAM_MB' "$ROOT/board/z4os/scripts/z4os-platform.sh" \
    && ok "platform.json 报告内存/zram" || bad "platform.json 缺内存字段"

echo "===== 13. Vulkan 1.1 降级档 ====="
[ -x "$ROOT/out/tools/libMaliVulkan-clamp.so" ] && ok "ICD 包装层已编译" || bad "缺 libMaliVulkan-clamp.so"
[ -f "$ROOT/src/buildroot/output/target/usr/lib/mali/g29p1-11/icd.json" ] \
    && ok "rootfs 有 g29p1-11/icd.json" || bad "rootfs 缺 g29p1-11"
grep -q 'VK_ICD_FILENAMES' "$ROOT/board/z4os/scripts/z4os-frontend-supervisor.sh" \
    && ok "supervisor 支持自带 ICD 的版本" || bad "supervisor 缺 VK_ICD_FILENAMES"

echo "===== 12. GPU 多版本（z4os-gpu） ====="
[ -f "$ROOT/board/z4os/scripts/z4os-gpu.sh" ] && ok "z4os-gpu 脚本存在" || bad "缺 z4os-gpu.sh"
[ -f "$ROOT/src/buildroot/output/target/usr/lib/mali/g29p1/libmali.so.1" ] \
    && ok "rootfs 有 g29p1 blob" || bad "rootfs 缺 g29p1 blob"
grep -q 'read_gpu' "$ROOT/board/z4os/scripts/z4os-frontend-supervisor.sh" \
    && ok "supervisor 支持按应用选 GPU" || bad "supervisor 缺 read_gpu"
grep -q 'GPU_BLOBS' "$ROOT/board/z4os/scripts/z4os-platform.sh" \
    && ok "platform.json 报告 gpu.blobs" || bad "platform.json 缺 gpu.blobs"

echo "===== 11. Vulkan 能力探测 ====="
[ -x "$ROOT/out/tools/z4os-vkcheck" ] && ok "z4os-vkcheck 二进制" || bad "缺 out/tools/z4os-vkcheck"
[ -x "$ROOT/src/buildroot/output/target/usr/bin/z4os-vkcheck" ] && ok "rootfs 内有 /usr/bin/z4os-vkcheck" || bad "rootfs 缺 z4os-vkcheck"
grep -q 'vulkan_safe' "$ROOT/board/z4os/scripts/z4os-platform.sh" \
    && ok "platform.json 报告 vulkan_safe" || bad "platform.json 缺 vulkan_safe"
grep -q 'z4os-vkcheck' "$ROOT/board/z4os/scripts/z4os-platform.sh" \
    && ok "platform.sh 调用 z4os-vkcheck" || bad "platform.sh 未用 vkcheck"

[ -x "$ROOT/out/tools/z4os-idle" ] \
    && ok "z4os-idle 已编译" || bad "缺 out/tools/z4os-idle（编译 tools/z4os-idle.c）"
[ -f "$ROOT/board/z4os/overlay/etc/systemd/system/z4os-idle.service" ] \
    && ok "z4os-idle.service 存在" || bad "缺 z4os-idle.service"
[ -x "$ROOT/board/z4os/overlay/usr/lib/systemd/system-sleep/z4os-wifi" ] \
    && ok "sleep hook 可执行（suspend 后恢复 WiFi）" || bad "sleep hook 缺或不可执行"
grep -q 'z4os-idle' "$ROOT/build/61-rootfs-inject.sh" \
    && ok "61-inject: 会安装 z4os-idle" || bad "61-inject: 没装 z4os-idle"

echo "===== 4. 显示栈会话切换（supervisor） ====="
SUP="$ROOT/board/z4os/scripts/z4os-frontend-supervisor.sh"
grep -q 'play_in_stack' "$SUP" && ok "supervisor: 会话级栈切换" || bad "supervisor: 缺 play_in_stack"
grep -q 'read_needs' "$SUP" && ok "supervisor: 读 launch.json.needs" || bad "supervisor: 不读 needs"
grep -q 'stack-error.json' "$SUP" && ok "supervisor: 失败写 stack-error.json" || bad "supervisor: 缺失败记录"
grep -q 'Z4OS_STACK' "$SUP" && ok "supervisor: 导出 Z4OS_STACK" || bad "supervisor: 没导出 Z4OS_STACK"

echo "===== 5. 不该存在的东西 ====="
[ -f "$ROOT/board/z4os/scripts/z4os-gamma.sh" ] \
    && bad "gamma 死脚本还在（board/z4os/scripts/z4os-gamma.sh）" || ok "无 gamma 死脚本"
for s in "$ROOT"/board/z4os/scripts/*.sh; do
    case "$(basename "$s")" in
        z4os-gamma*|z4os-*test*) bad "残留测试脚本: $(basename "$s")" ;;
    esac
done

echo "===== 6. 产物存在性 ====="
[ -f "$ROOT/out/nwjs/lib/libnw.so" ] \
    && ok "out/nwjs 就绪（$(du -sh "$ROOT/out/nwjs" | cut -f1)）" || bad "out/nwjs 不完整（跑 build/87-nwjs.sh）"
[ -f "$ROOT/out/tools/z4os-fallback-ui" ] && ok "兜底 UI 已编译" || bad "缺 out/tools/z4os-fallback-ui"
[ -f "$ROOT/out/kernel/Image" ] && ok "内核 Image" || bad "缺 out/kernel/Image"
[ -f "$ROOT/out/kernel/rk3562-ngp45h.dtb" ] && ok "设备树 DTB" || bad "缺 DTB"
[ -f "$ROOT/out/initramfs.cpio.gz" ] && ok "initramfs" || bad "缺 initramfs"

echo "===== 7. 压缩算法与内核匹配 ====="
COMP=$(grep -m1 '^SQUASH_COMP=' "$ROOT/build/61-rootfs-inject.sh" | cut -d= -f2 | tr -d '"')
case "$COMP" in
    lzo)  KOPT=CONFIG_SQUASHFS_LZO ;;
    zstd) KOPT=CONFIG_SQUASHFS_ZSTD ;;
    xz)   KOPT=CONFIG_SQUASHFS_XZ ;;
    gzip) KOPT=CONFIG_SQUASHFS_ZLIB ;;
    *)    KOPT="" ;;
esac
if [ -n "$KOPT" ] && grep -q "^$KOPT=y" "$ROOT/src/kernel/.config"; then
    ok "rootfs 压缩 $COMP 与内核 $KOPT 匹配"
else
    bad "rootfs 压缩 $COMP 与内核不匹配（$KOPT）——刷进去挂不上根分区"
fi

echo "===== 10. 开机画面（splash） ====="
# 资源
if [ -x "$ROOT/out/splash/z4os-splash" ]; then
    ok "z4os-splash 二进制（$(du -h "$ROOT/out/splash/z4os-splash" | cut -f1)）"
else
    bad "缺 out/splash/z4os-splash（先跑 build/25-splash.sh）"
fi
if ls "$ROOT"/out/splash/logo_*.ppm >/dev/null 2>&1; then
    ok "内核 logo PPM（$(ls "$ROOT"/out/splash/logo_*.ppm | head -1 | xargs basename)）"
else
    bad "缺 out/splash/logo_*.ppm"
fi
# 文件头必须是 ASCII P3（内核 pnmtologo 不认二进制 P6）
if [ -f "$ROOT/out/splash/logo_1024x768.ppm" ]; then
    head -1 "$ROOT/out/splash/logo_1024x768.ppm" | grep -qx 'P3' \
        && ok "logo 是 ASCII P3（pnmtologo 可接受）" || bad "logo 不是 P3（内核编不过）"
fi
# rootfs 内容
T="$ROOT/src/buildroot/output/target"
[ -x "$T/usr/bin/z4os-splash" ] && ok "rootfs 内有 /usr/bin/z4os-splash" || bad "rootfs 缺 z4os-splash"
[ -f "$T/etc/systemd/system/z4os-splash.service" ] && ok "splash 服务已装" || bad "缺 z4os-splash.service"
[ -L "$T/etc/systemd/system/multi-user.target.wants/z4os-splash.service" ] \
    && ok "splash 服务已 enable" || bad "splash 服务未 enable"
# 内核配置
if grep -q '^CONFIG_LOGO=y' "$ROOT/src/kernel/.config" 2>/dev/null; then
    ok "内核已启用 CONFIG_LOGO"
else
    bad "内核未启用 CONFIG_LOGO（不会有启动 logo）"
fi
# cmdline 静音
if grep -q 'quiet loglevel=3' "$ROOT/board/z4os/extlinux/extlinux.conf"; then
    ok "extlinux 已静音（quiet loglevel=3）"
else
    bad "extlinux 未静音（会满屏文字）"
fi
# 前端交接
grep -q 'frontend.started' "$ROOT/board/z4os/scripts/z4os-frontend-supervisor.sh" \
    && ok "supervisor 会通知 splash 退出" || bad "supervisor 缺 splash 交接"

echo "===== 9. defconfig 完整性（曾被截断过） ====="
DEFCONFIG="$ROOT/board/z4os/buildroot/configs/z4os_defconfig"
EXT_CONFIG="$ROOT/board/z4os/buildroot/Config.in"
missing_syms=""
for sym in \
    BR2_TOOLCHAIN_BUILDROOT_CXX \
    BR2_PACKAGE_VULKAN_LOADER \
    BR2_PACKAGE_VULKAN_TOOLS \
    BR2_PACKAGE_XORG7 \
    BR2_PACKAGE_Z4OS_ATK \
    BR2_PACKAGE_PANGO \
    BR2_PACKAGE_AT_SPI2_CORE \
    BR2_PACKAGE_LIBNSS \
    BR2_PACKAGE_CUPS \
    BR2_PACKAGE_XLIB_LIBXCOMPOSITE \
    BR2_PACKAGE_XLIB_LIBXDAMAGE \
    BR2_PACKAGE_XLIB_LIBXFIXES \
    BR2_PACKAGE_XLIB_LIBXRANDR \
    BR2_PACKAGE_SDL2_X11 \
    BR2_PACKAGE_WLROOTS_XWAYLAND \
    BR2_PACKAGE_EXFATPROGS ; do
    grep -q "^$sym=y" "$DEFCONFIG" || missing_syms="$missing_syms $sym"
done
if [ -z "$missing_syms" ]; then
    ok "defconfig 关键符号齐全（16 项）"
else
    bad "defconfig 缺:$missing_syms"
fi
# 外部树的包必须在 Config.in 里显式 source（kconfig 不支持通配符）
for pkg in z4os-libmali atk; do
    grep -q "package/$pkg/Config.in" "$EXT_CONFIG" \
        && ok "外部树已 source $pkg" || bad "外部树 Config.in 缺 $pkg 的 source 行"
done

echo "===== 8. 文档口径与实现一致性 ====="
CONTRACT="$DOCS/平台接口约定.md"
SPEEDUP="$DOCS/前端开发速查.md"
if [ -f "$CONTRACT" ]; then
    grep -q '系统侧不提供命令' "$CONTRACT" && ok "契约: gamma 归前端" || bad "契约: gamma 口径不对"
    grep -q 'NW.js' "$CONTRACT" && ok "契约: 有 NW.js 一节" || bad "契约: 缺 NW.js 一节"
    grep -q 'z4os-idle' "$CONTRACT" && ok "契约: 有电源/空闲一节" || bad "契约: 缺电源/空闲一节"
else
    bad "缺 docs/平台接口约定.md"
fi
if [ -f "$SPEEDUP" ]; then
    grep -q 'z4os-gamma set' "$SPEEDUP" && bad "速查: 仍写 z4os-gamma set（已废除）" || ok "速查: 无废除的 gamma 命令"
else
    bad "缺 docs/前端开发速查.md"
fi
# 契约 §6 的 platform.json 字段，必须在 platform.sh 里真的输出
PLATFORM="$ROOT/board/z4os/scripts/z4os-platform.sh"
if [ -f "$CONTRACT" ] && [ -f "$PLATFORM" ]; then
    FIELDS=$(awk '/^## 6\. platform\.json/,/^## 7\./' "$CONTRACT" \
             | grep -oE '"[a-z_]+"[[:space:]]*:' | tr -d '":' | sort -u)
    miss=0; checked=0
    for f in $FIELDS; do
        checked=$((checked + 1))
        grep -q "\"$f\"" "$PLATFORM" || { echo "  ✗ 契约 §6 有 $f，platform.sh 不输出"; miss=$((miss + 1)); }
    done
    if [ "$miss" -eq 0 ]; then ok "契约字段与 platform.sh 一致（查了 $checked 个）"; else fail=$((fail + miss)); fi
else
    bad "缺契约或 platform.sh，跳过字段交叉校验"
fi

echo "===== 音频声道模式（z4os-audio，2026-12-15）====="
[ -x "$T/usr/bin/z4os-audio" ] && ok "z4os-audio 已安装" || bad "缺 z4os-audio"
[ -f "$T/etc/z4os/mono-fc.conf" ] && ok "mono filter-chain 配置已装" || bad "缺 etc/z4os/mono-fc.conf"
grep -q "z4os-audio apply" "$T/etc/systemd/system/z4os-audio-init.service" && ok "audio-init 调 z4os-audio apply" || bad "audio-init 缺 z4os-audio apply"
grep -q "z4os_mono_sink" "$T/etc/z4os/mono-fc.conf" && ok "mono sink 名字对" || bad "mono sink 名不对"

echo "===== 红灯（power:red）低电/充电指示 ====="
grep -q "set_red_led" "$T/usr/bin/z4os-power.sh" && ok "z4os-power 含红灯逻辑" || bad "z4os-power 缺红灯逻辑"
[ -f "$T/etc/udev/rules.d/90-z4os-power-led.rules" ] && ok "红灯 udev 规则已装" || bad "缺 udev 红灯规则"
grep -q "power_supply" "$T/etc/udev/rules.d/90-z4os-power-led.rules" && ok "udev 规则匹配 power_supply" || bad "udev 规则内容不对"

echo "===== 挂载跟随 root 设备（2026-12-19 eMMC 克隆后）====="
GEN="$T/usr/lib/systemd/system-generators/z4os-follow-root"
[ -x "$GEN" ] && ok "z4os-follow-root generator 已装" || bad "缺 z4os-follow-root generator"
grep -q "Z4OS_MOUNTINFO" "$GEN" && ok "generator 含测试钩子" || bad "generator 内容不对"
if grep -qE '^LABEL=(BOOT|Z4OS-DATA|Z4OS-APPS)[[:space:]]' "$T/etc/fstab"; then
    bad "fstab 仍有 LABEL=BOOT/Z4OS-DATA/Z4OS-APPS（克隆后会和 eMMC 同名冲突）"
else
    ok "fstab 不再 LABEL 挂 boot/apps/data（走 generator 跟随 root）"
fi
grep -q '^LABEL=Z4OS-ROM' "$T/etc/fstab" && ok "ROM 卡 LABEL 挂载保留" || bad "ROM 卡挂载丢了"

echo
if [ "$fail" -eq 0 ]; then
    echo "===== 自检全部通过 ====="
    exit 0
fi
echo "===== 自检失败 $fail 项，先修再出镜像 ====="
exit 1
