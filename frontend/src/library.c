/* library —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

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

void xml_tag(const char *s, const char *end, const char *tag, char *out, int n)
{
    out[0] = 0;
    char open[32], close[32];
    snprintf(open, sizeof(open), "<%s>", tag);
    snprintf(close, sizeof(close), "</%s>", tag);
    const char *p = strstr(s, open);
    if (!p || (end && p > end)) return;
    p += strlen(open);
    const char *e = strstr(p, close);
    if (!e || (end && e > end)) return;
    int len = (int)(e - p);
    if (len >= n) len = n - 1;
    memcpy(out, p, len);
    out[len] = 0;
}


void parse_gamelist(const char *path)
{
    LibraryState *z4s_lib = library_state();
    FILE *f = fopen(path, "rb");
    if (!f) return;
    size_t cap = 1 << 20;
    char *buf = (char *)malloc(cap);
    if (!buf) { fclose(f); return; }
    size_t n = fread(buf, 1, cap - 1, f);
    fclose(f);
    buf[n] = 0;
    const char *p = buf;
    while ((p = strstr(p, "<game>")) != NULL) {
        const char *e = strstr(p, "</game>");
        if (!e) break;
        char pv[300], nv[96], iv[260];
        xml_tag(p, e, "path", pv, sizeof(pv));
        xml_tag(p, e, "name", nv, sizeof(nv));
        xml_tag(p, e, "image", iv, sizeof(iv));
        if (pv[0] && z4s_lib->ngl < 256) {
            const char *b = strrchr(pv, '/');
            b = b ? b + 1 : pv;
            ccpy(z4s_lib->glent[z4s_lib->ngl].base, sizeof(z4s_lib->glent[z4s_lib->ngl].base), b);
            snprintf(z4s_lib->glent[z4s_lib->ngl].name, sizeof(z4s_lib->glent[z4s_lib->ngl].name), "%s", nv);
            snprintf(z4s_lib->glent[z4s_lib->ngl].img, sizeof(z4s_lib->glent[z4s_lib->ngl].img), "%s", iv);
            z4s_lib->ngl++;
        }
        p = e + 7;
    }
    free(buf);
}

const Uint32 SYSC[NSYS] = { 0xc45cf0, 0x9696af, 0xb08f5a, 0x9a7ab8, 0x7a5cc8, 0x6f8fc0, 0xc07a5a, 0xd08f4f, 0x5f9f8f, 0xe08a5a, 0xc85a5a, 0x5aa0a0, 0x4fb0a0, 0x4f8fd0, 0x8f8fa8, 0xd0a05a, 0x5a8fb0, 0xc07a7a, 0x7a9ac0, 0xc07ac0, 0xa07ac0, 0x8f6fc0, 0x9f8f6f, 0x6fbf9f };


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


void add_game_ex(const char *sysdir, const char *sys, const char *fname, int check_size)
{
    LibraryState *z4s_lib = library_state();
    {
        char full[512];
        struct stat st;
        snprintf(full, sizeof(full), "%s/%s", sysdir, fname);
        if (stat(full, &st) != 0) return;
        /* 只对普通 ROM 做"跳过空占位"检查；.gdi/.cue/.ccd/.mds 这类光盘描述文件
         * 本身就是几十字节的文本（GDI 只有 87 字节），不能按大小过滤 */
        if (check_size && st.st_size < 4096) return;
    }
    if (z4s_lib->ngames >= MAX_GAMES) return;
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

    for (int i = 0; i < z4s_lib->ngl; i++) {
        if (strcasecmp(z4s_lib->glent[i].base, fname) == 0) {
            if (z4s_lib->glent[i].name[0]) utf8_display(z4s_lib->glent[i].name, g->name, sizeof(g->name));
            if (z4s_lib->glent[i].img[0]) {
                if (z4s_lib->glent[i].img[0] == '/')
                    ccpy(g->img, sizeof(g->img), z4s_lib->glent[i].img);
                else
                    snprintf(g->img, sizeof(g->img), "%s/%s", sysdir,
                             z4s_lib->glent[i].img[0] == '.' ? z4s_lib->glent[i].img + 2 : z4s_lib->glent[i].img);
            }
            break;
        }
    }
    if (!g->img[0]) {
        const char *dirs[] = { "media", "images", "covers", ".", NULL };
        const char *e = strrchr(fname, '.');
        char stem[128];
        snprintf(stem, sizeof(stem), "%s", fname);
        if (e) stem[e - fname] = 0;
        for (int i = 0; dirs[i] && !g->img[0]; i++) {
            const char *cand[4] = { ".png", ".jpg", ".PNG", ".JPG" };
            for (int k = 0; k < 4 && !g->img[0]; k++) {
                char p[300];
                snprintf(p, sizeof(p), "%s/%s/%s%s", sysdir, dirs[i], stem, cand[k]);
                if (access(p, R_OK) == 0) snprintf(g->img, sizeof(g->img), "%s", p);
            }
        }
    }
    z4s_lib->ngames++;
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
    const char *dirs[] = { "media", "images", ".", NULL };
    const char *cand[4] = { ".png", ".jpg", ".PNG", ".JPG" };
    for (int i = 0; dirs[i] && !g->img[0]; i++) {
        for (int k = 0; k < 4 && !g->img[0]; k++) {
            char p2[400];
            snprintf(p2, sizeof(p2), "%s/%s/%s%s", sysdir, dirs[i], dname, cand[k]);
            if (access(p2, R_OK) == 0) snprintf(g->img, sizeof(g->img), "%s", p2);
        }
    }
}

/* ---------------- Ports / APPS（PortMaster 约定）----------------
 * 目录结构：<dir>/config.json + 启动脚本（config.launch → launch.sh → 任意 *.sh）
 * config.json 支持字段：label（显示名）、icon（图标）、launch（脚本）、needs（kms|wayland）
 * 说明：这条约定同时适用于 PortMaster 的 ports 和用户自己放的 APPS。 */

