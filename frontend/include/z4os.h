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
#include "nav_state.h"
#include "osk_state.h"
#include "nav_handoff.h"

/* ---------------- 宏 ---------------- */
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
typedef struct { int id; Uint32 color; SDL_Texture *t; Uint32 used; } IconTex;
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
extern Platform P;
extern Uint32 tick;
extern int running, dirty;
extern Uint32 last_input;
extern const char *TABS[];
extern const char *SYS[];
extern const char *RGB_FX_NAME[4];
extern const char *RGB_FX_KEY[4];
extern const char *CPU_MODE_NAME[];
extern const char *ROMSYS[];
extern const EmuEnt EMUS[];
extern const int STANDBY_MIN[5];
extern const char *CPU_MODE_NAME[NCPU_MODE];
extern const char *GPU_DEV;
extern const char *DDR_DEV;
extern const char *POWERS[];
extern const OskKey *const OSK_TAB[2][OSK_NROWS];
extern const float OSK_INDENT[OSK_NROWS];

extern const Uint32 SYSC[NSYS];

/* ---------------- 函数原型（按域拆分） ---------------- */
#include "proto_gfx.h"
#include "proto_data.h"
#include "proto_sys.h"
#include "proto_ui.h"
#include "proto_core.h"

#include "settings_state.h"
#include "ui_pages_state.h"
#include "toast_state.h"
#include "cpu_state.h"
#include "sys_state.h"

#include "core_state.h"
#include "library_state.h"
#include "i18n_state.h"

#include "wifi_state.h"

#ifndef Z4OS_NO_COMPAT_MACROS   /* 状态实现文件（如 core_state.c）可关掉旧名宏，直接访问结构体字段 */
/* ---- NavState 迁移期兼容宏（2026-12-17）----
 * 旧代码里的 tab / sel_* 全局已收进 nav_state.c 的 NavState；这里映射到 nav_state()->字段，
 * 让各调用点逐步迁移而不必一次全改。新代码请写 nav_state()->tab / nav_state()->sel_game。 */
#define tab        (nav_state()->tab)
#define sel_game   (nav_state()->sel_game)
#define sel_chip   (nav_state()->sel_chip)
#define sel_emu    (nav_state()->sel_emu)
#define sel_tile   (nav_state()->sel_tile)
#define sel_core   (nav_state()->sel_core)
#define focus      (nav_state()->focus)
#define nfocus     (nav_state()->nfocus)
#define focus_idx  (nav_state()->focus_idx)

/* OskState 迁移期兼容宏（2026-12-17） */
#define osk_open    (osk_state()->open)
#define osk_layer   (osk_state()->layer)
#define osk_focus   (osk_state()->focus_key)
#define osk_text    (osk_state()->text)
#define osk_len     (osk_state()->len)
#define osk_purpose (osk_state()->purpose)
#define osk_rect    (osk_state()->rect)
#define osk_nkey    (osk_state()->nkey)

/* ---- SettingsState / UiPagesState / ToastState / CpuState / SysState 迁移期兼容宏（2026-12-17） ---- */
#define overlay            (settings_state()->overlay)
#define setting_lock       (settings_state()->setting_lock)
#define setting_lock_idx   (settings_state()->setting_lock_idx)
#define setting_lock_rect  (settings_state()->setting_lock_rect)
#define set_cat            (settings_state()->set_cat)
#define set_brightness     (settings_state()->set_brightness)
#define set_volume         (settings_state()->set_volume)
#define set_standby        (settings_state()->set_standby)
#define set_cpu_mode       (settings_state()->set_cpu_mode)
#define set_gamma_r        (settings_state()->set_gamma_r)
#define set_gamma_g        (settings_state()->set_gamma_g)
#define set_gamma_b        (settings_state()->set_gamma_b)
#define set_audio_out      (settings_state()->set_audio_out)
#define set_rgb_mode       (settings_state()->set_rgb_mode)
#define set_rgb_bright     (settings_state()->set_rgb_bright)
#define set_sfx_style      (settings_state()->set_sfx_style)
#define about_open         (ui_pages_state()->about_open)
#define about_top          (ui_pages_state()->about_top)
#define about_n            (ui_pages_state()->about_n)
#define about_lines        (ui_pages_state()->about_lines)
#define dirs_open          (ui_pages_state()->dirs_open)
#define dirs_top           (ui_pages_state()->dirs_top)
#define dirs_n             (ui_pages_state()->dirs_n)
#define dirs_lines         (ui_pages_state()->dirs_lines)
#define sysinfo_open       (ui_pages_state()->sysinfo_open)
#define input_test_open    (ui_pages_state()->input_test_open)
#define files_open         (ui_pages_state()->files_open)
#define viewer_open        (ui_pages_state()->viewer_open)
#define emu_top            (ui_pages_state()->emu_top)
#define soft_top           (ui_pages_state()->soft_top)
#define g_rows_vis         (ui_pages_state()->rows_vis)
#define power_open         (ui_pages_state()->power_open)
#define power_arm          (ui_pages_state()->power_arm)
#define want_power_cancel  (ui_pages_state()->want_power_cancel)
#define search_str         (ui_pages_state()->search_str)
#define search_open        (ui_pages_state()->search_open)
#define nidx               (ui_pages_state()->nidx)
#define idx_labels         (ui_pages_state()->idx_labels)
#define toast              (toast_state()->text)
#define toast_until        (toast_state()->until)
#define cpu_nominal_khz    (cpu_state()->cpu_nominal_khz)
#define cpu_temp_c         (cpu_state()->cpu_temp_c)
#define cpu_sys_tier       (cpu_state()->cpu_sys_tier)
#define cpu_refresh_at     (cpu_state()->cpu_refresh_at)
#define battery            (sys_state()->battery)
#define charging           (sys_state()->charging)
#define prewarm_done       (*render_prewarm_done_ptr())

/* ---- CoreState / LibraryState / I18nState 迁移期兼容宏（2026-12-17） ---- */
#define copts           (core_state()->copts)
#define ncopts          (core_state()->ncopts)
#define copts_index     (core_state()->copts_index)
#define copt_tot        (core_state()->copt_tot)
#define copt_com        (core_state()->copt_com)
#define n_copt_sys      (core_state()->n_copt_sys)
#define copt_vis        (core_state()->copt_vis)
#define n_copt_vis      (core_state()->n_copt_vis)
#define common_keys     (core_state()->common_keys)
#define n_common        (core_state()->n_common)
#define core_sys        (core_state()->core_sys)
#define core_open       (core_state()->core_open)
#define core_sel        (core_state()->core_sel)
#define core_top        (core_state()->core_top)
#define core_lock       (core_state()->core_lock)
#define core_view       (core_state()->core_view)
#define games           (library_state()->games)
#define ngames          (library_state()->ngames)
#define filt            (library_state()->filt)
#define nfilt           (library_state()->nfilt)
#define softs           (library_state()->softs)
#define nsofts          (library_state()->nsofts)
#define softs_rom_was   (library_state()->softs_rom_was)
#define glent           (library_state()->glent)
#define ngl             (library_state()->ngl)
#define icc             (library_state()->icc)
#define nicc            (library_state()->nicc)
#define zh_kkey         (i18n_state()->zh_kkey)
#define zh_kval         (i18n_state()->zh_kval)
#define n_zh_k          (i18n_state()->n_zh_k)
#define zh_vkey         (i18n_state()->zh_vkey)
#define zh_vval         (i18n_state()->zh_vval)
#define n_zh_v          (i18n_state()->n_zh_v)
#define zh_loaded       (i18n_state()->zh_loaded)

#endif /* Z4OS_NO_COMPAT_MACROS */

#ifndef Z4OS_NO_COMPAT_MACROS
/* ---- WifiState 迁移期兼容宏（2026-12-17，最后一批） ---- */
#define wifi               (wifi_ctx()->wifi)
#define wifi_aps           (wifi_ctx()->wifi_aps)
#define wifi_n             (wifi_ctx()->wifi_n)
#define wifi_sel           (wifi_ctx()->wifi_sel)
#define wifi_top           (wifi_ctx()->wifi_top)
#define wifi_open          (wifi_ctx()->wifi_open)
#define wifi_scanning      (wifi_ctx()->wifi_scanning)
#define wifi_scan_t0       (wifi_ctx()->wifi_scan_t0)
#define wifi_ssid          (wifi_ctx()->wifi_ssid)
#define wifi_ip            (wifi_ctx()->wifi_ip)
#define wifi_msg           (wifi_ctx()->wifi_msg)
#define wifi_state         (wifi_ctx()->wifi_state)
#define wifi_signal        (wifi_ctx()->wifi_signal)
#define wifi_status_t      (wifi_ctx()->wifi_status_t)
#define wifi_pending       (wifi_ctx()->wifi_pending)
#define net_wifi_on        (wifi_ctx()->net_wifi_on)
#define net_ssh_on         (wifi_ctx()->net_ssh_on)
#define net_pending        (wifi_ctx()->net_pending)
#define net_pending_until  (wifi_ctx()->net_pending_until)
#define net_hold_until     (wifi_ctx()->net_hold_until)
#define wifi_switch_on     (wifi_ctx()->wifi_switch_on)
#define net_state_t        (wifi_ctx()->net_state_t)
#define wifi_connecting    (wifi_ctx()->wifi_connecting)
#define wifi_conn_t0       (wifi_ctx()->wifi_conn_t0)
#define wifi_poll_t0       (wifi_ctx()->wifi_poll_t0)
#define wifi_conn_ssid     (wifi_ctx()->wifi_conn_ssid)
#define wifi_conn_pid      (wifi_ctx()->wifi_conn_pid)
#endif /* Z4OS_NO_COMPAT_MACROS */

#endif /* Z4OS_H */
