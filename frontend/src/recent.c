/* recent —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 最近游玩状态（原 app.c 全局 → recent.c 私有；ui_home 通过 recent_count()/recent_at() 读取） */
static char recent_rom[RECENT_MAX][512];
static int nrecent;

void recent_load(void)
{
    nrecent = 0;
    FILE *f = fopen("/data/config/recent.txt", "rb");
    if (!f) return;
    char line[600];
    while (fgets(line, sizeof(line), f) && nrecent < RECENT_MAX) {
        char *q = line;
        while (*q == ' ' || *q == '\t') q++;
        size_t n = strlen(q);
        while (n > 0 && (q[n-1] == '\n' || q[n-1] == '\r' || q[n-1] == ' ')) q[--n] = 0;
        if (n == 0) continue;
        snprintf(recent_rom[nrecent], sizeof(recent_rom[0]), "%s", q);
        nrecent++;
    }
    fclose(f);
}


void recent_save(void)
{
    char tmp[96];
    snprintf(tmp, sizeof(tmp), "/data/config/recent.txt.tmp.%d", (int)getpid());
    FILE *f = fopen(tmp, "wb");
    if (!f) return;
    for (int i = 0; i < nrecent; i++) fprintf(f, "%s\n", recent_rom[i]);
    fclose(f);
    rename(tmp, "/data/config/recent.txt");
}

/* 把刚启动的游戏插到最前（去重、截断） */

void recent_push(const char *rom)
{
    if (!rom || !rom[0]) return;
    int w = 0;
    for (int i = 0; i < nrecent; i++) {
        if (strcmp(recent_rom[i], rom) == 0) continue;
        if (w != i) ccpy(recent_rom[w], sizeof(recent_rom[0]), recent_rom[i]);
        w++;
    }
    nrecent = w;
    if (nrecent >= RECENT_MAX) nrecent = RECENT_MAX - 1;
    for (int i = nrecent; i > 0; i--)
        snprintf(recent_rom[i], sizeof(recent_rom[0]), "%s", recent_rom[i-1]);
    snprintf(recent_rom[0], sizeof(recent_rom[0]), "%s", rom);
    nrecent++;
    recent_save();
}


void session_save(void)
{
    NavState *z4s_nav = nav_state();
    char tmp[64], buf[96];
    int n = snprintf(buf, sizeof(buf), "{\"tab\":%d,\"focus\":%d,\"game\":%d}\n", z4s_nav->tab, z4s_nav->focus_idx, z4s_nav->sel_game);
    snprintf(tmp, sizeof(tmp), "/data/config/session.json.tmp.%d", (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd < 0) return;
    if (write(fd, buf, n) != n) { close(fd); unlink(tmp); return; }
    close(fd);
    rename(tmp, "/data/config/session.json");
}

void session_load(void)
{
    NavState *z4s_nav = nav_state();
    /* 2026-12-26: 冷启动/重启前端固定回首页第一个焦点（不再恢复上次会话的 tab/focus/game）。
     * 例外：从游戏/应用退出返回 UI 时，由 return_focus_restore() 在同一次 boot 内恢复进入前焦点（return_focus.c）。
     * 之前 session.json 恢复旧 tab/focus/sel_game 会造成重启后焦点停在旧状态/错位、卡顿；
     * 同时清空各页选中项/滚动/翻转/请求，保证首页第一项与后续导航从干净状态开始。
     * （session_save 保留写盘兼容；加载端不再读取。） */
    z4s_nav->tab = 0;
    z4s_nav->focus_idx = 0;
    z4s_nav->nfocus = 0;
    z4s_nav->sel_game = 0;
    z4s_nav->sel_chip = 0;
    z4s_nav->sel_emu = 0;
    z4s_nav->sel_tile = 0;
    z4s_nav->sel_core = 0;
    nav_grid_first_set(0);
    nav_fav_page_set(0);
    nav_fav_focus_set(-1);
    nav_page_lock_set(0);
    nav_cat_req_set(-1);
    nav_set_first_focus_set(-1);
}

/* ---- 归属 API ---- */
int recent_count(void) { return nrecent; }

const char *recent_at(int i)
{
    if (i < 0 || i >= nrecent) return "";
    return recent_rom[i];
}
