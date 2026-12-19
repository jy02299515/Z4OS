/* z4util.h —— 纯逻辑工具（无 SDL / 无全局依赖，可主机单测） */
#ifndef Z4UTIL_H
#define Z4UTIL_H

#include <stddef.h>

/* 把 s 转成 shell 单引号字面量（含首尾单引号），写进 out（至少 n 字节）。
 * 内部单引号转义为 '\'' ；'$' '`' '"' '\' 等在单引号内都按字面量处理，不会被展开。
 * 返回所需长度（不含结尾 NUL）。若 need >= n，则 out 置空并返回 need（调用方应视为失败）。 */
size_t zu_sh_quote(char *out, size_t n, const char *s);

/* 把 s 转义成 JSON 字符串内容（不含首尾双引号）。'"' '\' 与控制字符会被转义。
 * 返回所需长度（不含结尾 NUL）。若 need >= n，则 out 置空并返回 need。 */
/* JSON 字符串转义：输出必为合法 UTF-8（非法字节→U+FFFD；合法 UTF-8 原样）。 */
size_t zu_json_escape(char *out, size_t n, const char *s);

/* 文件路径：fm_join/fm_base/fm_in_root 抽离出来的纯逻辑（行为与 ui_files.c 原实现一致） */
void zu_join(char *out, size_t n, const char *dir, const char *name);
const char *zu_base(const char *p);
int zu_in_root(const char *p, const char *root);

#endif
