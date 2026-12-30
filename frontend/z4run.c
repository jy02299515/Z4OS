/* z4run —— 最小 libretro 宿主（软件渲染核心）
 *
 * 用法: z4run <core.so> <rom>
 *
 * 只支持软件渲染核心（视频回调是内存帧缓冲）：
 *   gambatte / snes9x / genesis_plus_gx / fceumm / mgba / pcsx_rearmed ...
 * 硬件渲染核心（GL 回调）后续再加。
 */
#define _GNU_SOURCE   /* dladdr/Dl_info 需要 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <stdbool.h>
#include <linux/input.h>
#include <sys/stat.h>
#include <time.h>
#include <ctype.h>
#include <sys/resource.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <SDL2/SDL.h>
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"
#include <GLES2/gl2.h>
#include <execinfo.h>
#include <dlfcn.h>
#include <dlfcn.h>

/* ---------------- libretro 头（最小子集） ---------------- */
#include "z4run_min.h"
#include "z4run.h"
#include "osd_client.h"


#define MAX_CORE_OPTS 160
char g_opt_key[MAX_CORE_OPTS][96];
char g_opt_val[MAX_CORE_OPTS][160];
int g_nopt;

static void opt_store(const char *key, const char *val)
{
    if (!key || !val || g_nopt >= MAX_CORE_OPTS) return;
    for (int i = 0; i < g_nopt; i++)
        if (!strcmp(g_opt_key[i], key)) { snprintf(g_opt_val[i], sizeof(g_opt_val[i]), "%s", val); return; }
    snprintf(g_opt_key[g_nopt], sizeof(g_opt_key[0]), "%s", key);
    snprintf(g_opt_val[g_nopt], sizeof(g_opt_val[0]), "%s", val);
    g_nopt++;
}
static const char *opt_get(const char *key)
{
    if (!key) return NULL;
    for (int i = 0; i < g_nopt; i++)
        if (!strcmp(g_opt_key[i], key)) return g_opt_val[i];
    return NULL;
}


/* ---------------- 核心符号 ---------------- */
void *g_core;
static unsigned (*p_api_version)(void);
static void (*p_set_environment)(int (*)(unsigned, void *));
static void (*p_set_video_refresh)(void (*)(const void *, unsigned, unsigned, size_t));
static void (*p_set_audio_sample)(void (*)(int16_t, int16_t));
static void (*p_set_audio_sample_batch)(size_t (*)(const int16_t *, size_t));
static void (*p_set_input_poll)(void (*)(void));
static void (*p_set_input_state)(int16_t (*)(unsigned, unsigned, unsigned, unsigned));
static void (*p_set_controller_port_device)(unsigned, unsigned);
static void (*p_init)(void);
static void (*p_deinit)(void);
static int (*p_load_game)(const struct retro_game_info *);
static void (*p_unload_game)(void);
static size_t (*p_serialize_size)(void);
static int (*p_serialize)(void *, size_t);
static int (*p_unserialize)(const void *, size_t);
static void (*p_run)(void);
static void (*p_get_av_info)(struct retro_system_av_info *);
static void *(*p_get_memory_data)(unsigned);
static size_t (*p_get_memory_size)(unsigned);

/* ---------------- 状态 ---------------- */
SDL_Window *g_win;
SDL_Renderer *g_ren;
SDL_Texture *g_tex;
int g_tex_w, g_tex_h;
int g_pix_fmt = RETRO_PIXEL_FORMAT_0RGB1555;
int g_running = 1;
int g_force_quit = 0;
unsigned g_frames;
const char *g_rom_path;
char g_save_path[640];
char g_state_path[640];      /* 即时存档路径 <stem>.state */
static int g_osd_daemon;     /* 统一 OSD 守护可用（v0.3.6；sway） */
Uint32 g_flash_until;        /* 存档/读档反馈闪烁截止 */
char g_toast_name[64];       /* 提示条资源名 */
Uint32 g_toast_until;        /* 提示条显示截止 */
unsigned char *g_toast_px;   /* 解码后的 RGBA */
int g_toast_w, g_toast_h;
SDL_Texture *g_toast_sdl;
/* 音量 OSD（预渲染 21 档 PNG） */
int g_vol_state = 70;
Uint32 g_vol_until;
char g_vol_img[256];
unsigned char *g_vol_px;
int g_vol_w, g_vol_h;
SDL_Texture *g_vol_sdl;
GLuint g_vol_gl;
GLuint g_toast_gl;
Uint32 g_flash_color;        /* RGB */
char g_sys_dir[512] = "/media/roms/BIOS";   /* BIOS：bios7/bios9/firmware 放这里 */
char g_save_dir[512] = "/media/roms/SAVES";
int g_save_dir_set;
void *g_rom_buf;
unsigned long g_run_frames;   /* 主循环帧数（含 dupe frame） */   /* 读入内存的 ROM（≤64MB） */

/* 音频环形缓冲 */
#define ABUF_FRAMES (48000 * 2)   /* 索引环容量（int16 单位，约 1.09 秒立体声） */
/* 输出音量百分比：默认 80，给 BGM+音效叠加留余量，避免数字削波
 * 可用 Z4RUN_VOLUME=xx 覆盖（10~100） */
atomic_int g_vol_pct = 100;   /* 软件音量；正常走系统音量（z4os-volume），这里默认不衰减（原子：主线程写/音频线程读） */

/* 输入 */
int g_pad = -1;
int16_t g_joy[16];
static void save_state(void);
static void load_state(void);
/* 模拟摇杆：g_axis[analog_index][0=x,1=y]，范围 int16（-32768~32767）
 * N64 等核心通过 RETRO_DEVICE_ANALOG 读取，之前完全没实现 → 摇杆无效 */
int16_t g_axis[2][2];
int g_ax_min = -32768, g_ax_max = 32767, g_ax_ctr = 0;
Uint32 g_combo_since;

static void on_sig(int s) { (void)s; g_force_quit = 1; }

static void *sym(const char *n)
{
    void *p = dlsym(g_core, n);
    if (!p) fprintf(stderr, "z4run: 缺少符号 %s\n", n);
    return p;
}

/* ---------------- 音频 ---------------- */
/* 音频：固定速率消费（不拉伸，避免音频滞后累积）
 * 实测：帧率不足时把音频"拉长"会让延迟无限增长，音画不同步，
 * 因此只做两件事：①缓冲放大吸收抖动 ②欠载时保持上个样本避免咔哒 */
int16_t g_abuf[ABUF_FRAMES * 2];
atomic_ulong g_au_underrun, g_au_drop;
atomic_int g_aw, g_ar;
SDL_AudioDeviceID g_adev;
int g_audio_started;
SDL_AudioSpec g_aspec;
long g_fill_target;            /* 预填目标（int16 单位） */


/* ---------------- 硬件渲染（GLES）----------------
 * libretro 的 GL 核心（mkxp-z / melonDS DS / flycast 等）会通过
 * RETRO_ENVIRONMENT_SET_HW_RENDER 要求宿主提供上下文。这里用 SDL 建
 * OpenGL ES 上下文，自己管一个 FBO，核心渲染进去，我们再贴到屏幕上。
 */
SDL_GLContext g_gl;
GLuint g_hw_fbo, g_hw_tex, g_hw_depth, g_hw_prog, g_hw_vbo;
/* 有界拼接：dir + "/" + stem + suffix（避免 snprintf 截断告警与不可控截断位置） */
static void join_path(char *out, size_t n, const char *dir, const char *stem, const char *suffix)
{
    if (!n) return;
    n--;
    size_t l = 0;
    for (const char *p = dir; p && *p && l < n; p++) out[l++] = *p;
    if (l < n) out[l++] = '/';
    for (const char *p = stem; p && *p && l < n; p++) out[l++] = *p;
    for (const char *p = suffix; p && *p && l < n; p++) out[l++] = *p;
    out[l] = 0;
}

/* ---------------- 环境变量缓存 ----------------
 * getenv 每次都会线性扫描 environ；hw_present 每帧要查 10+ 个开关，
 * 在 60fps 下是纯浪费。这里在首次访问时缓存指针（环境变量运行期不会变）。
 * 注意：Z4RUN_* 由 launch.sh 在 exec 前设置，之后不会修改。 */
#define ENV_CACHE_MAX 80
EnvEnt g_envc[ENV_CACHE_MAX];
int g_envc_n;
/* 缓存 key 必须复制：GET_VARIABLE 的 Z4RUN_OPT_<key> 查询用栈缓冲拼名字，
 * 旧代码只存指针 → 下一次 key 覆盖栈后所有查询命中同一缓存项（core 选项全部串值）。 */
static char g_envc_names[ENV_CACHE_MAX][128];

const char *env_str(const char *name)
{
    for (int i = 0; i < g_envc_n; i++)
        if (g_envc[i].name == name || !strcmp(g_envc[i].name, name))
            return g_envc[i].val;
    const char *v = getenv(name);
    if (g_envc_n < ENV_CACHE_MAX) {
        snprintf(g_envc_names[g_envc_n], sizeof(g_envc_names[0]), "%s", name);
        g_envc[g_envc_n].name = g_envc_names[g_envc_n];
        g_envc[g_envc_n].val = v;
        g_envc_n++;
    }
    return v;
}

static double now_us(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec * 1e6 + (double)ts.tv_nsec / 1e3;
}
/* 睡到绝对时刻（CLOCK_MONOTONIC，TIMER_ABSTIME）。
 * 比"相对 sleep 累加 next_t"更稳：不会因为每次唤醒的误差累积漂移。 */
static void sleep_until_us(double t_us)
{
    if (t_us <= 0) return;
    struct timespec ts;
    ts.tv_sec = (time_t)(t_us / 1000000.0);
    ts.tv_nsec = (long)((t_us - (double)ts.tv_sec * 1000000.0) * 1000.0);
    if (ts.tv_nsec < 0) ts.tv_nsec = 0;
    if (ts.tv_nsec > 999999999L) ts.tv_nsec = 999999999L;
    clock_nanosleep(CLOCK_MONOTONIC, TIMER_ABSTIME, &ts, NULL);
}

/* GLES2 头里没有这些（GLES3/EXT 才有），补上常量值 */
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8          0x88F0
#endif
#ifndef GL_DRAW_BUFFER0
#define GL_DRAW_BUFFER0              0x8825
#endif
#ifndef GL_DEPTH_STENCIL_ATTACHMENT
#define GL_DEPTH_STENCIL_ATTACHMENT  0x821A
#endif

int g_hw_mode, g_hw_w, g_hw_h;
int g_clear_frames;   /* 几何变化后强制清屏的剩余帧数 */
float g_aspect;
static unsigned g_rotation;  /* libretro SET_ROTATION: 0=0°,1=90°CCW,2=180°,3=270°CCW（前端负责转显示） */
/* libretro Disk Control（env 13；PCSX-ReARMed 等用）：核心给回调，前端在换盘热键里调用。
 * 只存前 7 个字段（base 与 ext 回调结构体开头一致）；ext 版本由 env 57 返回 0 回退到 base。 */
struct z4_disk_cb {
    bool (*set_eject_state)(bool);
    bool (*get_eject_state)(void);
    unsigned (*get_image_index)(void);
    bool (*set_image_index)(unsigned);
    unsigned (*get_num_images)(void);
    bool (*replace_image_index)(unsigned, const struct retro_game_info *);
    bool (*add_image_index)(void);
    /* 以下仅 ext interface（env 58）提供；base（env 13）时不可访问 */
    bool (*set_initial_image)(unsigned, const char *);
    bool (*get_image_path)(unsigned, char *, size_t);
    bool (*get_image_label)(unsigned, char *, size_t);
};
static const struct z4_disk_cb *g_disk_cb;
static int g_disk_ext;   /* 1=核心注册了 SET_DISK_CONTROL_EXT_INTERFACE（有盘名 get_image_label） */
/* 换盘热键独立防连发状态（不要用 g_joy[14/15] 作虚拟槽：libretro id14/15 = L3/R3，
 * input_state() 会把它们当成 L3/R3 按下暴露给核心）。 */
static int g_disc_l1_hold, g_disc_r1_hold;
static int g_disc_hint_shown;   /* 多碟启动提示只弹一次（不改换盘逻辑） */

/* 换盘列表弹窗（2026-12-30 用户决定：不再盲切上下一张，SELECT+R1 弹出列表选任意盘）。
 * 列表由 z4os-osd 画（中/英、真实盘名）；z4run 负责暂停/输入/确认后按原 Eject→切盘→Insert 顺序执行。
 * OSD 不可用时（kmsdrm）回退原来的直接下一张/上一张。 */
#define DISC_MENU_MAX 8
static int g_disc_menu_open, g_disc_menu_sel, g_disc_menu_cur, g_disc_menu_n;
static char g_disc_menu_labels[DISC_MENU_MAX][96];
static int g_disc_m_up, g_disc_m_down, g_disc_m_l1, g_disc_m_r1, g_disc_m_a, g_disc_m_b;
static Uint32 g_disc_test_at;   /* Z4RUN_TEST_DISC_MENU 计时用 */
int g_disp_w, g_disp_h;      /* 核心实际画面尺寸（base）*/
int g_disp_x, g_disp_y;      /* 画面在 FBO 中的偏移（GL 左下原点）*/
int g_auto_disp = 0;         /* 自动探测 FBO 内的画面区域（默认关，仅 SwanStation 等需要）*/
int g_hw_blorigin;           /* 核心坐标原点：1=左下 */
GLint g_hw_uvloc = -1;   /* 显示宽高比（核心给的 aspect_ratio，非方形像素用） */
int g_hw_has_depth;
int g_hw_has_stencil;
int g_ctxreset_done;
struct retro_hw_render_callback *g_hw_cb;

/* ---------------- 显示选项（宿主级，与核心无关） ----------------
 * 环境变量：
 *   Z4RUN_SCALE=fit|integer|stretch   （默认 fit 等比）
 *   Z4RUN_FILTER=linear|nearest       （默认 linear）
 *   Z4RUN_OVERLAY=none|scanline|lcd|crt
 *   Z4RUN_OVERLAY_ALPHA=0..255        （默认 100）
 */
int g_opt_scale;          /* 0=等比 1=整数缩放 2=拉伸 */
int g_opt_filter;         /* 0=双线性 1=最近邻 */
int g_opt_overlay;        /* 0=无 1=扫描线 2=LCD 网格 3=CRT-lite */
int g_ov_alpha = 40;
int g_sram_autosave;
int g_state_hotkey = 1;   /* SELECT+L2/R2 是否生效 */
int g_swap_ab, g_swap_xy;  /* AB / XY 反向 */
int g_stick_pad;           /* 左摇杆当十字键（N64 等用模拟摇杆的机种不开） */      /* SRAM 自动存档间隔（秒），0=关 */
Uint32 g_last_sram_save;
int g_cli_mask;          /* 命令行已指定的显示项，环境变量不再覆盖 */
GLuint g_ov_tex;
int g_ov_w, g_ov_h;
int g_ov_vx, g_ov_vy, g_ov_vw, g_ov_vh, g_ov_sw, g_ov_sh;
SDL_Texture *g_ov_sdl;
int g_ov_sdl_w, g_ov_sdl_h, g_ov_sdl_cw, g_ov_sdl_ch;



/* 生成叠加层纹理：按"游戏像素网格"对齐（不是屏幕 1px 棋盘）。
 * 扫描线 = 每条源行底 1px 压暗；LCD = 每个游戏像素边界 1px 压暗；
 * CRT = 扫描线 + 暗角。纹理按窗口尺寸生成，绘制时铺满整屏。 */


/* SDL 回退路径的叠加层：软件核心走这里（GBA/FC 等），
 * 按 dst 矩形尺寸生成同尺寸 alpha 图案，再带混合叠上去。 */











/* 建 ES 上下文 + FBO + 贴屏着色器；成功返回 1 */


/* 每帧把 FBO 纹理贴到屏幕 */
/* 按核心真实分辨率重建 FBO 附件（保留 g_hw_fbo 这个 id，核心缓存的 id 仍然有效）。 */




/* ---------------- 顶部提示条（即时存档/读档反馈） ----------------
 * 资源：/apps/frontend/ui/<name>.png（半透明圆角标签，420x84）
 */
/* KMS 回退 OSD 的英文 PNG 选择：读 settings.json lang（环境变量覆盖，便于测试/生成）。
 * 英文资源在 /apps/frontend/ui/en/（frontend/assets/osd-en/ 同步）；缺该文件则回退中文 PNG。 */
static int run_lang_en(void)
{
    const char *e = getenv("Z4OS_OSD_LANG");
    if (!e || !e[0]) e = getenv("Z4OS_LANG");
    if (e && e[0]) return !strcmp(e, "en-US") || !strcmp(e, "en_US") || !strcmp(e, "en");
    FILE *f = fopen("/data/config/settings.json", "rb");
    if (!f) return 0;
    char b[1024];
    size_t n = fread(b, 1, sizeof b - 1, f);
    fclose(f);
    b[n] = 0;
    const char *p = strstr(b, "\"lang\"");
    if (!p) return 0;
    p = strchr(p, ':');
    if (!p) return 0;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return 0;
    p++;
    return !strncmp(p, "en-US", 5) || !strncmp(p, "en_US", 5) || (p[0] == 'e' && p[1] == 'n' && p[2] == '"');
}

static void toast_show(const char *name, Uint32 ms)
{
    if (strcmp(g_toast_name, name) != 0) {
        snprintf(g_toast_name, sizeof(g_toast_name), "%s", name);
        if (g_toast_px) { stbi_image_free(g_toast_px); g_toast_px = NULL; }
        if (g_toast_sdl) { SDL_DestroyTexture(g_toast_sdl); g_toast_sdl = NULL; }
        if (g_toast_gl) { glDeleteTextures(1, &g_toast_gl); g_toast_gl = 0; }
        char path[256];
        snprintf(path, sizeof(path), "/apps/frontend/ui/%s.png", name);
        if (run_lang_en()) {
            char ep[256];
            snprintf(ep, sizeof(ep), "/apps/frontend/ui/en/%s.png", name);
            if (access(ep, R_OK) == 0) snprintf(path, sizeof(path), "%s", ep);
        }
        int w = 0, h = 0, n = 0;
        g_toast_px = stbi_load(path, &w, &h, &n, 4);
        if (g_toast_px) { g_toast_w = w; g_toast_h = h; }
        else fprintf(stderr, "z4run: 提示条资源缺失 %s\n", path);
    }
    g_toast_until = SDL_GetTicks() + ms;
}

static void toast_draw_sdl(int ow, int oh)
{
    if (!g_toast_px || g_toast_until <= SDL_GetTicks() || !g_ren) return;
    if (!g_toast_sdl) {
        g_toast_sdl = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888,
                                        SDL_TEXTUREACCESS_STATIC, g_toast_w, g_toast_h);
        if (!g_toast_sdl) return;
        SDL_UpdateTexture(g_toast_sdl, NULL, g_toast_px, g_toast_w * 4);
        SDL_SetTextureBlendMode(g_toast_sdl, SDL_BLENDMODE_BLEND);
    }
    SDL_Rect r = { (ow - g_toast_w) / 2, oh / 14, g_toast_w, g_toast_h };
    SDL_RenderCopy(g_ren, g_toast_sdl, NULL, &r);
}

void toast_draw_gl(int ow, int oh)
{
    if (!g_toast_px || g_toast_until <= SDL_GetTicks() || !g_hw_prog) return;
    if (!g_toast_gl) {
        glGenTextures(1, &g_toast_gl);
        glBindTexture(GL_TEXTURE_2D, g_toast_gl);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_toast_w, g_toast_h, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, g_toast_px);
    }
    int y_top = oh / 14;
    glViewport((ow - g_toast_w) / 2, oh - y_top - g_toast_h, g_toast_w, g_toast_h);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(g_hw_prog);
    if (g_hw_uvloc >= 0) glUniform4f(g_hw_uvloc, 0.0f, 1.0f, 1.0f, -1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_toast_gl);
    glBindBuffer(GL_ARRAY_BUFFER, g_hw_vbo);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)(2 * sizeof(GLfloat)));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, 0);
}

/* ---------------- 音量 OSD + 音量键 ---------------- */
static int read_settings_volume(void)
{
    /* 优先读全局音量文件（/data/config/volume：前端/z4os-volume/全局音量键守护都会更新它），
     * 避免其它模拟器/串流里用音量键调过之后，z4run 还拿旧 settings.json 而跳回旧值。 */
    int v = -1;
    FILE *vf = fopen("/data/config/volume", "r");
    if (vf) {
        if (fscanf(vf, "%d", &v) == 1 && v >= 0 && v <= 100) { fclose(vf); return v; }
        fclose(vf);
    }
    FILE *f = fopen("/data/config/settings.json", "r");
    if (!f) return -1;
    char b[2048];
    size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f);
    b[n] = 0;
    const char *p = strstr(b, "\"volume\"");
    if (!p) return -1;
    p = strchr(p, ':');
    if (!p) return -1;
    return atoi(p + 1);
}

static void vol_osd_show(void)
{
    int v = (g_vol_state / 5) * 5;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    char path[256];
    snprintf(path, sizeof(path), "/apps/frontend/ui/vol_%02d.png", v);
    if (run_lang_en()) {
        char ep[256];
        snprintf(ep, sizeof(ep), "/apps/frontend/ui/en/vol_%02d.png", v);
        if (access(ep, R_OK) == 0) snprintf(path, sizeof(path), "%s", ep);
    }
    if (strcmp(g_vol_img, path) != 0) {
        snprintf(g_vol_img, sizeof(g_vol_img), "%s", path);
        if (g_vol_px) { stbi_image_free(g_vol_px); g_vol_px = NULL; }
        if (g_vol_sdl) { SDL_DestroyTexture(g_vol_sdl); g_vol_sdl = NULL; }
        if (g_vol_gl) { glDeleteTextures(1, &g_vol_gl); g_vol_gl = 0; }
        int w = 0, h = 0, n = 0;
        g_vol_px = stbi_load(path, &w, &h, &n, 4);
        if (g_vol_px) { g_vol_w = w; g_vol_h = h; }
        else fprintf(stderr, "z4run: 音量 OSD 缺失 %s\n", path);
    }
    g_vol_until = SDL_GetTicks() + 2000;
}

/* 音量键由全局 daemon 唯一处理（写 /data/config/volume）；z4run 只观察文件变化并显示自己的 OSD。 */
static void vol_poll(void)
{
    FILE *f = fopen("/data/config/volume", "r");
    if (!f) return;
    int v = -1;
    if (fscanf(f, "%d", &v) == 1 && v >= 0 && v <= 100 && v != g_vol_state) {
        g_vol_state = v;
        /* 统一 OSD：daemon 自己监听 /data/config/volume 并显示；不可用时回退原 PNG OSD（KMS/降级） */
        if (!(g_osd_daemon && osd_available())) vol_osd_show();
        fprintf(stderr, "z4run: 音量 -> %d%%（/data/config/volume）\n", g_vol_state);
    }
    fclose(f);
}

static void vol_draw_sdl(int ow, int oh)
{
    if (!g_vol_px || g_vol_until <= SDL_GetTicks() || !g_ren) return;
    if (!g_vol_sdl) {
        g_vol_sdl = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ABGR8888,
                                      SDL_TEXTUREACCESS_STATIC, g_vol_w, g_vol_h);
        if (!g_vol_sdl) return;
        SDL_UpdateTexture(g_vol_sdl, NULL, g_vol_px, g_vol_w * 4);
        SDL_SetTextureBlendMode(g_vol_sdl, SDL_BLENDMODE_BLEND);
    }
    SDL_Rect r = { (ow - g_vol_w) / 2, oh - g_vol_h - 40, g_vol_w, g_vol_h };
    SDL_RenderCopy(g_ren, g_vol_sdl, NULL, &r);
}

void vol_draw_gl(int ow, int oh)
{
    if (!g_vol_px || g_vol_until <= SDL_GetTicks() || !g_hw_prog) return;
    if (!g_vol_gl) {
        glGenTextures(1, &g_vol_gl);
        glBindTexture(GL_TEXTURE_2D, g_vol_gl);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_vol_w, g_vol_h, 0,
                     GL_RGBA, GL_UNSIGNED_BYTE, g_vol_px);
    }
    int y_top = oh - g_vol_h - 40;
    glViewport((ow - g_vol_w) / 2, oh - y_top - g_vol_h, g_vol_w, g_vol_h);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(g_hw_prog);
    if (g_hw_uvloc >= 0) glUniform4f(g_hw_uvloc, 0.0f, 1.0f, 1.0f, -1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_vol_gl);
    glBindBuffer(GL_ARRAY_BUFFER, g_hw_vbo);
    glEnableVertexAttribArray(0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 4 * sizeof(GLfloat), (void *)(2 * sizeof(GLfloat)));
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0);
    glDisableVertexAttribArray(1);
    glDisable(GL_BLEND);
    glBindTexture(GL_TEXTURE_2D, 0);
}

/* present 后的 GL 错误检查（默认关；Z4RUN_GLCHECK=1 开启）。
 * 放在 swap 之后查一次成本极低，专门抓“只在某些核心/分辨率下出现”的 API 误用。 */
/* 核心 retro_run 之后的 GL 错误（Z4RUN_GLCHECK=1 时）。
 * 与 glcheck_after_present 配对：哪个方向报错，就是哪一侧的 API 误用。 */




/* ---------------- 调试探针（从 hw_present 抽出，下一步搬进 z4run_debug.c） ---------------- */










/* 核心销毁上下文时调用 */


/* 崩溃回溯：核心（尤其是 GL 核心）崩了要能看出死在哪 */
char g_sigstack[64 * 1024];
struct sigaction g_old_sa[8];
int g_old_sig[8];
int g_nold;





/* ---------------- 视频 ---------------- */
static void video_refresh(const void *data, unsigned w, unsigned h, size_t pitch)
{
    if (g_hw_mode) {
        /* 硬件渲染：画面在 FBO 里，data 恒为 NULL，直接贴屏 */
        if (env_str("Z4RUN_TRACE")) {
            static int vc;
            if ((vc++ % 120) == 0)
                fprintf(stderr, "z4run: [vref] data=%p w=%u h=%u pitch=%zu\n", data, w, h, pitch);
        }
        hw_present();
        g_frames++;
        return;
    }
    if (!data || !g_ren) return;
    if (!g_tex || (int)w != g_tex_w || (int)h != g_tex_h) {
        if (g_tex) SDL_DestroyTexture(g_tex);
        g_tex_w = (int)w;
        g_tex_h = (int)h;
        g_tex = SDL_CreateTexture(g_ren, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STREAMING, g_tex_w, g_tex_h);
        SDL_SetTextureBlendMode(g_tex, SDL_BLENDMODE_NONE);
    }
    if (!g_tex) return;

    void *pixels = NULL;
    int tpitch = 0;
    if (SDL_LockTexture(g_tex, NULL, &pixels, &tpitch) != 0) return;
    Uint32 *dst = (Uint32 *)pixels;
    const unsigned char *src = (const unsigned char *)data;
    for (unsigned y = 0; y < h; y++) {
        const unsigned char *row = src + (size_t)y * pitch;
        Uint32 *d = dst + (size_t)y * (tpitch / 4);
        switch (g_pix_fmt) {
        case RETRO_PIXEL_FORMAT_RGB565: {
            const Uint16 *s = (const Uint16 *)row;
            for (unsigned x = 0; x < w; x++) {
                Uint16 v = s[x];
                Uint32 r = (v >> 11) & 0x1f, g = (v >> 5) & 0x3f, b = v & 0x1f;
                d[x] = 0xff000000u | ((r << 3) << 16) | ((g << 2) << 8) | (b << 3);
            }
            break;
        }
        case RETRO_PIXEL_FORMAT_XRGB8888: {
            const Uint32 *s = (const Uint32 *)row;
            for (unsigned x = 0; x < w; x++) d[x] = 0xff000000u | (s[x] & 0x00ffffffu);
            break;
        }
        default: {
            const Uint16 *s = (const Uint16 *)row;
            for (unsigned x = 0; x < w; x++) {
                Uint16 v = s[x];
                Uint32 r = (v >> 10) & 0x1f, g = (v >> 5) & 0x1f, b = v & 0x1f;
                d[x] = 0xff000000u | ((r << 3) << 16) | ((g << 3) << 8) | (b << 3);
            }
            break;
        }
        }
    }
    SDL_UnlockTexture(g_tex);

    int ow = 0, oh = 0;
    SDL_GetRendererOutputSize(g_ren, &ow, &oh);
    unsigned rot = g_rotation & 3u;
    int rw = (rot & 1u) ? (int)h : (int)w;   /* 旋转后的显示宽高（与核心给出的 aspect 对应） */
    int rh = (rot & 1u) ? (int)w : (int)h;
    int dvx = 0, dvy = 0, dvw = ow, dvh = oh;
    calc_viewport(ow, oh, rw, rh, g_aspect, &dvx, &dvy, &dvw, &dvh);
    SDL_Rect view_r = (SDL_Rect){ dvx, dvy, dvw, dvh };
    SDL_Rect dst_r = view_r;
    double rot_angle = 0.0;
    if (rot) {
        rot_angle = (double)((4u - rot) & 3u) * 90.0;   /* libretro CCW -> SDL_RenderCopyEx 顺时针角度 */
        if (rot & 1u) {   /* 90/270：旋转前 dst 宽高对调并中心对齐 viewport → 旋转后正好铺满 view_r */
            dst_r.w = dvh; dst_r.h = dvw;
            dst_r.x = dvx + (dvw - dst_r.w) / 2;
            dst_r.y = dvy + (dvh - dst_r.h) / 2;
        }
    }
    SDL_SetTextureScaleMode(g_tex, g_opt_filter ? SDL_ScaleModeNearest : SDL_ScaleModeLinear);
    SDL_SetRenderDrawColor(g_ren, 0, 0, 0, 255);
    /* 调试截图：Z4RUN_SHOT=/data/shot.bmp 时在第 90 帧存一张 BMP */
    {
        static int shot_n;
        const char *sp = env_str("Z4RUN_SHOT");
        int shot_at = 90;
        const char *sf = env_str("Z4RUN_SHOT_FRAME");
        if (sf && sf[0]) shot_at = atoi(sf);
        if (sp && sp[0] && shot_n == 0 && (long)g_run_frames >= shot_at) {
            SDL_Surface *ss = SDL_CreateRGBSurfaceWithFormat(0, 1024, 768, 32, SDL_PIXELFORMAT_ABGR8888);
            if (ss) {
                if (SDL_RenderReadPixels(g_ren, NULL, SDL_PIXELFORMAT_ABGR8888, ss->pixels, ss->pitch) == 0) {
                    SDL_SaveBMP(ss, sp);
                    fprintf(stderr, "z4run: shot -> %s\n", sp);
                }
                SDL_FreeSurface(ss);
            }
            shot_n = 1;
        }
    }
    overlay_build_sdl(dvw, dvh, rw, rh);
    SDL_RenderClear(g_ren);
    SDL_RenderCopyEx(g_ren, g_tex, NULL, &dst_r, rot_angle, NULL, SDL_FLIP_NONE);
    if (g_ov_sdl) SDL_RenderCopy(g_ren, g_ov_sdl, NULL, &view_r);   /* overlay 按显示方向生成，铺最终视口 */
    if (g_flash_until > SDL_GetTicks()) {
        SDL_SetRenderDrawBlendMode(g_ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(g_ren, (Uint8)((g_flash_color >> 16) & 0xff),
                               (Uint8)((g_flash_color >> 8) & 0xff),
                               (Uint8)(g_flash_color & 0xff), 60);
        SDL_RenderFillRect(g_ren, NULL);
    }
    toast_draw_sdl(ow, oh);
    vol_draw_sdl(ow, oh);
    SDL_RenderPresent(g_ren);
    g_frames++;
}

/* ---------------- 环境回调 ---------------- */
/* 核心日志：给核心一个真实可用的回调（FBNeo 等会在 retro_init 里直接调用） */
static void retro_log_cb(enum retro_log_level level, const char *fmt, ...)
{
    (void)level;
    va_list ap;
    va_start(ap, fmt);
    vfprintf(stderr, fmt, ap);
    va_end(ap);
}

static int env_cb(unsigned cmd, void *data)
{
    if (env_str("Z4RUN_TRACE")) fprintf(stderr, "ENV %u data=%p\n", cmd, data);
    switch (cmd) {
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:
        g_pix_fmt = *(const int *)data;
        return 1;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
        *(const char **)data = g_sys_dir;
        return 1;
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
        *(const char **)data = g_save_dir;
        return 1;
    case RETRO_ENVIRONMENT_SET_HW_RENDER: {
        struct retro_hw_render_callback *cb = (struct retro_hw_render_callback *)data;
        /* 我们只提供 GLES：桌面 GL / Vulkan 请求必须拒绝，
         * 否则核心会误以为拿到了桌面 GL 4.6 之类而崩溃（mkxp-z 就是按序试的） */
        /* 有些核心（mkxp-z）在 ES 3.2 路径上会崩，而在 ES 3.1 路径正常
         * （RetroArch 也只提供到 3.1，核心自动走 3.1 分支）。
         * 这里拒绝 >3.1 的请求，让核心按规范回退到更低版本。 */
        if (cb->context_type == RETRO_HW_CONTEXT_OPENGLES_VERSION &&
            (cb->version_major > 3 || (cb->version_major == 3 && cb->version_minor > 1))) {
            if (env_str("Z4RUN_TRACE"))
                fprintf(stderr, "ENV 14 拒绝 ES %u.%u（只提供到 3.1）\n", cb->version_major, cb->version_minor);
            return 0;
        }
        int accept_gl = 0;
        { const char *a = env_str("Z4RUN_ACCEPT_GL"); if (a && a[0] == '1') accept_gl = 1; }
        if (cb->context_type != RETRO_HW_CONTEXT_OPENGLES2 &&
            cb->context_type != RETRO_HW_CONTEXT_OPENGLES3 &&
            cb->context_type != RETRO_HW_CONTEXT_OPENGLES_VERSION) {
            if (!accept_gl) {
                if (env_str("Z4RUN_TRACE"))
                    fprintf(stderr, "ENV 14 拒绝 context_type=%d（非 GLES）\n", (int)cb->context_type);
                return 0;
            }
            /* 模仿 RetroArch：接受桌面 GL 请求，但实际提供 GLES 上下文。
             * 有些核心（mupen64plus_next）的 GL 路径能在 GLES 上正常工作，
             * 而它的 GLES 路径反而输出黑帧。 */
            if (env_str("Z4RUN_TRACE"))
                fprintf(stderr, "ENV 14 接受桌面 GL 请求(type=%d)，实际提供 GLES\n", (int)cb->context_type);
        }
        unsigned mw = 1024, mh = 768;
        if (p_get_av_info) {
            struct retro_system_av_info av;
            memset(&av, 0, sizeof(av));
            p_get_av_info(&av);
            if (av.geometry.max_width > 0 && av.geometry.max_height > 0) {
                mw = (unsigned)av.geometry.max_width;
                mh = (unsigned)av.geometry.max_height;
            }
        }
        if (!hw_init(cb, mw, mh)) return 0;
        cb->context_destroy = hw_context_destroy;
        g_hw_cb = cb;
        return 1;
    }
    case RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER: {
        const char *a = env_str("Z4RUN_ACCEPT_GL");
        *(unsigned *)data = (a && a[0] == '1') ? RETRO_HW_CONTEXT_OPENGL    /* 像 RA 一样回答桌面 GL */
                                              : RETRO_HW_CONTEXT_OPENGLES3;
        if (env_str("Z4RUN_TRACE")) fprintf(stderr, "ENV 56 preferred=%u\n", *(unsigned *)data);
        return 1;
    }
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:
        *(bool *)data = true;
        return 1;
    case RETRO_ENVIRONMENT_SET_VARIABLES: {
        /* TRACE 时把核心注册的选项连同合法值全打出来（方便查"能填什么"） */
        if (env_str("Z4RUN_TRACE")) {
            const struct retro_variable *v = (const struct retro_variable *)data;
            for (int i = 0; v && v[i].key && i < 400; i++)
                fprintf(stderr, "z4run: [var] %s = %s\n", v[i].key, v[i].value ? v[i].value : "(null)");
        }
        return 1;
    }
    case RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS:
    case RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL:
        return 1;
    case RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION:   /* 57：声明支持 ext（拿盘名） */
        if (data) *(unsigned *)data = 1;
        return 1;
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE: {   /* 58：带 get_image_label/path 的扩展回调 */
        g_disk_cb = (const struct z4_disk_cb *)data;
        g_disk_ext = 1;
        fprintf(stderr, "z4run: [disc] disk control ext interface %s\n", data ? "registered" : "cleared");
        return 1;
    }
    case RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE: {   /* 13：核心注册换盘回调（旧版 base 接口） */
        g_disk_cb = (const struct z4_disk_cb *)data;
        g_disk_ext = 0;
        fprintf(stderr, "z4run: [disc] disk control interface %s\n", data ? "registered" : "cleared");
        return 1;
    }
    case RETRO_ENVIRONMENT_SET_ROTATION: {   /* 1：FBNeo 等核心请求前端旋转显示（0..3 = 0/90/180/270° CCW） */
        unsigned r = data ? (*(const unsigned *)data) & 3u : 0;
        g_rotation = r;
        fprintf(stderr, "z4run: [rot] SET_ROTATION=%u (%u° CCW) handled\n", r, r * 90u);
        return 1;
    }
    case RETRO_ENVIRONMENT_GET_OVERSCAN: {    /* 2：bool*，不是 av_info（旧代码误读成 av_info 打印垃圾） */
        if (data) *(bool *)data = true;
        return 1;
    }
    case RETRO_ENVIRONMENT_SET_MESSAGE: {     /* 6：retro_message*，不是 av_info */
        const struct retro_message *m = (const struct retro_message *)data;
        if (m && m->msg) fprintf(stderr, "z4run: [msg] %s\n", m->msg);
        return 1;
    }
    case RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO: { /* 32 */
        const struct retro_system_av_info *a = (const struct retro_system_av_info *)data;
        if (a) {
            float ar = a->geometry.aspect_ratio;
            if (ar > 0.5f && ar < 3.0f) g_aspect = ar;   /* 只接受合理范围，拒绝垃圾值 */
            fprintf(stderr, "z4run: [geom] SET_SYSTEM_AV_INFO base=%ux%u max=%ux%u aspect=%.4f\n",
                    a->geometry.base_width, a->geometry.base_height,
                    a->geometry.max_width, a->geometry.max_height, g_aspect);
        }
        return 1;
    }
    case 37: { /* SET_GEOMETRY */
        const struct retro_game_geometry *g = (const struct retro_game_geometry *)data;
        if (g) {
            fprintf(stderr, "z4run: [geom] SET_GEOMETRY base=%ux%u max=%ux%u\n",
                    g->base_width, g->base_height, g->max_width, g->max_height);
            float ar = g->aspect_ratio;
            if (ar > 0.5f && ar < 3.0f) g_aspect = ar;
            if (g->base_width > 0 && g->base_height > 0) {
                g_disp_w = (int)g->base_width;
                g_disp_h = (int)g->base_height;
                if (g_disp_w > g_hw_w) g_disp_w = g_hw_w;
                if (g_disp_h > g_hw_h) g_disp_h = g_hw_h;
            }
        }
        return 1;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE: {
        /* 核心查询选项：有注册就返回默认值（返回 1 时必须给 value，
         * 否则核心 strcmp(NULL,…) 崩溃；没有注册则返回 0 让核心用内置默认）。 */
        struct retro_variable *rv = (struct retro_variable *)data;
        if (rv && rv->key) {
            /* 允许用环境变量覆盖核心选项：Z4RUN_OPT_<key>=<value>（key 原样，含 - 也行） */
            char ek[192], sane[128];
            size_t si = 0;
            for (const char *q = rv->key; *q && si < sizeof(sane) - 1; q++)
                sane[si++] = (isalnum((unsigned char)*q) ? *q : '_');
            sane[si] = 0;
            snprintf(ek, sizeof(ek), "Z4RUN_OPT_%s", sane);   /* 环境变量名不能带 '-' */
            const char *ov = env_str(ek);
            if (!ov || !ov[0]) { snprintf(ek, sizeof(ek), "Z4RUN_OPT_%s", rv->key); ov = env_str(ek); }
            if (ov && ov[0]) {
                if (env_str("Z4RUN_TRACE")) fprintf(stderr, "z4run: [opt-ovr] %s = %s\n", rv->key, ov);
                rv->value = ov;
                return 1;
            }
            const char *v = opt_get(rv->key);
            if (env_str("Z4RUN_TRACE")) {
                static char seen[64][96]; static int ns;
                int dup = 0;
                for (int i2 = 0; i2 < ns; i2++) if (!strcmp(seen[i2], rv->key)) { dup = 1; break; }
                if (!dup && ns < 64) {
                    snprintf(seen[ns], sizeof(seen[ns]), "%s", rv->key); ns++;
                    fprintf(stderr, "z4run: [opt] %s = %s\n", rv->key, v ? v : "(null)");
                }
            }
            if (v) {
                rv->value = v; return 1;
            }
        }
        return 0;
    }
    case 51: /* GET_INPUT_BITMASKS：不支持位掩码，让核心退回逐键查询 */
        return 0;
    case 52: /* GET_CORE_OPTIONS_VERSION：必须是 unsigned，之前错当 bool 写了 1 字节，
              * 导致核心读到垃圾版本号 → set_core_options 走错分支崩溃 */
        if (data) *(unsigned *)data = 2;   /* 与 RetroArch 一致：v2 */
        return 1;
    case 53: { /* SET_CORE_OPTIONS（v1）：保存 key → 默认值，供 GET_VARIABLE 返回 */
        const struct retro_core_option_definition *d = (const struct retro_core_option_definition *)data;
        if (d) {
            for (; d->key; d++) {
                const char *def = d->default_value;
                if (!def && d->values[0].value) def = d->values[0].value;
                opt_store(d->key, def ? def : "");
            }
        }
        return 1;
    }
    case 67: { /* SET_CORE_OPTIONS_V2：保存 key → 默认值 */
        struct retro_core_options_v2 *o = (struct retro_core_options_v2 *)data;
        if (o && o->definitions) {
            for (struct retro_core_option_v2_definition *d = o->definitions; d->key; d++) {
                const char *def = d->default_value;
                if (!def && d->values[0].value) def = d->values[0].value;
                opt_store(d->key, def ? def : "");
            }
            fprintf(stderr, "z4run: 核心选项 v2 已注册 %d 项\n", g_nopt);
            if (env_str("Z4RUN_TRACE")) {
                for (struct retro_core_option_v2_definition *d = o->definitions; d->key; d++) {
                    fprintf(stderr, "z4run: [var2] %s | default=%s |", d->key,
                            d->default_value ? d->default_value : "-");
                    for (int k = 0; k < 128 && d->values[k].value; k++)
                        fprintf(stderr, " %s", d->values[k].value);
                    fprintf(stderr, "\n");
                }
            }
        }
        return 1;
    }
    case 68: { /* SET_CORE_OPTIONS_V2_INTL */
        /* 注：flycast 等核心走这个分支注册选项；下面的转储放在 return 前（见 case 末尾） */
        struct retro_core_options_intl *i = (struct retro_core_options_intl *)data;
        if (i && i->us) {
            struct retro_core_options_v2 *o = (struct retro_core_options_v2 *)i->us;
            if (o->definitions) {
                for (struct retro_core_option_v2_definition *d = o->definitions; d->key; d++) {
                    const char *def = d->default_value;
                    if (!def && d->values[0].value) def = d->values[0].value;
                    opt_store(d->key, def ? def : "");
                }
            }
        }
                    /* 本地化定义（翻译）转储：i->local 是 v2 结构，desc/values[].label 为译文 */
                    if (env_str("Z4RUN_TRACE") && i->local) {
                        struct retro_core_options_v2 *lo = (struct retro_core_options_v2 *)i->local;
                        if (lo->definitions) {
                            for (struct retro_core_option_v2_definition *d = lo->definitions; d->key; d++) {
                                fprintf(stderr, "z4run: [varl] %s | desc=%s |", d->key,
                                        d->desc ? d->desc : "-");
                                for (int k = 0; k < 128 && d->values[k].value; k++)
                                    fprintf(stderr, " %s=%s", d->values[k].value,
                                            d->values[k].label ? d->values[k].label : d->values[k].value);
                                fprintf(stderr, "\n");
                            }
                        }
                    }
                    if (env_str("Z4RUN_TRACE")) {
                struct retro_core_options_v2 *o2 = (struct retro_core_options_v2 *)i->us;
                if (o2 && o2->definitions) {
                    for (struct retro_core_option_v2_definition *d = o2->definitions; d->key; d++) {
                        fprintf(stderr, "z4run: [var2] %s | default=%s |", d->key,
                                d->default_value ? d->default_value : "-");
                        for (int k = 0; k < 128 && d->values[k].value; k++)
                            fprintf(stderr, " %s", d->values[k].value);
                        fprintf(stderr, "\n");
                    }
                }
            }
        return 1;
    }
    case 65587: /* VFS / 其它可选能力：明确不支持 */
        return 0;
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:
        *(bool *)data = false;
        return 1;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE: {
        struct retro_log_callback *cb = (struct retro_log_callback *)data;
        if (cb) cb->log = retro_log_cb;   /* 不能给 NULL：核心会直接调用 */
        return 1;
    }
    case RETRO_ENVIRONMENT_SHUTDOWN:
        g_running = 0;
        return 1;
    default:
        return 0;
    }
}

/* ---------------- 输入 ---------------- */
/* Read /run/z4os/platform.json -> input.<key> (gamepad/power/volume). 0 = ok. */
static int platform_input_path(const char *key, char *out, size_t outsz)
{
    FILE *f = fopen("/run/z4os/platform.json", "rb");
    if (!f) return -1;
    char buf[8192];
    size_t n = fread(buf, 1, sizeof buf - 1, f);
    fclose(f);
    buf[n] = 0;
    const char *in = strstr(buf, "\"input\"");
    if (!in) return -1;
    in = strchr(in, '{');
    if (!in) return -1;
    const char *end = strchr(in, '}');
    if (!end) return -1;
    char pat[64];
    snprintf(pat, sizeof pat, "\"%s\"", key);
    const char *p = strstr(in, pat);
    if (!p || p > end) return -1;
    p += strlen(pat);
    p = strchr(p, ':');
    if (!p || p > end) return -1;
    p++;
    while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    if (*p != '"') return -1;
    p++;
    const char *q = strchr(p, '"');
    if (!q || q > end) return -1;
    size_t l = (size_t)(q - p);
    if (l == 0 || l >= outsz) return -1;
    memcpy(out, p, l);
    out[l] = 0;
    return 0;
}

/* 换盘：标准 RetroArch Disk Control 顺序 = Eject(true) → set_image_index(next) → Eject(false)。
 * dir=+1 下一张、-1 上一张（循环）。无 Disk Control / 单盘时只打日志。 */
/* 按指定盘号换盘：标准 RetroArch Disk Control 顺序 = Eject(true) → set_image_index → Eject(false)。
 * 与 v0.4.0 的原 disc_swap 完全同序，只把“下一张/上一张”改为列表里选中的任意盘。 */
static void disc_swap_to(unsigned target)
{
    unsigned n = g_disk_cb->get_num_images();
    if (target >= n) target = 0;
    unsigned cur = g_disk_cb->get_image_index();
    bool ej1 = g_disk_cb->set_eject_state(true);
    bool sw  = g_disk_cb->set_image_index(target);
    bool ej2 = g_disk_cb->set_eject_state(false);
    fprintf(stderr, "z4run: [disc] swap %u→%u / %u  eject=%d set=%d insert=%d\n",
            cur, target, n, ej1 ? 1 : 0, sw ? 1 : 0, ej2 ? 1 : 0);
    if (!sw) fprintf(stderr, "z4run: [disc] set_image_index(%u) failed\n", target);
}

static void disc_swap(int dir)
{
    if (!g_disk_cb || !g_disk_cb->get_num_images || !g_disk_cb->set_image_index ||
        !g_disk_cb->get_image_index || !g_disk_cb->set_eject_state) {
        fprintf(stderr, "z4run: [disc] no disk control interface (single-disc core?)\n");
        return;
    }
    unsigned n = g_disk_cb->get_num_images();
    if (n < 2) {
        fprintf(stderr, "z4run: [disc] only %u image(s), nothing to swap\n", n);
        return;
    }
    unsigned cur = g_disk_cb->get_image_index();
    unsigned next = (dir > 0) ? (cur + 1 >= n ? 0 : cur + 1) : (cur == 0 ? n - 1 : cur - 1);
    disc_swap_to(next);
}

/* 只有核心注册了 Disk Control 且盘数 >= 2 时，SELECT+L1/R1 才作为换盘热键并吞掉 L/R；
 * 单盘/无接口时 L/R 照常传给核心（不置虚拟槽、不暴露 L3/R3）。 */
static int disc_can_swap(void)
{
    return g_disk_cb && g_disk_cb->get_num_images && g_disk_cb->get_num_images() >= 2;
}

/* ---------------- 换盘列表弹窗（SELECT+R1/L1 打开；z4os-osd 画；z4run 管输入/暂停） ---------------- */
static void disc_label(unsigned i, char *out, size_t n)
{
    out[0] = 0;
    if (g_disk_ext && g_disk_cb && g_disk_cb->get_image_label &&
        g_disk_cb->get_image_label(i, out, n) && out[0])
        return;
    snprintf(out, n, "Disc %u", i + 1);
}

static void disc_menu_send(void)
{
    char cmd[1400];
    int p = snprintf(cmd, sizeof(cmd), "discmenu %d %d", g_disc_menu_sel, g_disc_menu_cur);
    for (int i = 0; i < g_disc_menu_n && p > 0 && p < (int)sizeof(cmd) - 100; i++) {
        cmd[p++] = '\t';
        snprintf(cmd + p, sizeof(cmd) - (size_t)p, "%s", g_disc_menu_labels[i]);
        p = (int)strlen(cmd);
    }
    osd_send(cmd);
}

static int disc_menu_open(void)
{
    if (g_disc_menu_open) return 1;
    if (!disc_can_swap() || !osd_available()) return 0;
    unsigned n = g_disk_cb->get_num_images();
    if (n > DISC_MENU_MAX) n = DISC_MENU_MAX;
    unsigned cur = g_disk_cb->get_image_index();
    if (cur >= n) cur = 0;
    g_disc_menu_n = (int)n;
    g_disc_menu_cur = (int)cur;
    for (unsigned i = 0; i < n; i++) disc_label(i, g_disc_menu_labels[i], sizeof(g_disc_menu_labels[i]));
    g_disc_menu_sel = (int)((cur + 1) % n);   /* 默认下一张；↑↓/L1R1 可选任意盘 */
    g_disc_menu_open = 1;
    g_disc_m_up = g_disc_m_down = g_disc_m_l1 = g_disc_m_r1 = g_disc_m_a = g_disc_m_b = 0;
    memset(g_joy, 0, sizeof(g_joy));
    g_disc_test_at = SDL_GetTicks();
    if (g_adev) SDL_PauseAudioDevice(g_adev, 1);
    disc_menu_send();
    fprintf(stderr, "z4run: [disc] menu open cur=%u sel=%d n=%u\n", cur, g_disc_menu_sel, n);
    return 1;
}

static void disc_menu_close(int resume)
{
    if (!g_disc_menu_open) return;
    g_disc_menu_open = 0;
    osd_send("discmenu close");
    memset(g_joy, 0, sizeof(g_joy));
    if (resume && g_adev && g_audio_started) SDL_PauseAudioDevice(g_adev, 0);
    fprintf(stderr, "z4run: [disc] menu closed\n");
}

static void disc_menu_confirm(void)
{
    int target = g_disc_menu_sel, cur = g_disc_menu_cur;
    disc_menu_close(1);
    if (target != cur) disc_swap_to((unsigned)target);
    else fprintf(stderr, "z4run: [disc] menu confirm current disc %d (no swap)\n", cur);
}

static int disc_menu_key(int code, int down)
{
    if (!g_disc_menu_open) return 0;
    if (code == 103 || code == 544) {          /* D-pad 上 */
        if (down && !g_disc_m_up) { g_disc_menu_sel = (g_disc_menu_sel + g_disc_menu_n - 1) % g_disc_menu_n; disc_menu_send(); }
        g_disc_m_up = down;
    } else if (code == 108 || code == 545) {   /* D-pad 下 */
        if (down && !g_disc_m_down) { g_disc_menu_sel = (g_disc_menu_sel + 1) % g_disc_menu_n; disc_menu_send(); }
        g_disc_m_down = down;
    } else if (code == 310) {                  /* L1 */
        if (down && !g_disc_m_l1) { g_disc_menu_sel = (g_disc_menu_sel + g_disc_menu_n - 1) % g_disc_menu_n; disc_menu_send(); }
        g_disc_m_l1 = down;
    } else if (code == 311) {                  /* R1 */
        if (down && !g_disc_m_r1) { g_disc_menu_sel = (g_disc_menu_sel + 1) % g_disc_menu_n; disc_menu_send(); }
        g_disc_m_r1 = down;
    } else if (code == 305) {                  /* 物理 A：确认 */
        if (down && !g_disc_m_a) disc_menu_confirm();
        g_disc_m_a = down;
    } else if (code == 304) {                  /* 物理 B：取消 */
        if (down && !g_disc_m_b) disc_menu_close(1);
        g_disc_m_b = down;
    }
    return 1;   /* 菜单打开期间吞掉所有按键，不传给核心 */
}

/* 多碟启动提示（2026-12-30 用户要求）：进入多碟游戏后约 0.5s 用全局 OSD 弹一次
 * “SELECT+R1 打开换盘列表”提示（约 4s 自动消失），让用户知道怎么换盘。
 * 单碟/无 Disk Control/OSD 不可用（kmsdrm 等）不弹；Z4RUN_NO_DISC_HINT=1 可关掉。 */
static void disc_hint_tick(void)
{
    static unsigned long next_try = 30;
    if (g_disc_hint_shown || !disc_can_swap() || g_run_frames < 30) return;
    if (env_str("Z4RUN_NO_DISC_HINT")) { g_disc_hint_shown = 1; return; }
    if (g_run_frames < next_try) return;
    if (osd_send("hint disc") == 0) {
        g_disc_hint_shown = 1;
        fprintf(stderr, "z4run: [disc] multi-disc hint shown at frame %lu (SELECT+R1 open disc menu)\n",
                g_run_frames);
    } else if (g_run_frames >= 300) {
        g_disc_hint_shown = 1;
        fprintf(stderr, "z4run: [disc] multi-disc hint skipped: OSD unavailable\n");
    } else {
        next_try = g_run_frames + 30;   /* OSD 还没就绪：隔 0.5s 再试 */
    }
}

/* SELECT+L1/R1 热键处理（input_poll 与 Z4RUN_TEST_HOTKEY 自测共用同一函数）。
 * 返回 1=已消费（换盘）；0=不消费（input_poll 会把 L/R 当普通按键传核心）。
 * 绝不使用 g_joy[14/15]（libretro id14/15 = L3/R3）。 */
static int disc_hotkey_l1r1(int code, int down)
{
    int is_next = (code == 311);
    int *hold = is_next ? &g_disc_r1_hold : &g_disc_l1_hold;
    if (down && g_joy[RETRO_DEVICE_ID_JOYPAD_SELECT] && disc_can_swap()) {
        if (!*hold) {
            *hold = 1;
            /* v2：SELECT+R1/L1 打开换盘列表（不再直接切）；OSD 不可用时回退旧的直接下一张/上一张 */
            if (!disc_menu_open()) disc_swap(is_next ? 1 : -1);
        }
        return 1;
    }
    *hold = 0;
    return 0;
}

static void input_poll(void)
{
    if (g_pad < 0) return;
    struct input_event ev[32];
    ssize_t n;
    while ((n = read(g_pad, ev, sizeof(ev))) > 0) {
        int cnt = (int)(n / sizeof(ev[0]));
        for (int i = 0; i < cnt; i++) {
            if (ev[i].type == EV_ABS) {
                int code = ev[i].code, raw = ev[i].value;
                int ax = -1, ay = -1;
                switch (code) {
                case 0: ax = 0; ay = 0; break;   /* ABS_X  → 左摇杆 X */
                case 1: ax = 0; ay = 1; break;   /* ABS_Y  → 左摇杆 Y */
                case 3: ax = 1; ay = 0; break;   /* ABS_RX → 右摇杆 X */
                case 4: ax = 1; ay = 1; break;   /* ABS_RY → 右摇杆 Y */
                default: break;
                }
                if (ax >= 0) {
                    int half = (g_ax_max - g_ax_min) / 2;
                    if (half <= 0) half = 32768;
                    long v = ((long)(raw - g_ax_ctr) * 32767L) / half;
                    if (v > 32767) v = 32767;
                    if (v < -32768) v = -32768;
                    g_axis[ax][ay] = (int16_t)v;
                    if (env_str("Z4RUN_TRACE"))
                        fprintf(stderr, "z4run: [abs] code=%d raw=%d -> axis[%d][%d]=%d\n",
                                code, raw, ax, ay, (int)g_axis[ax][ay]);
                }
                continue;
            }
            if (ev[i].type != EV_KEY) continue;
            int code = ev[i].code, down = ev[i].value != 0;
            if (env_str("Z4RUN_TRACE_KEYS"))
                fprintf(stderr, "z4run: [key] code=%d value=%d\n", code, ev[i].value);
            if (g_disc_menu_open) { disc_menu_key(code, down); continue; }
            int id = -1;
            switch (code) {
            case 304: id = RETRO_DEVICE_ID_JOYPAD_B; break;   /* 物理 B */
            case 305: id = RETRO_DEVICE_ID_JOYPAD_A; break;   /* 物理 A */
            case 307: id = RETRO_DEVICE_ID_JOYPAD_Y; break;
            case 308: id = RETRO_DEVICE_ID_JOYPAD_X; break;
            case 310:   /* L1：SELECT+L1 上一张盘 */
            case 311:   /* R1：SELECT+R1 下一张盘 */
                if (disc_hotkey_l1r1(code, down)) continue;   /* 仅可换盘时吞掉 L/R；不写 g_joy[14/15] */
                id = (code == 311) ? RETRO_DEVICE_ID_JOYPAD_R : RETRO_DEVICE_ID_JOYPAD_L;
                break;
            /* 历史已知：L2/R2 热键用 g_joy[12/13]（libretro id12/13 = L2/R2）作防连发；
             * 保持旧行为不动（不扩大），新换盘热键已改用独立 hold 状态。 */
            case 312:   /* L2：SELECT+L2 即时存档 */
            case 313:   /* R2：SELECT+R2 即时读档 */
                if (down && g_state_hotkey && g_joy[RETRO_DEVICE_ID_JOYPAD_SELECT]) {
                    int slot = (code == 312) ? 12 : 13;   /* L2/R2 状态位（防连发） */
                    if (!g_joy[slot]) {
                        g_joy[slot] = 1;
                        if (code == 312) save_state(); else load_state();
                    }
                } else if (!down) {
                    g_joy[code == 312 ? 12 : 13] = 0;
                }
                continue;
            case 314: id = RETRO_DEVICE_ID_JOYPAD_SELECT; break;
            case 315: id = RETRO_DEVICE_ID_JOYPAD_START; break;
            case 103: case 544: id = RETRO_DEVICE_ID_JOYPAD_UP; break;
            case 108: case 545: id = RETRO_DEVICE_ID_JOYPAD_DOWN; break;
            case 105: case 546: id = RETRO_DEVICE_ID_JOYPAD_LEFT; break;
            case 106: case 547: id = RETRO_DEVICE_ID_JOYPAD_RIGHT; break;
            default: break;
            }
            if (id >= 0) g_joy[id] = down ? 1 : 0;
            if (g_joy[RETRO_DEVICE_ID_JOYPAD_START] && g_joy[RETRO_DEVICE_ID_JOYPAD_SELECT])
                g_combo_since = 1;
            else
                g_combo_since = 0;
        }

    }
}
static int16_t input_state(unsigned port, unsigned device, unsigned index, unsigned id)
{
    if (g_swap_ab) {
        if (id == RETRO_DEVICE_ID_JOYPAD_A) id = RETRO_DEVICE_ID_JOYPAD_B;
        else if (id == RETRO_DEVICE_ID_JOYPAD_B) id = RETRO_DEVICE_ID_JOYPAD_A;
    }
    if (g_swap_xy) {
        if (id == RETRO_DEVICE_ID_JOYPAD_X) id = RETRO_DEVICE_ID_JOYPAD_Y;
        else if (id == RETRO_DEVICE_ID_JOYPAD_Y) id = RETRO_DEVICE_ID_JOYPAD_X;
    }
    if (env_str("Z4RUN_TRACE_INPUT")) {
        static char seen[48][64]; static int ns;
        char tag[64];
        snprintf(tag, sizeof(tag), "port%u dev%u idx%u id%u", port, device, index, id);
        int dup = 0;
        for (int i2 = 0; i2 < ns; i2++) if (!strcmp(seen[i2], tag)) { dup = 1; break; }
        if (!dup && ns < 48) { snprintf(seen[ns], sizeof(seen[ns]), "%s", tag); ns++;
            fprintf(stderr, "z4run: [in] %s\n", tag); }
    }
    if (port != 0) return 0;
    if (device == RETRO_DEVICE_JOYPAD) {
        /* 左摇杆映射成十字键：按方向阈值判定 */
        if (g_stick_pad) {
            const int th = 600;
            int ax = g_axis[0][0], ay = g_axis[0][1];
            switch (id) {
            case RETRO_DEVICE_ID_JOYPAD_LEFT:  if (ax < -th) return 1; break;
            case RETRO_DEVICE_ID_JOYPAD_RIGHT: if (ax >  th) return 1; break;
            case RETRO_DEVICE_ID_JOYPAD_UP:    if (ay < -th) return 1; break;
            case RETRO_DEVICE_ID_JOYPAD_DOWN:  if (ay >  th) return 1; break;
            default: break;
            }
        }
        if (id < 16) return g_joy[id];
        return 0;
    }
    if (device == RETRO_DEVICE_ANALOG) {
        int idx = (index == RETRO_DEVICE_INDEX_ANALOG_RIGHT) ? 1 : 0;
        if (g_stick_pad && idx == 0) return 0;   /* 已映射为十字键，不再给模拟值 */
        if (id == RETRO_DEVICE_ID_ANALOG_X) return g_axis[idx][0];
        if (id == RETRO_DEVICE_ID_ANALOG_Y) return g_axis[idx][1];
        return 0;
    }
    return 0;
}

/* ---------------- 存档 ---------------- */
static void save_sram(void)
{
    if (!p_get_memory_data || !p_get_memory_size) return;
    void *d = p_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t sz = p_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    if (!d || !sz || !g_save_path[0]) return;
    FILE *f = fopen(g_save_path, "wb");
    if (!f) return;
    fwrite(d, 1, sz, f);
    fclose(f);
    fprintf(stderr, "z4run: SRAM 已保存 %s (%u 字节)\n", g_save_path, (unsigned)sz);
}
static void load_sram(void)
{
    if (!p_get_memory_data || !p_get_memory_size || !g_save_path[0]) return;
    void *d = p_get_memory_data(RETRO_MEMORY_SAVE_RAM);
    size_t sz = p_get_memory_size(RETRO_MEMORY_SAVE_RAM);
    FILE *f = fopen(g_save_path, "rb");
    if (!f || !d || !sz) return;
    size_t got = fread(d, 1, sz, f);
    fclose(f);
    fprintf(stderr, "z4run: SRAM 已加载 %s (%u/%u 字节)\n", g_save_path, (unsigned)got, (unsigned)sz);
}

/* 即时存档 / 读档（libretro serialize），单槽：<stem>.state */
static void state_feedback(Uint32 rgb, const char *toast)
{
    (void)rgb;              /* 不再整屏闪光，用顶部标签提示 */
    if (!toast) return;
    /* 统一 OSD：把即时存档/读档反馈交给全局 z4os-osd（文案/样式统一）；失败回退原 PNG toast */
    if (g_osd_daemon) {
        char cmd[80];
        snprintf(cmd, sizeof(cmd), "toast %s", toast);
        if (osd_send(cmd) == 0) return;
    }
    toast_show(toast, 1500);
}

static void save_state(void)
{
    if (!p_serialize_size || !p_serialize || !g_state_path[0]) {
        fprintf(stderr, "z4run: 即时存档不可用（核心未实现 serialize）\n");
        state_feedback(0xff0000, "save_fail");
        return;
    }
    size_t sz = p_serialize_size();
    if (sz == 0 || sz > (64u << 20)) { state_feedback(0xff0000, "save_fail"); return; }
    void *buf = malloc(sz);
    if (!buf) { state_feedback(0xff0000, "save_fail"); return; }
    if (!p_serialize(buf, sz)) { free(buf); state_feedback(0xff0000, "save_fail"); return; }
    FILE *f = fopen(g_state_path, "wb");
    if (!f) { free(buf); state_feedback(0xff0000, "save_fail"); return; }
    fwrite(buf, 1, sz, f);
    fclose(f);
    free(buf);
    state_feedback(0x00ff00, "save_ok");
    fprintf(stderr, "z4run: 即时存档 -> %s (%u 字节)\n", g_state_path, (unsigned)sz);
}

static void load_state(void)
{
    if (!p_unserialize || !g_state_path[0]) { state_feedback(0xff0000, "save_fail"); return; }
    FILE *f = fopen(g_state_path, "rb");
    if (!f) {
        fprintf(stderr, "z4run: 没有即时存档 %s\n", g_state_path);
        state_feedback(0xff0000, "no_state");
        return;
    }
    fseek(f, 0, SEEK_END);
    long sz = ftell(f);
    fseek(f, 0, SEEK_SET);
    if (sz <= 0 || sz > (64L << 20)) { fclose(f); state_feedback(0xff0000, "load_fail"); return; }
    void *buf = malloc((size_t)sz);
    if (!buf) { fclose(f); state_feedback(0xff0000, "load_fail"); return; }
    size_t got = fread(buf, 1, (size_t)sz, f);
    fclose(f);
    int ok = (got == (size_t)sz) ? p_unserialize(buf, (size_t)sz) : 0;
    free(buf);
    state_feedback(ok ? 0x00a0ff : 0xff0000, ok ? "load_ok" : "load_fail");
    fprintf(stderr, "z4run: 即时读档 <- %s (%s)\n", g_state_path, ok ? "成功" : "失败");
}

int main(int argc, char **argv)
{
    setvbuf(stderr, NULL, _IONBF, 0);   /* 无缓冲：崩溃/被 kill 也不丢日志 */
    g_osd_daemon = osd_ensure_daemon();   /* v0.3.6 统一 OSD：sway 下确保全局守护 */
    {
        const char *ev = env_str("Z4RUN_VOLUME");
        if (ev && ev[0]) {
            int pv = atoi(ev);
            if (pv >= 10 && pv <= 100) g_vol_pct = pv;
        }
        const char *e1 = env_str("Z4RUN_SYS_DIR");
        const char *e2 = env_str("Z4RUN_SAVE_DIR");
        if (e1 && e1[0]) snprintf(g_sys_dir, sizeof(g_sys_dir), "%s", e1);
        if (e2 && e2[0]) { snprintf(g_save_dir, sizeof(g_save_dir), "%s", e2); g_save_dir_set = 1; }
    }
    /* 参数：可选的 --scale/--filter/--overlay/--overlay-alpha，其余按位置解析
     *   z4run [--scale fit|integer|stretch] [--filter linear|nearest]
     *         [--overlay none|scanline|lcd|crt] [--overlay-alpha 0..255]
     *         <core.so> <rom> [save_stem] */
    const char *core_path = NULL;
    const char *save_stem = NULL;
    {
        const char *pos[3];
        int np = 0;
        for (int i = 1; i < argc; i++) {
            const char *a = argv[i];
            if (!strcmp(a, "--scale") && i + 1 < argc) {
                const char *v = argv[++i];
                if (!strcmp(v, "integer")) g_opt_scale = 1;
                else if (!strcmp(v, "stretch")) g_opt_scale = 2;   /* 拉伸（UI 不再暴露） */
                else if (atoi(v) > 0) g_opt_scale = 1;             /* 旧 JSON 数字 → 整数缩放 */
                else g_opt_scale = 0;                              /* fit/full：等比全屏 */
                g_cli_mask |= 1;
                continue;
            }
            if (!strcmp(a, "--filter") && i + 1 < argc) {
                g_opt_filter = !strcmp(argv[++i], "nearest");
                g_cli_mask |= 2;
                continue;
            }
            if (!strcmp(a, "--overlay") && i + 1 < argc) {
                const char *v = argv[++i];
                if (!strncmp(v, "scanline", 8)) g_opt_overlay = 1;
                else if (!strncmp(v, "lcd", 3)) g_opt_overlay = 2;
                else if (!strncmp(v, "crt", 3)) g_opt_overlay = 3;
                else g_opt_overlay = 0;
                g_cli_mask |= 4;
                continue;
            }
            if (!strcmp(a, "--overlay-alpha") && i + 1 < argc) {
                int av = atoi(argv[++i]);
                if (av >= 0 && av <= 255) g_ov_alpha = av;
                g_cli_mask |= 8;
                continue;
            }
            if (np < 3) pos[np++] = a;
        }
        if (np < 2) {
            fprintf(stderr, "usage: z4run [--scale fit|integer|stretch] [--filter linear|nearest] "
                            "[--overlay none|scanline|lcd|crt] [--overlay-alpha 0..255] <core.so> <rom> [save_stem]\n");
            return 2;
        }
        core_path = pos[0];
        g_rom_path = pos[1];
        save_stem = (np >= 3 && pos[2][0]) ? pos[2] : NULL;
    }

    {
        int cv = read_settings_volume();
        if (cv >= 0 && cv <= 100) g_vol_state = cv;
    }
    /* 默认【不装】信号处理器！
     * 有些核心（mkxp-z 的 WASM 沙箱）用 SIGILL/SIGBUS/SIGUSR2 + siglongjmp 实现陷阱/异常，
     * 前端抢装处理器会把它的机制劫持 → 陷阱一触发就被我们杀掉（实测 SIGBUS code=SI_TKILL）。
     * 仅在调试时用 Z4RUN_DEBUG_SIGNALS=1 开启。 */
    if (!env_str("Z4RUN_NO_SIGHANDLER")) {
        install_sigaltstack();
        struct sigaction sa;
        static const int sigs[] = { SIGSEGV, SIGABRT, SIGBUS, SIGILL };
        for (unsigned i = 0; i < sizeof(sigs) / sizeof(sigs[0]); i++) {
            memset(&sa, 0, sizeof(sa));
            sigaction(sigs[i], NULL, &sa);            /* 先看内核里现有处理器 */
            g_old_sig[g_nold] = sigs[i];
            g_old_sa[g_nold++] = sa;
            memset(&sa, 0, sizeof(sa));
            sa.sa_sigaction = signal_backtrace;
            sa.sa_flags = SA_ONSTACK | SA_SIGINFO;
            sigaction(sigs[i], &sa, NULL);
        }
    }
    /* mkxp-z 的 WASM 沙箱 Ruby 递归很深，8MB 默认栈会溢出（表现为无输出直接死）。
     * 主线程栈在 exec 时确定，所以抬高 RLIMIT_STACK 后 re-exec 自己一次。 */
    {
        struct rlimit rl;
        if (getrlimit(RLIMIT_STACK, &rl) == 0) {
            rlim_t want = (rlim_t)64 << 20;
            if (rl.rlim_max != RLIM_INFINITY && want > rl.rlim_max) want = rl.rlim_max;
            if (rl.rlim_cur == RLIM_INFINITY || rl.rlim_cur < want) {
                rl.rlim_cur = want;
                if (setrlimit(RLIMIT_STACK, &rl) == 0)
                    execv("/proc/self/exe", argv);
            }
        }
    }

    signal(SIGTERM, on_sig);
    signal(SIGINT, on_sig);

    g_core = dlopen(core_path, RTLD_LAZY | RTLD_LOCAL);
    if (!g_core) { fprintf(stderr, "z4run: dlopen 失败: %s\n", dlerror()); return 3; }

    p_api_version = sym("retro_api_version");
    if (p_api_version) {
        unsigned av = p_api_version();
        if (av != RETRO_API_VERSION)
            fprintf(stderr, "z4run: 警告：核心 retro_api_version=%u，宿主期望 %d（ABI 可能不兼容）\n",
                    av, RETRO_API_VERSION);
        else
            fprintf(stderr, "z4run: core API version=%u (OK)\n", av);
    }
    p_set_environment = sym("retro_set_environment");
    p_set_video_refresh = sym("retro_set_video_refresh");
    p_set_audio_sample = sym("retro_set_audio_sample");
    p_set_audio_sample_batch = sym("retro_set_audio_sample_batch");
    p_set_input_poll = sym("retro_set_input_poll");
    p_set_input_state = sym("retro_set_input_state");
    p_set_controller_port_device = sym("retro_set_controller_port_device");
    p_init = sym("retro_init");
    p_deinit = sym("retro_deinit");
    p_load_game = sym("retro_load_game");
    p_unload_game = sym("retro_unload_game");
    p_run = sym("retro_run");
    p_get_av_info = sym("retro_get_system_av_info");
    p_get_memory_data = sym("retro_get_memory_data");
    p_get_memory_size = sym("retro_get_memory_size");
    p_serialize_size = sym("retro_serialize_size");
    p_serialize = sym("retro_serialize");
    p_unserialize = sym("retro_unserialize");
    if (!p_init || !p_load_game || !p_run || !p_get_av_info || !p_set_environment ||
        !p_set_video_refresh || !p_set_audio_sample_batch || !p_set_input_poll ||
        !p_set_input_state || !p_set_audio_sample) {
        fprintf(stderr, "z4run: 核心符号不全\n");
        return 3;
    }

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_AUDIO) != 0) {
        fprintf(stderr, "z4run: SDL_Init: %s\n", SDL_GetError());
        return 4;
    }
    g_win = SDL_CreateWindow("z4run", 0, 0, 1024, 768,
                                SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN | SDL_WINDOW_OPENGL);
    if (!g_win) { fprintf(stderr, "z4run: window: %s\n", SDL_GetError()); return 4; }
    g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_ACCELERATED | SDL_RENDERER_PRESENTVSYNC);
    if (!g_ren) g_ren = SDL_CreateRenderer(g_win, -1, SDL_RENDERER_SOFTWARE);
    if (!g_ren) { fprintf(stderr, "z4run: renderer: %s\n", SDL_GetError()); return 4; }

    p_set_environment(env_cb);
    p_init();

    struct retro_game_info info;
    memset(&info, 0, sizeof(info));
    info.path = g_rom_path;
    /* 部分核心（gambatte/mgba 等）要求 data/size 而非仅 path。
     * ≤256MB 整体读入内存（melonDS 这类核心只认 data）；更大的镜像只给 path。 */
    {
        FILE *rf = fopen(g_rom_path, "rb");
        if (rf) {
            long sz = 0;
            if (fseek(rf, 0, SEEK_END) == 0) sz = ftell(rf);
            if (!env_str("Z4RUN_NO_DATA") && sz > 0 && sz <= (256L << 20)) {
                void *buf = malloc((size_t)sz);
                if (buf && fseek(rf, 0, SEEK_SET) == 0 && fread(buf, 1, (size_t)sz, rf) == (size_t)sz) {
                    info.data = buf;
                    info.size = (size_t)sz;
                    g_rom_buf = buf;
                } else {
                    free(buf);
                }
            }
            fclose(rf);
        }
    }
    if (!p_load_game(&info)) {
        fprintf(stderr, "z4run: retro_load_game 失败: %s\n", g_rom_path);
        return 5;
    }

    struct retro_system_av_info av;
    memset(&av, 0, sizeof(av));
    p_get_av_info(&av);
    /* 显示宽高比：PS1 等核心输出 384x224 这类非方形像素画面，
     * 必须用 geometry.aspect_ratio（4:3），否则铺满会变形。 */
    g_aspect = av.geometry.aspect_ratio;
    if (!(g_aspect > 0.01f))
        g_aspect = (av.geometry.base_height > 0)
                 ? (float)av.geometry.base_width / (float)av.geometry.base_height : 0.0f;
    fprintf(stderr, "z4run: %ux%u @%.3ffps  audio %.0fHz  aspect=%.4f\n",
            av.geometry.base_width, av.geometry.base_height, av.timing.fps, av.timing.sample_rate, g_aspect);

    /* 音频 */
    SDL_AudioSpec want;
    memset(&want, 0, sizeof(want));
    want.freq = (int)(av.timing.sample_rate > 0 ? av.timing.sample_rate : 48000);
    want.format = AUDIO_S16SYS;
    want.channels = 2;
    want.samples = 1024;
    {   /* SDL 音频缓冲：PipeWire 之后从 4096 降到 2048（约 46ms@44.1k）。
         * 原来 4096 是为 ALSA 直写吸收抖动；现在 PipeWire 有自己的缓冲+重采样，
         * 保留过大缓冲只会增加延迟。仍可用 Z4RUN_AUDIO_SAMPLES 覆盖。 */
        const char *as = env_str("Z4RUN_AUDIO_SAMPLES");
        if (as && as[0]) { int v = atoi(as); if (v >= 256 && v <= 8192) want.samples = (Uint16)v; }
        else want.samples = 2048;
    }
    want.callback = audio_cb;
    g_adev = SDL_OpenAudioDevice(NULL, 0, &want, &g_aspec, SDL_AUDIO_ALLOW_FREQUENCY_CHANGE);
    if (g_adev) {
        {   /* 预填水位：默认 40ms（原 100ms）。Z4RUN_AUDIO_FILL_MS 可覆盖。 */
            int ms = 40;
            const char *fm = env_str("Z4RUN_AUDIO_FILL_MS");
            if (fm && fm[0]) { int v = atoi(fm); if (v >= 10 && v <= 500) ms = v; }
            g_fill_target = (long)((g_aspec.freq / 1000) * ms) * 2;
            fprintf(stderr, "z4run: 音频预填 %dms\n", ms);
        }
        SDL_PauseAudioDevice(g_adev, 1);   /* 先暂停，等预填 */
        fprintf(stderr, "z4run: 音频设备: 请求 %d Hz -> 实际 %d Hz, %d 声道, %d 样本\n",
                want.freq, g_aspec.freq, g_aspec.channels, g_aspec.samples);
    }
    else fprintf(stderr, "z4run: 音频打开失败: %s\n", SDL_GetError());

    /* 存档路径：/media/roms/SAVES/<system>/<rom>.srm */
    {
        char sys[64] = "other";
        const char *p = strrchr(g_rom_path, '/');
        if (p) {
            const char *pp = p - 1;
            while (pp > g_rom_path && *pp != '/') pp--;
            if (*pp == '/') {
                size_t n = (size_t)(p - pp - 1);
                if (n > 0 && n < sizeof(sys)) { memcpy(sys, pp + 1, n); sys[n] = 0; }
            }
        }
        char stem[256];
        if (save_stem) {
            snprintf(stem, sizeof(stem), "%s", save_stem);
        } else {
            const char *base = p ? p + 1 : g_rom_path;
            snprintf(stem, sizeof(stem), "%s", base);
            char *dot = strrchr(stem, '.');
            if (dot) *dot = 0;
        }
        if (!g_save_dir_set)
            snprintf(g_save_dir, sizeof(g_save_dir), "/media/roms/SAVES/%s", sys);
        join_path(g_save_path, sizeof(g_save_path), g_save_dir, stem, ".srm");
        join_path(g_state_path, sizeof(g_state_path), g_save_dir, stem, ".state");
        mkdir("/media/roms/SAVES", 0755);
        mkdir(g_save_dir, 0755);
    }
    load_sram();

    /* 把 FBO 尺寸对齐到核心真实分辨率（之前按窗口尺寸建的，会导致画面只占一角） */
    /* 恢复原逻辑：FBO 直接缩到核心的实际画面尺寸（mkxp 等核心就按这个尺寸渲染） */
    if (g_hw_mode && av.geometry.base_width > 0 && av.geometry.base_height > 0)
        hw_resize((int)av.geometry.base_width, (int)av.geometry.base_height);
    if (g_hw_mode) {
        g_disp_w = g_hw_w;
        g_disp_h = g_hw_h;
        fprintf(stderr, "z4run: 画面区域 %dx%d（blorigin=%d）\n", g_disp_w, g_disp_h, g_hw_blorigin);
    }

    /* 硬件渲染上下文已就绪，且核心的 SET_HW_RENDER 早已返回 → 现在才调 context_reset */
    if (g_hw_mode && g_hw_cb && g_hw_cb->context_reset && !g_ctxreset_done && !env_str("Z4RUN_SKIP_CTXRESET")) {
        /* 重新激活上下文并把核心的 FBO 绑回去：load_game 期间状态可能被改动 */
        if (g_gl) SDL_GL_MakeCurrent(g_win, g_gl);
        glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
        glViewport(0, 0, g_hw_w, g_hw_h);
        fprintf(stderr, "z4run: 调用核心 context_reset（load_game 之后）... cb=%p ctx_reset=%p ctx_destroy=%p sizeof=%zu\n",
                (void *)g_hw_cb, (void *)g_hw_cb->context_reset,
                (void *)g_hw_cb->context_destroy, sizeof(*g_hw_cb));
        g_hw_cb->context_reset();
        fprintf(stderr, "z4run: context_reset 返回\n");
    }

    {
        char padpath[128] = "";
        if (platform_input_path("gamepad", padpath, sizeof padpath) != 0 || !padpath[0])
            snprintf(padpath, sizeof padpath, "/dev/input/event3");
        g_pad = open(padpath, O_RDONLY | O_NONBLOCK);
        if (g_pad < 0) fprintf(stderr, "z4run: 打不开手柄 %s，用键盘调试\n", padpath);
        else fprintf(stderr, "z4run: 手柄 %s\n", padpath);
    }
    if (g_pad >= 0) {
        struct input_absinfo ai;
        if (ioctl(g_pad, EVIOCGABS(ABS_X), &ai) == 0) {
            g_ax_min = ai.minimum; g_ax_max = ai.maximum;
            g_ax_ctr = (ai.minimum + ai.maximum) / 2;
            fprintf(stderr, "z4run: 摇杆范围 %d..%d（中点 %d）\n", g_ax_min, g_ax_max, g_ax_ctr);
        }
    }

    p_set_video_refresh(video_refresh);
    p_set_audio_sample(audio_sample);
    p_set_audio_sample_batch(audio_batch);
    p_set_input_poll(input_poll);
    p_set_input_state(input_state);
    /* 必须告诉核心每个口插了什么设备，否则核心不会去查询输入。
     * flycast 尤其依赖这个来初始化 Maple 总线（不调用 → 手柄无响应、提示未连接记忆卡）。 */
    if (p_set_controller_port_device) {
        p_set_controller_port_device(0, RETRO_DEVICE_JOYPAD);
        for (unsigned pt = 1; pt < 4; pt++)
            p_set_controller_port_device(pt, 0 /* RETRO_DEVICE_NONE */);
        fprintf(stderr, "z4run: 已注册手柄（port0=JOYPAD，port1-3=NONE）\n");
    }

    /* 帧节拍：核心不会自己限速，宿主必须按 av.timing.fps 控制节奏，
     * 否则快核心会以数倍速运行（实测 Naedoko 跑到 103fps，游戏快进）。 */
    double target_fps = av.timing.fps > 1.0 ? av.timing.fps : 60.0;
    if (env_str("Z4RUN_FPS")) {
        double f = atof(env_str("Z4RUN_FPS"));
        if (f > 1.0) target_fps = f;
    }
    double frame_us = 1e6 / target_fps;
    int pacing = env_str("Z4RUN_NO_PACING") ? 0 : 1;
    /* 显示选项 */
    {
        const char *v = env_str("Z4RUN_SCALE");
        if (v && v[0] && !(g_cli_mask & 1)) {
            if (!strcmp(v, "integer")) g_opt_scale = 1;
            else if (!strcmp(v, "stretch")) g_opt_scale = 2;
            else g_opt_scale = 0;                    /* fit/full：等比全屏 */
        }
        v = env_str("Z4RUN_FILTER");
        if (v && v[0] && !(g_cli_mask & 2)) g_opt_filter = !strcmp(v, "nearest") ? 1 : 0;
        v = env_str("Z4RUN_OVERLAY");
        if (v && v[0] && !(g_cli_mask & 4)) {
            if (!strncmp(v, "scanline", 8)) g_opt_overlay = 1;
            else if (!strncmp(v, "lcd", 3)) g_opt_overlay = 2;
            else if (!strncmp(v, "crt", 3)) g_opt_overlay = 3;
            else g_opt_overlay = 0;
        }
        v = env_str("Z4RUN_OVERLAY_ALPHA");
        if (v && v[0] && !(g_cli_mask & 8)) { int av = atoi(v); if (av >= 0 && av <= 255) g_ov_alpha = av; }
        v = env_str("Z4RUN_STICK_AS_DPAD");
        if (v && v[0]) g_stick_pad = atoi(v) ? 1 : 0;
        v = env_str("Z4RUN_SWAP_AB");
        if (v && v[0]) g_swap_ab = atoi(v) ? 1 : 0;
        v = env_str("Z4RUN_SWAP_XY");
        if (v && v[0]) g_swap_xy = atoi(v) ? 1 : 0;
        v = env_str("Z4RUN_STATE_HOTKEY");
        if (v && v[0]) g_state_hotkey = atoi(v) ? 1 : 0;
        if (g_swap_ab || g_swap_xy || g_stick_pad)
            fprintf(stderr, "z4run: input swap_ab=%d swap_xy=%d stick_as_dpad=%d\n",
                    g_swap_ab, g_swap_xy, g_stick_pad);
        v = env_str("Z4RUN_SRAM_AUTOSAVE");
        if (v && v[0]) { int n = atoi(v); if (n >= 0 && n <= 3600) g_sram_autosave = n; }
        if (g_opt_scale || g_opt_filter || g_opt_overlay)
            fprintf(stderr, "z4run: display scale=%d filter=%d overlay=%d alpha=%d\n",
                    g_opt_scale, g_opt_filter, g_opt_overlay, g_ov_alpha);
    }
    if (env_str("Z4RUN_AUTO_DISP")) g_auto_disp = 1;
    double next_t = now_us();
    fprintf(stderr, "z4run: 开始运行 %s（节拍 %.2f fps%s）\n", g_rom_path, target_fps,
            pacing ? "" : "，已关闭");
    Uint32 t0 = SDL_GetTicks();
    while (g_running && !g_force_quit) {
        /* 硬件渲染核心期望"自己的 FBO 在帧开始时是绑定的"（RetroArch 每帧都重绑）。
         * hw_present 结束时我们切回了 0，所以这里必须绑回去，否则核心会画到默认帧缓冲。 */
        if (g_hw_mode && g_gl) {
            SDL_GL_MakeCurrent(g_win, g_gl);
            glBindFramebuffer(GL_FRAMEBUFFER, g_hw_fbo);
            glViewport(0, 0, g_hw_w, g_hw_h);
            /* 清屏：不少核心（swanstation 等）只清自己当前的绘制区域，
             * 分辨率/视口变化时旧画面会残留在 FBO 其它区域 → 屏幕上出现
             * "多个画面重叠 + 频闪"。RetroArch 每帧都清，我们也清。 */
            /* 几何变化后强制清 2 帧：只清自己区域的核心会残留旧画面 */
            {
                static int last_w, last_h;
                if (g_hw_w != last_w || g_hw_h != last_h) {
                    last_w = g_hw_w; last_h = g_hw_h;
                    if (g_hw_w && g_hw_h) g_clear_frames = 2;
                }
            }
            if (env_str("Z4RUN_CLEAR_FBO") || g_clear_frames > 0) {
                glClearColor(0.f, 0.f, 0.f, 1.f);
                glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
                if (g_clear_frames > 0) g_clear_frames--;
            }
        }
        vol_poll();
        /* 换盘列表打开：暂停模拟（不跑核心、暂停音频），只轮询手柄输入；OSD 列表保持显示。 */
        if (g_disc_menu_open) {
            input_poll();
            const char *tm = env_str("Z4RUN_TEST_DISC_MENU");
            if (tm && strcmp(tm, "open") != 0) {   /* 调试：默认选中的下一张 → 确认/取消 */
                Uint32 dt = SDL_GetTicks() - g_disc_test_at;
                static int tstage;
                if (dt >= 700 && tstage == 0) {
                    int k = !strcmp(tm, "cancel") ? 304 : 305;
                    disc_menu_key(k, 1); disc_menu_key(k, 0); tstage = 1;
                }
            }
            SDL_Event me;
            while (SDL_PollEvent(&me)) { if (me.type == SDL_QUIT) g_running = 0; }
            SDL_Delay(16);
            continue;
        }
        if (env_str("Z4RUN_TEST_DISC_MENU")) {   /* 调试：到帧自动打开换盘列表（仅一次） */
            static long tf = -1;
            static int opened;
            if (tf < 0) {
                const char *e = env_str("Z4RUN_TEST_DISC_MENU_FRAME");
                tf = (e && e[0]) ? atol(e) : 300;
            }
            if (!opened && g_run_frames >= (unsigned long)tf && disc_can_swap()) {
                opened = 1;
                disc_menu_open();
            }
        }
        p_run();
        glcheck_after_core();
        g_run_frames++;
        disc_hint_tick();   /* 多碟启动提示：约 0.5s 后弹一次（换盘逻辑不变） */
        /* 调试：Z4RUN_VOL_TEST=1 在第 120 帧模拟音量+5，150 帧音量-5 */
        if (env_str("Z4RUN_VOL_TEST")) {
            if (g_run_frames == 120 || g_run_frames == 150) {
                g_vol_state += (g_run_frames == 120) ? 5 : -5;
                if (g_vol_state > 100) g_vol_state = 100;
                if (g_vol_state < 0) g_vol_state = 0;
                char vcmd[96];
                snprintf(vcmd, sizeof(vcmd), "z4os-volume set %d >/dev/null 2>&1 &", g_vol_state);
                if (system(vcmd) != 0) {}
                if (!(g_osd_daemon && osd_available())) vol_osd_show();
            }
        }
        /* 调试：Z4RUN_TEST_HOTKEY=1 在第 N 帧模拟 SELECT+R1、N+120 模拟 SELECT+L1（走 input_poll 同一处理函数），
         * 打印 consumed/pass_LR/g_joy14/g_joy15，用于回归“不注入 L3/R3、单盘不吞 L/R”。 */
        if (env_str("Z4RUN_TEST_HOTKEY")) {
            long f1 = 600;
            const char *e = env_str("Z4RUN_TEST_HOTKEY_FRAME");
            if (e && e[0]) f1 = atol(e);
            if (g_run_frames == f1 || g_run_frames == f1 + 120) {
                int code = (g_run_frames == f1) ? 311 : 310;
                g_joy[RETRO_DEVICE_ID_JOYPAD_SELECT] = 1;
                int consumed = disc_hotkey_l1r1(code, 1);
                fprintf(stderr, "z4run: [hotkey-test] SELECT+%s consumed=%d pass_LR=%d g_joy14=%d g_joy15=%d g_joyL=%d g_joyR=%d\n",
                        code == 311 ? "R1" : "L1", consumed, !consumed,
                        g_joy[14], g_joy[15], g_joy[RETRO_DEVICE_ID_JOYPAD_L], g_joy[RETRO_DEVICE_ID_JOYPAD_R]);
                disc_hotkey_l1r1(code, 0);
                g_joy[RETRO_DEVICE_ID_JOYPAD_SELECT] = 0;
            }
        }
        /* 调试：Z4RUN_TEST_DISC=1 在第 N 帧切下一张、N+120 切回（默认 N=600；用于真机验 m3u 换盘） */
        if (env_str("Z4RUN_TEST_DISC")) {
            long f1 = 600;
            const char *e = env_str("Z4RUN_TEST_DISC_FRAME");
            if (e && e[0]) f1 = atol(e);
            if (g_run_frames == f1) disc_swap(1);
            else if (g_run_frames == f1 + 120) disc_swap(-1);
        }
        /* 调试：Z4RUN_TEST_STATE=save 在第 N 帧存档、N+60 帧读档（默认 N=150） */
        if (env_str("Z4RUN_TEST_STATE")) {
            long f1 = 150;
            const char *e = env_str("Z4RUN_TEST_STATE_FRAME");
            if (e && e[0]) f1 = atol(e);
            if (g_run_frames == f1) save_state();
            else if (g_run_frames == f1 + 60) load_state();
        }
        /* SRAM 自动存档（Z4RUN_SRAM_AUTOSAVE=<秒>） */
        if (g_sram_autosave > 0) {
            Uint32 now = SDL_GetTicks();
            if (g_last_sram_save == 0) g_last_sram_save = now ? now : 1;
            else if (now - g_last_sram_save >= (Uint32)g_sram_autosave * 1000u) {
                save_sram();
                g_last_sram_save = now;
            }
        }
        if (g_adev && !g_audio_started) {
            int q = (atomic_load_explicit(&g_aw, memory_order_acquire) - atomic_load_explicit(&g_ar, memory_order_acquire) + ABUF_FRAMES) % ABUF_FRAMES;
            long need = g_fill_target > 0 ? g_fill_target : 8192;
            if (q >= need) { SDL_PauseAudioDevice(g_adev, 0); g_audio_started = 1; }
        }

        if (g_combo_since) {
            fprintf(stderr, "z4run: SELECT+START 退出\n");
            g_running = 0;
        }
        SDL_Event e;
        while (SDL_PollEvent(&e)) {
            if (e.type == SDL_QUIT) g_running = 0;
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_ESCAPE) g_running = 0;
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F1) disc_swap(1);    /* 调试/键盘：下一张盘 */
            if (e.type == SDL_KEYDOWN && e.key.keysym.sym == SDLK_F2) disc_swap(-1);   /* 上一张盘 */
        }
        if ((g_run_frames % 300) == 0 && g_run_frames) {
            Uint32 dt = SDL_GetTicks() - t0;
            if (dt) fprintf(stderr, "z4run: %u 帧 / %.1fs = %.1f fps  audio_underrun=%lu drop=%lu\n",
                             g_frames, dt / 1000.0, g_frames * 1000.0 / dt, atomic_load(&g_au_underrun), atomic_load(&g_au_drop));
        }

        /* 节拍：音频时钟优先（RA 也这么做）
         *  - 缓冲未满：不睡，让核心全速跑帧把音频补上（加载期自动加速，避免欠载）
         *  - 缓冲超过高水位：按 1ms 粒度等待，由声卡消耗
         *  - 核心连续 1 秒没有音频：判定为无音频核心，退回固定帧节拍
         */
        if (pacing) {
            /* 固定帧节拍（绝对时间）。历史上试过"音频时钟驱动"，实测在慢核心/欠载时
             * 会抖动，2026-12-12 移除该分支：固定节拍更可预测。
             *   - 睡到绝对 deadline（不累积相对睡眠误差）
             *   - 落后超过 2 帧才重置，避免连发补帧造成"跳一下" */
            next_t += frame_us;
            double now = now_us();
            if (next_t > now) sleep_until_us(next_t);
            else if (now - next_t > 2.0 * frame_us) next_t = now;
        }
    }

    save_sram();
    p_unload_game();
    p_deinit();
    if (g_adev) SDL_CloseAudioDevice(g_adev);
    SDL_DestroyRenderer(g_ren);
    SDL_DestroyWindow(g_win);
    SDL_Quit();
    dlclose(g_core);
    fprintf(stderr, "z4run: 退出（%u 帧）\n", g_frames);
    fprintf(stderr, "z4run: audio stats underrun=%lu drop=%lu\n", atomic_load(&g_au_underrun), atomic_load(&g_au_drop));
    return 0;
}

