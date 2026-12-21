/* library_state.c —— 游戏库/软件/图标扫描结果（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 注意：大数组必须零初始化（放 .bss）；若带初始值会整块进 .data，二进制会膨胀 11MB。
 * 非零默认值（softs_rom_was=-1）在首次访问时设置。 */
#include "z4os.h"
#include <stdlib.h>

static LibraryState LS;

LibraryState *library_state(void)
{
    static int inited;
    if (!inited) { inited = 1; LS.softs_rom_was = -1; }
    return &LS;
}


/* 游戏数组按需扩容：55 卡的 ROM 总数超过 16384（之前固定数组/上限会截断）。
 * 初始 16384 条，满了翻倍 realloc，绝对上限 MAX_GAMES（65536）。 */
Game *library_games_ensure(int need)
{
    if (need <= 0) return LS.games;
    if (LS.games && need <= LS.gcap) return LS.games;
    int nc = LS.gcap ? LS.gcap : 16384;
    while (nc < need && nc < MAX_GAMES) nc *= 2;
    if (nc > MAX_GAMES) nc = MAX_GAMES;
    if (nc < need) return NULL;
    Game *ng = (Game *)realloc(LS.games, (size_t)nc * sizeof(Game));
    if (!ng) return NULL;
    LS.games = ng;
    LS.gcap = nc;
    return ng;
}
