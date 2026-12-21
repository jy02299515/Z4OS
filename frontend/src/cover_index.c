/* cover_index —— 封面目录索引
 *
 * 背景：FAT32 目录没有哈希，access("sysdir/images/<file>") 每次都要线性扫目录项。
 * 旧 add_game_ex 对每个 gamelist 匹配不到的游戏做 4 目录 × 4 扩展名 = 16 次 access()，
 * 在 3400+ ROM 的 FAT 卡上几十万次目录扫描 → 启动 2~3 分钟。
 *
 * 现在：每个 sysdir 的 media/images/covers/根目录 只 readdir 一次，把 png/jpg
 * 按「目录优先级 media > images > covers > 根目录」「扩展名 png > jpg」建表；
 * 查找走大小写不敏感的二分查找。缓存按 sysdir 存（最多 32 个），重新扫描 ROM 卡时
 * 由 scan_library() 调 cover_index_reset() 清空。
 */
#include "cover_index.h"
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define CI_SLOTS 32
#define CI_STEM_MAX 256
#define CI_PATH_MAX 512

typedef struct {
    char stem[CI_STEM_MAX];
    char path[CI_PATH_MAX];
    unsigned char dr;   /* 目录优先级：0 media, 1 images, 2 covers, 3 根目录 */
    unsigned char er;   /* 扩展名优先级：0 png, 1 jpg */
} CiEnt;

typedef struct {
    char dir[CI_PATH_MAX];
    CiEnt *ents;
    int n;
    unsigned long stamp;
} CiSlot;

static CiSlot g_slots[CI_SLOTS];
static unsigned long g_stamp;

void cover_index_reset(void)
{
    for (int i = 0; i < CI_SLOTS; i++) {
        free(g_slots[i].ents);
        memset(&g_slots[i], 0, sizeof g_slots[i]);
    }
    g_stamp = 0;
}

static int ci_cmp(const void *a, const void *b)
{
    const CiEnt *x = (const CiEnt *)a, *y = (const CiEnt *)b;
    int c = strcasecmp(x->stem, y->stem);
    if (c) return c;
    if (x->dr != y->dr) return (int)x->dr - (int)y->dr;
    return (int)x->er - (int)y->er;
}

static int ci_push(CiEnt **arr, int *n, int *cap, const CiEnt *e)
{
    if (*n >= *cap) {
        int nc = *cap ? *cap * 2 : 64;
        CiEnt *p = (CiEnt *)realloc(*arr, (size_t)nc * sizeof(CiEnt));
        if (!p) return -1;
        *arr = p; *cap = nc;
    }
    (*arr)[(*n)++] = *e;
    return 0;
}

static void ci_build(CiSlot *s, const char *sysdir)
{
    static const char *subs[] = { "media", "images", "covers", "" };
    CiEnt *arr = NULL;
    int n = 0, cap = 0;

    for (int i = 0; i < 4; i++) {
        char dp[CI_PATH_MAX];
        if (subs[i][0]) snprintf(dp, sizeof dp, "%s/%s", sysdir, subs[i]);
        else snprintf(dp, sizeof dp, "%s", sysdir);
        DIR *d = opendir(dp);
        if (!d) continue;
        struct dirent *e;
        while ((e = readdir(d)) != NULL) {
            if (e->d_name[0] == '.') continue;
            const char *ext = strrchr(e->d_name, '.');
            if (!ext || ext == e->d_name) continue;
            int er;
            if (!strcasecmp(ext, ".png")) er = 0;
            else if (!strcasecmp(ext, ".jpg")) er = 1;
            else continue;
            size_t sl = (size_t)(ext - e->d_name);
            if (sl == 0 || sl >= CI_STEM_MAX) continue;
            CiEnt ce;
            memset(&ce, 0, sizeof ce);
            memcpy(ce.stem, e->d_name, sl);
            ce.stem[sl] = 0;
            size_t dl = strlen(dp), nl = strlen(e->d_name);
            if (dl + 1 + nl >= sizeof ce.path) continue;
            memcpy(ce.path, dp, dl);
            ce.path[dl] = '/';
            memcpy(ce.path + dl + 1, e->d_name, nl + 1);
            ce.dr = (unsigned char)i;
            ce.er = (unsigned char)er;
            if (ci_push(&arr, &n, &cap, &ce) != 0) break;
        }
        closedir(d);
    }

    if (n > 1) qsort(arr, (size_t)n, sizeof(CiEnt), ci_cmp);
    /* 同一 stem 去重：排序后第一条就是优先级最高的（dr 优先，其次 er） */
    int w = 0;
    for (int i = 0; i < n; i++) {
        if (w > 0 && strcasecmp(arr[w - 1].stem, arr[i].stem) == 0) continue;
        arr[w++] = arr[i];
    }
    s->ents = arr;
    s->n = w;
}

static CiSlot *ci_get(const char *sysdir)
{
    for (int i = 0; i < CI_SLOTS; i++)
        if (g_slots[i].dir[0] && !strcmp(g_slots[i].dir, sysdir)) {
            g_slots[i].stamp = ++g_stamp;
            return &g_slots[i];
        }
    int slot = -1;
    for (int i = 0; i < CI_SLOTS; i++)
        if (!g_slots[i].dir[0]) { slot = i; break; }
    if (slot < 0) {
        slot = 0;
        for (int i = 1; i < CI_SLOTS; i++)
            if (g_slots[i].stamp < g_slots[slot].stamp) slot = i;
        free(g_slots[slot].ents);
        memset(&g_slots[slot], 0, sizeof g_slots[slot]);
    }
    CiSlot *s = &g_slots[slot];
    snprintf(s->dir, sizeof s->dir, "%s", sysdir);
    ci_build(s, sysdir);
    s->stamp = ++g_stamp;
    return s;
}

int cover_index_lookup(const char *sysdir, const char *stem, char *out, size_t n)
{
    if (!sysdir || !sysdir[0] || !stem || !stem[0] || !out || n < 2) return 0;
    out[0] = 0;
    CiSlot *s = ci_get(sysdir);
    int lo = 0, hi = s->n - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int c = strcasecmp(s->ents[mid].stem, stem);
        if (c == 0) {
            if (strlen(s->ents[mid].path) >= n) return 0;
            strcpy(out, s->ents[mid].path);
            return 1;
        }
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return 0;
}
