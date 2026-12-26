/* favorites —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 收藏列表（原 app.c 全局 → favorites.c 私有；其他模块只读 fav_count()/fav_find()） */
static char favs[64][300];
static int nfav;

void favs_load(void)
{
    FILE *f = fopen("/data/config/favorites.txt", "r");
    if (!f) return;
    char line[320];
    while (fgets(line, sizeof(line), f) && nfav < 64) {
        size_t n = strlen(line);
        while (n && (line[n - 1] == '\n' || line[n - 1] == '\r')) line[--n] = 0;
        if (n) snprintf(favs[nfav++], 300, "%s", line);
    }
    fclose(f);
}

int fav_find(const char *rom)
{
    for (int i = 0; i < nfav; i++)
        if (!strcmp(favs[i], rom)) return i;
    return -1;
}

void favs_save(void)
{
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/favorites.tmp.%d", (int)getpid());
    FILE *f = fopen(tmp, "w");
    if (!f) return;
    for (int i = 0; i < nfav; i++) fprintf(f, "%s\n", favs[i]);
    fclose(f);
    rename(tmp, "/data/config/favorites.txt");
}

int fav_cap(void)
{
    return home_cols() * FAV_PAGES;       /* 4:3=20 / 16:9=24 */
}

int fav_visible_count(void)
{
    LibraryState *z4s_lib = library_state();
    int n = 0;
    for (int i = 0; i < z4s_lib->ngames; i++)
        if (fav_find(z4s_lib->games[i].rom) >= 0) n++;
    int cap = fav_cap();
    if (n > cap) n = cap;
    return n;
}

void fav_toggle_focused(void)
{
    NavState *z4s_nav = nav_state();
    OskState *z4s_osk = osk_state();
    LibraryState *z4s_lib = library_state();
    if (z4s_osk->open) { z4s_osk->layer = !z4s_osk->layer; dirty = 1; return; }
    if (z4s_nav->nfocus == 0) return;
    Focus *f = &z4s_nav->focus[z4s_nav->focus_idx];
    if ((f->act != 7 && f->act != 17) || f->idx < 0 || f->idx >= z4s_lib->ngames) { toast_set(ui_tr("选中一个游戏再收藏")); return; }
    int gi = f->idx;
    int k = fav_find(z4s_lib->games[gi].rom);
    if (k >= 0) {
        for (int i = k; i < nfav - 1; i++) snprintf(favs[i], 300, "%s", favs[i + 1]);
        nfav--;
        toast_set(ui_tr("已取消收藏"));
    } else if (nfav < fav_cap()) {
        ccpy(favs[nfav++], 300, z4s_lib->games[gi].rom);
        toast_set(ui_tr("已收藏"));
    } else {
        char msg[64];
        ui_fmt(msg, sizeof(msg), "收藏已满（最多 %d 个）", fav_cap());
        toast_set(msg);
        return;
    }
    favs_save();
    dirty = 1;
}





int ci_contains(const char *hay, const char *needle)
{
    if (!needle[0]) return 1;
    size_t hl = strlen(hay), nl = strlen(needle);
    if (nl > hl) return 0;
    for (size_t i = 0; i + nl <= hl; i++) {
        size_t k = 0;
        while (k < nl && tolower((unsigned char)hay[i + k]) == tolower((unsigned char)needle[k])) k++;
        if (k == nl) return 1;
    }
    return 0;
}

/* 某个机种分类下的游戏数量（0 = 全部） */

int sys_count(int i)
{
    LibraryState *z4s_lib = library_state();
    if (i <= 0) return z4s_lib->ngames;
    const char *want = ROMSYS[i];
    int n = 0;
    for (int k = 0; k < z4s_lib->ngames; k++)
        if (!strcasecmp(z4s_lib->games[k].sys, want)) n++;
    return n;
}

/* 空分类不显示（"全部"永远显示） */

int chip_ok(int i)
{
    /* 负值/越界一律不合法（旧实现 i<=0 会让 sys_count 返回 ngames、ROMSYS[i] 越界） */
    return i == 0 || (i > 0 && i < NSYS && sys_count(i) > 0);
}


void refilter(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    if (z4s_nav->sel_chip < 0 || z4s_nav->sel_chip >= NSYS || !chip_ok(z4s_nav->sel_chip))
        z4s_nav->sel_chip = 0;      /* 当前分类非法/空了就回"全部" */
    z4s_lib->nfilt = 0;
    const char *want = (z4s_nav->sel_chip == 0) ? "" : ROMSYS[z4s_nav->sel_chip];
    for (int i = 0; i < z4s_lib->ngames; i++) {
        if (want[0] && strcasecmp(z4s_lib->games[i].sys, want) != 0) continue;
        if (z4s_ui->search_str[0] && !search_match(z4s_lib->games[i].name, z4s_ui->search_str)) continue;
        z4s_lib->filt[z4s_lib->nfilt++] = i;
    }
    if (z4s_nav->sel_game >= z4s_lib->nfilt) z4s_nav->sel_game = z4s_lib->nfilt ? z4s_lib->nfilt - 1 : 0;
    if (z4s_nav->sel_game < 0) z4s_nav->sel_game = 0;
}


int cmp_str(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}

void build_index(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    LibraryState *z4s_lib = library_state();
    z4s_ui->nidx = 0;
    if (z4s_nav->sel_chip < 0 || z4s_nav->sel_chip >= NSYS || !chip_ok(z4s_nav->sel_chip))
        z4s_nav->sel_chip = 0;
    const char *want = (z4s_nav->sel_chip == 0) ? "" : ROMSYS[z4s_nav->sel_chip];
    for (int i = 0; i < z4s_lib->ngames && z4s_ui->nidx < 23; i++) {
        if (want[0] && strcasecmp(z4s_lib->games[i].sys, want) != 0) continue;
        const char *nm = z4s_lib->games[i].name;
        if (!nm[0]) continue;
        int l = utf8_len((unsigned char)nm[0]);
        if (l > 6) l = 6;
        char ch[8];
        memcpy(ch, nm, l);
        ch[l] = 0;
        int dup = 0;
        for (int j = 0; j < z4s_ui->nidx; j++)
            if (!strcmp(z4s_ui->idx_labels[j], ch)) { dup = 1; break; }
        if (!dup) snprintf(z4s_ui->idx_labels[z4s_ui->nidx++], 8, "%s", ch);
    }
    qsort(z4s_ui->idx_labels, z4s_ui->nidx, 8, cmp_str);
}






/* ---- 归属 API ---- */
int fav_count(void) { return nfav; }
