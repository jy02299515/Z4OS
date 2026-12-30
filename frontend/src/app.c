/*
 * z4os-shell v0.4.5 — 前端骨架
 *
 * 契约要点（docs/平台接口约定.md v2）:
 *   - 读 /run/z4os/platform.json
 *   - frontend.cmd 以 exec 启动；SIGTERM 后 500ms 内落盘 session.json
 *   - 启动游戏：原子写 /data/config/launch.sh + launch.json → exit(200)
 *   - 不依赖 libmali：默认 software 渲染，GLES 可选
 *
 * 本版范围：四页 + HUD + 焦点导航 + session 持久化 + 空卡引导。
 * 封面/缩略图/字形图集留到 v0.2。
 */
#include "z4os.h"
#include "icons.h"
#include <errno.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm/drm_mode.h>
void ccpy(char *dst, size_t n, const char *src)
{
    if (!n) return;
    size_t l = src ? strlen(src) : 0;
    if (l >= n) l = n - 1;
    if (l) memcpy(dst, src, l);
    dst[l] = 0;
}


/* ================= 全局变量（批 0 暂留 app.c，单 TU） ================= */
SDL_Window *win;
SDL_Renderer *ren;
TTF_Font *fonts[6];
int font_px[6] = { 17, 19, 21, 24, 28, 34 };
float S = 1.0f;
Platform P;
Uint32 tick;
static int    g_focus_req = -1;
static int    g_lockrect_pending;      /* 预热五页：跳过 present，避免开机闪页 */
int running = 1, dirty = 1;
static volatile sig_atomic_t got_term = 0;
Uint32 last_input;
static unsigned ev_count, fr_count, it_count;
static int autolaunch_idx = -1;
static char autolaunch_sys[32];
static Uint32 autolaunch_at;
const char *TABS[] = { "首页", "游戏", "软件", "模拟器", "其他" };
const char *SYS[]  = { "全部", "PSP", "PS1", "PS2", "FC", "SFC", "GB", "GBC", "GBA", "NDS", "3DS", "N64", "NGC", "WII", "MD", "SS", "DC", "街机", "Flash", "RPGMK", "ONS", "KRKR", "RENPY", "WOLF", "Ports" };
const char *ROMSYS[] = { "", "psp", "psx", "ps2", "fc", "sfc", "gb", "gbc", "gba", "nds", "3ds", "n64", "ngc", "wii", "md", "saturn", "dc", "fbneo", "flash", "rpgmk", "ons", "krkr", "renpy", "wolf", "port" };
_Static_assert(sizeof(SYS) / sizeof(SYS[0]) == NSYS, "SYS[] must match NSYS");
_Static_assert(sizeof(ROMSYS) / sizeof(ROMSYS[0]) == NSYS, "ROMSYS[] must match NSYS");
const EmuEnt EMUS[] = {
    { "PPSSPP",      "PSP",  "/apps/emulators/psp/run.sh",  "wayland" },
    { "ARMSX2",      "PS2",  "/apps/emulators/ps2/run.sh",  "wayland" },
    { "DSperate",    "NDS",  "/apps/emulators/nds2/run.sh", "kms"     },
    { "Azahar",      "3DS",  "/apps/emulators/3ds/run.sh",  "wayland" },
    { "Flycast",      "DC",   "/apps/emulators/dc-flycast/run.sh", "wayland" },
    { "Ymir",         "SS",   "/apps/emulators/saturn-ymir/run.sh", "wayland" },
};
const char *RGB_FX_NAME[RGB_FX_N] = { "关", "彩虹流光", "呼吸", "常亮" };
const char *RGB_FX_KEY[RGB_FX_N] = { "off", "rainbow", "breath", "static" };
/* RGB 颜色预设色板（0xRRGGBB）：主题粉默认 + 红橙黄绿青蓝紫白；AIS MCU 会按通道阈值量化，NGP WS 真彩。 */
const unsigned int RGB_COLOR_PRESET[RGB_COLOR_N] = {
    0xff5c7c, 0xff0000, 0xff9500, 0xffd60a, 0x30d158, 0x32d6d6, 0x0a84ff, 0xaf52de, 0xffffff
};
const int STANDBY_MIN[5] = { 1, 5, 10, 30, 0 };
const char *CPU_MODE_NAME[NCPU_MODE] = { "默认 1.8GHz", "高频 2.0GHz", "超频 2.2GHz" };
const char *GPU_DEV = "/sys/class/devfreq/ff320000.gpu";
const char *DDR_DEV = "/sys/class/devfreq/dmc";
const char *POWERS[] = { "关机", "重启", "待机", "重启前端", "取消" };
int page_dirty = 1;
static const OskKey O0[] = {
    {"`","`",1,0},{"1","1",1,0},{"2","2",1,0},{"3","3",1,0},{"4","4",1,0},{"5","5",1,0},
    {"6","6",1,0},{"7","7",1,0},{"8","8",1,0},{"9","9",1,0},{"0","0",1,0},{"-","-",1,0},
    {"=","=",1,0},{"退格","",1.2f,2},{NULL,NULL,0,0}
};
static const OskKey O1[] = {
    {"q","q",1,0},{"w","w",1,0},{"e","e",1,0},{"r","r",1,0},{"t","t",1,0},{"y","y",1,0},
    {"u","u",1,0},{"i","i",1,0},{"o","o",1,0},{"p","p",1,0},{"[","[",1,0},{"]","]",1,0},
    {"\\","\\",1.95f,0},{NULL,NULL,0,0}
};
static const OskKey O2[] = {
    {"a","a",1,0},{"s","s",1,0},{"d","d",1,0},{"f","f",1,0},{"g","g",1,0},{"h","h",1,0},
    {"j","j",1,0},{"k","k",1,0},{"l","l",1,0},{";",";",1,0},{"'","'",1,0},
    {"完成","",2.7f,3},{NULL,NULL,0,0}
};
static const OskKey O3[] = {
    {"z","z",1,0},{"x","x",1,0},{"c","c",1,0},{"v","v",1,0},{"b","b",1,0},{"n","n",1,0},
    {"m","m",1,0},{",",",",1,0},{".",".",1,0},{"/","/",1,0},
    {"空格"," ",2.4f,4},{"Shift","",1.05f,1},{NULL,NULL,0,0}
};
static const OskKey P0[] = {
    {"~","~",1,0},{"!","!",1,0},{"@","@",1,0},{"#","#",1,0},{"$","$",1,0},{"%","%",1,0},
    {"^","^",1,0},{"&","&",1,0},{"*","*",1,0},{"(","(",1,0},{")",")",1,0},{"_","_",1,0},
    {"+","+",1,0},{"退格","",1.2f,2},{NULL,NULL,0,0}
};
static const OskKey P1[] = {
    {"Q","Q",1,0},{"W","W",1,0},{"E","E",1,0},{"R","R",1,0},{"T","T",1,0},{"Y","Y",1,0},
    {"U","U",1,0},{"I","I",1,0},{"O","O",1,0},{"P","P",1,0},{"{","{",1,0},{"}","}",1,0},
    {"|","|",1.95f,0},{NULL,NULL,0,0}
};
static const OskKey P2[] = {
    {"A","A",1,0},{"S","S",1,0},{"D","D",1,0},{"F","F",1,0},{"G","G",1,0},{"H","H",1,0},
    {"J","J",1,0},{"K","K",1,0},{"L","L",1,0},{":",":",1,0},{"\"","\"",1,0},
    {"完成","",2.7f,3},{NULL,NULL,0,0}
};
static const OskKey P3[] = {
    {"Z","Z",1,0},{"X","X",1,0},{"C","C",1,0},{"V","V",1,0},{"B","B",1,0},{"N","N",1,0},
    {"M","M",1,0},{"<","<",1,0},{">",">",1,0},{"?","?",1,0},
    {"空格"," ",2.4f,4},{"Shift","",1.05f,1},{NULL,NULL,0,0}
};
const OskKey *const OSK_TAB[2][OSK_NROWS] = {
    { O0, O1, O2, O3 },
    { P0, P1, P2, P3 },
};
const float OSK_INDENT[OSK_NROWS] = { 0.0f, 0.25f, 0.5f, 0.75f };

/* ---------------- 函数原型 ---------------- */

static void on_term(int sig);
/* ---------------- 主题与常量 ---------------- */






static void on_term(int sig) { (void)sig; got_term = 1; }


/* ---------------- 页面：首页 / 游戏 / 搜索 ---------------- */


/* ---------------- 页面：关于 / 其他 ---------------- */

int main(int argc, char **argv)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    SettingsState *z4s_set = settings_state();
    UiPagesState *z4s_ui = ui_pages_state();
    ToastState *z4s_toast = toast_state();
    CpuState *z4s_cpu = cpu_state();
    CoreState *z4s_core = core_state();
    LibraryState *z4s_lib = library_state();
    WifiState *z4s_wifi = wifi_ctx();
    (void)argc; (void)argv;
    setvbuf(stdout, NULL, _IONBF, 0);
    signal(SIGTERM, on_term);
    signal(SIGINT, on_term);

    load_platform();
    storage_trim_all();   /* 日志/缩略图配额（启动时裁剪可再生数据） */
    {
        const char *ov = getenv("Z4OS_ROM_ROOT");
        if (ov && ov[0]) snprintf(P.rom_root, sizeof(P.rom_root), "%s", ov);
    }
    S = P.h / 720.0f;

    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        fprintf(stderr, "SDL_Init: %s\n", SDL_GetError());
        return 1;
    }
    SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY, "1");
    Uint32 wf = SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN;
    if (getenv("Z4OS_RES")) wf = SDL_WINDOW_SHOWN;   /* 调试分辨率：不要用桌面全屏，窗口=逻辑尺寸 */
    win = SDL_CreateWindow("z4os", 0, 0, P.w, P.h, wf);
    if (!win) { fprintf(stderr, "window: %s\n", SDL_GetError()); return 1; }

    Uint32 rf = SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC;
    ren = SDL_CreateRenderer(win, -1, rf);
    if (!ren) ren = SDL_CreateRenderer(win, -1, SDL_RENDERER_SOFTWARE);
    if (!ren) { fprintf(stderr, "renderer: %s\n", SDL_GetError()); return 1; }

    SDL_RendererInfo info;
    SDL_GetRendererInfo(ren, &info);
    gamma_init();
    load_fonts();
    session_load();
    recent_load();
    favs_load();
    /* 2026-12-27 v104：先读 platform.json（含 cpu.oc_available）再 settings_load。
     * 否则能力未读（默认0）会把 AIS 已保存的 cpu_mode=2 夹成1；且下面音量同步若触发
     * settings_save() 会把错误的 1 写回 settings.json。cpu_status_load 只读文件，可在 SDL 初始化后调用。 */
    cpu_status_load();
    settings_load();
    {
        int loaded_cpu_mode = z4s_set->set_cpu_mode;
        z4s_set->set_cpu_mode = cpu_mode_clamp(loaded_cpu_mode);   /* 2026-12-27 v104：能力已知后夹值；AIS(oc_available=true) 保持2；无能力 2→1 */
        if (z4s_set->set_cpu_mode != loaded_cpu_mode) settings_save();   /* 无 OC 能力时把 persisted 2 归一化回 1（NGP/旧rootfs）；AIS 不触发、不写回1 */
    }
    /* UI i18n：有效 Z4OS_LANG（调试）> settings.lang > 默认 zh-CN；与 coreopts i18n.c 独立。
     * 语言切换时 action.c 会保存后自动重启前端（rc=0），新进程在此读取 settings.lang；必须早于首帧/早期 settings_save。 */
    ui_lang_init(z4s_set->set_lang, getenv("Z4OS_LANG"));
    /* 全局音量键守护（独立模拟器/串流期间）会改 /data/config/volume → 前端启动时同步，
     * 避免旧 settings.json 里的 set_volume 再把系统音量覆盖回去。 */
    {
        FILE *vf = fopen("/data/config/volume", "r");
        if (vf) {
            int nv = -1;
            if (fscanf(vf, "%d", &nv) == 1 && nv >= 0 && nv <= 100 && nv != z4s_set->set_volume) {
                z4s_set->set_volume = nv;
                volume_apply();
                settings_save();
                fprintf(stderr, "z4os-shell: 音量同步自 /data/config/volume %d%%\n", nv);
            }
            fclose(vf);
        }
    }
    gpu_ddr_restore();    /* 回前端：GPU/DDR 还原 ondemand */
    /* SSH 开关持久化：/etc/systemd/system 只读，用 /data/config/ssh-off 标记 */
    if (access("/data/config/ssh-off", F_OK) == 0) {
        if (system("systemctl stop dropbear >/dev/null 2>&1") != 0) { }
    } else {
        if (system("systemctl start dropbear >/dev/null 2>&1") != 0) { }
    }
    /* 2026-12-27 v103 (B): 不再在这里调 z4os-cpu-oc boot。它会在每次前端启动时后台再做一遍
     * set_high_toggle(1800→2016) + verify_or_fallback；若正好撞上第一次进游戏（cpu_boost 写
     * governor=performance），实测 2016 档 CPLL 锁不住（PMU 396/577/520MHz）→ verify 读 0.573
     * → fallback max=1800 → "首次启动应用降频"。开机已由 z4os-cpu-oc.service 应用档位（stock
     * 档开机即 performance）；这里的 cpu_status_load() 只读状态，不改频率。 */
    cpu_status_load();    /* 读标称频率/温度/限频原因 */
    /* 2026-12-27 v104：以系统实际档位为准（0/1/2）。OC 第三档是否可用由 platform.json cpu.oc_available
     * （pwm-fan/DTB）决定：oc_available=false 时 cpu_mode_clamp 把 2 夹回 1，绝不向系统发 oc；
     * 不再把 tier==2 强制落回 stock（旧逻辑会抹掉 AIS 的 OC 档）。 */
    if (z4s_cpu->cpu_sys_tier >= 0) z4s_set->set_cpu_mode = cpu_mode_clamp(z4s_cpu->cpu_sys_tier);
    if (access("/data/config/cpu-mode", F_OK) != 0) {     /* 首次启动：默认档 1.8G */
        z4s_set->set_cpu_mode = 0;
        cpu_mode_apply();
    }
    vt_set_graphics(1);   /* 抑制 fbcon 把文字画到屏幕 */
    idle_apply();
    audio_out_load();
    rgb_load();
    fan_load();          /* 2026-12-26：AIS pwmfan；NGP/XF present=false → 设置项隐藏 */
    check_stack_error();
    if (P.brightness_ctl) {
        FILE *bp = popen("z4os-brightness get", "r");
        if (bp) {
            int hv = 0;
            if (fscanf(bp, "%d", &hv) == 1 && hv > 0) z4s_set->set_brightness = hv;
            pclose(bp);
        }
    }
    color_apply();
    brightness_apply();
    if (gamma_apply() != 0) { P.gamma_size = 0; color_apply(); brightness_apply(); }
    if (getenv("Z4OS_OVERLAY")) {
        z4s_set->overlay = 1;
        /* 调试/截图：Z4OS_SETCAT=0..4 指定设置分类（4=风扇，仅 AIS） */
        const char *sc = getenv("Z4OS_SETCAT");
        if (sc && sc[0]) { int c = atoi(sc); if (c >= 0 && c < 5) z4s_set->set_cat = c; }
    }
    if (getenv("Z4OS_POWER")) { z4s_ui->power_open = 1; z4s_ui->want_power_cancel = 1; }
    if (getenv("Z4OS_OSK")) { z4s_osk->open = 1; z4s_osk->focus_key = 100; }
    {
        const char *al = getenv("Z4OS_AUTOLAUNCH");
        if (al && al[0]) { autolaunch_idx = atoi(al); autolaunch_at = SDL_GetTicks() + 2000; }
        const char *als = getenv("Z4OS_AUTOLAUNCH_SYS");
        if (als && als[0]) { snprintf(autolaunch_sys, sizeof(autolaunch_sys), "%s", als); autolaunch_at = SDL_GetTicks() + 2000; }
    }
    {
        const char *tb = getenv("Z4OS_TAB");
        if (tb) { z4s_nav->tab = atoi(tb); if (z4s_nav->tab < 0) z4s_nav->tab = 0; if (z4s_nav->tab >= NTABS) z4s_nav->tab = NTABS - 1; }
    }
    refresh_status();
    scan_library();
    /* 调试：一次打印所有无封面游戏的兜底路径（不依赖当前视口） */
    if (getenv("Z4OS_COVDBG")) {
        for (int i = 0; i < z4s_lib->ngames; i++) {
            if (z4s_lib->games[i].img[0]) continue;
            const char *cp = cover_pool_path(z4s_lib->games[i].rom);
            fprintf(stderr, "z4os-shell: [cov] %s (%s) -> %s\n",
                    z4s_lib->games[i].name, z4s_lib->games[i].sys, cp ? cp : "(none)");
        }
    }
    scan_softs();     /* 启动即扫（卡已挂载），避免懒加载时按未挂载状态定死 */
    return_focus_restore();   /* 同一次开机从游戏/应用返回→恢复进入前焦点；冷启动/重启无快照→首页第一项 */
    if (getenv("Z4OS_WARM_COVERS")) warm_covers();
    sfx_init();
    pad_open();
    /* 调试钩子：Z4OS_CORE=<sys> 启动即打开该机种的核心设置窗口（配合 Z4OS_SHOT 截图） */
    if (getenv("Z4OS_ABOUT")) { z4s_nav->tab = 4; z4s_ui->about_open = 1; z4s_ui->about_top = 0; }
    if (getenv("Z4OS_TOAST")) toast_set_ms(getenv("Z4OS_TOAST"), 2000);   /* 调试：启动即弹提示 */
    if (getenv("Z4OS_VOLTEST")) {   /* 调试：启动即显示音量 OSD（截图验证层级用） */
        z4s_set->set_volume = atoi(getenv("Z4OS_VOLTEST"));
        if (z4s_set->set_volume < 0) z4s_set->set_volume = 0;
        if (z4s_set->set_volume > 100) z4s_set->set_volume = 100;
        input_vol_osd_show(8000);
    }
    if (getenv("Z4OS_SYSINFO")) { z4s_nav->tab = 4; z4s_ui->sysinfo_open = 1; }
    if (getenv("Z4OS_DIRS")) { z4s_nav->tab = 4; z4s_ui->dirs_open = 1; }
    if (getenv("Z4OS_FILES")) {
        z4s_nav->tab = 4;
        const char *fd = getenv("Z4OS_FILES_DIR");
        if (fd && fd[0]) files_open_at(fd); else files_open_root();
        if (getenv("Z4OS_FILES_MENU")) files_menu_key();
        if (getenv("Z4OS_FILES_PROG")) files_progtest();
    }
    if (getenv("Z4OS_INPUTTEST")) { z4s_nav->tab = 4; z4s_ui->input_test_open = 1; }
    if (getenv("Z4OS_OSK_SHIFT")) { z4s_set->overlay = 1; z4s_set->set_cat = 2; z4s_osk->purpose = 1; z4s_osk->open = 1; z4s_osk->layer = 1; z4s_osk->focus_key = 100; }
    if (getenv("Z4OS_NET")) { z4s_set->overlay = 1; z4s_set->set_cat = 2; }
    if (getenv("Z4OS_WIFI_OSK")) {
        z4s_set->overlay = 1; z4s_set->set_cat = 2; z4s_osk->purpose = 1; z4s_osk->open = 1;
        snprintf(z4s_wifi->wifi_pending, sizeof(z4s_wifi->wifi_pending), "TestNet");
        z4s_osk->focus_key = 100;
    }
    if (getenv("Z4OS_WIFI")) {
        z4s_set->overlay = 1; z4s_set->set_cat = 2; z4s_wifi->wifi_open = 1;
        wifi_status_load();
        wifi_scan_start();
        SDL_Delay(7000);
        wifi_scan_read();
    }
    {
        const char *fr = getenv("Z4OS_FOCUS");
        if (fr && fr[0]) { g_focus_req = atoi(fr); }
    }
    if (z4s_set->overlay && nav_cat_req_get() < 0 && g_focus_req < 0) nav_cat_req_set(z4s_set->set_cat);
    /* 调试钩子：Z4OS_SETLOCK=<idx> 启动即打开设置页并锁定该项（截图用） */
    {
        const char *sl = getenv("Z4OS_SETLOCK");
        if (sl && sl[0]) {
            z4s_set->overlay = 1;
            int li = atoi(sl);
            if (li >= 0) {
                z4s_set->setting_lock = 1; z4s_set->setting_lock_idx = li; g_lockrect_pending = 1;
                if (li == 5) z4s_set->set_cat = 1;            /* 音量 → 声音 */
                else if (li == 6) z4s_set->set_cat = 3;       /* CPU → 系统 */
                else if (li == SET_LOCK_FAN_SPEED || li == SET_LOCK_FAN_MODE) z4s_set->set_cat = 4;   /* 风扇独立类 */
                else z4s_set->set_cat = 0;                    /* 显示 */
                if (g_focus_req < 0) nav_cat_req_set(z4s_set->set_cat);
            }
            fprintf(stderr, "z4os-shell: Z4OS_SETLOCK=%s → 设置页打开%s\n",
                    sl, li >= 0 ? "并锁定" : "（未锁定）");
        }
    }
    {
        const char *cs = getenv("Z4OS_CORE");
        if (cs && cs[0]) {
            coreopts_index_scan();
            {
                const char *cv = getenv("Z4OS_COREVIEW");   /* 调试：0=通用 1=核心 */
                z4s_core->core_view = (cv && cv[0]) ? atoi(cv) : 0;
            }
            coreopts_load(cs);
            z4s_nav->tab = 3;                      /* 核心设置窗口只在模拟器页绘制 */
            for (int i = 0; i < z4s_core->n_copt_sys; i++)
                if (!strcasecmp(z4s_core->copts_index[i], cs)) { z4s_nav->sel_emu = NEMUS + i; break; }
            z4s_core->core_open = 1; z4s_core->core_sel = 0; z4s_core->core_top = 0;
            if (getenv("Z4OS_SAVE_TEST")) {          /* 调试：把 AB 反向置 1 并保存，验证写盘 */
                Copt *tc = disp_opt("@swapab");
                if (tc) snprintf(tc->cur, sizeof(tc->cur), "1");
                Copt *ts = disp_opt("@stick");
                if (ts) snprintf(ts->cur, sizeof(ts->cur), "1");
                coreopts_save();
                fprintf(stderr, "z4os-shell: Z4OS_SAVE_TEST → 已写盘\n");
            }
            fprintf(stderr, "z4os-shell: Z4OS_CORE=%s → 核心设置窗口已打开\n", cs);
        }
    }
    power_open_dev();
    vol_daemon_spawn();
    osd_daemon_start();

    fprintf(stderr, "z4os-shell: %dx%d mode=%s driver=%s renderer=%s pad=%s font=%s games=%d\n",
            P.w, P.h, P.video_mode, SDL_GetCurrentVideoDriver(), info.name,
            input_pad_ready() ? "evdev" : "none", fonts[0] ? "ok" : "missing", z4s_lib->ngames);

    if (getenv("Z4OS_VIEWER")) {
        z4s_nav->tab = 4;
        viewer_open_path(getenv("Z4OS_VIEWER"));
    }
    if (getenv("Z4OS_SEARCH")) {
        z4s_nav->tab = 1;
        search_apply(getenv("Z4OS_SEARCH"));
    }
    if (getenv("Z4OS_BENCH_FLIP")) {
        z4s_nav->tab = 1;
        z4s_nav->sel_chip = 0;
        const char *bc = getenv("Z4OS_BENCH_CHIP");
        if (bc && bc[0]) {
            for (int i = 0; i < NSYS; i++)
                if (!strcasecmp(SYS[i], bc)) { z4s_nav->sel_chip = i; break; }
        }
        refilter();
        int n = atoi(getenv("Z4OS_BENCH_FLIP"));
        if (n > 0 && z4s_lib->nfilt > 0) {
            for (int i = 0; i < n; i++) {
                z4s_nav->sel_game = (i * 4) % z4s_lib->nfilt;
                nav_grid_first_set((z4s_nav->sel_game / 4) * 4);
                page_dirty = 1;
                dirty = 1;
                Uint32 f0 = SDL_GetTicks();
                render();
                Uint32 fd = SDL_GetTicks() - f0;
                if (i % 10 == 0 || fd > 150)
                    fprintf(stderr, "z4os-shell: flip %d game=%d %ums ncov=%d ntex=%d cards=%d\n",
                            i, z4s_nav->sel_game, fd, cover_cache_count(), text_cache_count(), gfx_card_count());
            }
        }
    }
    if (getenv("Z4OS_BENCH")) {
        Uint32 b0 = SDL_GetTicks();
        Uint32 worst = 0;
        int nmax = z4s_nav->nfocus > 0 ? z4s_nav->nfocus : 1;
        for (int i = 0; i < 30; i++) {
            z4s_nav->focus_idx = i % nmax;
            Uint32 f0 = SDL_GetTicks();
            render();
            Uint32 fd = SDL_GetTicks() - f0;
            if (fd > worst) worst = fd;
        }
        GfxStats gs;
        gfx_stats(&gs);
        fprintf(stderr, "z4os-shell: bench 30 frames %ums avg=%ums worst=%ums | text=%ums(%u/%d) card=%ums(%u) shadow=%ums hud=%ums pagecopy=%ums present=%ums\n",
                SDL_GetTicks() - b0, (SDL_GetTicks() - b0) / 30, worst, gs.text_ms, gs.text_miss, gs.ntex, gs.card_ms, gs.card_miss, gs.shadow_ms, gs.hud_ms, gs.pagecopy_ms, gs.present_ms);
    }
    Uint32 last_status = SDL_GetTicks();
    Uint32 last_render = 0;
    int boot_renders = 0;
    struct pollfd pfds[3];
    int npfd = 0;
    npfd = input_pollfds(pfds, npfd, (int)(sizeof(pfds) / sizeof(pfds[0])));


    /* Z4OS_VOL_RETRY: PipeWire 起得比 ALSA 慢，开机前 3 秒内多试几次音量
     * （否则 sink 未就绪时 z4os-volume set 失败，音量会停在系统默认 90%） */
    Uint32 vol_retry_until = SDL_GetTicks() + 3000;
    Uint32 vol_retry_next  = SDL_GetTicks() + 500;

    while (running && !got_term) {
        SDL_Event e;
        it_count++;
        Uint32 now0 = SDL_GetTicks();
        if (now0 < vol_retry_until && now0 >= vol_retry_next) {
            volume_apply();
            vol_retry_next = now0 + 500;
        }
        int wait_ms = (now0 - last_input < 2000) ? 16 : 200;
        poll(pfds, npfd, wait_ms);
        pad_read();
        pad_repeat_tick();
        /* CPU 切档后延迟刷新（后台命令，避免阻塞 UI） */
        if (z4s_cpu->cpu_refresh_at && (Sint32)(SDL_GetTicks() - z4s_cpu->cpu_refresh_at) >= 0) {
            z4s_cpu->cpu_refresh_at = 0;
            cpu_status_load();
            /* 2026-12-27 v104: OC 切档需 ~5-8s（set_gov_perf / 1800→2016 toggle / verify / ocvol / refresh_platform）。
             * 在 platform.json 追上用户刚选的目标档之前，不能用旧 tier 覆盖 set_cpu_mode（否则 UI 显示回高频2.0，
             * 而系统实际已 marker=oc/vdd1300/gov=performance）。每 500ms 重读，最多 24 次（首次 2.5s 后共 ~12s）；
             * 仍不一致才接受系统实际档位（如 OC 被拒/失败）。 */
            if (z4s_cpu->cpu_sys_tier >= 0 && z4s_cpu->cpu_sys_tier != z4s_set->set_cpu_mode && z4s_cpu->cpu_refresh_tries < 24) {
                z4s_cpu->cpu_refresh_tries++;
                z4s_cpu->cpu_refresh_at = SDL_GetTicks() + 500;
            } else {
                if (z4s_cpu->cpu_sys_tier >= 0) z4s_set->set_cpu_mode = cpu_mode_clamp(z4s_cpu->cpu_sys_tier);
                z4s_cpu->cpu_refresh_tries = 0;
            }
            dirty = 1; page_dirty = 1;
        }
        /* WifiConn / net 状态机（原 app.c 主循环 ~40 行逐行搬到 wifi.c：wifi_conn_tick / net_pending_tick） */
        net_pending_tick();
        wifi_conn_tick();
        power_read();
        power_tick();
        cardinit_tick();
        files_tick();
        vol_read();
        if ((autolaunch_idx >= 0 || autolaunch_sys[0]) && SDL_GetTicks() >= autolaunch_at) {
            int ai = autolaunch_idx;
            if (ai < 0 && autolaunch_sys[0]) {
                for (int i = 0; i < z4s_lib->ngames; i++)
                    if (!strcmp(z4s_lib->games[i].sys, autolaunch_sys)) { ai = i; break; }
            }
            autolaunch_idx = -1;
            autolaunch_sys[0] = 0;
            if (ai < 0) { fprintf(stderr, "z4os-shell: autolaunch 未找到系统 %s\n", autolaunch_sys); dirty = 1; continue; }
            fprintf(stderr, "z4os-shell: autolaunch idx=%d\n", ai);
            launch_game(ai);
        }
        Uint32 nowp = SDL_GetTicks();
        static Uint32 last_pump;
        int pump = (nowp - last_pump > 80) || dirty;
        if (pump) {
            last_pump = nowp;
            SDL_PumpEvents();
            while (SDL_PollEvent(&e)) {
                ev_count++;
                if (e.type == SDL_QUIT) running = 0;
                else if (e.type == SDL_WINDOWEVENT) {
                    if (e.window.event == SDL_WINDOWEVENT_EXPOSED ||
                        e.window.event == SDL_WINDOWEVENT_SHOWN ||
                        e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED ||
                        e.window.event == SDL_WINDOWEVENT_RESTORED)
                        dirty = 1;
                } else if (e.type == SDL_KEYDOWN) {
                switch (e.key.keysym.sym) {
                case SDLK_UP: if (nav(0, -1)) sfx_move_play(); break;
                case SDLK_DOWN: if (nav(0, 1)) sfx_move_play(); break;
                case SDLK_LEFT: if (nav(-1, 0)) sfx_move_play(); break;
                case SDLK_RIGHT: if (nav(1, 0)) sfx_move_play(); break;
                case SDLK_RETURN: activate(); break;
                case SDLK_ESCAPE: go_back(); break;
                case SDLK_TAB: if (!z4s_ui->cardinit_open) {
                    z4s_set->overlay = !z4s_set->overlay;
                    if (!z4s_set->overlay) { z4s_ui->rgb_open = 0; z4s_ui->settings_focus_req = -1; z4s_set->setting_lock = 0; z4s_set->setting_lock_idx = -1; }
                    dirty = 1;
                } break;
                case SDLK_q: if (!z4s_ui->cardinit_open) { z4s_nav->tab = (z4s_nav->tab + NTABS - 1) % NTABS; tab_focus_sync(); dirty = 1; } break;
                case SDLK_e: if (!z4s_ui->cardinit_open) { z4s_nav->tab = (z4s_nav->tab + 1) % NTABS; tab_focus_sync(); dirty = 1; } break;
                case SDLK_y: if (!z4s_ui->cardinit_open) search_open_osk(); break;
                case SDLK_x: if (!z4s_ui->cardinit_open) fav_toggle_focused(); break;
                case SDLK_LEFTBRACKET: if (!z4s_ui->cardinit_open && z4s_nav->tab == 1) jump_chips(); break;
                case SDLK_RIGHTBRACKET: if (!z4s_ui->cardinit_open && z4s_nav->tab == 1) cycle_system(1); break;
                default: break;
                }
                }
            }
        }

        if (got_term) break;
        if (g_focus_req >= 0) {
            static int fr_done;
            if (!fr_done) { fr_done = 1; z4s_nav->focus_idx = g_focus_req; g_focus_req = -1; dirty = 1; }
        }
        if (g_lockrect_pending && z4s_nav->nfocus > 0 && z4s_nav->focus_idx < z4s_nav->nfocus) {
            g_lockrect_pending = 0;
            z4s_set->setting_lock_rect = z4s_nav->focus[z4s_nav->focus_idx].r;
            dirty = 1;
        }
        if (getenv("Z4OS_FORCE_RENDER") && SDL_GetTicks() - last_render > 700) dirty = 1;   /* 调试：周期重绘供逐状态截图 */
        if (dirty) {
            render();
            dirty = 0;
            fr_count++;
            last_render = SDL_GetTicks();
            if (boot_renders < 3) boot_renders++;
        } else if (boot_renders < 3 && SDL_GetTicks() - last_render > 250) {
            dirty = 1; /* 启动期补帧：kmsdrm 首帧可能在模式设置完成前被丢弃 */
        } else if (boot_renders >= 3 && (*render_prewarm_done_ptr()) < NTABS) {
            prewarm_step();      /* 首帧之后空闲时逐页预热（每轮一页，不阻塞） */
        }
        if (z4s_toast->text[0] && SDL_GetTicks() > z4s_toast->until) { z4s_toast->text[0] = 0; dirty = 1; }
        if (input_vol_osd_expired()) dirty = 1;   /* 到点重绘以清除 OSD */

        Uint32 now = SDL_GetTicks();
        if (now - last_status > 5000) { last_status = now; refresh_status(); }
        static Uint32 last_stat;
        if (now - last_stat > 5000) {
            last_stat = now;
            fprintf(stderr, "z4os-shell: stat ev=%u fr=%u it=%u\n", ev_count, fr_count, it_count);
            ev_count = fr_count = it_count = 0;
        }
    }

    if (got_term) session_save();
    SDL_DestroyRenderer(ren);
    SDL_DestroyWindow(win);
    SDL_Quit();
    return 0;
}







