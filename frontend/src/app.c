/*
 * z4os-shell v0.2.4 — 前端骨架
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

#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-prototypes"
#include "stb_image.h"
#include "stb_image_write.h"
#pragma GCC diagnostic pop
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
int page_dirty;
int setting_lock, setting_lock_idx;
R setting_lock_rect;   /* 被锁定行的矩形（提亮用，锁定后一直显示） */
int set_gamma_r, set_gamma_g, set_gamma_b;
Platform P;
Tex texc[MAX_TEXC];
int ntex;
Uint32 tick;
IconTex iconcache[16];
int nicons;
Card cards[MAX_CARD];
int ncards;
Uint32 g_text_ms, g_card_ms, g_shadow_ms, g_present_ms, g_hud_ms, g_pagecopy_ms;
int    g_prewarm;
static int    g_focus_req = -1;
static int    g_lockrect_pending;      /* 预热五页：跳过 present，避免开机闪页 */
unsigned g_text_miss, g_card_miss;
Focus focus[MAX_FOCUS];
int nfocus, focus_idx;
int running = 1, dirty = 1;
int tab = 0, sel_game = 0, sel_chip = 0, sel_emu = 0, sel_tile = 0, sel_core = 0;
int filt[MAX_GAMES];
int nfilt;
int want_game_focus = -1;
int want_chip_focus = -1;
int g_fr = 0;
int focus_locked_by_page;
int g_rows_vis = 2;
int overlay = 0;
char toast[128];
Uint32 toast_until;
static volatile sig_atomic_t got_term = 0;
int battery = -1, charging = 0, wifi = -1;
Uint32 last_input;
static unsigned ev_count, fr_count, it_count;
int pad_fd = -1;
int pwr_fd = -1, power_open = 0, power_arm = -1, want_power_cancel = 0;
int vol_fd = -1;
int osk_open, osk_layer, osk_focus;
char osk_text[160];
int osk_len;
WifiAp wifi_aps[WIFI_MAX];
int  wifi_n, wifi_sel, wifi_top, wifi_open;
int  wifi_scanning;
Uint32 wifi_scan_t0;
char wifi_ssid[64], wifi_ip[32], wifi_msg[128];
char wifi_state[32], wifi_signal[32];
Uint32 wifi_status_t;
int  osk_purpose;                 /* 0=搜索 1=Wi-Fi 密码 */
char wifi_pending[64];
int net_wifi_on, net_ssh_on;
int net_pending;            /* 开关刚切换：持续刷新直到系统状态落定 */
Uint32 net_pending_until;
Uint32 net_hold_until;       /* 开关过渡期：跳过状态轮询 */
int wifi_switch_on = 1;   /* z4wifi status 的「开关」行 */
Uint32 net_state_t;
static int autolaunch_idx = -1;
static char autolaunch_sys[32];
static Uint32 autolaunch_at;
Uint32 vol_osd_until;
Uint32 pwr_down_at;
int want_power_cancel;
Game games[MAX_GAMES];
int ngames;
char search_str[32];
int search_open;
int nidx;
char idx_labels[24][8];
const char *TABS[] = { "首页", "游戏", "软件", "模拟器", "其他" };
const char *SYS[]  = { "全部", "DC", "FC", "GB", "GBA", "GBC", "MD", "N64", "NDS", "3DS", "PS1", "PS2", "PSP", "SFC", "SS", "WII", "街机", "Flash", "RPGMK", "ONS", "KRKR", "RENPY", "WOLF", "Ports" };
int set_cat, set_brightness, set_volume, set_standby;
int setting_lock = 0, setting_lock_idx = -1;
int set_gamma_r = 100, set_gamma_g = 100, set_gamma_b = 100;
int set_cpu_mode;                 /* 0=省电1.8G 1=高频2.0G 2=超频2.2G */
const char *CPU_MODE_NAME[];      /* 名称表定义在 CPU 段 */
int  cpu_nominal_khz;             /* 系统侧标称频率（V22+） */
int  cpu_temp_c;                  /* 系统侧温度 */
int  cpu_sys_tier = -1;           /* 系统实际档位 0/1/2 */
Uint32 cpu_refresh_at;            /* 切档后延迟刷新时间点 */
int gfd = -1;
uint32_t g_crtc = 0, g_lut_prop = 0, g_lut_size = 0;
Copt copts[MAX_COPT];
int ncopts;
char core_sys[16];
int  core_open, core_sel, core_top;
int  core_lock;      /* 核心设置：A 选中后才允许改值，防误触 */
int emu_top, soft_top;          /* 首行 */
int  about_open, about_top;
int  sysinfo_open;
int  dirs_open, dirs_top;
int  files_open;
int  viewer_open;
int  nav_moved;
char dirs_lines[200][128];
int  dirs_n = -1;
int  input_test_open;
int  pad_raw[KEY_MAX + 1];      /* 原始按键状态（按键测试页用） */
int  pad_ax[4];                 /* ABS_X/Y/RX/RY */
char about_lines[ABOUT_MAX][128];
int  about_n = -1;
int want_emu_focus = -1, want_soft_focus = -1;
char copts_index[32][1024];
int  copt_tot[32];
int  copt_com[32];
int  n_copt_sys = -1;
int core_view;   /* 0=通用设置（收敛项） 1=核心设置（全部核心选项） */
int copt_vis[MAX_COPT];
int n_copt_vis;
char common_keys[MAX_COPT][72];
int  n_common = -1;
char zh_kkey[MAX_ZH][256];
char zh_kval[MAX_ZH][64];
int  n_zh_k;
char zh_vkey[MAX_ZH][256];
char zh_vval[MAX_ZH][48];
int  n_zh_v;
int  zh_loaded;
int set_gamma_r, set_gamma_g, set_gamma_b;
int gam_r = 100, gam_g = 100, gam_b = 100, sw_bright = 100;
unsigned char clut[3][256];
ShadowTex shtex[64];
int nshtex;
char recent_rom[RECENT_MAX][512];
int nrecent;
GLent glent[256];
int ngl;
const char *ROMSYS[] = { "", "dc", "fc", "gb", "gba", "gbc", "md", "n64", "nds", "3ds", "psx", "ps2", "psp", "sfc", "saturn", "wii", "fbneo", "flash", "rpgmk", "ons", "krkr", "renpy", "wolf", "port" };
int nicc;
Soft softs[MAX_SOFTS];
int nsofts;
Cover covc[COV_CACHE];
int ncov;
char g_pool[POOL_MAX][300];
int  g_npool = -1;      /* -1 = 还没扫描 */
Circ circs[16];
int ncircs;
char favs[64][300];
int nfav;
Grad grads[8];
int ngrads;
SDL_AudioDeviceID sfx_dev;
Uint8 *sfx_buf[SFX_N];
Uint32 sfx_len[SFX_N];
int sfx_ready;
int set_sfx_style;          /* 0=圆润 1=清脆 */
const EmuEnt EMUS[] = {
    { "PPSSPP",      "PSP",  "/apps/emulators/psp/run.sh",  "wayland" },
    { "ARMSX2",      "PS2",  "/apps/emulators/ps2/run.sh",  "wayland" },
    { "DSperate",    "NDS",  "/apps/emulators/nds2/run.sh", "kms"     },
    { "Azahar",      "3DS",  "/apps/emulators/3ds/run.sh",  "wayland" },
    { "Flycast",      "DC",   "/apps/emulators/dc-flycast/run.sh", "wayland" },
    { "Ymir",         "SS",   "/apps/emulators/saturn-ymir/run.sh", "wayland" },
};
int softs_rom_was = -1;
int wifi_connecting;
Uint32 wifi_conn_t0;
char wifi_conn_ssid[64];
int   wifi_connecting;
Uint32 wifi_conn_t0, wifi_poll_t0;
char wifi_conn_ssid[64];
pid_t wifi_conn_pid;
int set_cat = 0, set_brightness = 100, set_volume = 78, set_standby = 1; /* defined above */
int set_audio_out = 1, set_rgb_mode = 0, set_rgb_bright = 100;   /* audio: 0=立体声 1=单声道；rgb_mode: 0关 1彩虹 2呼吸 3静态 */
const char *RGB_FX_NAME[4] = { "关", "彩虹流光", "呼吸", "静态" };
const char *RGB_FX_KEY[4] = { "off", "rainbow", "breath", "static" };
int cat_focus_req = -1;                    /* 打开设置浮层时把焦点放到当前分类 */
int set_first_focus = -1;                  /* 设置页当前分类第一个右侧选项的焦点下标 */
int home_fav_page = 0;                     /* 首页收藏当前页 0..3 */
int want_fav_focus = -1;                   /* 翻页后焦点：0=首项 1=末项 */
const int STANDBY_MIN[5] = { 1, 5, 10, 30, 0 };
const char *CPU_MODE_NAME[NCPU_MODE] = { "默认 1.8GHz", "高频 2.0GHz" };
const char *GPU_DEV = "/sys/class/devfreq/ff320000.gpu";
const char *DDR_DEV = "/sys/class/devfreq/dmc";
SDL_Texture *bgtex;
int page_dirty;
const char *POWERS[] = { "关机", "重启", "待机", "取消" };
int shot_done;
SDL_Texture *bgtex;
SDL_Texture *page_tex;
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
R osk_rect[OSK_NROWS][16];
int osk_nkey[OSK_NROWS];
int prewarm_done;      /* 已预热的页数 */

IccEnt icc[24];
/* ---------------- 函数原型 ---------------- */

static void on_term(int sig);
/* ---------------- 主题与常量 ---------------- */






static void on_term(int sig) { (void)sig; got_term = 1; }


/* ---------------- 页面：首页 / 游戏 / 搜索 ---------------- */


/* ---------------- 页面：关于 / 其他 ---------------- */

int main(int argc, char **argv)
{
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
    settings_load();
    /* 游戏内改过音量（z4run 写了 volume.txt）→ 同步回设置并应用 */
    {
        FILE *vf = fopen("/data/config/volume.txt", "r");
        if (vf) {
            int nv = -1;
            if (fscanf(vf, "%d", &nv) == 1 && nv >= 0 && nv <= 100) {
                set_volume = nv;
                volume_apply();
                settings_save();
                fprintf(stderr, "z4os-shell: 音量同步自游戏内 %d%%\n", nv);
            }
            fclose(vf);
            unlink("/data/config/volume.txt");
        }
    }
    gpu_ddr_restore();    /* 回前端：GPU/DDR 还原 ondemand */
    /* SSH 开关持久化：/etc/systemd/system 只读，用 /data/config/ssh-off 标记 */
    if (access("/data/config/ssh-off", F_OK) == 0) {
        if (system("systemctl stop dropbear >/dev/null 2>&1") != 0) { }
    } else {
        if (system("systemctl start dropbear >/dev/null 2>&1") != 0) { }
    }
    cpu_boot_sync();      /* 按系统标记恢复频率档 */
    cpu_status_load();    /* 读标称频率/温度/限频原因 */
    if (cpu_sys_tier >= 0) set_cpu_mode = cpu_sys_tier > 0 ? 1 : 0;   /* 以系统实际档位为准（oc 视为高频） */
    if (cpu_sys_tier == 2) { set_cpu_mode = 1; cpu_mode_apply(); }     /* 本机型不提供超频，落回 2.0G */
    if (access("/data/config/cpu-mode", F_OK) != 0) {     /* 首次启动：默认档 1.8G */
        set_cpu_mode = 0;
        cpu_mode_apply();
    }
    vt_set_graphics(1);   /* 抑制 fbcon 把文字画到屏幕 */
    idle_apply();
    audio_out_load();
    rgb_load();
    check_stack_error();
    if (P.brightness_ctl) {
        FILE *bp = popen("z4os-brightness get", "r");
        if (bp) {
            int hv = 0;
            if (fscanf(bp, "%d", &hv) == 1 && hv > 0) set_brightness = hv;
            pclose(bp);
        }
    }
    color_apply();
    brightness_apply();
    if (gamma_apply() != 0) { P.gamma_size = 0; color_apply(); brightness_apply(); }
    if (getenv("Z4OS_OVERLAY")) overlay = 1;
    if (getenv("Z4OS_POWER")) { power_open = 1; want_power_cancel = 1; }
    if (getenv("Z4OS_OSK")) { osk_open = 1; osk_focus = 100; }
    {
        const char *al = getenv("Z4OS_AUTOLAUNCH");
        if (al && al[0]) { autolaunch_idx = atoi(al); autolaunch_at = SDL_GetTicks() + 2000; }
        const char *als = getenv("Z4OS_AUTOLAUNCH_SYS");
        if (als && als[0]) { snprintf(autolaunch_sys, sizeof(autolaunch_sys), "%s", als); autolaunch_at = SDL_GetTicks() + 2000; }
    }
    {
        const char *tb = getenv("Z4OS_TAB");
        if (tb) { tab = atoi(tb); if (tab < 0) tab = 0; if (tab >= NTABS) tab = NTABS - 1; }
    }
    refresh_status();
    scan_library();
    /* 调试：一次打印所有无封面游戏的兜底路径（不依赖当前视口） */
    if (getenv("Z4OS_COVDBG")) {
        for (int i = 0; i < ngames; i++) {
            if (games[i].img[0]) continue;
            const char *cp = cover_pool_path(games[i].rom);
            fprintf(stderr, "z4os-shell: [cov] %s (%s) -> %s\n",
                    games[i].name, games[i].sys, cp ? cp : "(none)");
        }
    }
    scan_softs();     /* 启动即扫（卡已挂载），避免懒加载时按未挂载状态定死 */
    if (getenv("Z4OS_WARM_COVERS")) warm_covers();
    sfx_init();
    pad_open();
    /* 调试钩子：Z4OS_CORE=<sys> 启动即打开该机种的核心设置窗口（配合 Z4OS_SHOT 截图） */
    if (getenv("Z4OS_ABOUT")) { tab = 4; about_open = 1; about_top = 0; }
    if (getenv("Z4OS_TOAST")) toast_set_ms(getenv("Z4OS_TOAST"), 2000);   /* 调试：启动即弹提示 */
    if (getenv("Z4OS_VOLTEST")) {   /* 调试：启动即显示音量 OSD（截图验证层级用） */
        set_volume = atoi(getenv("Z4OS_VOLTEST"));
        if (set_volume < 0) set_volume = 0;
        if (set_volume > 100) set_volume = 100;
        vol_osd_until = SDL_GetTicks() + 8000;
    }
    if (getenv("Z4OS_SYSINFO")) { tab = 4; sysinfo_open = 1; }
    if (getenv("Z4OS_DIRS")) { tab = 4; dirs_open = 1; }
    if (getenv("Z4OS_FILES")) {
        tab = 4;
        const char *fd = getenv("Z4OS_FILES_DIR");
        if (fd && fd[0]) files_open_at(fd); else files_open_root();
        if (getenv("Z4OS_FILES_MENU")) files_menu_key();
        if (getenv("Z4OS_FILES_PROG")) files_progtest();
    }
    if (getenv("Z4OS_INPUTTEST")) { tab = 4; input_test_open = 1; }
    if (getenv("Z4OS_OSK_SHIFT")) { overlay = 1; set_cat = 2; osk_purpose = 1; osk_open = 1; osk_layer = 1; osk_focus = 100; }
    if (getenv("Z4OS_NET")) { overlay = 1; set_cat = 2; }
    if (getenv("Z4OS_WIFI_OSK")) {
        overlay = 1; set_cat = 2; osk_purpose = 1; osk_open = 1;
        snprintf(wifi_pending, sizeof(wifi_pending), "TestNet");
        osk_focus = 100;
    }
    if (getenv("Z4OS_WIFI")) {
        overlay = 1; set_cat = 2; wifi_open = 1;
        wifi_status_load();
        wifi_scan_start();
        SDL_Delay(7000);
        wifi_scan_read();
    }
    {
        const char *fr = getenv("Z4OS_FOCUS");
        if (fr && fr[0]) { g_focus_req = atoi(fr); }
    }
    if (overlay && cat_focus_req < 0 && g_focus_req < 0) cat_focus_req = set_cat;
    /* 调试钩子：Z4OS_SETLOCK=<idx> 启动即打开设置页并锁定该项（截图用） */
    {
        const char *sl = getenv("Z4OS_SETLOCK");
        if (sl && sl[0]) {
            overlay = 1;
            int li = atoi(sl);
            if (li >= 0) {
                setting_lock = 1; setting_lock_idx = li; g_lockrect_pending = 1;
                if (li == 5) set_cat = 1;            /* 音量 → 声音 */
                else if (li == 6) set_cat = 3;       /* CPU → 系统 */
                else set_cat = 0;                    /* 显示 */
                if (g_focus_req < 0) cat_focus_req = set_cat;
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
                core_view = (cv && cv[0]) ? atoi(cv) : 0;
            }
            coreopts_load(cs);
            tab = 3;                      /* 核心设置窗口只在模拟器页绘制 */
            for (int i = 0; i < n_copt_sys; i++)
                if (!strcasecmp(copts_index[i], cs)) { sel_emu = NEMUS + i; break; }
            core_open = 1; core_sel = 0; core_top = 0;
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
    vol_open_dev();

    fprintf(stderr, "z4os-shell: %dx%d mode=%s driver=%s renderer=%s pad=%s font=%s games=%d\n",
            P.w, P.h, P.video_mode, SDL_GetCurrentVideoDriver(), info.name,
            pad_fd >= 0 ? "evdev" : "none", fonts[0] ? "ok" : "missing", ngames);

    if (getenv("Z4OS_VIEWER")) {
        tab = 4;
        viewer_open_path(getenv("Z4OS_VIEWER"));
    }
    if (getenv("Z4OS_SEARCH")) {
        tab = 1;
        search_apply(getenv("Z4OS_SEARCH"));
    }
    if (getenv("Z4OS_BENCH_FLIP")) {
        tab = 1;
        sel_chip = 0;
        const char *bc = getenv("Z4OS_BENCH_CHIP");
        if (bc && bc[0]) {
            for (int i = 0; i < NSYS; i++)
                if (!strcasecmp(SYS[i], bc)) { sel_chip = i; break; }
        }
        refilter();
        int n = atoi(getenv("Z4OS_BENCH_FLIP"));
        if (n > 0 && nfilt > 0) {
            for (int i = 0; i < n; i++) {
                sel_game = (i * 4) % nfilt;
                g_fr = (sel_game / 4) * 4;
                page_dirty = 1;
                dirty = 1;
                Uint32 f0 = SDL_GetTicks();
                render();
                Uint32 fd = SDL_GetTicks() - f0;
                if (i % 10 == 0 || fd > 150)
                    fprintf(stderr, "z4os-shell: flip %d game=%d %ums ncov=%d ntex=%d cards=%d\n",
                            i, sel_game, fd, ncov, ntex, ncards);
            }
        }
    }
    if (getenv("Z4OS_BENCH")) {
        Uint32 b0 = SDL_GetTicks();
        Uint32 worst = 0;
        int nmax = nfocus > 0 ? nfocus : 1;
        for (int i = 0; i < 30; i++) {
            focus_idx = i % nmax;
            Uint32 f0 = SDL_GetTicks();
            render();
            Uint32 fd = SDL_GetTicks() - f0;
            if (fd > worst) worst = fd;
        }
        fprintf(stderr, "z4os-shell: bench 30 frames %ums avg=%ums worst=%ums | text=%ums(%u/%d) card=%ums(%u) shadow=%ums hud=%ums pagecopy=%ums present=%ums\n",
                SDL_GetTicks() - b0, (SDL_GetTicks() - b0) / 30, worst, g_text_ms, g_text_miss, ntex, g_card_ms, g_card_miss, g_shadow_ms, g_hud_ms, g_pagecopy_ms, g_present_ms);
    }
    Uint32 last_status = SDL_GetTicks();
    Uint32 last_render = 0;
    int boot_renders = 0;
    struct pollfd pfds[3];
    int npfd = 0;
    if (pad_fd >= 0) { pfds[npfd].fd = pad_fd; pfds[npfd].events = POLLIN; npfd++; }
    if (pwr_fd >= 0) { pfds[npfd].fd = pwr_fd; pfds[npfd].events = POLLIN; npfd++; }
    if (vol_fd >= 0) { pfds[npfd].fd = vol_fd; pfds[npfd].events = POLLIN; npfd++; }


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
        if (cpu_refresh_at && (Sint32)(SDL_GetTicks() - cpu_refresh_at) >= 0) {
            cpu_refresh_at = 0;
            cpu_status_load();
            if (cpu_sys_tier >= 0) set_cpu_mode = cpu_sys_tier;
            dirty = 1; page_dirty = 1;
        }
        /* 开关刚切换：持续重绘，让状态在 systemctl/z4wifi 落定后自然刷新 */
        if (net_pending) {
            if ((Sint32)(SDL_GetTicks() - net_pending_until) > 0) net_pending = 0;
            else { dirty = 1; page_dirty = 1; }
        }
        /* Wi-Fi：扫描/连接期间保持重绘（否则要按键才会刷新列表） */
        if (wifi_open && wifi_scanning) dirty = 1;
        if (wifi_connecting) {
            dirty = 1;
            Uint32 nw = SDL_GetTicks();
            /* z4wifi connect 结束（成功或已回滚）→ 以退出码判定 */
            int cst = 0;
            pid_t cr = 0;
            if (wifi_conn_pid > 0) cr = waitpid(wifi_conn_pid, &cst, WNOHANG);
            if (wifi_conn_pid > 0 && cr == wifi_conn_pid) {
                wifi_conn_pid = 0;
                wifi_connecting = 0;
                wifi_status_load();
                int ok = (WIFEXITED(cst) && WEXITSTATUS(cst) == 0) &&
                         !strcmp(wifi_ssid, wifi_conn_ssid);
                if (ok) {
                    snprintf(wifi_msg, sizeof(wifi_msg), "已连接 %s（%s）", wifi_ssid,
                             wifi_ip[0] ? wifi_ip : "无 IP");
                } else {
                    /* 中性提示：不暴露兜底逻辑与旧网络信息（发布版没有回滚） */
                    snprintf(wifi_msg, sizeof(wifi_msg), "连接 %s 失败", wifi_conn_ssid);
                }
                page_dirty = 1;
            } else if (nw - wifi_poll_t0 > 2000) {
                wifi_poll_t0 = nw;
                wifi_status_load();
            }
            if (wifi_connecting && nw - wifi_conn_t0 > 120000) {   /* z4wifi 失败回滚可能 60~90 秒 */
                wifi_connecting = 0;
                if (wifi_conn_pid > 0) { waitpid(wifi_conn_pid, NULL, WNOHANG); wifi_conn_pid = 0; }
                wifi_status_load();
                snprintf(wifi_msg, sizeof(wifi_msg), "连接超时（系统仍在回滚，稍后看状态）");
                page_dirty = 1;
            }
        }
        power_read();
        power_tick();
        files_tick();
        vol_read();
        if ((autolaunch_idx >= 0 || autolaunch_sys[0]) && SDL_GetTicks() >= autolaunch_at) {
            int ai = autolaunch_idx;
            if (ai < 0 && autolaunch_sys[0]) {
                for (int i = 0; i < ngames; i++)
                    if (!strcmp(games[i].sys, autolaunch_sys)) { ai = i; break; }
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
                case SDLK_UP: nav(0, -1); if (nav_moved) sfx_move_play(); break;
                case SDLK_DOWN: nav(0, 1); if (nav_moved) sfx_move_play(); break;
                case SDLK_LEFT: nav(-1, 0); if (nav_moved) sfx_move_play(); break;
                case SDLK_RIGHT: nav(1, 0); if (nav_moved) sfx_move_play(); break;
                case SDLK_RETURN: activate(); break;
                case SDLK_ESCAPE: go_back(); break;
                case SDLK_TAB: overlay = !overlay; dirty = 1; break;
                case SDLK_q: tab = (tab + NTABS - 1) % NTABS; tab_focus_sync(); dirty = 1; break;
                case SDLK_e: tab = (tab + 1) % NTABS; tab_focus_sync(); dirty = 1; break;
                case SDLK_y: search_open_osk(); break;
                case SDLK_x: fav_toggle_focused(); break;
                case SDLK_LEFTBRACKET: if (tab == 1) jump_chips(); break;
                case SDLK_RIGHTBRACKET: if (tab == 1) cycle_system(1); break;
                default: break;
                }
                }
            }
        }

        if (got_term) break;
        if (g_focus_req >= 0) {
            static int fr_done;
            if (!fr_done) { fr_done = 1; focus_idx = g_focus_req; g_focus_req = -1; dirty = 1; }
        }
        if (g_lockrect_pending && nfocus > 0 && focus_idx < nfocus) {
            g_lockrect_pending = 0;
            setting_lock_rect = focus[focus_idx].r;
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
        } else if (boot_renders >= 3 && prewarm_done < NTABS) {
            prewarm_step();      /* 首帧之后空闲时逐页预热（每轮一页，不阻塞） */
        }
        if (toast[0] && SDL_GetTicks() > toast_until) { toast[0] = 0; dirty = 1; }
        if (vol_osd_until && SDL_GetTicks() >= vol_osd_until) { vol_osd_until = 0; dirty = 1; }   /* 到点重绘以清除 OSD */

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







