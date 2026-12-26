/* cpu —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "cpu_state.h"

void cpu_set_gov(const char *gov)
{
    for (int c = 0; c < 4; c++) {
        char p[96];
        snprintf(p, sizeof(p), "/sys/devices/system/cpu/cpu%d/cpufreq/scaling_governor", c);
        sysfs_write_str(p, gov);
    }
}

/* 系统侧状态（V22+）：档位标称频率 / 温度 / 限频原因（变量已在文件头声明） */



void cpu_status_load(void)
{
    CpuState *z4s_cpu = cpu_state();
    z4s_cpu->cpu_oc_available = 0;   /* 2026-12-27 v104：入口重置；fopen失败/无 cpu 对象/无字段绝不留旧值 */
    char b[8192];
    FILE *f = fopen("/run/z4os/platform.json", "r");
    if (!f) f = fopen("/etc/z4os/platform.json", "r");
    if (!f) return;
    size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f); b[n] = 0;
    char *c = strstr(b, "\"cpu\"");
    if (!c) return;
    int nk = json_int(c, "nominal_khz", 0);
    if (nk > 0) z4s_cpu->cpu_nominal_khz = nk;
    int tc = json_int(c, "temp_c", -1);
    if (tc >= 0) z4s_cpu->cpu_temp_c = tc;
    char *m = strstr(c, "\"mode\"");
    if (m) {
        char *a = strchr(m, ':');
        if (a) a = strchr(a, '"');
        if (a) {
            char *b2 = strchr(a + 1, '"');
            if (b2) {
                char mode[16]; size_t l = (size_t)(b2 - a - 1);
                if (l >= sizeof(mode)) l = sizeof(mode) - 1;
                memcpy(mode, a + 1, l); mode[l] = 0;
                z4s_cpu->cpu_sys_tier = !strcmp(mode, "saver") ? 0 :
                               !strcmp(mode, "stock") ? 1 :
                               !strcmp(mode, "oc")    ? 2 : -1;
            }
        }
    }
    /* 2026-12-27 v104：读平台能力 cpu.oc_available（AIS 有 pwm-fan → true；NGP/XF/旧 rootfs 无字段 → false）。
     * 旧 rootfs 的 platform.json 无该字段 → 0 → UI 仍只有默认1.8/高频2.0 两档，绝不向系统发 oc。 */
    {
        char *oa = strstr(c, "\"oc_available\"");
        if (oa) {
            char *col = strchr(oa, ':');
            if (col) {
                col++;
                while (*col == ' ' || *col == '\t') col++;
                z4s_cpu->cpu_oc_available = (*col == 't' || *col == '1') ? 1 : 0;
            } else z4s_cpu->cpu_oc_available = 0;
        } else {
            z4s_cpu->cpu_oc_available = 0;
        }
    }
}

/* 2026-12-27 v104：CPU 档位能力辅助（第三档 OC 仅 AIS 等 oc_available=true 的机型显示/允许） */
int cpu_mode_count(void)
{
    return cpu_state()->cpu_oc_available ? NCPU_MODE : 2;
}

int cpu_mode_clamp(int mode)
{
    CpuState *z4s_cpu = cpu_state();
    if (mode < 0 || mode >= NCPU_MODE) mode = 0;
    if (mode == 2 && !z4s_cpu->cpu_oc_available) mode = 1;   /* NGP/XF/旧rootfs：夹回 0/1，禁止进入 2/发 oc */
    return mode;
}

int cpu_mode_step(int cur, int dx)
{
    int n = cpu_mode_count();
    int m = cpu_mode_clamp(cur);
    if (m >= n) m = 0;
    return (m + (dx > 0 ? 1 : n - 1)) % n;
}

/* 启动/游戏退出后：按系统标记恢复频率档（不自己判断，避免不一致） */


void cpu_boot_sync(void) { (void)!system("z4os-cpu-oc boot >/dev/null 2>&1 &"); cpu_status_load(); }

/* ---------------- GPU / DDR 调频（Z4OS_GPU_BOOST）----------------
 * 2026-12-04 发现：新基线镜像下 GPU 长期停在 300MHz、DDR 324MHz
 * （simple_ondemand 的 load 只有 25%，永远不够触发升频），
 * 导致 PPSSPP / flycast / pcsx 这类 GLES 应用即使 CPU 没吃满也卡。
 * 对策：进游戏时把 GPU/DDR 锁满频，回前端时还原成 ondemand。 */



void cpu_boost_for_game(void) { cpu_set_gov("performance"); }

/* 把 CPU 锁在固定频率（先抬上限再抬下限） */

/* 三档：0=省电 1.8G / 1=高频 2.0G / 2=超频 2.2G（V24 起系统侧提供 mode 子命令）
 * 统一走 z4os-cpu-oc mode <saver|stock|oc>；旧版本回退 safe/off/on。
 * governor 由系统侧按档位设置（saver=schedutil，stock/oc=performance），前端不再自己写。 */


void cpu_mode_apply(void)
{
    SettingsState *z4s_set = settings_state();
    CpuState *z4s_cpu = cpu_state();
    int mode = cpu_mode_clamp(z4s_set->set_cpu_mode);   /* v104：无效/无能力档夹回 0/1，绝不向系统发 oc */
    z4s_set->set_cpu_mode = mode;
    static const char *margs[NCPU_MODE] = { "saver", "stock", "oc" };
    static const char *fargs[NCPU_MODE] = { "safe",  "off",   "on" };
    char cmd[192];
    /* 后台执行：mode 切换含电压调整 + platform 刷新（v25 约 600ms~数秒），
     * 同步调用会把 UI 主线程堵住，表现为"切档卡住"。 */
    snprintf(cmd, sizeof(cmd),
             "(z4os-cpu-oc mode %s >/dev/null 2>&1 || z4os-cpu-oc %s >/dev/null 2>&1) &",
             margs[mode], fargs[mode]);
    if (system(cmd) != 0) { }
    z4s_cpu->cpu_refresh_at = SDL_GetTicks() + 2500;    /* 2.5s 后开始读回真实状态（OC 可能需 5-8s，主循环重试） */
    z4s_cpu->cpu_refresh_tries = 0;
}



/* ---- CPU 状态归属（原 app.c 的 cpu_* → cpu.c 私有） ---- */
static CpuState CS = { 0, 0, -1, 0, 0, 0 };
CpuState *cpu_state(void) { return &CS; }
