/* stb_impl.c —— stb_image / stb_image_write 的唯一实现 TU（2026-12-17 从 app.c 拆出）
 * 不包含 z4os.h：避免 z4os.h 末尾的状态兼容宏（filt 等）与 stb_image_write.h 的局部变量撞名。
 * 声明由 z4os.h → stb_common.h 提供给其余源文件。 */
#define STB_IMAGE_IMPLEMENTATION
#define STBI_NO_HDR
#define STBI_NO_LINEAR
#define STB_IMAGE_WRITE_IMPLEMENTATION
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wmissing-prototypes"
#include "stb_image.h"
#include "stb_image_write.h"
#pragma GCC diagnostic pop
