/* ui_sysinfo —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void human_size(unsigned long long b, char *out, size_t n)
{
    static const char *u[] = { "B", "KB", "MB", "GB", "TB" };
    double v = (double)b;
    int i = 0;
    while (v >= 1024.0 && i < 4) { v /= 1024.0; i++; }
    if (i == 0) snprintf(out, n, "%.0f%s", v, u[i]);
    else snprintf(out, n, "%.1f%s", v, u[i]);
}



void fs_usage(const char *path, char *out, size_t n)
{
    struct statvfs sv;
    if (statvfs(path, &sv) != 0 || sv.f_blocks == 0) { snprintf(out, n, "—"); return; }
    unsigned long long total = (unsigned long long)sv.f_blocks * sv.f_frsize;
    unsigned long long avail = (unsigned long long)sv.f_bavail * sv.f_frsize;
    unsigned long long used = total > avail ? total - avail : 0;
    char a[24], b[24];
    human_size(used, a, sizeof(a));
    human_size(total, b, sizeof(b));
    snprintf(out, n, "%s / %s", a, b);
}



void page_sysinfo(void)
{
    SettingsState *z4s_set = settings_state();
    CpuState *z4s_cpu = cpu_state();
    LibraryState *z4s_lib = library_state();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b(ui_tr("系统信息"), p.x + px(28), p.y + px(22), 20, C_TXT);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    /* 采集 */
    char rows[12][2][192];
    int n = 0;
    char v[96];

    /* 系统版本 */
    snprintf(rows[n][0], 96, "%s", ui_tr("系统版本"));
    snprintf(rows[n][1], 96, "Z4OS ver0.3.9");
    n++;

    /* 前端版本/体积 */
    struct stat st;
    if (stat("/proc/self/exe", &st) == 0) {
        char hs[24];
        human_size((unsigned long long)st.st_size, hs, sizeof(hs));
        snprintf(rows[n][0], 96, "%s", ui_tr("前端程序"));
        snprintf(rows[n][1], 96, "z4os-shell 0.3.9 (%s)", hs);
        n++;
    }

    /* 内核 */
    struct utsname un;
    if (uname(&un) == 0) {
        snprintf(rows[n][0], 96, "%s", ui_tr("内核"));
        snprintf(rows[n][1], sizeof(rows[n][1]), "%s %s", un.sysname, un.release);
        n++;
    }

    /* 运行时长 */
    {
        FILE *f = fopen("/proc/uptime", "r");
        double up = 0;
        if (f) { if (fscanf(f, "%lf", &up) != 1) up = 0; fclose(f); }
        int d = (int)(up / 86400), h = (int)(up / 3600) % 24, m = (int)(up / 60) % 60;
        snprintf(rows[n][0], 96, "%s", ui_tr("运行时长"));
        if (d > 0) ui_fmt(rows[n][1], 96, "%d 天 %d 小时 %d 分", d, h, m);
        else ui_fmt(rows[n][1], 96, "%d 小时 %d 分", h, m);
        n++;
    }

    /* 内存 */
    {
        long tot = 0, avail = 0;
        FILE *f = fopen("/proc/meminfo", "r");
        if (f) {
            char key[64], unit[16];
            long val;
            while (fscanf(f, "%63s %ld %15s", key, &val, unit) == 3) {
                if (!strcmp(key, "MemTotal:")) tot = val;
                else if (!strcmp(key, "MemAvailable:")) avail = val;
            }
            fclose(f);
        }
        char a[24], b[24];
        human_size((unsigned long long)avail * 1024, a, sizeof(a));
        human_size((unsigned long long)tot * 1024, b, sizeof(b));
        snprintf(rows[n][0], 96, "%s", ui_tr("内存"));
        ui_fmt(rows[n][1], 96, "可用 %s / 共 %s", a, b);
        n++;
    }

    /* 存储（只保留 ROM 卡） */
    fs_usage(P.rom_root[0] ? P.rom_root : "/media/roms/ROM", v, sizeof(v));
    if (P.rom_label[0] && P.rom_layout[0])
        ui_fmt(rows[n][0], 96, "ROM 卡 (%s·%s)", P.rom_label, P.rom_layout);
    else if (P.rom_label[0])
        ui_fmt(rows[n][0], 96, "ROM 卡 (%s)", P.rom_label);
    else
        snprintf(rows[n][0], 96, "%s", ui_tr("ROM 卡"));
    snprintf(rows[n][1], 96, "%s", v); n++;

    /* 屏幕 */
    snprintf(rows[n][0], 96, "%s", ui_tr("屏幕"));
    snprintf(rows[n][1], 96, "%d×%d @%dHz · %s", P.w, P.h, P.hz, P.video_mode);
    n++;

    /* CPU */
    {
        int cur = read_int_file("/sys/devices/system/cpu/cpu0/cpufreq/scaling_cur_freq");
        /* 与 CPU_MODE_NAME 保持一致（该数组定义在本函数之后，此处用局部副本） */
        int mode = z4s_set->set_cpu_mode;
        if (mode < 0 || mode >= NCPU_MODE) mode = 0;
        snprintf(rows[n][0], 96, "CPU");
        int mhz = z4s_cpu->cpu_nominal_khz > 0 ? z4s_cpu->cpu_nominal_khz / 1000 : (cur > 0 ? cur / 1000 : 0);
        snprintf(rows[n][1], 96, "4×A53 %.2f GHz · %s", mhz / 1000.0, ui_tr(CPU_MODE_NAME[mode]));
        n++;
    }

    /* 温度（取所有 thermal zone 最大值） */
    {
        int maxt = -1;
        for (int i = 0; i < 8; i++) {
            char path[96];
            snprintf(path, sizeof(path), "/sys/class/thermal/thermal_zone%d/temp", i);
            int t = read_int_file(path);
            if (t > maxt) maxt = t;
        }
        snprintf(rows[n][0], 96, "%s", ui_tr("温度"));
        if (maxt > 0) snprintf(rows[n][1], 96, "%.1f°C", maxt / 1000.0);
        else snprintf(rows[n][1], 96, "—");
        n++;
    }

    /* 游戏库 */
    snprintf(rows[n][0], 96, "%s", ui_tr("游戏库"));
    ui_fmt(rows[n][1], 96, "%d 个游戏 · 收藏 %d", z4s_lib->ngames, fav_count());
    n++;

    int top = p.y + px(78), bottom = p.y + p.h - px(54);
    int row_h = (bottom - top) / (n > 0 ? n : 1);
    if (row_h > px(34)) row_h = px(34);
    for (int i = 0; i < n; i++) {
        int y = top + i * row_h;
        text_cy(rows[i][0], p.x + px(28), y + row_h / 2, 13, C_DIM);
        text_cy(rows[i][1], p.x + p.w - px(28) - text_w(rows[i][1], 13), y + row_h / 2, 13, 0xcfe6ff);
    }
    text(ui_tr("B 返回"), p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
}


