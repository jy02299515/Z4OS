/* settings —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void settings_load(void)
{
    FILE *f = fopen("/data/config/settings.json", "rb");
    if (f) {
        char b[512];
        size_t n = fread(b, 1, sizeof(b) - 1, f);
        fclose(f);
        b[n] = 0;
        set_brightness = json_int(b, "brightness", 100);
        set_volume = json_int(b, "volume", 78);
        set_standby = json_int(b, "standby", 1);
        set_gamma_r = json_int(b, "gamma_r", 100);
        set_gamma_g = json_int(b, "gamma_g", 100);
        set_gamma_b = json_int(b, "gamma_b", 100);
        set_cpu_mode = json_int(b, "cpu_mode", 0);
        set_sfx_style = json_int(b, "sfx_style", 0);   /* 0=省电(默认) 1=高频 2=超频 */
        set_audio_out = json_int(b, "audio_out", 0);   /* 0=立体声 1=单声道 */
        set_rgb_mode = json_int(b, "rgb_mode", 0);     /* 0=关 1=开 */
    }
    if (set_cpu_mode < 0 || set_cpu_mode >= NCPU_MODE) set_cpu_mode = 0;   /* 旧值 2=超频 → 归 0 */
    if (set_audio_out < 0 || set_audio_out > 1) set_audio_out = 0;
    if (set_rgb_mode < 0 || set_rgb_mode > 1) set_rgb_mode = 0;
    if (set_brightness < 0) set_brightness = 0;
    if (set_brightness > 100) set_brightness = 100;
    if (set_volume < 0) set_volume = 0;
    if (set_volume > 100) set_volume = 100;
    if (set_standby < 0 || set_standby >= NSTANDBY) set_standby = 1;
    if (set_gamma_r < 50) set_gamma_r = 50;
    if (set_gamma_r > 150) set_gamma_r = 150;
    if (set_gamma_g < 50) set_gamma_g = 50;
    if (set_gamma_g > 150) set_gamma_g = 150;
    if (set_gamma_b < 50) set_gamma_b = 50;
    if (set_gamma_b > 150) set_gamma_b = 150;
}


void settings_save(void)
{
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/settings.tmp.%d", (int)getpid());
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "{\"brightness\":%d,\"volume\":%d,\"standby\":%d,\"gamma_r\":%d,\"gamma_g\":%d,\"gamma_b\":%d,\"cpu_mode\":%d,\"sfx_style\":%d,\"audio_out\":%d,\"rgb_mode\":%d}\n",
            set_brightness, set_volume, set_standby, set_gamma_r, set_gamma_g, set_gamma_b, set_cpu_mode, set_sfx_style,
            set_audio_out, set_rgb_mode);
    fclose(f);
    rename(tmp, "/data/config/settings.json");
}


void idle_apply(void)
{
    int minutes = STANDBY_MIN[set_standby];
    char tmp[64];
    int fd;
    snprintf(tmp, sizeof(tmp), "/data/config/idle_screen.tmp.%d", (int)getpid());
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char b[16];
        int n = snprintf(b, sizeof(b), "%d\n", minutes * 60);
        if (write(fd, b, n) < 0) {}
        close(fd);
        rename(tmp, "/data/config/idle_screen");
    }
    snprintf(tmp, sizeof(tmp), "/data/config/idle_suspend.tmp.%d", (int)getpid());
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char b[16];
        int n = snprintf(b, sizeof(b), "%d\n", minutes * 60 * 2);
        if (write(fd, b, n) < 0) {}
        close(fd);
        rename(tmp, "/data/config/idle_suspend");
    }
}



void volume_apply(void)
{
    char cmd[96];
    snprintf(cmd, sizeof(cmd), "z4os-volume set %d >/dev/null 2>&1 &", set_volume);
    if (system(cmd) != 0) { /* 忽略：命令缺失时只存偏好 */ }
}


void brightness_apply(void)
{
    char cmd[96];
    snprintf(cmd, sizeof(cmd), "z4os-brightness set %d >/dev/null 2>&1 &", set_brightness);
    if (system(cmd) != 0) { }
}

/* ---------------- CPU 模式（全局：作用于所有模拟器/游戏） ----------------
 * 2026-12-03 与系统侧约定（Z4OS-系统侧变更 §13）：
 *   前端**不再直接写 scaling_max_freq**；频率档统一交给 z4os-cpu-oc on|off|boot
 *   前端只负责 governor（schedutil / performance / powersave）
 *   游戏退出/前端启动时调 z4os-cpu-oc boot，按系统标记恢复，避免"标记与实际不一致" */




/* 音频输出：写 /data/config/audio_out（mono|stereo）并尝试调可选系统助手 z4os-audio。
 * 系统侧尚未提供助手时，只是保存偏好（不报错）。 */
void audio_out_apply(void)
{
    const char *mode = set_audio_out ? "mono" : "stereo";
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/audio_out.tmp.%d", (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char b[16];
        int n = snprintf(b, sizeof(b), "%s\n", mode);
        if (write(fd, b, (size_t)n) < 0) {}
        close(fd);
        rename(tmp, "/data/config/audio_out");
    }
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "z4os-audio set %s >/dev/null 2>&1 &", mode);
    if (system(cmd) != 0) { }
}


/* RGB 灯效：写 /data/config/rgb_mode（0|1）并尝试调可选系统助手 z4os-rgb。 */
void rgb_apply(void)
{
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/rgb_mode.tmp.%d", (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char b[16];
        int n = snprintf(b, sizeof(b), "%d\n", set_rgb_mode ? 1 : 0);
        if (write(fd, b, (size_t)n) < 0) {}
        close(fd);
        rename(tmp, "/data/config/rgb_mode");
    }
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "z4os-rgb set %s >/dev/null 2>&1 &", set_rgb_mode ? "on" : "off");
    if (system(cmd) != 0) { }
}
