/* storage —— /data 可再生数据配额（日志 / 封面缩略图），启动时裁剪 */
#include "z4os.h"

typedef struct {
    char path[512];
    unsigned long long size;
    long mtime;
} StEnt;

static int st_cmp(const void *a, const void *b)
{
    const StEnt *x = a, *y = b;
    if (x->mtime != y->mtime) return x->mtime < y->mtime ? -1 : 1;
    return strcmp(x->path, y->path);
}


static int st_scan(const char *dir, StEnt **out, int *n_out, unsigned long long *bytes)
{
    DIR *d = opendir(dir);
    if (!d) return -1;
    StEnt *v = NULL;
    int n = 0, cap = 0;
    unsigned long long total = 0;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char p[512];
        snprintf(p, sizeof(p), "%s/%.200s", dir, e->d_name);
        struct stat st;
        if (lstat(p, &st) != 0) continue;
        if (!S_ISREG(st.st_mode)) continue;
        if (n == cap) {
            int nc = cap ? cap * 2 : 64;
            StEnt *nv = realloc(v, (size_t)nc * sizeof(StEnt));
            if (!nv) break;
            v = nv; cap = nc;
        }
        snprintf(v[n].path, sizeof(v[n].path), "%s", p);
        v[n].size = (unsigned long long)st.st_size;
        v[n].mtime = (long)st.st_mtime;
        total += (unsigned long long)st.st_size;
        n++;
    }
    closedir(d);
    *out = v;
    *n_out = n;
    *bytes = total;
    return 0;
}


/* 超过 max 就分批删最旧，直到降到 low（每批重新扫描，抗并发写入/日志轮转） */
void storage_trim_dir(const char *dir, unsigned long long max_bytes, unsigned long long low_bytes,
                      int max_files, int low_files)
{
    for (int iter = 0; iter < 64; iter++) {
        StEnt *v = NULL;
        int n = 0;
        unsigned long long bytes = 0;
        if (st_scan(dir, &v, &n, &bytes) != 0) return;
        if (n == 0) { free(v); return; }
        int over = (bytes > max_bytes) || (max_files > 0 && n > max_files);
        if (!over) { free(v); return; }

        qsort(v, (size_t)n, sizeof(v[0]), st_cmp);
        int batch = 0, want = max_files > 0 ? 256 : 64;
        while (batch < n && batch < want) {
            if (unlink(v[batch].path) == 0) {
                /* 删到 low 以下就停 */
                bytes = bytes > v[batch].size ? bytes - v[batch].size : 0;
                if (bytes <= low_bytes && (max_files <= 0 || n - batch - 1 <= low_files)) break;
            }
            batch++;
        }
        free(v);
        if (batch == 0) return;      /* 一个都删不掉，避免死循环 */
    }
}


void storage_trim_all(void)
{
    /* 日志：超过 32MB 裁到 16MB（按 mtime 最旧优先） */
    storage_trim_dir("/data/logs", 32ULL * 1024 * 1024, 16ULL * 1024 * 1024, 0, 0);
    /* 封面缩略图：超过 4096 张或 128MB，裁到 3072 张 / 96MB */
    storage_trim_dir("/data/cache/coverthumb",
                     128ULL * 1024 * 1024, 96ULL * 1024 * 1024, 4096, 3072);
}
