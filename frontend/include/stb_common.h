#ifndef Z4OS_STB_COMMON_H
#define Z4OS_STB_COMMON_H
/* stb 声明：实现只在 src/app.c 一个 TU（STB_*_IMPLEMENTATION）
 * 两个头各自有 include guard，重复包含安全。 */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-prototypes"
#include "stb_image.h"
#include "stb_image_write.h"
#pragma GCC diagnostic pop
#endif
