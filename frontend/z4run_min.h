/* z4run_min.h —— 手抄的 libretro ABI（结构体 / 枚举 / 回调类型）
 *
 * 为什么手抄：z4run 不依赖 libretro.h（避免构建引入 libretro-common）。
 * ABI 基准：libretro-common/include/libretro.h，RETRO_API_VERSION = 1（2019 后未变）。
 * 复核日期：2026-12-12。文件名只作参考，真正的门禁是文件末尾的 _Static_assert。
 *
 * 结构体布局与核心编译时不一致 → 核心按自己的布局读写我们的栈 → 静默破坏。
 * 因此任何布局变化都必须在编译期报错，而不是运行时崩溃。
 */
#ifndef Z4RUN_MIN_H
#define Z4RUN_MIN_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/* ---- 常量 / 设备 / 环境命令 ---- */
#define RETRO_API_VERSION 1
#define RETRO_DEVICE_JOYPAD 1
#define RETRO_DEVICE_ANALOG 5
#define RETRO_DEVICE_INDEX_ANALOG_LEFT  0
#define RETRO_DEVICE_INDEX_ANALOG_RIGHT 1
#define RETRO_DEVICE_ID_ANALOG_X 0
#define RETRO_DEVICE_ID_ANALOG_Y 1
#define RETRO_DEVICE_ID_JOYPAD_B 0
#define RETRO_DEVICE_ID_JOYPAD_Y 1
#define RETRO_DEVICE_ID_JOYPAD_SELECT 2
#define RETRO_DEVICE_ID_JOYPAD_START 3
#define RETRO_DEVICE_ID_JOYPAD_UP 4
#define RETRO_DEVICE_ID_JOYPAD_DOWN 5
#define RETRO_DEVICE_ID_JOYPAD_LEFT 6
#define RETRO_DEVICE_ID_JOYPAD_RIGHT 7
#define RETRO_DEVICE_ID_JOYPAD_A 8
#define RETRO_DEVICE_ID_JOYPAD_X 9
#define RETRO_DEVICE_ID_JOYPAD_L 10
#define RETRO_DEVICE_ID_JOYPAD_R 11

#define RETRO_ENVIRONMENT_SET_ROTATION 1
#define RETRO_ENVIRONMENT_GET_OVERSCAN 2
#define RETRO_ENVIRONMENT_SET_MESSAGE 6
#define RETRO_ENVIRONMENT_SET_SYSTEM_AV_INFO 32
#define RETRO_ENVIRONMENT_SET_GEOMETRY 37
#define RETRO_ENVIRONMENT_SET_DISK_CONTROL_INTERFACE 13
#define RETRO_ENVIRONMENT_GET_DISK_CONTROL_INTERFACE_VERSION 57
#define RETRO_ENVIRONMENT_SET_DISK_CONTROL_EXT_INTERFACE 58
#define RETRO_ENVIRONMENT_SET_PIXEL_FORMAT 10
#define RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY 9
#define RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY 31
#define RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY 30
#define RETRO_ENVIRONMENT_SET_VARIABLES 16
#define RETRO_ENVIRONMENT_GET_VARIABLE 15
#define RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE 17
#define RETRO_ENVIRONMENT_GET_LOG_INTERFACE 27
#define RETRO_ENVIRONMENT_GET_CAN_DUPE 3
#define RETRO_ENVIRONMENT_SET_INPUT_DESCRIPTORS 11
#define RETRO_ENVIRONMENT_SET_PERFORMANCE_LEVEL 8
#define RETRO_ENVIRONMENT_SHUTDOWN 7

#define RETRO_PIXEL_FORMAT_0RGB1555 0
#define RETRO_PIXEL_FORMAT_XRGB8888 1
#define RETRO_PIXEL_FORMAT_RGB565 2

#define RETRO_MEMORY_SAVE_RAM 0

/* ---- 日志接口 ---- */
enum { RETRO_ENVIRONMENT_SET_HW_RENDER = 14,
       RETRO_ENVIRONMENT_GET_PREFERRED_HW_RENDER = 56 };
enum retro_log_level { RETRO_LOG_DEBUG = 0, RETRO_LOG_INFO, RETRO_LOG_WARN, RETRO_LOG_ERROR };
typedef void (*retro_log_printf_t)(enum retro_log_level level, const char *fmt, ...);
struct retro_log_callback { retro_log_printf_t log; };

/* ---- game / av ---- */
struct retro_game_info {
    const char *path;
    const void *data;
    size_t size;
    const char *meta;
};
struct retro_game_geometry {
    unsigned base_width, base_height, max_width, max_height;
    float aspect_ratio;
};
struct retro_system_timing { double fps, sample_rate; };
struct retro_system_av_info {
    struct retro_game_geometry geometry;
    struct retro_system_timing timing;
};
struct retro_variable { const char *key; const char *value; };
struct retro_input_descriptor { unsigned port, device, index, id; const char *description; };
struct retro_message { const char *msg; unsigned frames; };

/* ---- 硬件渲染上下文 ---- */
enum retro_hw_context_type {
    RETRO_HW_CONTEXT_NONE = 0,
    RETRO_HW_CONTEXT_OPENGL,
    RETRO_HW_CONTEXT_OPENGLES2,
    RETRO_HW_CONTEXT_OPENGL_CORE,
    RETRO_HW_CONTEXT_OPENGLES3,
    RETRO_HW_CONTEXT_OPENGLES_VERSION,
    RETRO_HW_CONTEXT_VULKAN,
    RETRO_HW_CONTEXT_D3D11,
    RETRO_HW_CONTEXT_D3D10,
    RETRO_HW_CONTEXT_D3D12,
    RETRO_HW_CONTEXT_VULKAN_HDR_SWAPCHAIN
};
typedef uintptr_t (*retro_hw_get_current_framebuffer_t)(void);
typedef void *(*retro_hw_get_proc_address_t)(const char *sym);
typedef void (*retro_hw_context_reset_t)(void);

/* ---- 核心选项（V1 / V2） ---- */
struct retro_core_option_value {
    const char *value;
    const char *label;
};
struct retro_core_option_definition {
    const char *key;
    const char *desc;
    const char *info;
    struct retro_core_option_value values[128];
    const char *default_value;
};
struct retro_core_options_intl { void *us; void *local; };
/* ---- 核心选项 V2（RetroArch 用的就是这套，避开核心 v1 回退路径里的越界 bug）---- */
struct retro_core_option_v2_category {
    const char *key;
    const char *desc;
    const char *info;
};
struct retro_core_option_v2_definition {
    const char *key;
    const char *desc;
    const char *desc_categorized;
    const char *info;
    const char *info_categorized;
    const char *category_key;
    struct retro_core_option_value values[128];
    const char *default_value;
};
struct retro_core_options_v2 {
    struct retro_core_option_v2_category *categories;
    struct retro_core_option_v2_definition *definitions;
};

/* ---- 硬件渲染回调（字段顺序见注释：这是踩过 SIGBUS 的地方） ---- */
/* 注意：字段顺序必须严格匹配 libretro.h！
 * 正确顺序是 context_type 之后紧跟 context_reset，然后才是
 * get_current_framebuffer / get_proc_address。
 * 我们之前把 context_reset 放到后面，结果：
 *   ① 用 get_current_framebuffer 覆盖了核心的 context_reset（它的 lambda）
 *   ② 读 context_reset 读到的其实是 version_minor（=2）→ 调用地址 0x2 → SIGBUS
 *   ③ 核心的 get_proc_address 也错位 → 一次 proc 请求都没有
 */
struct retro_hw_render_callback {
    enum retro_hw_context_type context_type;
    retro_hw_context_reset_t context_reset;
    retro_hw_get_current_framebuffer_t get_current_framebuffer;
    retro_hw_get_proc_address_t get_proc_address;
    bool depth;
    bool stencil;
    bool bottom_left_origin;
    unsigned version_major;
    unsigned version_minor;
    bool cache_context;
    retro_hw_context_reset_t context_destroy;
    bool debug_context;
};


/* ---- ABI 布局断言（与 libretro.h 对齐；不匹配时编译期报错） ---- */
_Static_assert(sizeof(struct retro_game_info) == 32, "retro_game_info 布局变了");
_Static_assert(sizeof(struct retro_game_geometry) == 20, "retro_game_geometry 布局变了");
_Static_assert(sizeof(struct retro_system_timing) == 16, "retro_system_timing 布局变了");
_Static_assert(sizeof(struct retro_system_av_info) == 40, "retro_system_av_info 布局变了");
_Static_assert(sizeof(struct retro_variable) == 16, "retro_variable 布局变了");
_Static_assert(sizeof(struct retro_message) == 16, "retro_message 布局变了");
_Static_assert(sizeof(struct retro_core_option_value) == 16, "retro_core_option_value 布局变了");
_Static_assert(sizeof(struct retro_core_option_definition) == 2080, "retro_core_option_definition 布局变了");
_Static_assert(sizeof(struct retro_core_option_v2_category) == 24, "retro_core_option_v2_category 布局变了");
_Static_assert(sizeof(struct retro_core_option_v2_definition) == 2104, "retro_core_option_v2_definition 布局变了");
_Static_assert(sizeof(struct retro_core_options_v2) == 16, "retro_core_options_v2 布局变了");
_Static_assert(sizeof(struct retro_hw_render_callback) == 64, "retro_hw_render_callback 布局变了");
_Static_assert(offsetof(struct retro_hw_render_callback, context_reset) == 8, "hw_render_callback.context_reset 偏移变了");
_Static_assert(offsetof(struct retro_hw_render_callback, get_current_framebuffer) == 16, "hw_render_callback.get_current_framebuffer 偏移变了");
_Static_assert(offsetof(struct retro_hw_render_callback, get_proc_address) == 24, "hw_render_callback.get_proc_address 偏移变了");

#endif /* Z4RUN_MIN_H */
