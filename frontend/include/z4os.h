#ifndef Z4OS_H
#define Z4OS_H

/* 系统 / SDL / DRM 头 */
#include <stdio.h>
#include <stdatomic.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/statvfs.h>
#include <sys/utsname.h>
#include <dirent.h>
#include <signal.h>
#include <math.h>
#include <time.h>
#include <ctype.h>
#include <linux/input.h>
#include <linux/kd.h>
#include <poll.h>
#include <SDL2/SDL.h>
#include <SDL2/SDL_ttf.h>
#include <SDL2/SDL_syswm.h>
#include <errno.h>
#include <xf86drm.h>
#include <xf86drmMode.h>
#include <drm/drm_mode.h>
#include "stb_common.h"

#include "theme.h"
#include "z4util.h"
#include "nav_logic.h"

/* ---------------- 宏 ---------------- */
#define MAX_FOCUS 64
#define GRID_COLS 4
#define FAV_PAGES 4   /* 首页收藏 4 页；每页=home_cols()（4:3 5 / 16:9 6）→ 上限 20 / 24 */
#define MAX_TEXC  1024
#define MAX_CARD  256
#define WIFI_MAX 24
#define MAX_GAMES 8192
#define NTABS 5
#define NSYS 24   /* SYS[] 元素数（字面量，供跨文件使用） */
#define NCPU_MODE 2
#define NSTANDBY 5
#define MAX_COPT     512
#define COPT_ROWS    11
#define TILE_COLS 5
#define TILE_ROWS 3
#define ABOUT_MAX 240
#define ABOUT_ROWS 12
#define MAX_ZH 512
#define RECENT_MAX 12
#define MAX_SOFTS 32
#define COV_CACHE 64
#define POOL_MAX 64
#define COVER_TW 240
#define COVER_TH 320
#define NEMUS 6  /* EMUS[] 元素数（字面量） */
#define OSK_NROWS 4

/* ---------------- 枚举 ---------------- */
enum { ICON_BATTERY = 0, ICON_GEAR = 1, ICON_WIFI = 2 };
enum { SFX_WARM, SFX_CRISP, SFX_OK, SFX_BACK, SFX_N };

/* ---------------- 类型 ---------------- */
typedef struct { int x, y, w, h; } R;
typedef struct { R r; int act; int idx; } Focus;
typedef struct {
    int w, h, hz;
    char video_mode[16];
    char font_ui[256];
    char rom_root[256];
    char rom_layout[16];     /* z4os | rocknix | ee | empty */
    char rom_label[64];
    char gamepad[128];       /* 手柄 evdev；128 字节以容纳 by-path/by-id 稳定软链 */
    char power[128];         /* 电源键 evdev（platform.json input.power） */
    char volume[128];        /* 音量键 evdev（platform.json input.volume） */
    int rom_mounted;
    int has_platform;
    int brightness_ctl;
    int gamma_size;
} Platform;
typedef struct { char s[160]; int dp; Uint32 color; int bold; SDL_Texture *t; int w, h; Uint32 used; } Tex;
typedef struct { int id; Uint32 color; SDL_Texture *t; } IconTex;
typedef struct { int w, h, radius, thick, top_only, alpha; Uint32 color; SDL_Texture *t; Uint32 used; } Card;
typedef struct { char ssid[64]; int sig; int enc; } WifiAp;
typedef struct { char name[256]; char rom[512]; char img[512]; char sys[24]; char eng[16]; char needs_hint[16]; } Game;
typedef struct { char key[64]; char def[32]; char vals[600]; char cur[32]; int common; } Copt;
typedef struct { int w, h, r, spread, alpha; SDL_Texture *t; Uint32 used; } ShadowTex;
typedef struct { char base[256]; char name[128]; char img[512]; } GLent;
typedef struct {
    char label[64];
    char sub[64];
    char script[400];
    char needs[16];
    char icon[400];
} Soft;
typedef struct { char path[300]; SDL_Texture *t; int w, h; Uint32 used; } Cover;
typedef struct { int r; Uint32 color; SDL_Texture *t; Uint32 used; } Circ;
typedef struct { int w, h, alpha, radius; SDL_Texture *t; Uint32 used; } Grad;
typedef struct { const char *label; const char *sub; const char *script; const char *needs; } EmuEnt;
typedef struct { const char *label; const char *out; float w; int kind; } OskKey;
typedef void (*FopsProg)(const char *name, unsigned long long done, unsigned long long total, void *ud);

typedef struct { char path[256]; SDL_Texture *t; } IccEnt;

/* ---------------- 全局变量（定义在 app.c） ---------------- */
extern SDL_Window *win;
extern SDL_Renderer *ren;
extern TTF_Font *fonts[6];
extern int font_px[6];
extern float S;
extern int page_dirty;
extern int setting_lock, setting_lock_idx;
extern R setting_lock_rect;
extern int set_gamma_r, set_gamma_g, set_gamma_b;
extern Platform P;
extern Tex texc[MAX_TEXC];
extern int ntex;
extern Uint32 tick;
extern IconTex iconcache[16];
extern int nicons;
extern Card cards[MAX_CARD];
extern int ncards;
extern Uint32 g_text_ms, g_card_ms, g_shadow_ms, g_present_ms, g_hud_ms, g_pagecopy_ms;
extern int g_prewarm;
extern unsigned g_text_miss, g_card_miss;
extern Focus focus[MAX_FOCUS];
extern int nfocus, focus_idx;
extern int nav_moved;
extern int running, dirty;
extern int tab, sel_game, sel_chip, sel_emu, sel_tile, sel_core;
extern int filt[MAX_GAMES];
extern int nfilt;
extern int want_game_focus;
extern int want_chip_focus;
extern int g_fr;
extern int focus_locked_by_page;
extern int g_rows_vis;
extern int overlay;
extern char toast[128];
extern Uint32 toast_until;
extern int battery, charging, wifi;
extern Uint32 last_input;
extern int pad_fd;
extern int pwr_fd, power_open, power_arm, want_power_cancel;
extern int vol_fd;
extern int osk_open, osk_layer, osk_focus;
extern char osk_text[160];
extern int osk_len;
extern WifiAp wifi_aps[WIFI_MAX];
extern int wifi_n, wifi_sel, wifi_top, wifi_open;
extern int wifi_scanning;
extern Uint32 wifi_scan_t0;
extern char wifi_ssid[64], wifi_ip[32], wifi_msg[128];
extern char wifi_state[32], wifi_signal[32];
extern Uint32 wifi_status_t;
extern int osk_purpose;
extern char wifi_pending[64];
extern int net_wifi_on, net_ssh_on;
extern int net_pending;
extern Uint32 net_pending_until;
extern Uint32 net_hold_until;
extern int wifi_switch_on;
extern Uint32 net_state_t;
extern Uint32 vol_osd_until;
extern Uint32 pwr_down_at;
extern int want_power_cancel;
extern Game games[MAX_GAMES];
extern int ngames;
extern char search_str[32];
extern int search_open;
extern int nidx;
extern char idx_labels[24][8];
extern const char *TABS[];
extern const char *SYS[];
extern int set_cat, set_brightness, set_volume, set_standby;
extern int set_audio_out, set_rgb_mode, set_rgb_bright;
extern const char *RGB_FX_NAME[4];
extern const char *RGB_FX_KEY[4];
extern int cat_focus_req;
extern int set_first_focus;
extern int home_fav_page, want_fav_focus;
extern int set_cpu_mode;
extern const char *CPU_MODE_NAME[];
extern int cpu_nominal_khz;
extern int cpu_temp_c;
extern int cpu_sys_tier;
extern Uint32 cpu_refresh_at;
extern int gfd;
extern uint32_t g_crtc, g_lut_prop, g_lut_size;
extern Copt copts[MAX_COPT];
extern int ncopts;
extern char core_sys[16];
extern int core_open, core_sel, core_top;
extern int core_lock;
extern int emu_top, soft_top;
extern int about_open, about_top;
extern int sysinfo_open;
extern int dirs_open, dirs_top;
extern int files_open;
extern int viewer_open;
extern char dirs_lines[200][128];
extern int dirs_n;
extern int input_test_open;
extern int pad_raw[KEY_MAX + 1];
extern int pad_ax[4];
extern char about_lines[ABOUT_MAX][128];
extern int about_n;
extern int want_emu_focus, want_soft_focus;
extern char copts_index[32][1024];
extern int copt_tot[32];
extern int copt_com[32];
extern int n_copt_sys;
extern int core_view;
extern int copt_vis[MAX_COPT];
extern int n_copt_vis;
extern char common_keys[MAX_COPT][72];
extern int n_common;
extern char zh_kkey[MAX_ZH][256];
extern char zh_kval[MAX_ZH][64];
extern int n_zh_k;
extern char zh_vkey[MAX_ZH][256];
extern char zh_vval[MAX_ZH][48];
extern int n_zh_v;
extern int zh_loaded;
extern int gam_r, gam_g, gam_b, sw_bright;
extern unsigned char clut[3][256];
extern ShadowTex shtex[64];
extern int nshtex;
extern char recent_rom[RECENT_MAX][512];
extern int nrecent;
extern GLent glent[256];
extern int ngl;
extern const char *ROMSYS[];
extern int nicc;
extern Soft softs[MAX_SOFTS];
extern int nsofts;
extern Cover covc[COV_CACHE];
extern int ncov;
extern char g_pool[POOL_MAX][300];
extern int g_npool;
extern Circ circs[16];
extern int ncircs;
extern char favs[64][300];
extern int nfav;
extern Grad grads[8];
extern int ngrads;
extern SDL_AudioDeviceID sfx_dev;
extern Uint8 *sfx_buf[SFX_N];
extern Uint32 sfx_len[SFX_N];
extern int sfx_ready;
extern int set_sfx_style;
extern const EmuEnt EMUS[];
extern int softs_rom_was;
extern int wifi_connecting;
extern Uint32 wifi_conn_t0;
extern char wifi_conn_ssid[64];
extern Uint32 wifi_conn_t0, wifi_poll_t0;
extern pid_t wifi_conn_pid;
extern const int STANDBY_MIN[5];
extern const char *CPU_MODE_NAME[NCPU_MODE];
extern const char *GPU_DEV;
extern const char *DDR_DEV;
extern SDL_Texture *bgtex;
extern const char *POWERS[];
extern int shot_done;
extern SDL_Texture *page_tex;
extern const OskKey *const OSK_TAB[2][OSK_NROWS];
extern const float OSK_INDENT[OSK_NROWS];
extern R osk_rect[OSK_NROWS][16];
extern int osk_nkey[OSK_NROWS];
extern int prewarm_done;
extern IccEnt icc[24];

extern const Uint32 SYSC[NSYS];

/* ---------------- 函数原型（按域拆分） ---------------- */
#include "proto_gfx.h"
#include "proto_data.h"
#include "proto_sys.h"
#include "proto_ui.h"
#include "proto_core.h"

#endif /* Z4OS_H */
