# z4os-saves.sh — Z4OS 存档目录“有卡→ROM 卡 / 无卡→/data”切换（3DS / DC / SS / Dolphin 即时存档共用）
#
# 用法（启动器 source 后调用）：
#   [ -f /apps/emulators/lib/z4os-saves.sh ] && . /apps/emulators/lib/z4os-saves.sh
#   command -v z4os_save_link >/dev/null 2>&1 && z4os_save_link <内部路径> <卡上路径> [标签]
#
# 语义：
#   - 有卡（platform.json "rom_mounted": true 且 /media/roms/SAVES 存在）：
#       卡上目录不存在则建；内部已有真实目录内容首次搬到卡（cp -a，失败退回 cp -r；都失败则保留内部不切），
#       然后内部路径变成指向卡上目录的软链（幂等；已指向别处则改链）。
#   - 无卡：若内部是软链则拆掉并建真实目录，之后新存档落 /data（卡上的旧数据不动）。
#   - ROM 卡是 exFAT（不能建软链）：软链一定建在内部 ext4 上指向卡目录，
#     与 wii/run.sh 的 GC/Wii、ps2/run.sh 的 memcards/sstates 同一模式。
#   - 返回 0 成功；非 0 失败（调用方继续用内部/默认路径，不阻断启动）。
#   - 测试钩子：Z4OS_PLATFORM_JSON、Z4OS_SAVES_ROOT 可覆盖判定路径（仅 host 测试用）。

z4os_save_card_mounted() {
    local pj sr
    pj=${Z4OS_PLATFORM_JSON:-/run/z4os/platform.json}
    sr=${Z4OS_SAVES_ROOT:-/media/roms/SAVES}
    grep -q '"rom_mounted": *true' "$pj" 2>/dev/null && [ -d "$sr" ]
}

z4os_save_link() {
    local int card tag cur
    int=${1:-}; card=${2:-}; tag=${3:-save}
    [ -n "$int" ] && [ -n "$card" ] || return 1
    if z4os_save_card_mounted; then
        mkdir -p "$(dirname "$card")" "$card" 2>/dev/null || { echo "z4os-save: $tag mkdir card failed: $card" >&2; return 1; }
        mkdir -p "$(dirname "$int")" 2>/dev/null || { echo "z4os-save: $tag mkdir internal failed: $int" >&2; return 1; }
        if [ -e "$int" ] && [ ! -L "$int" ]; then
            # 首次切卡：内部已有内容搬到卡（cp -a 在 exFAT 上可能因属主/权限返回非 0 → 退回 cp -r）
            if [ -d "$int" ]; then
                cp -a "$int/." "$card/" >/dev/null 2>&1 || cp -r "$int/." "$card/" >/dev/null 2>&1 || {
                    echo "z4os-save: $tag copy internal->card failed; keeping $int" >&2; return 1; }
                rm -rf "$int" 2>/dev/null || { echo "z4os-save: $tag remove internal failed: $int" >&2; return 1; }
            else
                rm -f "$int" 2>/dev/null || return 1
            fi
        fi
        if [ -L "$int" ]; then
            cur=$(readlink "$int" 2>/dev/null)
            if [ "$cur" != "$card" ]; then
                rm -f "$int" 2>/dev/null || return 1
                ln -s "$card" "$int" 2>/dev/null || { echo "z4os-save: $tag ln failed: $int -> $card" >&2; return 1; }
            fi
        elif [ ! -e "$int" ]; then
            ln -s "$card" "$int" 2>/dev/null || { echo "z4os-save: $tag ln failed: $int -> $card" >&2; return 1; }
        else
            # 内部仍是真实目录（迁移中 rm 失败等）：不覆盖，保留内部
            echo "z4os-save: $tag internal still real dir; skip switch: $int" >&2
            return 1
        fi
        echo "z4os-save: $tag -> card $card"
    else
        if [ -L "$int" ]; then rm -f "$int" 2>/dev/null || true; fi
        mkdir -p "$int" 2>/dev/null || { echo "z4os-save: $tag mkdir internal failed: $int" >&2; return 1; }
        echo "z4os-save: $tag -> internal $int"
    fi
    return 0
}
