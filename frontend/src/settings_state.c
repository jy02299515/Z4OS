/* settings_state.c —— 设置状态（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 初值与旧 app.c 定义一致。 */
#include "settings_state.h"

static SettingsState SS = {
    .overlay = 0,
    .setting_lock = 0,
    .setting_lock_idx = -1,
    .setting_lock_rect = { 0, 0, 0, 0 },
    .set_cat = 0,
    .set_brightness = 100,
    .set_volume = 78,
    .set_standby = 1,
    .set_cpu_mode = 0,
    .set_fan_present = 0,
    .set_fan_mode = 0,
    .set_fan_pct = 50,
    .set_fan_pwm = 0,
    .set_fan_temp = 0,
    .set_gamma_r = 100, .set_gamma_g = 100, .set_gamma_b = 100,
    .set_audio_out = 1,
    .set_rgb_mode = 0,
    .set_rgb_bright = 100,
    .set_rgb_last = 1,
    .set_rgb_color = 0xff5c7c,
    .set_sfx_on = 1,
    .set_sfx_style = 0,
    .set_lang = "zh-CN",
};

SettingsState *settings_state(void) { return &SS; }
