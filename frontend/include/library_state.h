/* library_state.h —— 游戏库/软件/模拟器图标扫描结果状态（2026-12-17 从 app.c 全局收敛） */
#ifndef LIBRARY_STATE_H
#define LIBRARY_STATE_H

typedef struct {
    Game games[MAX_GAMES];
    int  ngames;
    int  filt[MAX_GAMES];       /* 当前机种过滤后的游戏下标 */
    int  nfilt;
    Soft softs[MAX_SOFTS];
    int  nsofts;
    int  softs_rom_was;         /* 初值 -1 */
    GLent glent[256];           /* 机种图标表（library.c/apps_scan.c 用） */
    int  ngl;
    IccEnt icc[24];             /* 机种色点表（ports.c 用） */
    int  nicc;
} LibraryState;

LibraryState *library_state(void);

#endif
