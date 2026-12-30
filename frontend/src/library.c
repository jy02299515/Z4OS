/* library —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "cover_index.h"

/* 判断是否为合法 UTF-8（GBK 文件名会出现非法序列） */
int utf8_valid(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if (*p < 0x80) { p++; continue; }
        int n;
        if ((*p & 0xE0) == 0xC0) { n = 1; if (*p < 0xC2) return 0; }
        else if ((*p & 0xF0) == 0xE0) n = 2;
        else if ((*p & 0xF8) == 0xF0) { n = 3; if (*p > 0xF4) return 0; }
        else return 0;
        p++;
        for (int i = 0; i < n; i++, p++)
            if ((*p & 0xC0) != 0x80) return 0;
    }
    return 1;
}

/* GBK 双字节 → Unicode 码点；返回 0 表示无效 */
static unsigned gbk_uni(unsigned char l, unsigned char t)
{
    if (l < 0x81 || l > 0xFE) return 0;
    if (t < 0x40 || t > 0xFE || t == 0x7F) return 0;
    int idx = (l - 0x81) * 190 + (t < 0x7F ? t - 0x40 : t - 0x80 + 63);
    return GBK_UNI[idx];
}

static char *put_utf8(char *o, char *end, unsigned cp)
{
    if (cp < 0x80) { if (o < end) *o++ = (char)cp; }
    else if (cp < 0x800) {
        if (o + 1 < end) { *o++ = (char)(0xC0 | (cp >> 6)); *o++ = (char)(0x80 | (cp & 0x3F)); }
    } else {
        if (o + 2 < end) {
            *o++ = (char)(0xE0 | (cp >> 12));
            *o++ = (char)(0x80 | ((cp >> 6) & 0x3F));
            *o++ = (char)(0x80 | (cp & 0x3F));
        }
    }
    return o;
}

/* 显示名：合法 UTF-8 原样；否则按 GBK 解码（系统没有 gconv，自带表）。
 * 只用于显示，ROM 路径仍用原始字节。 */
void utf8_display(const char *in, char *out, size_t n)
{
    if (!n) return;
    if (utf8_valid(in)) { ccpy(out, n, in); return; }
    const unsigned char *p = (const unsigned char *)in;
    char *o = out, *end = out + n - 1;
    while (*p) {
        if (*p < 0x80) { *o++ = (char)*p++; continue; }
        if (*p == 0x80) { o = put_utf8(o, end, 0x20AC); p++; continue; }
        if (p[1]) {
            unsigned u = gbk_uni(p[0], p[1]);
            if (u) { o = put_utf8(o, end, u); p += 2; continue; }
        }
        *o++ = '?';
        p++;
    }
    *o = 0;
}

/* 在 [s,end) 范围内查找 needle（不越过 end）。
 * 旧实现用 strstr(s, open) 扫到整个 buffer 末尾：缺 <image> 的 game 条目
 * 会把后面所有条目再扫一遍 → 4500 条 no-image gamelist 变成 ~5GB 扫描。 */
static const char *bounded_strstr(const char *s, const char *end, const char *needle)
{
    size_t nl = strlen(needle);
    if (nl == 0) return s;
    const char *q = s;
    while (q + nl <= end) {
        const char *r = (const char *)memchr(q, needle[0], (size_t)(end - q - nl + 1));
        if (!r) return NULL;
        if (memcmp(r, needle, nl) == 0) return r;
        q = r + 1;
    }
    return NULL;
}

void xml_tag(const char *s, const char *end, const char *tag, char *out, int n)
{
    out[0] = 0;
    char open[32], close[32];
    snprintf(open, sizeof(open), "<%s>", tag);
    snprintf(close, sizeof(close), "</%s>", tag);
    const char *lim = end ? end : s + strlen(s);
    const char *p = bounded_strstr(s, lim, open);
    if (!p) return;
    p += strlen(open);
    const char *e = bounded_strstr(p, lim, close);
    if (!e) return;
    int len = (int)(e - p);
    if (len >= n) len = n - 1;
    memcpy(out, p, len);
    out[len] = 0;
}


static int glent_cmp(const void *a, const void *b)
{
    return strcasecmp(((const GLent *)a)->base, ((const GLent *)b)->base);
}

static int glent_find(const LibraryState *z4s_lib, const char *base)
{
    int lo = 0, hi = z4s_lib->ngl - 1;
    while (lo <= hi) {
        int mid = lo + (hi - lo) / 2;
        int c = strcasecmp(z4s_lib->glent[mid].base, base);
        if (c == 0) return mid;
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return -1;
}

/* gamelist.xml 全量读取 + 动态条目。
 * 旧版硬上限 256 条、只读 1MB：XF55H 的 sfc/gamelist.xml 有 4500 条 1.15MB，
 * 第 257 条起全被丢弃 → 剩下几千个游戏逐个走 16 次 FAT access()，启动 2~3 分钟。 */
#define GL_READ_MAX (64u * 1024u * 1024u)
#define GL_ENT_MAX 32768

void parse_gamelist(const char *path)
{
    LibraryState *z4s_lib = library_state();
    z4s_lib->ngl = 0;
    FILE *f = fopen(path, "rb");
    if (!f) return;

    size_t cap = 0;
    if (fseek(f, 0, SEEK_END) == 0) {
        long sz = ftell(f);
        if (sz > 0) cap = (size_t)sz + 1;
        fseek(f, 0, SEEK_SET);
    }
    if (cap == 0) cap = 1 << 20;
    if (cap > GL_READ_MAX) cap = GL_READ_MAX;
    char *buf = (char *)malloc(cap);
    if (!buf) { fclose(f); return; }
    size_t n = fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;

    const char *p = buf;
    while ((p = strstr(p, "<game>")) != NULL) {
        const char *e = strstr(p, "</game>");
        if (!e) break;
        char pv[512], nv[128], iv[512];
        xml_tag(p, e, "path", pv, sizeof(pv));
        xml_tag(p, e, "name", nv, sizeof(nv));
        xml_tag(p, e, "image", iv, sizeof(iv));
        if (pv[0]) {
            if (z4s_lib->ngl >= GL_ENT_MAX) {
                fprintf(stderr, "z4os-shell: gamelist %s 超过 %d 条，后部忽略\n", path, GL_ENT_MAX);
                break;
            }
            if (z4s_lib->ngl >= z4s_lib->glcap) {
                int nc = z4s_lib->glcap ? z4s_lib->glcap * 2 : 1024;
                if (nc > GL_ENT_MAX) nc = GL_ENT_MAX;
                GLent *ng = (GLent *)realloc(z4s_lib->glent, (size_t)nc * sizeof(GLent));
                if (!ng) { fprintf(stderr, "z4os-shell: gamelist 内存不足（%d 条）\n", z4s_lib->ngl); break; }
                z4s_lib->glent = ng;
                z4s_lib->glcap = nc;
            }
            const char *b = strrchr(pv, '/');
            b = b ? b + 1 : pv;
            GLent *ge = &z4s_lib->glent[z4s_lib->ngl];
            ccpy(ge->base, sizeof(ge->base), b);
            snprintf(ge->name, sizeof(ge->name), "%s", nv);
            snprintf(ge->img, sizeof(ge->img), "%s", iv);
            z4s_lib->ngl++;
        }
        p = e + 7;
    }
    free(buf);
    if (z4s_lib->ngl > 1) qsort(z4s_lib->glent, (size_t)z4s_lib->ngl, sizeof(GLent), glent_cmp);
    if (z4s_lib->ngl > 0)
        fprintf(stderr, "z4os-shell: gamelist %s: %d 条（%zu 字节）\n", path, z4s_lib->ngl, n);
}

const Uint32 SYSC[NSYS] = {
    0xc45cf0, 0x4fb0a0, 0xc85a5a, 0x5aa0a0, 0xb08f5a, 0x4f8fd0,
    0x9a7ab8, 0x6f8fc0, 0x7a5cc8, 0x5f9f8f, 0xe08a5a, 0xd08f4f,
    0x8a7be0, 0xd0a05a, 0xc07a5a, 0x8f8fa8, 0x9696af, 0x5a8fb0,
    0xc07a7a, 0x7a9ac0, 0xc07ac0, 0xa07ac0, 0x8f6fc0, 0x9f8f6f,
    0x6fbf9f
};


int has_rom_ext(const char *name)
{
    static const char *exts[] = {
        ".gba", ".gbc", ".gb", ".sfc", ".smc", ".nes", ".md", ".gen", ".bin",
        ".cue", ".iso", ".cso", ".chd", ".pbp", ".m3u", ".n64", ".z64", ".nds", ".pce", ".gg",
        ".sms", ".zip", ".swf",
        /* 光盘镜像：Dreamcast 常见 .cdi/.gdi，PCECD/土星偶见 .ccd/.mds/.mdf */
        ".cdi", ".gdi", ".ccd", ".mds", ".mdf",
        /* GC/Wii（Dolphin）：压缩镜像与可执行格式 */
        ".rvz", ".wbfs", ".gcm", ".dol", ".elf", ".wad", ".gcz",
        /* 3DS（Azahar）：.3ds/.cci 是卡带镜像，.cia 是安装包 */
        ".3ds", ".cci", ".cia", NULL
    };
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    for (int i = 0; exts[i]; i++)
        if (strcasecmp(dot, exts[i]) == 0) return 1;
    return 0;
}


int dir_has_file(const char *dir, const char *name)
{
    char p[400];
    snprintf(p, sizeof(p), "%s/%s", dir, name);
    return access(p, R_OK) == 0;
}

/* 目录里是否有某个扩展名的文件（Flash 游戏用） */

int dir_has_ext(const char *dir, const char *ext)
{
    DIR *d = opendir(dir);
    if (!d) return 0;
    struct dirent *e;
    int found = 0;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        const char *dot = strrchr(e->d_name, '.');
        if (dot && strcasecmp(dot, ext) == 0) { found = 1; break; }
    }
    closedir(d);
    return found;
}

/* 按标志文件判定游戏引擎（与所在目录名无关，方便任意摆放） */

const char *detect_engine(const char *path)
{
    /* Ren'Py：game/script.rpyc、renpy/ 目录、*.rpa 归档 */
    if (dir_has_file(path, "game/script.rpyc") || dir_has_file(path, "game/script.rpy") ||
        dir_has_file(path, "renpy/common/00start.rpy") || dir_has_ext(path, ".rpa"))
        return "renpy";
    /* KiriKiri2：data.xp3 / *.xp3 / startup.tjs */
    if (dir_has_file(path, "data.xp3") || dir_has_file(path, "startup.tjs") ||
        dir_has_ext(path, ".xp3"))
        return "krkr";
    if (dir_has_file(path, "package.json") || dir_has_file(path, "www/package.json") ||
        dir_has_file(path, "nw/package.json"))
        return "rpgmk-mv";                  /* NW.js / RPG Maker MV */
    if (dir_has_file(path, "Game.ini") || dir_has_file(path, "game.ini") ||
        dir_has_file(path, "Game.rgss3a") || dir_has_file(path, "Game.rgssad"))
        return "mkxp";                      /* RPG Maker XP/VX/VX Ace */
    if (dir_has_file(path, "nscript.dat") || dir_has_file(path, "nscript.___") ||
        dir_has_file(path, "0.txt"))
        return "ons";                       /* ONScripter */
    if (dir_has_file(path, "RPG_RT.ldb") || dir_has_file(path, "RPG_RT.ini"))
        return "easyrpg";                   /* RPG Maker 2000/2003 */
    if (dir_has_ext(path, ".swf"))
        return "flash";                     /* Flash */
    return NULL;
}

/* 目录型游戏（RPG Maker / ONS / NW.js / Flash）：按标志文件识别 */

/* 整个目录算一个游戏（rom 就是目录路径） */

static int ci_has(const char *hay, const char *needle)
{
    if (!needle[0]) return 1;
    size_t nl = strlen(needle);
    for (const char *p = hay; *p; p++) {
        size_t i = 0;
        while (i < nl && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == nl) return 1;
    }
    return 0;
}


/* 搜索匹配：原文子串（忽略大小写）或拼音首字母子串。
 * 例：塞尔达 → "sed"；超级马里奥 → "cjmwa"；Super Mario → "supermario"。 */
int search_match(const char *name, const char *q)
{
    if (!name || !q || !q[0]) return 1;
    if (ci_has(name, q)) return 1;

    char ini[256];
    size_t n = 0;
    const unsigned char *p = (const unsigned char *)name;
    while (*p && n + 2 < sizeof(ini)) {
        if (*p < 0x80) {
            if (isalnum(*p)) ini[n++] = (char)tolower(*p);
            p++;
            continue;
        }
        unsigned cp = 0;
        int len = 0;
        if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; len = 2; }
        else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; len = 3; }
        else if ((*p & 0xF8) == 0xF0) { cp = *p & 0x07; len = 4; }
        else { p++; continue; }
        if (len > 1) {
            for (int i = 1; i < len; i++) {
                if ((p[i] & 0xC0) != 0x80) { len = 0; break; }
                cp = (cp << 6) | (p[i] & 0x3F);
            }
        }
        if (len == 0) { p++; continue; }
        if (cp >= 0x3400 && cp <= 0x9FFF) {
            unsigned char v = PY_INIT[cp - 0x3400];
            if (v) ini[n++] = (char)('a' + v - 1);
        }
        p += len;
    }
    ini[n] = 0;
    return ci_has(ini, q);
}


void add_game_dir(const char *sysdir, const char *sys, const char *dname)
{
    LibraryState *z4s_lib = library_state();
    if (z4s_lib->ngames >= MAX_GAMES) return;
    Game *g = &z4s_lib->games[z4s_lib->ngames];
    snprintf(g->rom, sizeof(g->rom), "%s/%s", sysdir, dname);
    snprintf(g->sys, sizeof(g->sys), "%s", sys);
    /* 分类看所在目录（sys），启动看识别出的引擎（eng） */
    {
        const char *eng = detect_engine(g->rom);
        snprintf(g->eng, sizeof(g->eng), "%s", eng ? eng : sys);
    }
    utf8_display(dname, g->name, sizeof(g->name));
    g->img[0] = 0;   /* 封面改为绘制时按需查找（cover_find），避免启动时几万次 stat */
    z4s_lib->ngames++;
}


static void add_game_commit(const char *sysdir, const char *sys, const char *fname)
{
    LibraryState *z4s_lib = library_state();
    if (z4s_lib->ngames >= MAX_GAMES) return;
    if (!library_games_ensure(z4s_lib->ngames + 1)) return;
    Game *g = &z4s_lib->games[z4s_lib->ngames];
    snprintf(g->rom, sizeof(g->rom), "%s/%s", sysdir, fname);
    snprintf(g->sys, sizeof(g->sys), "%s", sys);
    snprintf(g->eng, sizeof(g->eng), "%s", sys);
    char base[128];
    snprintf(base, sizeof(base), "%s", fname);
    char *dot = strrchr(base, '.');
    if (dot) *dot = 0;
    utf8_display(base, g->name, sizeof(g->name));
    g->img[0] = 0;

    int gi = glent_find(z4s_lib, fname);
    if (gi >= 0) {
        if (z4s_lib->glent[gi].name[0]) utf8_display(z4s_lib->glent[gi].name, g->name, sizeof(g->name));
        if (z4s_lib->glent[gi].img[0]) {
            if (z4s_lib->glent[gi].img[0] == '/')
                ccpy(g->img, sizeof(g->img), z4s_lib->glent[gi].img);
            else {
                const char *rel = z4s_lib->glent[gi].img[0] == '.' ? z4s_lib->glent[gi].img + 2
                                                                 : z4s_lib->glent[gi].img;
                size_t dl = strlen(sysdir);
                if (dl + 1 < sizeof(g->img)) {
                    memcpy(g->img, sysdir, dl);
                    g->img[dl] = '/';
                    ccpy(g->img + dl + 1, sizeof(g->img) - dl - 1, rel);
                }
            }
        }
    }
    if (!g->img[0]) {
        /* 封面兜底：走 cover_index（每目录一次 readdir，内存查表），
         * 不再对 FAT 做 4 目录 × 4 扩展名 = 16 次 access()。 */
        char stem[256];
        snprintf(stem, sizeof(stem), "%s", fname);
        char *dot = strrchr(stem, '.');
        if (dot) *dot = 0;
        cover_index_lookup(sysdir, stem, g->img, sizeof(g->img));
    }
    z4s_lib->ngames++;
}

/* ---------- gamelist 自动补全 ----------
 * 每次扫描完某机种后调用：把本次实际显示的游戏（m3u 隐藏分盘不在 games 内）与已有
 * gamelist.xml 对比，只为缺少的 basename 追加 <game><path><name>；已有文件内容原样保留
 * （中文名、<image>、注释、排序、未知标签一个字节不动），只在最后一个 </gameList> 前插入。
 * 新 ROM → 自动出现骨架条目（name=当前显示名，方便后续在 gamelist 里改中文名）；
 * 删除 ROM 不自动删旧条目（无害，避免误删已改好的名字）。Z4OS_GAMELIST_AUTO=0 可关闭。 */

static void xml_escape_text(const char *in, char *out, size_t n)
{
    if (!n) return;
    size_t o = 0;
    for (; *in && o + 1 < n; in++) {
        const char *r = NULL;
        switch (*in) {
        case '&': r = "&amp;"; break;
        case '<': r = "&lt;"; break;
        case '>': r = "&gt;"; break;
        case '"': r = "&quot;"; break;
        case '\'': r = "&apos;"; break;
        default: break;
        }
        if (r) {
            size_t rl = strlen(r);
            if (o + rl >= n) break;
            memcpy(out + o, r, rl); o += rl;
        } else {
            out[o++] = *in;
        }
    }
    out[o] = 0;
}

static void gl_append(char **buf, size_t *len, size_t *cap, const char *s)
{
    size_t l = strlen(s);
    if (*len + l + 1 > *cap) {
        size_t nc = *cap ? *cap * 2 : 8192;
        while (nc < *len + l + 1) nc *= 2;
        char *nb = (char *)realloc(*buf, nc);
        if (!nb) return;
        *buf = nb; *cap = nc;
    }
    memcpy(*buf + *len, s, l);
    *len += l; (*buf)[*len] = 0;
}

void gamelist_auto_add(const char *sysdir, const char *gl_path, int first_game, int last_game)
{
    LibraryState *z4s_lib = library_state();
    const char *ae = getenv("Z4OS_GAMELIST_AUTO");
    if (ae && !strcmp(ae, "0")) return;
    if (last_game <= first_game || z4s_lib->ngl >= GL_ENT_MAX) return;

    int total = last_game - first_game;
    const char **bases = (const char **)calloc((size_t)total, sizeof(char *));
    if (!bases) return;
    int nb = 0;
    char *add = NULL;
    size_t alen = 0, acap = 0;
    for (int i = first_game; i < last_game; i++) {
        Game *g = &z4s_lib->games[i];
        const char *rom = g->rom;
        const char *base = strrchr(rom, '/');
        base = base ? base + 1 : rom;
        if (glent_find(z4s_lib, base) >= 0) continue;
        int dup = 0;
        for (int k = 0; k < nb; k++)
            if (!strcasecmp(bases[k], base)) { dup = 1; break; }
        if (dup) continue;
        bases[nb++] = base;

        size_t dl = strlen(sysdir);
        const char *rel = rom;
        if (!strncmp(rom, sysdir, dl) && rom[dl] == '/') rel = rom + dl + 1;
        char rawpath[1024], rawname[256];
        snprintf(rawpath, sizeof(rawpath), "./%s", rel);
        ccpy(rawname, sizeof(rawname), g->name[0] ? g->name : base);
        char epath[4096], ename[1024];
        xml_escape_text(rawpath, epath, sizeof(epath));
        xml_escape_text(rawname, ename, sizeof(ename));
        char entry[6144];
        snprintf(entry, sizeof(entry),
                 "  <game>\n    <path>%s</path>\n    <name>%s</name>\n  </game>\n",
                 epath, ename);
        gl_append(&add, &alen, &acap, entry);
    }
    free(bases);
    if (!add || nb == 0) { free(add); return; }

    char *orig = NULL;
    size_t olen = 0;
    FILE *fi = fopen(gl_path, "rb");
    if (fi) {
        if (fseek(fi, 0, SEEK_END) == 0) {
            long sz = ftell(fi);
            if (sz > 0 && (unsigned long)sz <= GL_READ_MAX) {
                olen = (size_t)sz;
                orig = (char *)malloc(olen + 1);
                if (orig) {
                    fseek(fi, 0, SEEK_SET);
                    if (fread(orig, 1, olen, fi) != olen) { free(orig); orig = NULL; olen = 0; }
                    else orig[olen] = 0;
                }
            }
        }
        fclose(fi);
        if (!orig) {
            fprintf(stderr, "z4os-shell: gamelist auto %s: 已有文件读取失败/过大，跳过\n", gl_path);
            free(add); return;
        }
    }

    char *close = NULL;
    if (orig) {
        for (char *q = orig; (q = strstr(q, "</gameList>")) != NULL; q += 11) close = q;
        if (!close) {
            fprintf(stderr, "z4os-shell: gamelist auto %s: 找不到 </gameList>，跳过（不破坏原文件）\n", gl_path);
            free(orig); free(add); return;
        }
    }

    char tmp[1200];
    snprintf(tmp, sizeof(tmp), "%s/.gamelist-auto.tmp.%d", sysdir, (int)getpid());
    FILE *fo = fopen(tmp, "wb");
    if (!fo) {
        fprintf(stderr, "z4os-shell: gamelist auto %s: 无法写临时文件（只读？），跳过\n", gl_path);
        free(orig); free(add); return;
    }
    int ok = 1;
    if (orig) {
        size_t pre = (size_t)(close - orig);
        if (pre && fwrite(orig, 1, pre, fo) != pre) ok = 0;
        if (ok && pre && orig[pre - 1] != '\n') fputc('\n', fo);
        if (ok && fwrite(add, 1, alen, fo) != alen) ok = 0;
        if (ok && fwrite(close, 1, strlen(close), fo) != strlen(close)) ok = 0;
    } else {
        static const char hdr[] = "<?xml version=\"1.0\"?>\n<gameList>\n";
        static const char end[] = "</gameList>\n";
        if (fwrite(hdr, 1, sizeof(hdr) - 1, fo) != sizeof(hdr) - 1) ok = 0;
        if (ok && fwrite(add, 1, alen, fo) != alen) ok = 0;
        if (ok && fwrite(end, 1, sizeof(end) - 1, fo) != sizeof(end) - 1) ok = 0;
    }
    if (fclose(fo) != 0) ok = 0;
    if (!ok || rename(tmp, gl_path) != 0) {
        unlink(tmp);
        fprintf(stderr, "z4os-shell: gamelist auto %s: 写入失败，原文件未改\n", gl_path);
    } else {
        fprintf(stderr, "z4os-shell: gamelist auto %s: +%d 条（原 %d 条；已有名字/图片保留）\n", gl_path, nb, z4s_lib->ngl);
    }
    free(orig);
    free(add);
}

void add_game_ex(const char *sysdir, const char *sys, const char *fname, int check_size)
{
    {
        char full[512];
        struct stat st;
        snprintf(full, sizeof(full), "%s/%s", sysdir, fname);
        if (stat(full, &st) != 0) return;
        /* 只对普通 ROM 做"跳过空占位"检查；.gdi/.cue/.ccd/.mds 这类光盘描述文件
         * 本身就是几十字节的文本（GDI 只有 87 字节），不能按大小过滤 */
        if (check_size && st.st_size < 4096) return;
    }
    add_game_commit(sysdir, sys, fname);
}

/* scan_sys_dir 专用：FAT32 上每次 stat() 都要线性扫目录项，不能对每个 ROM 做。
 * d_type 已知是普通文件时不带 size（have_size=0）：
 *   - gamelist 匹配到的 ROM 直接加入（gamelist 就是权威列表，免 4KB 空占位检查）；
 *   - 不在 gamelist 的 ROM 才 stat 一次做空占位过滤。
 * d_type==DT_UNKNOWN/符号链接等回退路径已 stat 过，带 size 进来。 */
void add_game_scan(const char *sysdir, const char *sys, const char *fname, int have_size, long long size)
{
    LibraryState *z4s_lib = library_state();
    if (z4s_lib->ngames >= MAX_GAMES) return;
    /* m3u 播放列表本身就是几十字节文本：不能按“<4KB 空占位”过滤掉 */
    int is_m3u = 0;
    {
        const char *dot = strrchr(fname, '.');
        if (dot && !strcasecmp(dot, ".m3u")) is_m3u = 1;
    }
    if (!is_m3u) {
        if (have_size) {
            if (size < 4096) return;
        } else if (glent_find(z4s_lib, fname) < 0) {
            char full[512];
            struct stat st;
            snprintf(full, sizeof(full), "%s/%s", sysdir, fname);
            if (stat(full, &st) != 0 || st.st_size < 4096) return;
        }
    }
    add_game_commit(sysdir, sys, fname);
}

/* 光盘游戏常见"一个目录 = 一个游戏"（GDI/CUE 需要同目录的 track 文件）：
 *   ROM/dc/鸦-Karous/disc.gdi + track01.bin ...
 * 这里把它当一个游戏加入，名字和封面都用目录名（而不是内层的 disc.gdi）。 */

void add_game(const char *sysdir, const char *sys, const char *fname)
{
    add_game_ex(sysdir, sys, fname, 1);
}


void add_disc_dir(const char *sysdir, const char *sys, const char *dname)
{
    LibraryState *z4s_lib = library_state();
    char dpath[400];
    snprintf(dpath, sizeof(dpath), "%s/%s", sysdir, dname);
    DIR *sd = opendir(dpath);
    if (!sd) return;
    char found[200] = "";
    struct dirent *se;
    while ((se = readdir(sd)) != NULL) {
        if (se->d_name[0] == '.') continue;
        const char *dot = strrchr(se->d_name, '.');
        if (!dot) continue;
        if (!strcasecmp(dot, ".gdi") || !strcasecmp(dot, ".cue") ||
            !strcasecmp(dot, ".chd") || !strcasecmp(dot, ".cdi") ||
            !strcasecmp(dot, ".ccd") || !strcasecmp(dot, ".mds")) {
            ccpy(found, sizeof(found), se->d_name);
            break;
        }
    }
    closedir(sd);
    if (!found[0]) return;

    char rel[300];
    snprintf(rel, sizeof(rel), "%s/%s", dname, found);
    int before = z4s_lib->ngames;
    add_game_ex(sysdir, sys, rel, 0);   /* 光盘描述文件不做大小检查 */
    if (z4s_lib->ngames <= before) return;

    Game *g = &z4s_lib->games[z4s_lib->ngames - 1];
    utf8_display(dname, g->name, sizeof(g->name));
    g->img[0] = 0;
    /* 封面兜底：走 cover_index 内存索引（不再逐个 access()） */
    cover_index_lookup(sysdir, dname, g->img, sizeof(g->img));
}

/* ---------------- Ports / APPS（PortMaster 约定）----------------
 * 目录结构：<dir>/config.json + 启动脚本（config.launch → launch.sh → 任意 *.sh）
 * config.json 支持字段：label（显示名）、icon（图标）、launch（脚本）、needs（kms|wayland）
 * 说明：这条约定同时适用于 PortMaster 的 ports 和用户自己放的 APPS。 */

