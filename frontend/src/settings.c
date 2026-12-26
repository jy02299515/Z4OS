/* settings —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void settings_load(void)
{
    SettingsState *z4s_set = settings_state();
    FILE *f = fopen("/data/config/settings.json", "rb");
    if (f) {
        char b[512];
        size_t n = fread(b, 1, sizeof(b) - 1, f);
        fclose(f);
        b[n] = 0;
        z4s_set->set_brightness = json_int(b, "brightness", 100);
        z4s_set->set_volume = json_int(b, "volume", 78);
        z4s_set->set_standby = json_int(b, "standby", 1);
        z4s_set->set_gamma_r = json_int(b, "gamma_r", 100);
        z4s_set->set_gamma_g = json_int(b, "gamma_g", 100);
        z4s_set->set_gamma_b = json_int(b, "gamma_b", 100);
        z4s_set->set_cpu_mode = json_int(b, "cpu_mode", 0);
        z4s_set->set_sfx_style = json_int(b, "sfx_style", 0);   /* 注释沿用旧字段；CPU 档位见 cpu_mode */
        z4s_set->set_audio_out = json_int(b, "audio_out", 1);   /* 0=立体声 1=单声道（本机单扬声器默认 mono） */
        z4s_set->set_rgb_mode = json_int(b, "rgb_fx", json_int(b, "rgb_mode", 0));   /* 0关 1彩虹 2呼吸 3常亮(static) */
        z4s_set->set_rgb_bright = json_int(b, "rgb_bright", 100);
        {
            char cb[16];
            json_str(b, "rgb_color", cb, sizeof cb);
            if (cb[0]) {
                char *ep = NULL;
                unsigned long cv = strtoul(cb, &ep, 16);
                if (ep && *ep == 0 && cv <= 0xfffffful) z4s_set->set_rgb_color = (int)cv;
            }
        }
        z4s_set->set_rgb_last = json_int(b, "rgb_last", 1);   /* 最近/默认灯效：缺省彩虹 */
        z4s_set->set_sfx_on = json_int(b, "sfx_on", 1);       /* 按键音效：旧 settings 缺省开，保持旧行为 */
        /* UI 语言：旧 settings.json 无 lang → 保持默认 zh-CN；非白名单值忽略 */
        {
            char lb[16];
            json_str(b, "lang", lb, sizeof lb);
            if (lb[0] && !ui_lang_valid(lb)) fprintf(stderr, "z4os-shell: ignoring invalid settings.lang=%s\n", lb);
            if (lb[0]) {
                char canon[UI_LANG_CODE_MAX];
                if (ui_lang_normalize(lb, canon, sizeof canon)) ccpy(z4s_set->set_lang, sizeof(z4s_set->set_lang), canon);
            }
        }
    }
    if (z4s_set->set_cpu_mode < 0 || z4s_set->set_cpu_mode >= NCPU_MODE) z4s_set->set_cpu_mode = 0;   /* v104：settings_load 只做 0..NCPU_MODE-1 范围校验；OC 能力夹值在 cpu_status_load 之后（app.c）统一做 */
    if (z4s_set->set_audio_out < 0 || z4s_set->set_audio_out > 1) z4s_set->set_audio_out = 1;
    if (z4s_set->set_rgb_mode < 0 || z4s_set->set_rgb_mode >= RGB_FX_N) z4s_set->set_rgb_mode = 0;
    if (z4s_set->set_rgb_bright < 0) z4s_set->set_rgb_bright = 0;
    if (z4s_set->set_rgb_bright > 100) z4s_set->set_rgb_bright = 100;
    if (z4s_set->set_rgb_color < 0 || z4s_set->set_rgb_color > 0xffffff) z4s_set->set_rgb_color = RGB_COLOR_DEFAULT;
    if (z4s_set->set_rgb_last < 1 || z4s_set->set_rgb_last >= RGB_FX_N) z4s_set->set_rgb_last = 1;
    if (z4s_set->set_rgb_mode > 0) z4s_set->set_rgb_last = z4s_set->set_rgb_mode;
    if (z4s_set->set_sfx_on != 0 && z4s_set->set_sfx_on != 1) z4s_set->set_sfx_on = 1;
    if (z4s_set->set_brightness < 0) z4s_set->set_brightness = 0;
    if (z4s_set->set_brightness > 100) z4s_set->set_brightness = 100;
    if (z4s_set->set_volume < 0) z4s_set->set_volume = 0;
    if (z4s_set->set_volume > 100) z4s_set->set_volume = 100;
    if (z4s_set->set_standby < 0 || z4s_set->set_standby >= NSTANDBY) z4s_set->set_standby = 1;
    if (z4s_set->set_gamma_r < 50) z4s_set->set_gamma_r = 50;
    if (z4s_set->set_gamma_r > 150) z4s_set->set_gamma_r = 150;
    if (z4s_set->set_gamma_g < 50) z4s_set->set_gamma_g = 50;
    if (z4s_set->set_gamma_g > 150) z4s_set->set_gamma_g = 150;
    if (z4s_set->set_gamma_b < 50) z4s_set->set_gamma_b = 50;
    if (z4s_set->set_gamma_b > 150) z4s_set->set_gamma_b = 150;
}


void settings_save(void)
{
    SettingsState *z4s_set = settings_state();
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/settings.tmp.%d", (int)getpid());
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    fprintf(f, "{\"brightness\":%d,\"volume\":%d,\"standby\":%d,\"gamma_r\":%d,\"gamma_g\":%d,\"gamma_b\":%d,\"cpu_mode\":%d,\"sfx_style\":%d,\"audio_out\":%d,\"rgb_fx\":%d,\"rgb_bright\":%d,\"rgb_color\":\"%06x\",\"rgb_last\":%d,\"sfx_on\":%d,\"lang\":\"%s\"}\n",
            z4s_set->set_brightness, z4s_set->set_volume, z4s_set->set_standby, z4s_set->set_gamma_r, z4s_set->set_gamma_g, z4s_set->set_gamma_b, z4s_set->set_cpu_mode, z4s_set->set_sfx_style,
            z4s_set->set_audio_out, z4s_set->set_rgb_mode, z4s_set->set_rgb_bright, (unsigned)(z4s_set->set_rgb_color & 0xffffff), z4s_set->set_rgb_last, z4s_set->set_sfx_on,
            (ui_lang_valid(z4s_set->set_lang) ? z4s_set->set_lang : "zh-CN"));
    fclose(f);
    rename(tmp, "/data/config/settings.json");
}


void idle_apply(void)
{
    SettingsState *z4s_set = settings_state();
    int minutes = STANDBY_MIN[z4s_set->set_standby];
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
    SettingsState *z4s_set = settings_state();
    char cmd[96];
    snprintf(cmd, sizeof(cmd), "z4os-volume set %d >/dev/null 2>&1 &", z4s_set->set_volume);
    if (system(cmd) != 0) { /* 忽略：命令缺失时只存偏好 */ }
}


void brightness_apply(void)
{
    SettingsState *z4s_set = settings_state();
    char cmd[96];
    snprintf(cmd, sizeof(cmd), "z4os-brightness set %d >/dev/null 2>&1 &", z4s_set->set_brightness);
    if (system(cmd) != 0) { }
}

/* ---------------- CPU 模式（全局：作用于所有模拟器/游戏） ----------------
 * 2026-12-03 与系统侧约定（Z4OS-系统侧变更 §13）：
 *   前端**不再直接写 scaling_max_freq**；频率档统一交给 z4os-cpu-oc on|off|boot
 *   前端只负责 governor（schedutil / performance / powersave）
 *   游戏退出/前端启动时调 z4os-cpu-oc boot，按系统标记恢复，避免"标记与实际不一致" */




/* 音频输出：用户切换时调 z4os-audio set mono|stereo（系统写 /data/config/audio_out）；
 * 旧系统没有 z4os-audio 时回退写文件。启动不要调用本函数（用 audio_out_load 读状态）。 */
void audio_out_apply(void)
{
    SettingsState *z4s_set = settings_state();
    const char *mode = z4s_set->set_audio_out ? "mono" : "stereo";
    char cmd[128];
    snprintf(cmd, sizeof(cmd), "z4os-audio set %s >/dev/null 2>&1", mode);
    if (system(cmd) == 0) return;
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
}


/* 启动读取：以系统状态为准（z4os-audio get，再退 /data/config/audio_out），不主动 set */
void audio_out_load(void)
{
    SettingsState *z4s_set = settings_state();
    int got = 0;
    FILE *p = popen("z4os-audio get 2>/dev/null", "r");
    if (p) {
        char b[32] = "";
        if (fgets(b, sizeof(b), p)) {
            if (strstr(b, "mono")) { z4s_set->set_audio_out = 1; got = 1; }
            else if (strstr(b, "stereo")) { z4s_set->set_audio_out = 0; got = 1; }
        }
        pclose(p);
    }
    if (!got) {
        FILE *f = fopen("/data/config/audio_out", "rb");
        if (f) {
            char b[32] = "";
            if (fgets(b, sizeof(b), f)) {
                if (strstr(b, "mono")) { z4s_set->set_audio_out = 1; got = 1; }
                else if (strstr(b, "stereo")) { z4s_set->set_audio_out = 0; got = 1; }
            }
            fclose(f);
        }
    }
    (void)got;
}


/* RGB 灯效（v50+）：用户切换时调 z4os-rgb set <off|rainbow|breath|static>；系统存 /data/config/rgb.conf。
 * 旧系统兜底：命令失败时写 /data/config/rgb_mode 0/1。 */
void rgb_apply(void)
{
    SettingsState *z4s_set = settings_state();
    int m = (z4s_set->set_rgb_mode >= 0 && z4s_set->set_rgb_mode < RGB_FX_N) ? z4s_set->set_rgb_mode : 0;
    unsigned int c = (unsigned)z4s_set->set_rgb_color & 0xffffffu;
    char cmd[128];
    /* 系统侧 RGB 契约：off/rainbow 无需颜色；breath 可带 RRGGBB；static(常亮) 必须带 RRGGBB；
     * 默认主题粉 #ff5c7c；AIS(MUC) 会按通道阈值量化，NGP(WS) 真彩。 */
    if (m == 1) snprintf(cmd, sizeof(cmd), "z4os-rgb set rainbow >/dev/null 2>&1");
    else if (m == 2) snprintf(cmd, sizeof(cmd), "z4os-rgb set breath %06x >/dev/null 2>&1", c);
    else if (m == 3) snprintf(cmd, sizeof(cmd), "z4os-rgb set static %06x >/dev/null 2>&1", c);
    else snprintf(cmd, sizeof(cmd), "z4os-rgb set off >/dev/null 2>&1");
    if (system(cmd) == 0) return;
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/rgb_mode.tmp.%d", (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) {
        char b[16];
        int n = snprintf(b, sizeof(b), "%d\n", z4s_set->set_rgb_mode ? 1 : 0);
        if (write(fd, b, (size_t)n) < 0) {}
        close(fd);
        rename(tmp, "/data/config/rgb_mode");
    }
}


void rgb_bright_apply(void)
{
    SettingsState *z4s_set = settings_state();
    char cmd[96];
    snprintf(cmd, sizeof(cmd), "z4os-rgb bright %d >/dev/null 2>&1", z4s_set->set_rgb_bright);
    if (system(cmd) != 0) { }
}

/* AIS MCU（无 ws2812）：bri 只有 3 档；系统侧 v97 映射 0-33→暗/34-66→中/67-100→亮。
 * 前端 AIS 亮度行显示 暗/中/亮，切档写入 5/50/100（同一档内系统亮度相同）。 */
int rgb_bright_level(int v)
{
    if (v <= 33) return 0;
    if (v <= 66) return 1;
    return 2;
}

const char *rgb_bright_level_name(int v)
{
    static const char *n[3] = { "暗", "中", "亮" };
    return n[rgb_bright_level(v)];
}


/* 启动读取：z4os-rgb status JSON → set_rgb_mode / set_rgb_bright（不主动 set，避免盖掉开机恢复） */
void rgb_load(void)
{
    SettingsState *z4s_set = settings_state();
    FILE *p = popen("z4os-rgb status 2>/dev/null", "r");
    if (!p) return;
    char b[256] = "";
    if (fgets(b, sizeof(b), p)) {
        if (strstr(b, "\"mode\":\"rainbow\"")) z4s_set->set_rgb_mode = 1;
        else if (strstr(b, "\"mode\":\"breath\"")) z4s_set->set_rgb_mode = 2;
        else if (strstr(b, "\"mode\":\"static\"")) z4s_set->set_rgb_mode = 3;
        else if (strstr(b, "\"mode\":\"off\"")) z4s_set->set_rgb_mode = 0;
        else if (strstr(b, "\"mode\":\"on\"")) z4s_set->set_rgb_mode = 1;
        char *bp = strstr(b, "\"bright\":");
        if (bp) {
            int v = atoi(bp + 9);
            if (v >= 0 && v <= 100) z4s_set->set_rgb_bright = v;
        }
        char *cp = strstr(b, "\"color\":\"");
        if (cp) {
            char *ep = NULL;
            unsigned long cv = strtoul(cp + 9, &ep, 16);
            if (ep && *ep == '"' && cv <= 0xfffffful) z4s_set->set_rgb_color = (int)cv;
        }
        if (z4s_set->set_rgb_mode > 0) z4s_set->set_rgb_last = z4s_set->set_rgb_mode;
    }
    pclose(p);
}



/* ---------------- 风扇（2026-12-26，AIS only） ----------------
 * 系统接口 /usr/bin/z4os-fan（rootfs 7dfacd67+）：
 *   status → {"present":true,"mode":"auto|off|manual","enable":2,"pwm1":0,"max":200,"temp_mc":41176}
 *   无风扇机型 NGP/XF → {"present":false}；命令缺失也视为无风扇。
 * 前端不直接写 sysfs；统一调 `z4os-fan mode auto|off|manual <pwm>`。
 * 设置项用 50..100% 表示手动转速（低于 50% 不提供；系统仍接受 0..200），PWM = pct*2（上限 200）。
 * 模式/数值由系统 /data/config/fan_mode 持久化。 */
void fan_load(void)
{
    SettingsState *z4s_set = settings_state();
    z4s_set->set_fan_present = 0;
    if (z4s_set->set_fan_pct < 50 || z4s_set->set_fan_pct > 100) z4s_set->set_fan_pct = 50;
    if (getenv("Z4OS_FAN_ABSENT")) { fprintf(stderr, "z4os-shell: fan absent (debug Z4OS_FAN_ABSENT)\n"); return; }
    FILE *p = popen("z4os-fan status 2>/dev/null", "r");
    if (!p) return;
    char b[320] = "";
    if (fgets(b, sizeof(b), p) && strstr(b, "\"present\":true")) {
        int m = 0, pwm = 0, temp = 0;
        if (strstr(b, "\"mode\":\"off\"")) m = 1;
        else if (strstr(b, "\"mode\":\"manual\"")) m = 2;
        char *pp = strstr(b, "\"pwm1\":");
        if (pp) pwm = atoi(pp + 7);
        char *tp = strstr(b, "\"temp_mc\":");
        if (tp) temp = atoi(tp + 10);
        z4s_set->set_fan_present = 1;
        z4s_set->set_fan_mode = m;
        z4s_set->set_fan_pwm = pwm;
        z4s_set->set_fan_temp = temp / 1000;
        if (m == 2) {
            int pct = (pwm + 1) / 2;          /* PWM 200 → 100%；150 → 75%；旧 <100 → 按 50% 显示 */
            if (pct < 50) pct = 50;
            if (pct > 100) pct = 100;
            z4s_set->set_fan_pct = pct;
        }
        fprintf(stderr, "z4os-shell: fan present mode=%d pwm=%d pct=%d temp=%d\n", m, pwm, z4s_set->set_fan_pct, z4s_set->set_fan_temp);
    }
    pclose(p);
}


void fan_mode_apply(void)
{
    SettingsState *z4s_set = settings_state();
    int m = z4s_set->set_fan_mode;
    if (m < 0 || m > 2) m = 0;
    z4s_set->set_fan_mode = m;
    int pct = z4s_set->set_fan_pct;      /* 手动范围 50..100%（PWM 100..200） */
    if (pct < 50) pct = 50;
    if (pct > 100) pct = 100;
    z4s_set->set_fan_pct = pct;
    char cmd[128];
    if (m == 0) snprintf(cmd, sizeof(cmd), "z4os-fan mode auto >/dev/null 2>&1");
    else if (m == 1) snprintf(cmd, sizeof(cmd), "z4os-fan mode off >/dev/null 2>&1");
    else snprintf(cmd, sizeof(cmd), "z4os-fan mode manual %d >/dev/null 2>&1", pct * 2);
    if (system(cmd) != 0) {
        fprintf(stderr, "z4os-shell: fan_mode_apply failed mode=%d pct=%d → reload\n", m, pct);
        fan_load();
    } else {
        fprintf(stderr, "z4os-shell: fan mode=%d pct=%d applied\n", m, pct);
        fan_load();          /* 刷新 pwm1/temp_mc（状态行）并确认系统实际值 */
    }
}
