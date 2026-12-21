/* library_state.h —— 游戏库/软件/模拟器图标扫描结果状态（2026-12-17 从 app.c 全局收敛） */
#ifndef LIBRARY_STATE_H
#define LIBRARY_STATE_H

typedef struct {
    Game *games;                /* 动态扩容（library_games_ensure）；绝对上限 MAX_GAMES */
    int  gcap;
    int  ngames;
    int  filt[MAX_GAMES];       /* 当前机种过滤后的游戏下标 */
    int  nfilt;
    Soft softs[MAX_SOFTS];
    int  nsofts;
    int  softs_rom_was;         /* 初值 -1 */
    GLent *glent;               /* 机种图标表：动态（parse_gamelist 扩容；原固定 256 条上限） */
    int  ngl;
    int  glcap;
    IccEnt icc[24];             /* 机种色点表（ports.c 用） */
    int  nicc;
} LibraryState;

LibraryState *library_state(void);
Game *library_games_ensure(int need);

#endif
