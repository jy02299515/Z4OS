/* cover —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "cover_index.h"

/* 封面缓存 + 占位图池（原 app.c 全局 → cover.c 私有；color_apply 调 cover_cache_reset） */
static Cover covc[COV_CACHE];
static int ncov;
static char g_pool[POOL_MAX][300];
static int g_npool = -1;      /* -1 = 还没扫描 */

int pool_cmp(const void *a, const void *b)
{
    return strcmp((const char *)a, (const char *)b);
}


void pool_scan(void)
{
    g_npool = 0;
    DIR *d = opendir("/apps/assets/covers/pool");
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) && g_npool < POOL_MAX) {
        const char *n = e->d_name;
        size_t l = strlen(n);
        int ok = 0;
        if (l > 4) {
            const char *x = n + l - 4;
            if (!strcasecmp(x, ".png") || !strcasecmp(x, ".jpg")) ok = 1;
        }
        if (!ok) continue;
        snprintf(g_pool[g_npool], sizeof(g_pool[0]),
                 "/apps/assets/covers/pool/%s", n);
        g_npool++;
    }
    closedir(d);
    if (g_npool > 1) qsort(g_pool, g_npool, sizeof(g_pool[0]), pool_cmp);
}


const char *cover_pool_path(const char *key)
{
    if (g_npool < 0) pool_scan();
    if (g_npool <= 0) return NULL;
    unsigned long h = 2166136261UL;        /* FNV-1a */
    for (const unsigned char *p = (const unsigned char *)key; p && *p; p++) {
        h ^= *p;
        h *= 16777619UL;
    }
    return g_pool[h % (unsigned long)g_npool];
}

/* 一次性预热：给所有游戏生成封面缩略图（Z4OS_WARM_COVERS=1 时调用） */


/* 按需查找游戏自带封面：<目录>/media|images|covers|同目录/<名字>.png|jpg。
 * 走 cover_index 内存索引（目录只扫一次），不会每帧对 FAT 做 access()。 */
int cover_find(const Game *g, char *out, size_t n)
{
    if (!g || !out || n < 8) return 0;
    char dir[520], base[160];
    snprintf(dir, sizeof(dir), "%s", g->rom);
    char *slash = strrchr(dir, '/');
    if (!slash) return 0;
    *slash = 0;
    snprintf(base, sizeof(base), "%s", g->rom + (slash - dir) + 1);
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
    if (cover_index_lookup(dir, base, out, n)) return 1;
    out[0] = 0;
    return 0;
}

void warm_covers(void)
{
    LibraryState *z4s_lib = library_state();
    Uint32 t0 = SDL_GetTicks();
    int made = 0, miss = 0;
    for (int i = 0; i < z4s_lib->ngames; i++) {
        char cb[600];
        const char *p = z4s_lib->games[i].img[0] ? z4s_lib->games[i].img : NULL;
        if (!p && cover_find(&z4s_lib->games[i], cb, sizeof(cb))) p = cb;
        SDL_Texture *t = p ? cover_get(p) : NULL;
        if (!t) {
            const char *pool = cover_pool_path(z4s_lib->games[i].rom);
            if (pool) t = cover_get(pool);
            p = pool;
        }
        if (t) made++;
        else { miss++; if (miss <= 8) fprintf(stderr, "z4os-shell: [covfail] %s\n", p ? p : "(null)"); }
    }
    fprintf(stderr, "z4os-shell: 封面预热 %d 张（失败 %d）耗时 %ums\n",
            made, miss, (unsigned)(SDL_GetTicks() - t0));
}

/* 封面缩略图缓存：首次解码后写 240x320 小图到 /data/cache/coverthumb/，
 * 以后直接读小图（解码 ~1ms），避免大图反复解码导致翻页卡顿。
 * 缓存键 = 源路径 + 源文件 mtime + 大小：同名替换/重压封面会换键重建，不再命中旧缩略图。
 * 注意：进程内 covc[] 纹理仍按 path 缓存，换图后需重开/重启 UI 才刷新画面；
 *       磁盘缩略图键已自动失效，无需手动清封面缓存。 */

void cover_thumb_path(const char *src, char *out, size_t n)
{
    unsigned long h = 2166136261UL;
    for (const unsigned char *p = (const unsigned char *)src; p && *p; p++) {
        h ^= *p; h *= 16777619UL;
    }
    struct stat st;
    if (stat(src, &st) == 0) {
        unsigned long long v = (unsigned long long)st.st_mtime;
        for (int i = 0; i < 8; i++) {
            h ^= (unsigned long)((v >> (i * 8)) & 0xff);
            h *= 16777619UL;
        }
        v = (unsigned long long)st.st_size;
        for (int i = 0; i < 8; i++) {
            h ^= (unsigned long)((v >> (i * 8)) & 0xff);
            h *= 16777619UL;
        }
    }
    snprintf(out, n, "/data/cache/coverthumb/%08lx.jpg", h & 0xffffffffUL);
}

/* 简单 box 滤波降采样（RGBA） */

void downscale_rgba(const unsigned char *src, int sw, int sh,
                           unsigned char *dst, int dw, int dh)
{
    for (int y = 0; y < dh; y++) {
        int sy0 = y * sh / dh, sy1 = (y + 1) * sh / dh;
        if (sy1 <= sy0) sy1 = sy0 + 1;
        for (int x = 0; x < dw; x++) {
            int sx0 = x * sw / dw, sx1 = (x + 1) * sw / dw;
            if (sx1 <= sx0) sx1 = sx0 + 1;
            int r = 0, g = 0, b = 0, a = 0, cnt = 0;
            for (int yy = sy0; yy < sy1; yy++) {
                const unsigned char *row = src + ((size_t)yy * sw + sx0) * 4;
                for (int xx = sx0; xx < sx1; xx++) {
                    r += row[0]; g += row[1]; b += row[2]; a += row[3];
                    row += 4; cnt++;
                }
            }
            unsigned char *o = dst + ((size_t)y * dw + x) * 4;
            o[0] = (unsigned char)(r / cnt); o[1] = (unsigned char)(g / cnt);
            o[2] = (unsigned char)(b / cnt); o[3] = (unsigned char)(a / cnt);
        }
    }
}



SDL_Texture *cover_get(const char *path)
{
    if (!path || !path[0]) return NULL;
    for (int i = 0; i < ncov; i++)
        if (!strcmp(covc[i].path, path)) { covc[i].used = tick; return covc[i].t; }
    int w = 0, h = 0, n = 0, tw = 0, th = 0;
    unsigned char *data = NULL;

    /* 先试缩略图 */
    char thumb[300];
    cover_thumb_path(path, thumb, sizeof(thumb));
    if (access(thumb, R_OK) == 0) {
        data = stbi_load(thumb, &tw, &th, &n, 4);
        if (data) { w = tw; h = th; }
    }
    if (!data) {
        data = stbi_load(path, &w, &h, &n, 4);
        if (!data) return NULL;
        /* 裁成 3:4 */
        tw = w; th = (int)((float)w / 0.75f);
        if (th > h) { th = h; tw = (int)((float)h * 0.75f); }
        int x0 = (w - tw) / 2, y0 = (h - th) / 2;
        unsigned char *crop = (unsigned char *)malloc((size_t)tw * th * 4);
        if (!crop) { stbi_image_free(data); return NULL; }
        for (int y = 0; y < th; y++)
            memcpy(crop + (size_t)y * tw * 4, data + ((size_t)(y0 + y) * w + x0) * 4, (size_t)tw * 4);
        stbi_image_free(data);
        /* 降采样到 COVER_TW x COVER_TH 并落盘 */
        unsigned char *small = (unsigned char *)malloc((size_t)COVER_TW * COVER_TH * 4);
        if (small) {
            downscale_rgba(crop, tw, th, small, COVER_TW, COVER_TH);
            free(crop);
            if (access("/data/cache", F_OK) != 0) mkdir("/data/cache", 0755);
            if (access("/data/cache/coverthumb", F_OK) != 0) mkdir("/data/cache/coverthumb", 0755);
            if (!stbi_write_jpg(thumb, COVER_TW, COVER_TH, 4, small, 85))
                fprintf(stderr, "z4os-shell: 缩略图写入失败 %s\n", thumb);
            data = small; tw = COVER_TW; th = COVER_TH;
        } else {
            data = crop;
        }
    }

    /* 烘圆角 */
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, tw, th, 32, SDL_PIXELFORMAT_ABGR8888);
    if (!su) { stbi_image_free(data); return NULL; }
    unsigned char *dst = (unsigned char *)su->pixels;
    for (int y = 0; y < th; y++)
        memcpy(dst + (size_t)y * su->pitch, data + (size_t)y * tw * 4, (size_t)tw * 4);
    stbi_image_free(data);

    int rr = (int)((tw < th ? tw : th) * 0.11f);
    if (rr < 2) rr = 2;
    for (int y = 0; y < th; y++) {
        for (int x = 0; x < tw; x++) {
            float dx = 0, dy = 0;
            if (x < rr) dx = (float)(rr - x); else if (x >= tw - rr) dx = (float)(x - (tw - rr - 1));
            if (y < rr) dy = (float)(rr - y); else if (y >= th - rr) dy = (float)(y - (th - rr - 1));
            float cov = 1.0f;
            if (dx > 0 && dy > 0) {
                float dd = sqrtf(dx * dx + dy * dy);
                cov = (float)rr - dd;
                if (cov < 0) cov = 0;
                if (cov > 1) cov = 1;
            }
            unsigned char *px = dst + (size_t)y * su->pitch + (size_t)x * 4 + 3;
            *px = (unsigned char)(cov * (float)(*px));
        }
    }
    SDL_Texture *t = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
    if (!t) return NULL;
    int slot = -1;
    for (int i = 0; i < ncov; i++) if (!covc[i].path[0]) { slot = i; break; }
    if (slot < 0) {
        if (ncov < COV_CACHE) slot = ncov++;
        else {
            slot = 0;
            for (int i = 1; i < ncov; i++) if (covc[i].used < covc[slot].used) slot = i;
            SDL_DestroyTexture(covc[slot].t);
        }
    }
    covc[slot].t = t; covc[slot].w = tw; covc[slot].h = th; covc[slot].used = tick;
    snprintf(covc[slot].path, sizeof(covc[slot].path), "%s", path);
    return t;
}


void draw_cover(R r, int radius, const char *path)
{
    SDL_Texture *t = cover_get(path);
    if (!t) { card(r, radius, 0x232a38); return; }
    SDL_Rect d = { r.x, r.y, r.w, r.h };
    SDL_RenderCopy(ren, t, NULL, &d);
}


void cover_title_r(R box, const char *name, int radius)
{
    int th = px(92);
    if (th > box.h) th = box.h;
    SDL_Texture *gt = grad_tex(box.w, th, 225, radius);   /* 圆角必须与封面/底框一致 */
    if (gt) { SDL_Rect d = { box.x, box.y + box.h - th, box.w, th }; SDL_RenderCopy(ren, gt, NULL, &d); }
    char l1[96] = "", l2[96] = "";
    int maxw = box.w - px(18);
    int n = (int)strlen(name), i = 0;
    char *dst = l1;
    while (i < n) {
        int l = utf8_len((unsigned char)name[i]);
        if (l < 1) l = 1;
        char tmp[96];
        snprintf(tmp, sizeof(tmp), "%s%.*s", dst, l, name + i);
        if (dst[0] && text_w(tmp, 14) > maxw) {
            if (dst == l1) { dst = l2; continue; }
            break;
        }
        snprintf(dst, 96, "%s", tmp);
        i += l;
    }
    int dy = l2[0] ? px(52) : px(30);
    if (l2[0]) {
        text(l1, box.x + (box.w - text_w(l1, 14)) / 2, box.y + box.h - dy, 14, 0xffffff);
        text(l2, box.x + (box.w - text_w(l2, 14)) / 2, box.y + box.h - px(30), 14, 0xffffff);
    } else {
        text(l1, box.x + (box.w - text_w(l1, 14)) / 2, box.y + box.h - dy, 14, 0xffffff);
    }
}


void cover_title(R box, const char *name)
{
    cover_title_r(box, name, px(20));
}


/* ---- 缓存归属 API ---- */
void cover_cache_reset(void)
{
    for (int i = 0; i < ncov; i++) if (covc[i].t) { SDL_DestroyTexture(covc[i].t); covc[i].t = NULL; covc[i].path[0] = 0; }
    ncov = 0;
}

int cover_cache_count(void) { return ncov; }
