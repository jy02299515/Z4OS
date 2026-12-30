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
#define MAX_GAMES 65536
#define NTABS 5
#define NSYS 25   /* SYS[] 元素数（字面量，供跨文件使用；2026-12-30 加 NGC） */
#define NCPU_MODE 3   /* 0=默认1.8 1=高频2.0 2=超频2.2（2 仅 cpu.oc_available 时可用） */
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
enum { ICON_BATTERY = 0, ICON_GEAR = 1, ICON_WIFI = 2, ICON_CHARGE = 3 };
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
    int ws2812;              /* features 含 "ws2812"（NGP45H 真彩，RGB 亮度 0-100 连续）；AIS MCU 只有 3 档亮度 */
} Platform;
typedef struct { char s[160]; int dp; Uint32 color; int bold; SDL_Texture *t; int w, h; Uint32 used; } Tex;
typedef struct { int id; Uint32 color; SDL_Texture *t; Uint32 used; } IconTex;
typedef struct { int w, h, radius, thick, top_only, alpha; Uint32 color; SDL_Texture *t; Uint32 used; } Card;
typedef struct { char ssid[64]; int sig; int enc; } WifiAp;
typedef struct { char name[256]; char rom[512]; char img[512]; char sys[24]; char eng[16]; char needs_hint[16]; } Game;
typedef struct { char key[64]; char def[64]; char vals[3200]; char cur[64]; int common; } Copt; /* GB 调色板值列表最长 ~2956 字符；2026-12-27 def/cur 32→64（完整值名最长 42）；vals 值用 \x1f 分隔（旧逗号兼容，见 coreopts_step） */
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
#define RGB_FX_N 4   /* RGB 灯效数（0=关，1..RGB_FX_N-1 为可选项；以后加效果改这里+app.c 数组） */
extern const char *RGB_FX_NAME[RGB_FX_N];
extern const char *RGB_FX_KEY[RGB_FX_N];
#define RGB_COLOR_DEFAULT 0xff5c7c   /* 主题粉；与 z4os-rgb conf 默认一致 */
#define RGB_COLOR_N 9                /* 颜色预设数（主题粉/红/橙/黄/绿/青/蓝/紫/白） */
extern const unsigned int RGB_COLOR_PRESET[RGB_COLOR_N];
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

#include "ui_lang.h"
#include "settings_state.h"
#include "ui_pages_state.h"
#include "toast_state.h"
#include "cpu_state.h"
#include "sys_state.h"

#include "core_state.h"
#include "library_state.h"
#include "i18n_state.h"

#include "wifi_state.h"

/* 2026-12-19：迁移期兼容宏已全部删除——调用点改用函数内局部状态指针访问字段（如 NavState *z4s_nav = nav_state(); z4s_nav->tab）。 */

#endif /* Z4OS_H */
