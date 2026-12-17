/* z4run.h —— 跨文件共享状态与接口（拆分 z4run 用）
 * 全局变量定义仍在 z4run.c；其余 .c 通过本头文件的 extern 访问。
 */
#ifndef Z4RUN_H
#define Z4RUN_H

#include <stdint.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <dlfcn.h>
#include <SDL2/SDL.h>
#include <GLES2/gl2.h>
#include "z4run_min.h"
/* 数组维度等常量（定义处已在 z4run.c，这里保证头文件可见） */
#ifndef MAX_CORE_OPTS
#define MAX_CORE_OPTS 160
#endif
#ifndef ABUF_FRAMES
#define ABUF_FRAMES (48000 * 2)
#endif
#ifndef ENV_CACHE_MAX
#define ENV_CACHE_MAX 80
#endif


/* ---------------- 全局状态（定义在 z4run.c） ---------------- */
extern GLint g_hw_uvloc;
extern GLuint g_hw_fbo, g_hw_tex, g_hw_depth, g_hw_prog, g_hw_vbo;
extern GLuint g_ov_tex;
extern GLuint g_toast_gl;
extern GLuint g_vol_gl;
extern SDL_AudioDeviceID g_adev;
extern SDL_AudioSpec g_aspec;
extern SDL_GLContext g_gl;
extern SDL_Renderer *g_ren;
extern SDL_Texture *g_ov_sdl;
extern SDL_Texture *g_tex;
extern SDL_Texture *g_toast_sdl;
extern SDL_Texture *g_vol_sdl;
extern SDL_Window *g_win;
extern Uint32 g_combo_since;
extern Uint32 g_flash_color;
extern Uint32 g_flash_until;
extern Uint32 g_last_sram_save;
extern Uint32 g_toast_until;
extern Uint32 g_vol_until;
extern char g_opt_key[MAX_CORE_OPTS][96];
extern char g_opt_val[MAX_CORE_OPTS][160];
extern char g_save_dir[512];
extern char g_save_path[640];
extern char g_sigstack[64 * 1024];
extern char g_state_path[640];
extern char g_sys_dir[512];
extern char g_toast_name[64];
extern char g_vol_img[256];
extern const char *g_rom_path;
extern float g_aspect;
extern int g_audio_started;
extern int g_auto_disp;
extern int g_ax_min, g_ax_max, g_ax_ctr;
extern int g_clear_frames;
extern int g_cli_mask;
extern int g_ctxreset_done;
extern int g_disp_w, g_disp_h;
extern int g_disp_x, g_disp_y;
extern int g_envc_n;
extern int g_force_quit;
extern int g_hw_blorigin;
extern int g_hw_has_depth;
extern int g_hw_has_stencil;
extern int g_hw_mode, g_hw_w, g_hw_h;
extern int g_nold;
extern int g_nopt;
extern int g_old_sig[8];
extern int g_opt_filter;
extern int g_opt_overlay;
extern int g_opt_scale;
extern int g_ov_alpha;
extern int g_ov_sdl_w, g_ov_sdl_h, g_ov_sdl_cw, g_ov_sdl_ch;
extern int g_ov_vx, g_ov_vy, g_ov_vw, g_ov_vh, g_ov_sw, g_ov_sh;
extern int g_ov_w, g_ov_h;
extern int g_pad;
extern int g_pix_fmt;
extern int g_running;
extern int g_save_dir_set;
extern int g_sram_autosave;
extern int g_state_hotkey;
extern int g_stick_pad;
extern int g_swap_ab, g_swap_xy;
extern int g_tex_w, g_tex_h;
extern int g_toast_w, g_toast_h;
extern int g_vol_fd;
extern atomic_int g_vol_pct;
extern int g_vol_state;
extern int g_vol_w, g_vol_h;
extern int16_t g_abuf[ABUF_FRAMES * 2];
extern int16_t g_axis[2][2];
extern int16_t g_joy[16];
extern long g_fill_target;
extern struct retro_hw_render_callback *g_hw_cb;
extern struct sigaction g_old_sa[8];
typedef struct { const char *name; const char *val; } EnvEnt;
extern EnvEnt g_envc[ENV_CACHE_MAX];
extern unsigned char *g_toast_px;
extern unsigned char *g_vol_px;
extern unsigned g_frames;
extern atomic_ulong g_au_underrun, g_au_drop;
extern unsigned long g_run_frames;
extern void *g_core;
extern void *g_rom_buf;
extern atomic_int g_aw, g_ar;

/* ---------------- 音频接口（z4run_audio.c） ---------------- */
void audio_cb(void *ud, Uint8 *stream, int len);
size_t audio_batch(const int16_t *data, size_t frames);
void audio_sample(int16_t l, int16_t r);

/* ---------------- 调试接口（z4run_debug.c） ---------------- */
void dbg_fbo_scan();
void dbg_auto_disp();
void dbg_dump_once();
void dbg_trace_entry();
void dbg_trace_present();
void dbg_trace_uv(float du, float dv, float v0);
void dbg_shot(int ow, int oh);
void dump_fbo_bmp(const char *path);
void glcheck_after_core(void);
void glcheck_after_present(const char *where);
void install_sigaltstack(void);
void signal_backtrace(int sig, siginfo_t *si, void *uc_);

/* 环境变量缓存（定义在 z4run.c） */
const char *env_str(const char *name);

/* GLES2 头缺的常量（与 z4run.c 保持一致） */
#ifndef GL_DEPTH24_STENCIL8
#define GL_DEPTH24_STENCIL8          0x88F0
#endif
#ifndef GL_DRAW_BUFFER0
#define GL_DRAW_BUFFER0              0x8825
#endif

/* ---------------- 硬件渲染接口（z4run_hw.c） ---------------- */
void calc_viewport(int ow, int oh, int sw, int sh, float aspect, int *vx, int *vy, int *vw, int *vh);
void overlay_build(int ow, int oh, int vx, int vy, int vw, int vh, int sw, int sh);
void overlay_build_sdl(int vw, int vh, int sw, int sh);
void overlay_draw(int ow, int oh);
GLuint hw_get_fbo(void);
uintptr_t hw_get_fbo_cb(void);
void *hw_get_proc(const char *sym);
GLuint hw_make_shader(GLenum type, const char *src);
int hw_init(struct retro_hw_render_callback *cb, unsigned vw, unsigned vh);
void hw_resize(int w, int h);
void hw_present(void);
void hw_context_destroy(void);

#ifndef GL_DEPTH_STENCIL_ATTACHMENT
#define GL_DEPTH_STENCIL_ATTACHMENT 0x821A
#endif

/* 由 z4run.c 提供、hw.c 调用 */
void toast_draw_gl(int ow, int oh);
void vol_draw_gl(int ow, int oh);

#endif /* Z4RUN_H */
