/* settings_state.h —— 设置/设置浮层状态（2026-12-17 从 app.c 全局收敛）
 * 含：浮层开关 overlay、滑条锁定、亮度/音量/待机/伽马/CPU/音频/RGB/音效风格偏好。
 * 2026-12-19：迁移期兼容宏已删除；调用点用 SettingsState *z4s_set = settings_state(); z4s_set->...。 */
#ifndef SETTINGS_STATE_H
#define SETTINGS_STATE_H

#include "z4types.h"

/* setting_lock_idx 编码：0..7 既有（0亮度 1音量 2..4伽马 5待机 6CPU 7RGB亮度）。
 * 2026-12-26 统一设置页右侧选项为“模式1”：A 进入/确认，←→ 修改，A 确定；
 * 以下 8..12 为确认型行（音频输出/RGB灯效/Wi-Fi/SSH/语言）；13/14 为按键音效/RGB总开关。 */
#define SET_LOCK_AUDIO_OUT 8
#define SET_LOCK_RGB_FX    9
#define SET_LOCK_WIFI      10
#define SET_LOCK_SSH       11
#define SET_LOCK_LANG      12
#define SET_LOCK_SFX_ON    13
#define SET_LOCK_RGB_POWER 14
#define SET_LOCK_RGB_COLOR 15
/* 2026-12-26 风扇（AIS only）：16=转速滑条，17=模式行 */
#define SET_LOCK_FAN_SPEED 16
#define SET_LOCK_FAN_MODE  17

typedef struct {
    int overlay;               /* 设置浮层是否打开 */
    int setting_lock;          /* 当前行处于锁定调值 */
    int setting_lock_idx;      /* 锁定行下标（-1=无） */
    R   setting_lock_rect;     /* 被锁定行的矩形（提亮用） */
    int set_cat;               /* 设置分类 0=显示 1=声音 2=网络 3=系统 4=风扇（仅 AIS 有风扇时显示） */
    int set_brightness;        /* 亮度 0..100 */
    int set_volume;            /* 音量 0..100 */
    int set_standby;           /* 待机分钟档位下标 */
    int set_cpu_mode;          /* 0=默认1.8 1=高频2.0 2=超频2.2（2 仅 cpu.oc_available 时可用） */
    /* 风扇（AIS 有 pwmfan；NGP/XF present=false → 设置项隐藏）。由 z4os-fan 持久化，不进 settings.json */
    int set_fan_present;       /* 1=有风扇/接口可用；0=无（隐藏） */
    int set_fan_mode;          /* 0=自动 1=关闭 2=手动 */
    int set_fan_pct;           /* 手动目标 50..100（映射 PWM 100..200，步进 5；低于 50% 不提供） */
    int set_fan_pwm;           /* 最近一次 status 的 pwm1（风扇页状态行显示） */
    int set_fan_temp;          /* 最近一次 status 的 temp_mc/1000（°C） */
    int set_gamma_r, set_gamma_g, set_gamma_b;   /* 伽马 50..150 */
    int set_audio_out;         /* 0=立体声 1=单声道 */
    int set_rgb_mode;          /* 0关 1彩虹 2呼吸 3常亮(static)（0=总开关关；RGB设置子页选效果会开） */
    int set_rgb_bright;        /* RGB 亮度 0..100（RGB 设置子页内） */
    int set_rgb_last;          /* 最近/默认开启的灯效（1..RGB_FX_N-1） */
    int set_rgb_color;         /* RGB 颜色 0xRRGGBB（默认主题粉 #ff5c7c；呼吸/常亮可调，彩虹忽略） */
    int set_sfx_on;            /* 按键音效开关 0/1（默认 1） */
    int set_sfx_style;         /* 0=圆润 1=清脆 */
    char set_lang[8];          /* UI 语言：zh-CN（默认）/ en-US；切换确认后自动重启前端生效；不含核心词典 */
} SettingsState;

SettingsState *settings_state(void);

#endif
