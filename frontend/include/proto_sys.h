#ifndef Z4OS_PROTO_SYS_H
#define Z4OS_PROTO_SYS_H
/* sys 域函数原型（由 z4os.h 统一包含；依赖 z4os.h 中的类型） */
const OskKey *const *osk_rows(void);
int gamma_apply(void);
void brightness_apply(void);
void cpu_boost_for_game(void);
void cpu_boot_sync(void);
void cpu_mode_apply(void);
int  cpu_mode_count(void);          /* 可用 CPU 档位数：oc_available ? 3 : 2 */
int  cpu_mode_clamp(int mode);      /* 夹到可用档位；oc_available=false 时 2→1，禁止进入 2/发 oc */
int  cpu_mode_step(int cur, int dx);/* 在可用档位内循环：AIS 0/1/2；NGP/XF 0/1 */
void cpu_set_gov(const char *gov);
void cpu_status_load(void);
void devfreq_set(const char *dev, const char *gov, const char *min_freq);
void draw_volume_osd(void);
void gamma_init(void);
void gpu_ddr_boost(void);
void gpu_ddr_restore(void);
void hex_unescape(const char *s, char *out, size_t n);
void idle_apply(void);
void net_state_load(void);
void osk_activate(void);
void osk_draw(void);
void osk_layout(R panel);
void osk_nav(int dx, int dy);
void pad_open(void);
void pad_read(void);
void pad_repeat_tick(void);
void paint_splash(void);
const char *sway_bg_sh(void);
void sway_splash_bg(void);
void power_open_dev(void);
void power_read(void);
void power_tick(void);
void settings_load(void);
void settings_save(void);
void sfx_back_play(void);
void sfx_init(void);
void sfx_move_play(void);
void sfx_ok_play(void);
void sfx_play(int id, Uint32 dedupe_ms);
void toast_set(const char *s);
void toast_set_ms(const char *s, Uint32 ms);
void vol_read(void);
void vol_daemon_spawn(void);
void osd_daemon_start(void);
void volume_apply(void);
void audio_out_apply(void);
void audio_out_load(void);
void rgb_apply(void);
void rgb_load(void);
void rgb_bright_apply(void);
void fan_load(void);                         /* z4os-fan status → present/mode/pct（AIS only） */
void fan_mode_apply(void);                   /* z4os-fan mode auto|off|manual <pct*2> */
int rgb_bright_level(int v);                 /* AIS MCU 3 档亮度：0=暗(0-33) 1=中(34-66) 2=亮(67-100) */
const char *rgb_bright_level_name(int v);    /* "暗"/"中"/"亮"（ui_tr 调用方处理） */
void vt_set_graphics(int graphics);
void wifi_clean_ssid(const char *in, char *out, size_t n);
void wifi_connect(const char *ssid, const char *psk);
void wifi_scan_read(void);
void wifi_scan_start(void);
void wifi_conn_tick(void);   /* wifi.c：连接状态机 tick（原 app.c 主循环 WifiConn 块） */
void net_pending_tick(void);    /* wifi.c：网络开关过渡期重绘 tick */
void wifi_status_load(void);

/* input.c 状态归属 API（2026-12-17） */
int input_pad_ready(void);
int input_pad_raw(int code);
int input_pad_ax(int i);
void input_pad_reset(void);
int input_pollfds(struct pollfd *pfds, int npfd, int max);
void input_vol_osd_show(Uint32 ms);
int input_vol_osd_expired(void);

#endif
