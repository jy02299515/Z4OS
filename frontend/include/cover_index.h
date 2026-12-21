/* cover_index.h —— 封面目录一次性索引（替代每游戏 16 次 FAT access()） */
#ifndef COVER_INDEX_H
#define COVER_INDEX_H

#include <stddef.h>

/* 在 sysdir 的 media/images/covers/根目录 里找 <stem>.png|jpg（忽略大小写）。
 * 目录内容首次查找时扫描一次并缓存；命中返回 1 并写 out（绝对路径），否则 0。 */
int cover_index_lookup(const char *sysdir, const char *stem, char *out, size_t n);

/* 清空缓存（重新扫描 ROM 卡 / 单测用）。 */
void cover_index_reset(void);

#endif
