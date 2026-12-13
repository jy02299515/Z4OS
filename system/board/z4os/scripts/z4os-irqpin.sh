#!/bin/sh
# z4os-irqpin —— 把外设中断从 CPU0 分散开（默认不启用）
#
# 背景：RK3562 上 GPU/vop/mmc/ehci/ADC 的中断默认全落在 CPU0（无 irqbalance）。
# 游戏时 GPU 中断密集，可能造成单核软中断饱和，而其他核空闲。
#
# 用法（手动）：
#   z4os-irqpin status    查看当前亲和性
#   z4os-irqpin apply     应用分散方案
#   z4os-irqpin reset     恢复默认（0-3）
#
# 注意：没有实测证明必须分散；如需开机自动应用，创建 /data/config/irqpin 后
#       在 systemd 里启用 z4os-irqpin.service（本脚本不自动改系统）。

set -u

cpu_of() {
    cat "/proc/irq/$1/smp_affinity_list" 2>/dev/null
}

# 按中断名匹配找 irq 号
find_irqs() {
    awk -v pat="$1" 'NR>1 {
        line=$0; sub(/^[^:]*:/, "", line);
        if (line ~ pat && line !~ /IPI|arch_timer|rk_timer|Rescheduling/) {
            sub(/:.*/, "", $0); gsub(/ /, "", $0); print $0
        }
    }' /proc/interrupts 2>/dev/null
}

pin() {
    name="$1"; cpu="$2"
    for irq in $(find_irqs "$name"); do
        if echo "$cpu" > "/proc/irq/$irq/smp_affinity_list" 2>/dev/null; then
            echo "  $name (irq $irq) -> cpu$cpu"
        else
            echo "  $name (irq $irq) 设置失败"
        fi
    done
}

case "${1:-status}" in
    status)
        echo "=== 当前外设中断亲和性 ==="
        for name in "ff320000.gpu" "ff400000.vop" "dw-mci" "ehci_hcd" "saradc" "ff990000.dma"; do
            for irq in $(find_irqs "$name"); do
                printf "  %-18s irq %-4s -> %s\n" "$name" "$irq" "$(cpu_of "$irq")"
            done
        done
        ;;
    apply)
        echo "=== 分散中断 ==="
        pin "ff320000.gpu" 2          # GPU -> CPU2
        pin "ff400000.vop" 2          # 显示 -> CPU2
        pin "ff407e00.iommu" 2
        pin "dw-mci" 1                # SD 卡 -> CPU1
        pin "ehci_hcd" 3              # USB -> CPU3
        pin "saradc" 3                # ADC 按键 -> CPU3
        pin "ff990000.dma" 1          # DMA -> CPU1
        echo "完成（重启后恢复默认）"
        ;;
    reset)
        echo "=== 恢复默认 0-3 ==="
        for name in "ff320000.gpu" "ff400000.vop" "ff407e00.iommu" "dw-mci" "ehci_hcd" "saradc" "ff990000.dma"; do
            for irq in $(find_irqs "$name"); do
                echo "0-3" > "/proc/irq/$irq/smp_affinity_list" 2>/dev/null && echo "  irq $irq -> 0-3"
            done
        done
        ;;
    *)
        echo "用法: z4os-irqpin status|apply|reset" >&2
        exit 2
        ;;
esac
