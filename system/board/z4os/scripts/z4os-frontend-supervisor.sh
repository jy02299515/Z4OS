#!/bin/sh
# z4os-frontend-supervisor —— 前端守护循环（P0-3 日志 / P0-4 退出码语义 / P0-1 双栈）
#
# 退出码契约：
#   0   正常退出          → 立即重启前端
#   200 主动让出（起游戏）→ 有 launch.json|launch.sh 就先跑游戏，再立即重启前端
#   其它 崩溃             → 3 秒后重启；连续 3 次 → 30 秒退避
#
# 日志：
#   /data/logs/frontend.log         supervisor 事件流（超过 1MB 截半）
#   /data/logs/frontend.last        异常退出时最后 64 行（纯文本，人读）
#   /data/logs/frontend.exit.json   异常退出时的 {"rc":..,"at":".."}（机器读）
#   前端自身 stdout/stderr 走 journal（journalctl -u z4os-frontend）
#
# 停止语义：systemctl restart/stop = 停止整个会话（前端 + 游戏），见契约 §停止与重启。

set -u

LOG_DIR=/data/logs
LOG=$LOG_DIR/frontend.log
LAST=$LOG_DIR/frontend.last
EXITJ=$LOG_DIR/frontend.exit.json
mkdir -p "$LOG_DIR" /data/config /run/z4os 2>/dev/null
chmod 700 /run/z4os 2>/dev/null

export XDG_RUNTIME_DIR=/run/z4os
export XDG_CACHE_HOME=/run/z4os/cache
mkdir -p "$XDG_CACHE_HOME" 2>/dev/null

log() {
    ts=$(date '+%Y-%m-%d %H:%M:%S' 2>/dev/null || echo "--:--:--")
    echo "[$ts] $*" | tee -a "$LOG"
}

rotate() {
    [ -f "$LOG" ] || return 0
    sz=$(wc -c < "$LOG" 2>/dev/null || echo 0)
    if [ "$sz" -gt 1048576 ]; then
        tail -c 524288 "$LOG" > "$LOG.tmp" 2>/dev/null && mv -f "$LOG.tmp" "$LOG"
    fi
}

read_mode() {
    m=$(head -1 /data/config/frontend.mode 2>/dev/null | tr -d '\r')
    [ -n "${m:-}" ] || m=sway   # 2026-12-24 缺省 sway（kmsdrm 为回退）
    case "$m" in
        kms|kmsdrm) echo kmsdrm ;;
        wayland|cage) echo wayland ;;
        sway) echo sway ;;
        weston|x11) echo weston ;;
        *) echo kmsdrm ;;
    esac
}

read_cmd() {
    c=$(head -1 /data/config/frontend.cmd 2>/dev/null | tr -d '\r')
    [ -n "${c:-}" ] || c=$(head -1 /boot/frontend.cmd 2>/dev/null | tr -d '\r')
    echo "$c"
}

# ── 显示栈：三栈并存、会话级切换（见 docs/平台接口约定.md）────────────
# needs: kms | wayland | x11（缺省=沿用前端模式）
# gpu: 选 Mali 用户态驱动版本（launch.json 的 "gpu"，缺省读 /data/config/gpu.default）
#      可选值来自 /usr/lib/mali/*（如 g29p1 / g24p0），无效则返回空（用系统默认）
read_gpu() {
    g=$(sed -n 's/.*"gpu"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' /data/config/launch.json 2>/dev/null | head -1)
    if [ -z "$g" ] && [ -f /data/config/gpu.default ]; then
        g=$(head -1 /data/config/gpu.default 2>/dev/null | tr -d ' \r\n')
    fi
    [ -n "$g" ] || g=g29p1
    [ -f "/usr/lib/mali/$g/libmali.so.1" ] || g=""
    echo "$g"
}

read_needs() {
    # v0.3.6 当前日常（三机型均 frontend.mode=sway）：sway 模式下所有游戏统一走 sway 合成器（旋转；不再有 kms 独占）。
    # 个别 kms-only 应用由 run.sh 自行适配 SDL Wayland；不回落 kms，避免和 sway 抢 DRM。
    if [ "$(read_mode)" = sway ]; then
        # 2026-12-24: eMMC 工具是 kms-only 独占应用：id/system=emmc + needs=kms → 允许从 sway 切 kms。
        # 其余仍统一 sway（不回落 kms，避免和 sway 抢 DRM）。
        if grep -qE '"system"[[:space:]]*:[[:space:]]*"emmc"' /data/config/launch.json 2>/dev/null && \
           grep -qE '"needs"[[:space:]]*:[[:space:]]*"kms"' /data/config/launch.json 2>/dev/null; then
            echo kms; return
        fi
        echo sway; return
    fi
    n=$(sed -n 's/.*"needs"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' /data/config/launch.json 2>/dev/null | head -1)
    if [ -z "${n:-}" ]; then
        case "$(read_mode)" in
            wayland) n=wayland ;;
            weston)  n=weston ;;
            *)       n=kms ;;
        esac
    fi
    case "$n" in kms|wayland|wayland-input|weston|x11|sway) echo "$n" ;; *) echo kms ;; esac
}

# 写"栈启动失败"记录，前端可读；绝不用别的栈偷偷跑
stack_fail() {
    id=$(sed -n 's/.*"id"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' /data/config/launch.json 2>/dev/null | head -1)
    ts=$(date -Iseconds 2>/dev/null || date)
    printf '{"id":"%s","rc":-1,"error":"stack:%s","at":"%s"}\n' "${id:-unknown}" "$1" "$ts" \
        > /data/config/stack-error.json 2>/dev/null
    rm -f /data/config/launch.json /data/config/launch.sh /data/config/launch.done 2>/dev/null
    log "!! 目标栈 $1 起不来，已写 stack-error.json（不回落）"
}

# 等 card0 被释放（切换必须串行）
wait_card0_free() {
    i=0
    while [ "$i" -lt 30 ]; do
        if ! ls -l /proc/[0-9]*/fd/* 2>/dev/null | grep -q 'dri/card0'; then
            return 0
        fi
        sleep 0.1
        i=$((i + 1))
    done
    return 1
}

# ── sway 合成器（2026-12-23 起三机型统一日常显示栈）─────────────────
# frontend.mode=sway（当前日常配置）使用；Z4OS 同时支持 KMSDRM 等其它显示栈。最小 kiosk 配置 /etc/sway/z4os.conf（无 bar/bg）。
# 旋转依 DTB rotation：XF55H=90/1280x720，AIS/NGP45H normal/1024x768。
# 固定 WAYLAND_DISPLAY=wayland-0；客户端 SDL_VIDEODRIVER=wayland。
# 退出：SIGTERM sway → 等退出 → 兜底 SIGKILL；清理 socket/lock。
SWAY_PID=""
SWAY_WL=""

start_sway() {
    # 2026-12-25: 同一 sway 会话复用（UI↔游戏不重建合成器，消除 ~0.85s 无 plane 黑窗）
    if [ -n "${SWAY_PID:-}" ] && kill -0 "$SWAY_PID" 2>/dev/null; then
        return 0
    fi
    SWAY_PID=""; SWAY_WL=""
    wait_card0_free || log "card0 仍被占用，尝试继续"
    rm -f /run/z4os/wayland-* /run/z4os/wayland-*.lock 2>/dev/null
    SWAY_WL=""
    # 注意：合成器自身不能带 WAYLAND_DISPLAY（否则 wlroots 走 nested Wayland 后端，
    # 报 Could not connect to remote display；和 cage 的坑一样，只给客户端设）。
    XDG_RUNTIME_DIR=/run/z4os XKB_CONFIG_ROOT=/usr/share/X11/xkb \
        sh -c 'unset WAYLAND_DISPLAY; exec /usr/bin/z4os-sway' >>"$LOG_DIR/sway.log" 2>&1 &
    SWAY_PID=$!
    i=0
    while [ "$i" -lt 60 ]; do
        # sway/wlroots 自动选 socket 名（可能是 wayland-0 或 wayland-1），检测实际名字
        for s in /run/z4os/wayland-*; do
            case "$s" in *.lock) continue ;; esac
            if [ -S "$s" ]; then
                SWAY_WL=$(basename "$s")
                # 等输出配置完成再放客户端：否则 SDL wayland 立即报
                # "SDL_Init: The video driver did not add any displays"（socket 先于 wl_output 出现）。
                ipc="/run/z4os/sway-ipc.$(id -u).$SWAY_PID.sock"
                [ -S "$ipc" ] || ipc=$(ls /run/z4os/sway-ipc.* 2>/dev/null | head -1)
                j=0
                while [ "$j" -lt 50 ]; do
                    SWAYSOCK="$ipc" /usr/bin/swaymsg -t get_outputs 2>/dev/null | grep -q '"type": "output"' && return 0
                    kill -0 "$SWAY_PID" 2>/dev/null || break
                    sleep 0.1
                    j=$((j + 1))
                done
                log "sway socket 已出现但输出未就绪（SWAYSOCK=$ipc），继续尝试"
                return 0
            fi
        done
        kill -0 "$SWAY_PID" 2>/dev/null || break
        sleep 0.1
        i=$((i + 1))
    done
    log "sway 起不来（/run/z4os/wayland-* 未出现），见 $LOG_DIR/sway.log"
    tail -n 12 "$LOG_DIR/sway.log" 2>/dev/null | while IFS= read -r l; do log "sway: $l"; done
    stop_sway
    return 1
}

stop_sway() {
    [ -n "${SWAY_PID:-}" ] || return 0
    if kill -0 "$SWAY_PID" 2>/dev/null; then
        kill -TERM "$SWAY_PID" 2>/dev/null
        i=0
        while kill -0 "$SWAY_PID" 2>/dev/null && [ "$i" -lt 30 ]; do sleep 0.1; i=$((i + 1)); done
        kill -9 "$SWAY_PID" 2>/dev/null
    fi
    wait "$SWAY_PID" 2>/dev/null
    SWAY_PID=""
    [ -n "${SWAY_WL:-}" ] && rm -f "/run/z4os/$SWAY_WL" "/run/z4os/$SWAY_WL.lock" 2>/dev/null
    SWAY_WL=""
}

# 起游戏 = 一次会话：建目标栈 → 跑游戏 → 拆栈
play_in_stack() {
    st="$1"
    GCMD="$Z4OS_RUN_GAME /data/config/launch.json"

    # 2026-12-25: 目标栈不是 sway（如 eMMC 工具走 kms）→ 先停保留的 sway 会话
    if [ "$st" != sway ] && [ -n "${SWAY_PID:-}" ] && kill -0 "$SWAY_PID" 2>/dev/null; then
        log "目标栈 $st：停止保留的 sway 会话"
        stop_sway
    fi

    # ── 选 Mali 用户态驱动（每应用可不同）──
    GPUVER=$(read_gpu)
    if [ -n "$GPUVER" ]; then
        export LD_LIBRARY_PATH="/usr/lib/mali/$GPUVER${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
        export Z4OS_GPU_BLOB="$GPUVER"
        # 某些版本自带 ICD（例如 g29p1-11：把上报降级到 1.1 的包装层）
        if [ -f "/usr/lib/mali/$GPUVER/icd.json" ]; then
            export VK_ICD_FILENAMES="/usr/lib/mali/$GPUVER/icd.json"
            log "GPU blob=$GPUVER（自带 ICD）"
        else
            log "GPU blob=$GPUVER"
        fi
    fi
    # x11 是 weston 的别名；Z4OS_STACK 报告真实栈名（kms|wayland|weston）
    case "$st" in x11) st=weston ;; esac
    export Z4OS_STACK="$st"
    export XDG_RUNTIME_DIR="${XDG_RUNTIME_DIR:-/run/z4os}"
    if [ "$st" = sway ] && [ -n "${SWAY_PID:-}" ] && kill -0 "$SWAY_PID" 2>/dev/null; then
        :  # 复用已有 sway 会话；card0 由 sway 持有是正常的，不等它释放
    else
        wait_card0_free || log "card0 仍被占用，尝试继续"
    fi
    case "$st" in
      sway)
        log "栈=sway（XF55H 合成器：transform + XWayland）"
        start_sway || { stack_fail sway; return 1; }
        WAYLAND_DISPLAY="${SWAY_WL:-wayland-0}" /usr/bin/z4os-gamma.sh apply >/dev/null 2>&1 &
        WAYLAND_DISPLAY="${SWAY_WL:-wayland-0}" DISPLAY=:0 SDL_VIDEODRIVER=wayland sh -c "$GCMD"
        RC=$?
        # 2026-12-25: 不 stop_sway —— 同会话回 UI（下一轮 run_sway 复用）
        return $RC
        ;;
      kms)
        log "栈=kms（独占 DRM）"
        SDL_VIDEODRIVER=kmsdrm sh -c "$GCMD"
        ;;
      wayland)
        log "栈=wayland（cage -- 游戏，cage 内含 Xwayland）"
        # 重要：cage 自身的环境里**不能**有 WAYLAND_DISPLAY，
        # 否则 wlroots 会判定为 nested 后端（去连别人的显示）而不是接管 DRM，
        # 报 "Could not connect to remote display" 后秒退。
        # WAYLAND_DISPLAY / DISPLAY 只给 cage 启动的子进程（游戏）。
        XKB_CONFIG_ROOT=/usr/share/X11/xkb WLR_LIBINPUT_NO_DEVICES=1 \
            /usr/bin/cage -- env WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 sh -c "$GCMD"
        ;;
      wayland-input)
        # 与 wayland 相同，但**不禁用 libinput**：允许 gptokeyb 等 uinput 虚拟设备
        # 被合成器识别（Ruffle/Flash 这类需要"手柄→虚拟鼠标/键盘"的移植）。
        # 注意：SDL/libretro 类应用自己读 evdev，开了 libinput 会双重输入，
        # 所以只有声明 needs="wayland-input" 的游戏才走这里。
        log "栈=wayland-input（cage + libinput，供 gptokeyb 等虚拟输入）"
        XKB_CONFIG_ROOT=/usr/share/X11/xkb \
            /usr/bin/cage -- env WAYLAND_DISPLAY=wayland-0 DISPLAY=:0 sh -c "$GCMD"
        ;;
      weston|x11)
        log "栈=$st（weston + XWayland）"
        /usr/bin/weston --backend=drm --xwayland --socket=wayland-0 \
                        --idle-time=0 >>"$LOG_DIR/weston.log" 2>&1 &
        WP=$!
        i=0
        while [ "$i" -lt 50 ]; do
            [ -S /run/z4os/wayland-0 ] && [ -S /tmp/.X11-unix/X0 ] && break
            sleep 0.1
            i=$((i + 1))
        done
        if [ ! -S /tmp/.X11-unix/X0 ]; then
            kill $WP 2>/dev/null; wait $WP 2>/dev/null
            stack_fail x11
            return 1
        fi
        DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 sh -c "$GCMD"
        RC=$?
        kill $WP 2>/dev/null; wait $WP 2>/dev/null
        return $RC
        ;;
    esac

}

# 通知开机画面退出（避免和前端抢 DRM）
splash_handoff() {
    mkdir -p /run/z4os 2>/dev/null
    : > /run/z4os/frontend.started 2>/dev/null
}

run_sway() {
    export Z4OS_STACK=sway
    log "mode=sway 启动: sway + $1"
    splash_handoff
    start_sway || return 1
    # 2026-12-24: sway 下重放 gamma（wlr-gamma-control 客户端常驻；sway 重启后要重新 apply）
    WAYLAND_DISPLAY="${SWAY_WL:-wayland-0}" /usr/bin/z4os-gamma.sh apply >/dev/null 2>&1 &
    WAYLAND_DISPLAY="${SWAY_WL:-wayland-0}" DISPLAY=:0 SDL_VIDEODRIVER=wayland sh -c "$1"
    RC=$?
    if [ "$RC" -eq 200 ]; then
        # 2026-12-25: 让出给游戏 —— 保留 sway 会话（同会话跑游戏，避免重建 ~0.85s 黑窗）
        log "mode=sway 前端让出 rc=200（保留 sway 会话）"
        return $RC
    fi
    log "mode=sway 前端退出 rc=$RC，关闭 sway"
    stop_sway
    return $RC
}

run_kmsdrm() {
    log "mode=kmsdrm 启动: $1"
    splash_handoff
    SDL_VIDEODRIVER=kmsdrm sh -c "$1"
}

run_wayland() {
    if [ -z "$1" ]; then
        log "mode=wayland 无前端，cage 空转（改配置后需 restart）"
        /usr/bin/cage -- /bin/sleep 86400
        return 0
    fi
    log "mode=wayland 启动: cage -- $1"
    splash_handoff
    XKB_CONFIG_ROOT=/usr/share/X11/xkb WLR_LIBINPUT_NO_DEVICES=1 \
        /usr/bin/cage -- sh -c "$1"
}

run_weston() {
    log "mode=weston 启动 weston(DRM+XWayland)"
    /usr/bin/weston --backend=drm --xwayland --socket=wayland-0 \
                    --idle-time=0 >>"$LOG_DIR/weston.log" 2>&1 &
    WPID=$!
    i=0
    while [ $i -lt 50 ]; do
        [ -S /run/z4os/wayland-0 ] && break
        sleep 0.1
        i=$((i + 1))
    done
    if [ -z "$1" ]; then
        log "mode=weston 无前端，合成器常驻"
        wait $WPID
        return $?
    fi
    log "mode=weston 运行: $1"
    splash_handoff
    DISPLAY=:0 WAYLAND_DISPLAY=wayland-0 SDL_VIDEODRIVER=wayland sh -c "$1"
    RC=$?
    log "mode=weston 前端退出 rc=$RC，关闭 weston"
    kill $WPID 2>/dev/null
    wait $WPID 2>/dev/null
    return $RC
}

BOOT_UP=$(cut -d" " -f1 /proc/uptime 2>/dev/null || echo 0)
log "=== supervisor 启动 === (uptime=${BOOT_UP}s，即内核启动后这么久)"
log "platform.json: $([ -f /run/z4os/platform.json ] && echo 已生成 || echo 缺失)"

fail=0
idle_logged=0
while :; do
    rotate
    MODE=$(read_mode)
    [ "${force_kms:-0}" = 1 ] && MODE=kmsdrm   # 2026-12-24: 写 mode 失败时本进程内存回退
    # 2026-12-25: 模式不再是 sway 时，停掉保留的 sway 会话（避免和 kms/cage 抢 DRM）
    if [ "$MODE" != sway ] && [ -n "${SWAY_PID:-}" ] && kill -0 "$SWAY_PID" 2>/dev/null; then
        log "mode=$MODE：停止保留的 sway 会话"
        stop_sway
    fi
    CMD=$(read_cmd)

    # 没有可用前端（未配置 / 不存在 / 不可执行）→ 用内置兜底 UI，
    # 保证屏幕永远不是黑的，并把原因显示出来（它自己读 frontend.cmd / exit.json）。
    FALLBACK=/usr/bin/z4os-fallback-ui
    USING_FALLBACK=0
    if [ -z "$CMD" ]; then
        [ "$idle_logged" = 1 ] || { log "没有配置前端，显示兜底 UI"; idle_logged=1; }
        CMD=$FALLBACK
        USING_FALLBACK=1
    else
        FIRST=${CMD%% *}
        case "$FIRST" in
            /*) [ -x "$FIRST" ] || { log "前端不可执行: $FIRST → 兜底 UI"; CMD=$FALLBACK; USING_FALLBACK=1; } ;;
            *)  command -v "$FIRST" >/dev/null 2>&1 || { log "前端命令不存在: $FIRST → 兜底 UI"; CMD=$FALLBACK; USING_FALLBACK=1; } ;;
        esac
        [ "$CMD" = "$FALLBACK" ] || idle_logged=0
    fi

    if [ "${USING_FALLBACK:-0}" = 1 ]; then
        # 兜底 UI 只在 kmsdrm 下跑：不需要合成器，也避开 SDL wayland+software 的段错误
        MODE_SAVED=$MODE
        MODE=kmsdrm
        [ "$MODE_SAVED" = "kmsdrm" ] || log "兜底 UI 改用 kmsdrm 渲染（原模式 $MODE_SAVED，合成器依赖不满足）"
        if [ -n "${SWAY_PID:-}" ] && kill -0 "$SWAY_PID" 2>/dev/null; then stop_sway; fi
    fi

    run_t0=$(date +%s)
    case "$MODE" in
        kmsdrm)  run_kmsdrm "$CMD" ;;
        wayland) run_wayland "$CMD" ;;
        weston)  run_weston "$CMD" ;;
        sway)    run_sway "$CMD" ;;
    esac
    rc=$?

    if [ "$rc" -eq 200 ]; then
        log "前端主动让出（rc=200）"
        fail=0
        if [ -f /data/config/launch.json ] || [ -f /data/config/launch.sh ]; then
            RUN_GAME=${Z4OS_RUN_GAME:-/usr/bin/z4os-run-game}
            [ -x "$RUN_GAME" ] || RUN_GAME="$(dirname "$0")/z4os-run-game.sh"
            export Z4OS_RUN_GAME="$RUN_GAME"
            STACK=$(read_needs)
            log "启动游戏: $(sed -n 's/.*"id"[[:space:]]*:[[:space:]]*"\([^"]*\)".*/\1/p' /data/config/launch.json 2>/dev/null | head -1)  栈=$STACK"
            # 子 shell 隔离：play_in_stack 里的 LD_LIBRARY_PATH（GPU blob 选择）
            # 不会污染 supervisor 之后启动前端的进程环境
            ( play_in_stack "$STACK" )
            GRC=$?
            log "游戏结束 rc=$GRC（栈=$STACK）"
            # 游戏期间合成器已随游戏退出，回到前端栈由下一轮循环重建
        else
            log "没有 launch.json/launch.sh，忽略让出请求"
        fi
        continue
    fi

    if [ "$rc" -eq 0 ]; then
        log "前端正常退出（rc=0），重启"
        fail=0
        continue
    fi

    # 2026-12-24: 部署/停止时被信号终止（HUP/INT/TERM）不算失败，不触发自动回退
    case "$rc" in
        129|130|143)
            log "前端被信号终止 rc=$rc（部署/停止，不计失败）"
            fail=0
            sleep 1
            continue
            ;;
    esac

    # 2026-12-24: 稳定运行 >=60s → 连续失败清零（避免偶发退出累积误判回退）
    run_dur=$(( $(date +%s) - run_t0 ))
    if [ "$run_dur" -ge 60 ]; then fail=0; fi
    fail=$((fail + 1))
    log "前端异常退出 rc=$rc（连续第 $fail 次，本次运行 ${run_dur}s）"
    tail -n 64 "$LOG" > "$LAST" 2>/dev/null
    printf '{"rc":%s,"at":"%s"}\n' "$rc" "$(date -Iseconds 2>/dev/null)" > "$EXITJ" 2>/dev/null
    if [ "$fail" -ge 3 ]; then
        if [ "$MODE" = "sway" ]; then
            # 安全阀: sway 连败 3 次 → 自动回退 kmsdrm（持久写 mode，重启仍生效）
            if printf 'kmsdrm\n' > /data/config/frontend.mode.tmp.$$ 2>/dev/null && mv -f /data/config/frontend.mode.tmp.$$ /data/config/frontend.mode 2>/dev/null; then
                log "!! sway 连续失败 ${fail} 次 → 自动回退 kmsdrm（已写 /data/config/frontend.mode）"
            else
                force_kms=1
                log "!! sway 连续失败 ${fail} 次 → 自动回退 kmsdrm（写 mode 失败！本进程内存回退，直到下次重启/切换）"
            fi
            if printf '{"at":"%s","from":"sway","to":"kmsdrm","rc":%s,"fail":%s}\n' "$(date -Iseconds 2>/dev/null || date)" "$rc" "$fail" > /data/logs/frontend-fallback.json 2>/dev/null; then
                :
            else
                log "!! 写 /data/logs/frontend-fallback.json 失败"
            fi
            fail=0
        else
            log "连续失败 3 次，退避 30 秒"
            sleep 30
        fi
    else
        sleep 3
    fi
done
