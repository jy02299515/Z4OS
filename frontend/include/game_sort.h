#ifndef Z4OS_GAME_SORT_H
#define Z4OS_GAME_SORT_H
#include <stddef.h>

/* 游戏名排序键（机种内部“按首字母”）：
 *   数字 '0'-'9' < 字母 'a'-'z'（英文忽略大小写；中文取 PY_INIT 拼音首字母） < 未知 '~'
 *   标点/空格跳过；键里保存整名的首字母序列，用于同一首字母下继续细分。
 * 返回写入 out 的长度（不含 NUL）；out 始终 NUL 结尾（cap>0 时）。 */
size_t game_name_key(const char *name, char *out, size_t cap);

/* 游戏名比较（键 → 忽略大小写全名 → 原全名，保证确定性）。 */
int game_name_cmp(const char *a, const char *b);

#endif
