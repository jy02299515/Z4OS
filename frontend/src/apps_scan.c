/* apps_scan —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "cover_index.h"
#include "game_sort.h"

void soft_add(const char *label, const char *sub, const char *script,
                     const char *needs)
{
    LibraryState *z4s_lib = library_state();
    if (z4s_lib->nsofts >= MAX_SOFTS) return;
    if (script && script[0] && access(script, X_OK) != 0) return;
    Soft *s = &z4s_lib->softs[z4s_lib->nsofts++];
    {
        char disp[64];
        utf8_display(label, disp, sizeof(disp));
        snprintf(s->label, sizeof(s->label), "%s", disp);
    }
    snprintf(s->sub, sizeof(s->sub), "%s", sub ? sub : "");
    snprintf(s->script, sizeof(s->script), "%s", script ? script : "");
    snprintf(s->needs, sizeof(s->needs), "%s", (needs && needs[0]) ? needs : "wayland");
}

/* 唯一被内置条目取代的旧卡软入口：label 精确等于 "Moonlight"（且内置 Moonlight 确实已注册）。
 * 其它内置（PortMaster / OldBits）不参与抑制：旧卡同名条目保持原行为（可与内置并存），
 * 不误伤其它 APPS 条目（2026-12-24 仓库 review：不能按“所有早先内置 label”泛化跳过）。 */
static int g_builtin_moonlight;

/* ROM 卡 APPS/ 下的软件（与 ports 同一套 config.json 约定） */

void scan_apps_dir(const char *base)
{
    LibraryState *z4s_lib = library_state();
    DIR *d = opendir(base);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char dir[400];
        snprintf(dir, sizeof(dir), "%s/%s", base, e->d_name);
        struct stat st;
        if (stat(dir, &st) != 0 || !S_ISDIR(st.st_mode)) continue;
        char cfg[512], buf[2048];
        snprintf(cfg, sizeof(cfg), "%s/config.json", dir);
        buf[0] = 0;
        FILE *f = fopen(cfg, "r");
        if (f) { size_t n = fread(buf, 1, sizeof(buf) - 1, f); buf[n] = 0; fclose(f); }
        char label[64] = "", launch[128] = "", needs[16] = "", icon[200] = "";
        json_field(buf, "label", label, sizeof(label));
        json_field(buf, "launch", launch, sizeof(launch));
        json_field(buf, "needs", needs, sizeof(needs));
        json_field(buf, "icon", icon, sizeof(icon));
        char script[400];
        port_find_script(dir, launch, script, sizeof(script));
        if (!script[0]) continue;
        if (g_builtin_moonlight && label[0] && strcmp(label, "Moonlight") == 0) {
            fprintf(stderr, "z4os-shell: skip legacy APPS soft label=[%s] dir=%s (builtin Moonlight takes precedence)\n",
                    label, dir);
            continue;
        }
        int _nb = z4s_lib->nsofts;
        soft_add(label[0] ? label : e->d_name, "APPS", script, needs);
        if (z4s_lib->nsofts == _nb) continue;      /* 没加成功（脚本不可执行），别给上一个设图标 */
        /* 图标：config.json 的 icon（相对应用目录）→ 否则 <dir>/icon.png */
        char ip[768] = "";
        if (icon[0]) {          /* config.json 显式指定优先 */
            if (icon[0] == '/') snprintf(ip, sizeof(ip), "%s", icon);
            else snprintf(ip, sizeof(ip), "%s/%s", dir, icon);
        }
        if (ip[0] == 0 || access(ip, R_OK) != 0) {
            /* 自动发现：<启动脚本同名>.<ext> → icon.<ext> → <目录名>.<ext> */
            const char *exts[] = { "png", "jpg", "jpeg", "webp" };
            char stem[128] = "";
            if (launch[0]) {
                snprintf(stem, sizeof(stem), "%s", launch);
                char *dot = strrchr(stem, '.');
                if (dot) *dot = 0;
            }
            const char *bn = strrchr(dir, '/');
            bn = bn ? bn + 1 : dir;
            for (unsigned ei = 0; ei < sizeof(exts)/sizeof(exts[0]) && access(ip, R_OK) != 0; ei++) {
                if (stem[0]) snprintf(ip, sizeof(ip), "%s/%s.%s", dir, stem, exts[ei]);
                if (access(ip, R_OK) != 0) snprintf(ip, sizeof(ip), "%s/icon.%s", dir, exts[ei]);
                if (access(ip, R_OK) != 0) {
                    ccpy(ip, sizeof(ip), dir);
                    size_t _l = strlen(ip);
                    if (_l + 1 < sizeof(ip)) { ip[_l++] = '/'; ip[_l] = 0; }
                    ccpy(ip + _l, sizeof(ip) - _l, bn);
                    _l = strlen(ip);
                    if (_l + 1 < sizeof(ip)) { ip[_l++] = '.'; ip[_l] = 0; }
                    ccpy(ip + _l, sizeof(ip) - _l, exts[ei]);
                }
            }
        }
        if (access(ip, R_OK) == 0 && z4s_lib->nsofts > _nb)
            snprintf(z4s_lib->softs[z4s_lib->nsofts-1].icon, sizeof(z4s_lib->softs[z4s_lib->nsofts-1].icon), "%s", ip);
    }
    closedir(d);
}



void scan_softs(void)
{
    LibraryState *z4s_lib = library_state();
    z4s_lib->nsofts = 0;
    int _before = z4s_lib->nsofts;
    soft_add("PortMaster", "移植游戏管理", "/apps/emulators/portmaster/run.sh", "wayland");
    if (z4s_lib->nsofts > _before && access("/apps/assets/icons/portmaster.png", R_OK) == 0)
        snprintf(z4s_lib->softs[z4s_lib->nsofts-1].icon, sizeof(z4s_lib->softs[z4s_lib->nsofts-1].icon), "%s", "/apps/assets/icons/portmaster.png");
    _before = z4s_lib->nsofts;
    soft_add("OldBits Hub", "静态重编译", "/media/roms/ports/OldBitsHub/run-ui.sh", "wayland");
    if (z4s_lib->nsofts > _before && access("/apps/assets/icons/oldbits.png", R_OK) == 0)
        snprintf(z4s_lib->softs[z4s_lib->nsofts-1].icon, sizeof(z4s_lib->softs[z4s_lib->nsofts-1].icon), "%s", "/apps/assets/icons/oldbits.png");
    g_builtin_moonlight = 0;
    _before = z4s_lib->nsofts;
    soft_add("Moonlight", "PC 串流", "/apps/emulators/moonlight/run.sh", "kms");
    if (z4s_lib->nsofts > _before) {
        g_builtin_moonlight = 1;
        if (access("/apps/emulators/moonlight/z4os-app/icon.jpg", R_OK) == 0)
            snprintf(z4s_lib->softs[z4s_lib->nsofts-1].icon, sizeof(z4s_lib->softs[z4s_lib->nsofts-1].icon), "%s", "/apps/emulators/moonlight/z4os-app/icon.jpg");
    }
    scan_apps_dir("/media/roms/APPS");
    for (int i = 0; i < z4s_lib->nsofts; i++)
        fprintf(stderr, "z4os-shell: soft[%d] label=[%s] exec=%d script=%s\n",
                i, z4s_lib->softs[i].label, access(z4s_lib->softs[i].script, X_OK) == 0, z4s_lib->softs[i].script);
    fprintf(stderr, "z4os-shell: %d 个软件入口\n", z4s_lib->nsofts);
}

/* 启动一个脚本型应用（port / APPS 共用）：写 launch.json + launch.sh 后让出 */

/* ---------------- 多碟 m3u：m3u 当一张卡；隐藏被它引用的分盘/子目录 ----------------
 * 约定（与 Batocera/muOS 等类似的简单布局）：
 *   psx/生化危机 2.m3u        <- 列表：生化危机 2 A.cue / 生化危机 2 B.cue
 *   psx/生化危机 2 A.cue + .bin ...
 * 同目录里被 m3u 引用的 cue/chd/bin（按 stem 匹配）不再单独显示；m3u 引用的子目录也不单独显示。
 * 支持分盘放隐藏目录（. / _ 开头）或普通子目录（目录本身会被隐藏）；m3u 可放同目录。
 * 只处理当前目录下的 m3u（不解析 m3u 嵌套目录）= 常见布局；m3u 自己是 <4KB，由 add_game_scan 放行。
 * 限制（未处理）：只按“同 stem”隐藏分盘——支持单 bin+cue（如 RE2）或单文件 chd；
 * 若 cue 为多轨、TrackNN.bin 为独立文件，这些 bin 可能仍单独显示（不解析 cue 的 FILE/TRACK 列表）；
 * m3u 放游戏子目录内（ES-DE 式 .m3u 目录）也未支持。 */
#define MD_IGN_MAX 64
static int md_ext_in(const char *name, const char *const *exts)
{
    const char *dot = strrchr(name, '.');
    if (!dot) return 0;
    for (int i = 0; exts[i]; i++)
        if (!strcasecmp(dot, exts[i])) return 1;
    return 0;
}

static void md_add(char dst[][128], int *n, int max, const char *s)
{
    if (!s || !s[0] || *n >= max || strlen(s) >= 128) return;
    for (int i = 0; i < *n; i++) if (!strcasecmp(dst[i], s)) return;
    snprintf(dst[*n], 128, "%s", s);
    (*n)++;
}

/* 扫描 dir 下的 .m3u，收集被引用盘的 stem 与引用到的子目录名 */
static void md_collect(const char *dir, char stems[][128], int *ns, int maxs,
                       char subs[][128], int *nd, int maxd)
{
    DIR *md = opendir(dir);
    if (!md) return;
    struct dirent *me;
    while ((me = readdir(md)) != NULL) {
        if (me->d_name[0] == '.') continue;
        const char *dot = strrchr(me->d_name, '.');
        if (!dot || strcasecmp(dot, ".m3u") != 0) continue;
        char mp[400];
        snprintf(mp, sizeof(mp), "%s/%s", dir, me->d_name);
        FILE *f = fopen(mp, "rb");
        if (!f) continue;
        char line[512];
        while (fgets(line, sizeof(line), f)) {
            char *p = line;
            if ((unsigned char)p[0] == 0xEF && (unsigned char)p[1] == 0xBB && (unsigned char)p[2] == 0xBF) p += 3;
            while (*p == ' ' || *p == '\t') p++;
            size_t l = strlen(p);
            while (l && (p[l-1] == '\n' || p[l-1] == '\r' || p[l-1] == ' ' || p[l-1] == '\t')) p[--l] = 0;
            if (!*p || *p == '#' || *p == '/') continue;      /* 注释/空行/绝对路径不映射 */
            while (p[0] == '.' && (p[1] == '/' || p[1] == '\\')) p += 2;   /* ./ 前缀 */
            if (!*p || *p == '/') continue;
            char *slash = strrchr(p, '/');
            char *bs = strrchr(p, '\\');
            if (!slash || (bs && bs > slash)) slash = bs;
            if (slash) {
                char sub[128];
                size_t sl = (size_t)(slash - p);
                if (sl >= sizeof(sub)) sl = sizeof(sub) - 1;
                memcpy(sub, p, sl); sub[sl] = 0;
                if (sub[0] && strcmp(sub, ".") && strcmp(sub, "..")) md_add(subs, nd, maxd, sub);
            }
            const char *base = slash ? slash + 1 : p;
            char stem[128];
            size_t bl = strlen(base);
            if (bl >= sizeof(stem)) bl = sizeof(stem) - 1;
            memcpy(stem, base, bl);
            stem[bl] = 0;
            char *b = strrchr(stem, '.');
            if (b) *b = 0;
            if (stem[0]) md_add(stems, ns, maxs, stem);
        }
        fclose(f);
    }
    closedir(md);
}

/* 被 m3u 引用的分盘文件：按 stem 匹配、仅限光盘/音频镜像扩展；m3u 自身永不隐藏 */
static int md_disc_hidden(const char *name, char stems[][128], int ns)
{
    static const char *const dexts[] = {
        ".bin", ".cue", ".chd", ".img", ".iso", ".mdf", ".ccd", ".mds", ".cdi",
        ".gdi", ".pbp", ".cso", ".toc", ".cbn", ".sub", ".sbi", ".wav", NULL
    };
    if (!md_ext_in(name, dexts)) return 0;
    char stem[128];
    size_t nl = strlen(name);
    if (nl >= sizeof(stem)) nl = sizeof(stem) - 1;
    memcpy(stem, name, nl);
    stem[nl] = 0;
    char *dot = strrchr(stem, '.');
    if (dot) *dot = 0;
    for (int i = 0; i < ns; i++)
        if (!strcasecmp(stem, stems[i])) return 1;
    return 0;
}

void scan_sys_dir(const char *dir, const char *sys, int depth)
{
    if (depth > 2) return;
    DIR *sd = opendir(dir);
    if (!sd) return;
    char md_stem[MD_IGN_MAX][128], md_sub[MD_IGN_MAX][128];
    int n_md_stem = 0, n_md_sub = 0;
    md_collect(dir, md_stem, &n_md_stem, MD_IGN_MAX, md_sub, &n_md_sub, MD_IGN_MAX);
    struct dirent *se;
    while ((se = readdir(sd)) != NULL) {
        if (se->d_name[0] == '.') continue;
        char path[400];
        snprintf(path, sizeof(path), "%s/%s", dir, se->d_name);
        /* 目录/普通文件用 d_type 判断（vfat 也返回 DT_DIR/DT_REG），
         * 避免每个条目一次 FAT stat()；只有 DT_UNKNOWN/符号链接等才 stat。 */
        int is_dir = (se->d_type == DT_DIR);
        int have_size = 0;
        long long fsize = 0;
        if (!is_dir && se->d_type != DT_REG) {
            struct stat st;
            if (stat(path, &st) != 0) continue;
            is_dir = S_ISDIR(st.st_mode);
            if (!is_dir) { have_size = 1; fsize = (long long)st.st_size; }
        }
        if (is_dir) {
            {   /* m3u 引用的子目录：不单独作为目录卡/递归扫描 */
                int hid = 0;
                for (int k = 0; k < n_md_sub; k++)
                    if (!strcasecmp(se->d_name, md_sub[k])) { hid = 1; break; }
                if (hid) continue;
            }
            /* 跳过元数据/资源目录：RPG Maker(NW.js) 的 www 里有 save.zip 等，
             * 递归进去会把存档当成 ROM 加进列表（曾出现一个叫 "save" 的卡片） */
            static const char *skipdirs[] = {
                "media", "images", "videos", "previews", "screenshots", "bios", "savestates",
                "www", "save", "saves", "data", "js", "img", "audio", "fonts", "effects",
                "node_modules", "locales", "libs", "plugins", "text", "movies", NULL
            };
            int skip = 0;
            for (int k = 0; skipdirs[k]; k++)
                if (!strcasecmp(se->d_name, skipdirs[k])) { skip = 1; break; }
            if (skip) continue;
            if (detect_engine(path)) { add_game_dir(dir, sys, se->d_name); continue; }
            /* 目录里含 .gdi/.cue/.chd/.cdi 等光盘描述文件 → 整个目录算一个游戏 */
            {
                int has_disc = 0;
                static const char *dexts[] = { ".gdi", ".cue", ".chd", ".cdi", ".ccd", ".mds", NULL };
                DIR *dd = opendir(path);
                if (dd) {
                    struct dirent *de;
                    while ((de = readdir(dd)) != NULL) {
                        const char *dot = strrchr(de->d_name, '.');
                        if (!dot) continue;
                        for (int k = 0; dexts[k]; k++)
                            if (!strcasecmp(dot, dexts[k])) { has_disc = 1; break; }
                        if (has_disc) break;
                    }
                    closedir(dd);
                }
                if (has_disc) { add_disc_dir(dir, sys, se->d_name); continue; }
            }
            scan_sys_dir(path, sys, depth + 1);
        } else if (has_rom_ext(se->d_name)) {
            if (md_disc_hidden(se->d_name, md_stem, n_md_stem)) continue;   /* m3u 已收录该盘 */
            /* 不再调 add_game()（它会再 stat 一次）：交给 add_game_scan；
             * 普通文件 d_type 已知，gamelist 命中则完全免 stat。 */
            add_game_scan(dir, sys, se->d_name, have_size, fsize);
        }
    }
    closedir(sd);
}

int sys_rank(const char *sys)
{
    for (int i = 1; i < NSYS; i++)
        if (!strcasecmp(sys, ROMSYS[i])) return i;
    return 99;
}

int cmp_games(const void *a, const void *b)
{
    const Game *x = (const Game *)a, *y = (const Game *)b;
    int rx = sys_rank(x->sys), ry = sys_rank(y->sys);
    if (rx != ry) return rx - ry;
    /* 机种内按“首字母”：中文拼音首字母/英文忽略大小写/数字在前（见 game_sort.c）。
     * 旧实现是 strcmp(name) 字节序：中文按 Unicode 码位排，看起来像首字母但不是拼音。 */
    return game_name_cmp(x->name, y->name);
}

/* 目录名 → 我们的系统名（ROMSYS）。兼容 ROCKNIX / EmuELEC / Batocera 的命名。
 * 返回 NULL 表示“不是系统目录”（BIOS/存档/封面/元数据…），扫描时跳过。 */
const char *canon_sys(const char *name)
{
    if (!name || !name[0]) return NULL;
    static const struct { const char *dir; const char *sys; } map[] = {
        { "nes", "fc" }, { "fds", "fc" },
        { "snes", "sfc" }, { "supernes", "sfc" }, { "superfamicom", "sfc" },
        { "megadrive", "md" }, { "genesis", "md" }, { "mastersystem", "md" }, { "sg1000", "md" },
        { "dreamcast", "dc" },
        { "mame", "fbneo" }, { "fba", "fbneo" }, { "arcade", "fbneo" }, { "fbneo", "fbneo" }, { "neogeo", "fbneo" },
        { "cps1", "fbneo" }, { "cps2", "fbneo" }, { "cps3", "fbneo" }, { "cps", "fbneo" },
        { "ps1", "psx" },
        { "saturn", "saturn" },
        { "gb", "gb" }, { "gbc", "gbc" }, { "gba", "gba" },
        { "n64", "n64" }, { "nds", "nds" }, { "3ds", "3ds" },
        { "ngc", "ngc" }, { "gamecube", "ngc" }, { "gc", "ngc" },
        { "psx", "psx" }, { "ps2", "ps2" }, { "psp", "psp" },
        { "flash", "flash" },
        { "rpgmk", "rpgmk" }, { "ons", "ons" }, { "krkr", "krkr" }, { "renpy", "renpy" }, { "wolf", "wolf" },
        { NULL, NULL }
    };
    static const char *junk[] = {
        "bios", "saves", "states", "media", "savestates",
        "system volume information", "ee_data", "bgm", "bezels", "ebook", "shaders",
        "assets", "cores", "database", "joypads", "overlays", "remappings", "backup",
        "configs", "system", "screenshots", "images", "videos", "previews", "gamelists",
        "lost+found", "roms", "apps", "ports", "port", "portmaster", "oldbitshub", "autoinstall",
        NULL
    };
    for (int k = 0; junk[k]; k++)
        if (!strcasecmp(name, junk[k])) return NULL;
    for (int k = 0; map[k].dir; k++)
        if (!strcasecmp(name, map[k].dir)) return map[k].sys;
    /* 已经是 ROMSYS 里的规范名（fc/sfc/md/...）也接受 */
    for (int i = 1; i < NSYS; i++)
        if (!strcasecmp(name, ROMSYS[i])) return ROMSYS[i];
    return NULL;   /* 未知目录：不当作系统，避免 EE 卡上一层杂物变成“系统” */
}

void scan_library(void)
{
    LibraryState *z4s_lib = library_state();
    Uint32 _t0 = SDL_GetTicks();
    Uint32 _gl_ms = 0, _scan_ms = 0;
    cover_index_reset();
    z4s_lib->ngames = 0;
    DIR *d = opendir(P.rom_root);
    if (!d) return;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (e->d_name[0] == '.') continue;
        const char *sys = canon_sys(e->d_name);
        if (!sys) continue;
        char sysdir[512];
        snprintf(sysdir, sizeof(sysdir), "%s/%s", P.rom_root, e->d_name);
        struct stat st;
        if (stat(sysdir, &st) != 0 || !S_ISDIR(st.st_mode)) continue;

        z4s_lib->ngl = 0;
        char gl[768];
        snprintf(gl, sizeof(gl), "%s/gamelist.xml", sysdir);
        Uint32 _g0 = SDL_GetTicks();
        parse_gamelist(gl);
        _gl_ms += SDL_GetTicks() - _g0;
        int _g_before = z4s_lib->ngames;
        Uint32 _s0 = SDL_GetTicks();
        scan_sys_dir(sysdir, sys, 0);
        _scan_ms += SDL_GetTicks() - _s0;
        /* 扫描后自动补全 gamelist（只追加缺失条目；已有中文名/图片原样保留） */
        gamelist_auto_add(sysdir, gl, _g_before, z4s_lib->ngames);
    }
    closedir(d);
        /* Ports：/media/roms/ports 下的移植游戏（排除 PM 自身与 OldBits 启动器） */
    {
        static const char *skip[] = { "PortMaster", "OldBitsHub", "autoinstall", NULL };
        int before = z4s_lib->ngames;
        scan_port_dirs("/media/roms/ports", "port", skip);
        if (z4s_lib->ngames > before)
            fprintf(stderr, "z4os-shell: %d 个 ports\n", z4s_lib->ngames - before);
    }
    /* 排序放在 Ports 扫描之后：Ports 也要按机种顺序（最后）并在组内按首字母排，
     * 旧实现 qsort 在 ports 之前，ports 只是按目录扫描顺序追加在末尾（组内无序）。 */
    qsort(z4s_lib->games, z4s_lib->ngames, sizeof(Game), cmp_games);
    if (getenv("Z4OS_SYSDBG")) {
        for (int i = 1; i < NSYS; i++) {
            int n = 0;
            for (int k = 0; k < z4s_lib->ngames; k++) if (!strcasecmp(z4s_lib->games[k].sys, ROMSYS[i])) n++;
            if (n) fprintf(stderr, "z4os-shell: [sys] %-8s %d\n", SYS[i], n);
        }
    }
    fprintf(stderr, "z4os-shell: library %d games from %s（扫描 %ums：gamelist %ums / 目录 %ums）%s\n", z4s_lib->ngames, P.rom_root,
            (unsigned)(SDL_GetTicks() - _t0), (unsigned)_gl_ms, (unsigned)_scan_ms,
            z4s_lib->ngames >= MAX_GAMES ? "（已达 MAX_GAMES 上限，列表被截断）" : "");
}



void launch_script(const char *script, const char *needs)
{
    launch_script_as(script, needs, "app", "port");
}


/* 封面池：/apps/assets/covers/pool/ 下的图片，按游戏 rom 路径哈希稳定分配
 * 同一个游戏永远拿到同一张（看起来随机，但不会每次刷新都变） */


/* 同 launch_script，但可指定 launch.json 的 id/system（供 eMMC 工具等需要 supervisor 特例路由的项使用）。 */
void launch_script_as(const char *script, const char *needs, const char *id, const char *system)
{
    char json[4096], sh[4096];
    char jscript[4096], qscript[2600], script_u8[2048];
    /* JSON 的 rom 字段用 UTF-8 显示路径（GBK 自动转码）；launch.sh 仍用原始字节 script */
    utf8_display(script, script_u8, sizeof(script_u8));
    if (zu_json_escape(jscript, sizeof(jscript), script_u8) >= sizeof(jscript) ||
        zu_sh_quote(qscript, sizeof(qscript), script) >= sizeof(qscript)) {
        toast_set("路径过长，无法启动"); return;
    }
    snprintf(json, sizeof(json),
             "{\"id\":\"%s\",\"system\":\"%s\",\"needs\":\"%s\",\"rom\":\"%.2500s\"}\n",
             (id && id[0]) ? id : "app", (system && system[0]) ? system : "port",
             (needs && needs[0]) ? needs : "wayland", jscript);
    snprintf(sh, sizeof(sh), "#!/bin/sh\nexec %.1800s\n", qscript);
    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/launch.json.tmp.%d", (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) { if (write(fd, json, strlen(json)) < 0) {} close(fd); rename(tmp, "/data/config/launch.json"); }
    snprintf(tmp, sizeof(tmp), "/data/config/launch.sh.tmp.%d", (int)getpid());
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0755);
    if (fd >= 0) {
        if (write(fd, sh, strlen(sh)) < 0) {}
        close(fd); chmod(tmp, 0755); rename(tmp, "/data/config/launch.sh");
    }
    return_focus_save();
    session_save();
    cpu_boost_for_game();
    gpu_ddr_boost();
    paint_splash();
    SDL_Quit();
    _exit(200);
}

