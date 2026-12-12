/* gpu —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void devfreq_set(const char *dev, const char *gov, const char *min_freq)
{
    char p[128];
    if (min_freq) {
        snprintf(p, sizeof(p), "%s/min_freq", dev);
        sysfs_write_str(p, min_freq);
    }
    if (gov) {
        snprintf(p, sizeof(p), "%s/governor", dev);
        sysfs_write_str(p, gov);
    }
}



void gpu_ddr_boost(void)
{
    /* 先抬 min 再切 performance，避免顺序问题 */
    /* GPU boost：优先 900MHz；旧镜像的 900 档 OPP 有 +63 错位会静默失败（回退 300MHz），
     * 写完后读回验证，低于 850MHz 则退到 800MHz（800 在所有镜像上都可用）。 */
    devfreq_set(GPU_DEV, "performance", "900000000");
    /* 用 min_freq 回读判断 900 是否被接受：刚启动时 cur_freq 还在 300MHz，
     * 用它判断会误判成"900 不支持"从而错误降频 */
    {
        int mn = read_int_file("/sys/class/devfreq/ff320000.gpu/min_freq");
        if (mn > 0 && mn < 850000000)
            devfreq_set(GPU_DEV, "performance", "800000000");
    }
    devfreq_set(DDR_DEV, "performance", "1056000000");
    fprintf(stderr, "z4os-shell: GPU/DDR 锁满频\n");
}



void gpu_ddr_restore(void)
{
    devfreq_set(GPU_DEV, "simple_ondemand", "300000000");
    devfreq_set(DDR_DEV, "simple_ondemand", "324000000");
}

/* 进游戏：只提升 governor，不碰频率 */

