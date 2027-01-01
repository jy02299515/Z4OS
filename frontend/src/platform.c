/* platform —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* features 数组内是否包含某特性（只看 "features":[ ... ] 段） */
static int features_has(const char *buf, const char *feat)
{
    const char *f = strstr(buf, "\"features\"");
    if (!f) return 0;
    f = strchr(f, '[');
    if (!f) return 0;
    const char *e = strchr(f, ']');
    if (!e) return 0;
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", feat);
    const char *p = strstr(f, pat);
    return p && p < e;
}

void load_platform(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    memset(&P, 0, sizeof(P));
    P.w = 1024; P.h = 768; P.hz = 60;
    snprintf(P.video_mode, sizeof(P.video_mode), "%s",
             getenv("SDL_VIDEODRIVER") ? getenv("SDL_VIDEODRIVER") : "kmsdrm");
    /* platform.json 的 font_ui 是旧系统/回退字体；主 UI 实际优先
     * /apps/assets/fonts/NotoSansSC-Medium.ttf（见 text.c load_fonts）。 */
    snprintf(P.font_ui, sizeof(P.font_ui), "/usr/share/fonts/wqy-zenhei/wqy-zenhei.ttc");
    snprintf(P.rom_root, sizeof(P.rom_root), "/media/roms/ROM");
    snprintf(P.gamepad, sizeof(P.gamepad), "/dev/input/event3");
    snprintf(P.power, sizeof(P.power), "/dev/input/event0");
    snprintf(P.volume, sizeof(P.volume), "/dev/input/event2");

    {
        const char *res = getenv("Z4OS_RES");       /* 调试：Z4OS_RES=1280x720 强制逻辑分辨率 */
        int rw = 0, rh = 0;
        if (res && sscanf(res, "%dx%d", &rw, &rh) == 2 && rw >= 320 && rh >= 240) { P.w = rw; P.h = rh; }
    }
    FILE *f = fopen("/run/z4os/platform.json", "rb");
    if (!f) return;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof(buf) - 1, f);
    fclose(f);
    buf[n] = 0;
    P.has_platform = 1;
    P.w = json_int(buf, "w", P.w);
    P.h = json_int(buf, "h", P.h);
    P.hz = json_int(buf, "hz", P.hz);
    /* platform.json 写的是布尔 true/false；json_int 的 atoi("true") 恒为 0（既存 bug）→ 用 json_bool，兼容旧数字写法 */
    P.rom_mounted = json_bool(buf, "rom_mounted", json_int(buf, "rom_mounted", 0));
    json_str(buf, "video_mode", P.video_mode, sizeof(P.video_mode));
    json_str(buf, "font_ui", P.font_ui, sizeof(P.font_ui));
    json_str(buf, "rom_root", P.rom_root, sizeof(P.rom_root));
    json_str(buf, "rom_layout", P.rom_layout, sizeof(P.rom_layout));
    json_str(buf, "rom_label", P.rom_label, sizeof(P.rom_label));
    json_str(buf, "gamepad", P.gamepad, sizeof(P.gamepad));
    {
        /* input 对象里的电源/音量 evdev（z4os-platform.sh 探测并输出；缺字段时保留默认 event0/event2） */
        char tmp[128];
        if (json_field(buf, "power", tmp, sizeof(tmp)) && tmp[0])
            snprintf(P.power, sizeof(P.power), "%s", tmp);
        if (json_field(buf, "volume", tmp, sizeof(tmp)) && tmp[0])
            snprintf(P.volume, sizeof(P.volume), "%s", tmp);
    }
    if (strstr(buf, "\"up\":true")) z4s_wifi->wifi = 1;
    else if (strstr(buf, "\"up\":false")) z4s_wifi->wifi = 0;
    P.brightness_ctl = json_bool(buf, "controllable", 0);
    P.gamma_size = json_int(buf, "gamma_lut_size", 0);
    P.ws2812 = features_has(buf, "ws2812");   /* NGP45H WS2812 真彩 0-100；AIS MCU 只有 3 档亮度 */
    {
        const char *res = getenv("Z4OS_RES");       /* 调试：在 json 解析后再覆盖一次 */
        int rw = 0, rh = 0;
        if (res && sscanf(res, "%dx%d", &rw, &rh) == 2 && rw >= 320 && rh >= 240) { P.w = rw; P.h = rh; }
    }
}

/* 启动自检：栈溢出检测（原在 app.c，按归属挪到平台层） */
void check_stack_error(void)
{
    const char *path = "/data/config/stack-error.json";
    FILE *f = fopen(path, "r");
    if (!f) return;
    char b[256] = {0};
    size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f);
    b[n] = 0;
    const char *e = strstr(b, "\"error\"");
    if (e) {
        e = strchr(e, ':');
        if (e) {
            e++;
            while (*e == ' ' || *e == '"') e++;
            char msg[160];
            size_t i = 0;
            while (*e && *e != '"' && *e != '}' && i < sizeof(msg) - 1) msg[i++] = *e++;
            msg[i] = 0;
            char t[256];
            ui_fmt(t, sizeof(t), "显示栈启动失败：%s（请检查日志）", msg);
            toast_set(t);
        }
    }
    remove(path);
}


/* 宽屏（16:9 起）列数：1280x720 → 游戏 5 列 / 首页 6 列 / 方块 6 列；4:3 维持原值 */
static int is_wide(void) { return P.w * 9 >= P.h * 16; }
int grid_cols(void) { return is_wide() ? 5 : GRID_COLS; }
int home_cols(void) { return is_wide() ? 6 : 5; }
int tile_cols(void) { return is_wide() ? 6 : TILE_COLS; }
