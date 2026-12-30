/* cardinit —— 新 TF 卡（空白卡）检测 + 确认后创建 Z4OS 标准目录
 * 2026-12-24：仅当 TF 卡为空白、且用户在弹框点「创建」后才 mkdir；有内容的卡完全不碰。
 * 不兼容/不写入 EE/Rocknix：LAYOUT!=empty 直接不提示。
 * 检测依据：/run/z4os/romcard.info（DEV/LABEL/LAYOUT/MODE）+ 真实卡根内容。
 * 真实卡根：MODE=premounted → /media/roms；MODE=overlay 且 /run/z4os/romcard 是挂载点 → 它；否则 /media/roms。
 * 调试钩子：Z4OS_CARDINIT=1 强制弹框；Z4OS_CARDINIT_ROOT=目录 指定根；
 *   Z4OS_ROMCARD_INFO=文件；Z4OS_CARDINIT_AUTO=create|decline（测试自动执行，必须同时设 Z4OS_CARDINIT_ROOT）；
 *   Z4OS_TFCARD_DECLINED=文件（默认 /data/config/tfcard_declined）。
 */
#include "z4os.h"
#include <sys/sysmacros.h>

#define CI_MARKER  ".z4os-card"
#define CI_README  "README-放ROM说明.txt"
#define CI_INFO_DEFAULT "/run/z4os/romcard.info"
#define CI_STAGE   "/run/z4os/romcard"
#define CI_DECLINE_DEFAULT "/data/config/tfcard_declined"
#define CI_HELP_DEFAULT "/apps/assets/help/dirs.txt"
#define CI_CREATED_MAX 48   /* created[] 容量；模板增长时由下方 _Static_assert 在编译期拦住 */

/* 前端 ROMSYS（app.c）里的 23 个机种目录（含 NGC）；PortMaster 的 port 不在这里（走 ports/） */
static const char *const CI_ROMSYSTEMS[] = {
    "psp", "psx", "ps2", "fc", "sfc", "gb", "gbc", "gba", "nds", "3ds", "n64",
    "ngc", "wii", "md", "saturn", "dc", "fbneo", "flash", "rpgmk", "ons",
    "krkr", "renpy", "wolf"
};
static const char *const CI_ROOTDIRS[] = { "ROM", "BIOS", "SAVES", "STATES", "MEDIA", "APPS", "ports" };
static const char *const CI_PMLIBS[] = { "libs", "libs.aarch64", "libs.armhf", "libs.x86_64" };

/* 模板实际会新建的目录总数：根 7 + ROM 机种 23 + ports/autoinstall 1 + portmaster-libs 1 + libs 4。
 * 若以后加模板而超过 created[] 容量，这里直接编译失败（避免回滚静默漏记）。 */
_Static_assert((sizeof(CI_ROOTDIRS) / sizeof(CI_ROOTDIRS[0])) + (sizeof(CI_ROMSYSTEMS) / sizeof(CI_ROMSYSTEMS[0])) + 1 + 1 + (sizeof(CI_PMLIBS) / sizeof(CI_PMLIBS[0])) <= CI_CREATED_MAX,
               "cardinit template dirs exceed CI_CREATED_MAX");

static int s_phase = 0;      /* 0=未定；1=已决定（本启动不再检测）；2=弹框中 */
static Uint32 s_next = 0;
static int s_forced = 0;
static char s_root[256];
static char s_mode[32];
static char s_key[200];

static void ci_trim(char *s)
{
    size_t n = s ? strlen(s) : 0;
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r' || s[n - 1] == ' ' || s[n - 1] == '\t')) s[--n] = 0;
}

static int ci_is_dir(const char *p)
{
    struct stat st;
    return p && stat(p, &st) == 0 && S_ISDIR(st.st_mode);
}

static int ci_dir_empty(const char *p)
{
    DIR *d = opendir(p);
    if (!d) return 0;
    struct dirent *e;
    int empty = 1;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        empty = 0;
        break;
    }
    closedir(d);
    return empty;
}

/* 文件系统自带噪声（不算“用户内容”） */
static int ci_fs_noise(const char *name)
{
    static const char *const noise[] = {
        "System Volume Information", "$RECYCLE.BIN", "lost+found", ".Trashes",
        ".fseventsd", ".Spotlight-V100", ".DS_Store", "Thumbs.db", "desktop.ini", NULL
    };
    for (int i = 0; noise[i]; i++)
        if (!strcasecmp(name, noise[i])) return 1;
    return 0;
}

/* 挂载脚本（z4os-romcard.sh overlay 模式）可能在空白卡上先建的小写占位目录：
 * saves/states/ports。只当它们存在且为空目录时，仍视为“空白卡”。 */
static int ci_placeholder(const char *name)
{
    return !strcasecmp(name, "saves") || !strcasecmp(name, "states") || !strcasecmp(name, "ports");
}

static int ci_is_mountpoint(const char *path);

/* 旧挂载脚本/pmbind 可能把系统 PortMaster 挂到 <卡根>/ports/PortMaster；
 * ports 里只有 PortMaster（挂载点或空目录）时，仍视为空卡占位（不是用户内容）。 */
static int ci_ports_placeholder_ok(const char *root)
{
    char p[512];
    snprintf(p, sizeof(p), "%s/ports", root);
    DIR *d = opendir(p);
    if (!d) return 0;
    int ok = 1;
    struct dirent *e;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (strcmp(e->d_name, "PortMaster") != 0) { ok = 0; break; }
        char q[1024];
        snprintf(q, sizeof(q), "%s/%s", p, e->d_name);
        if (!ci_is_mountpoint(q) && !(ci_is_dir(q) && ci_dir_empty(q))) { ok = 0; break; }
    }
    closedir(d);
    return ok;
}

static int ci_root_is_empty_card(const char *root)
{
    DIR *d = opendir(root);
    if (!d) return 0;
    struct dirent *e;
    int ok = 1;
    while ((e = readdir(d)) != NULL) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        if (ci_fs_noise(e->d_name)) continue;
        if (ci_placeholder(e->d_name)) {
            char p[512];
            snprintf(p, sizeof(p), "%s/%s", root, e->d_name);
            if (ci_is_mountpoint(p)) continue;                          /* 系统 bind（/data 等）：不是卡内容 */
            if (!strcasecmp(e->d_name, "ports")) {
                if (ci_ports_placeholder_ok(root)) continue;            /* 空 或 仅系统 PortMaster */
            } else if (ci_is_dir(p) && ci_dir_empty(p)) continue;
        }
        ok = 0;
        break;
    }
    closedir(d);
    return ok;
}

static int ci_get_kv(const char *line, const char *key, char *out, size_t n)
{
    size_t kl = strlen(key);
    if (strncmp(line, key, kl) != 0) return 0;
    snprintf(out, n, "%.*s", (int)(n > 0 ? n - 1 : 0), line + kl);
    ci_trim(out);
    return 1;
}

static int ci_read_info(char *dev, size_t dn, char *label, size_t ln, char *layout, size_t yn, char *mode, size_t mn)
{
    const char *p = getenv("Z4OS_ROMCARD_INFO");
    if (!p || !p[0]) p = CI_INFO_DEFAULT;
    dev[0] = label[0] = layout[0] = mode[0] = 0;
    FILE *f = fopen(p, "r");
    if (!f) return -1;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        if (!ci_get_kv(line, "DEV=", dev, dn)) {
            if (!ci_get_kv(line, "LABEL=", label, ln)) {
                if (!ci_get_kv(line, "LAYOUT=", layout, yn)) (void)ci_get_kv(line, "MODE=", mode, mn);
            }
        }
    }
    fclose(f);
    return 0;
}

static int ci_is_mountpoint(const char *path)
{
    FILE *f = fopen("/proc/mounts", "r");
    if (!f) return 0;
    char dev[128], mp[256];
    int found = 0;
    while (fscanf(f, "%127s %255s", dev, mp) == 2) {
        int c;
        while ((c = fgetc(f)) != '\n' && c != EOF) { }
        if (!strcmp(mp, path)) { found = 1; break; }
        if (c == EOF) break;
    }
    fclose(f);
    return found;
}

static void ci_real_root(const char *mode, char *out, size_t n)
{
    const char *env = getenv("Z4OS_CARDINIT_ROOT");
    if (env && env[0]) { snprintf(out, n, "%s", env); return; }
    if (mode && !strcmp(mode, "premounted")) { snprintf(out, n, "/media/roms"); return; }
    if (ci_is_mountpoint(CI_STAGE)) { snprintf(out, n, "%s", CI_STAGE); return; }
    snprintf(out, n, "/media/roms");
}

/* 卡身份：优先 /dev/disk/by-uuid（同一张卡）；否则 dev|label|size。 */
static void ci_identity(const char *dev, const char *label, char *out, size_t n)
{
    out[0] = 0;
    if (!dev || !dev[0]) {
        const char *env = getenv("Z4OS_CARDINIT_ROOT");
        snprintf(out, n, "debug=%.*s", (int)(n > 8 ? n - 8 : 0), env ? env : "");
        return;
    }
    struct stat ds;
    if (stat(dev, &ds) == 0) {
        DIR *d = opendir("/dev/disk/by-uuid");
        if (d) {
            struct dirent *e;
            while ((e = readdir(d)) != NULL) {
                if (e->d_name[0] == '.') continue;
                char p[320];
                snprintf(p, sizeof(p), "/dev/disk/by-uuid/%s", e->d_name);
                struct stat ss;
                if (stat(p, &ss) == 0 && ss.st_rdev == ds.st_rdev) {
                    snprintf(out, n, "uuid=%.*s", (int)(n > 6 ? n - 6 : 0), e->d_name);
                    break;
                }
            }
            closedir(d);
        }
    }
    if (out[0]) return;
    char sz[64] = "";
    const char *bn = strrchr(dev, '/');
    bn = bn ? bn + 1 : dev;
    char sp[256];
    snprintf(sp, sizeof(sp), "/sys/class/block/%s/size", bn);
    FILE *f = fopen(sp, "r");
    if (f) {
        if (fgets(sz, sizeof(sz), f)) ci_trim(sz);
        fclose(f);
    }
    snprintf(out, n, "dev=%s|label=%s|size=%s", bn, label ? label : "", sz);
}

static const char *ci_decline_path(void)
{
    const char *p = getenv("Z4OS_TFCARD_DECLINED");
    return (p && p[0]) ? p : CI_DECLINE_DEFAULT;
}

static int ci_declined_has(const char *key)
{
    if (!key || !key[0]) return 0;
    FILE *f = fopen(ci_decline_path(), "r");
    if (!f) return 0;
    char line[256];
    int found = 0;
    while (fgets(line, sizeof(line), f)) {
        ci_trim(line);
        if (line[0] && !strcmp(line, key)) { found = 1; break; }
    }
    fclose(f);
    return found;
}

static void ci_declined_add(const char *key)
{
    if (!key || !key[0]) return;
    if (ci_declined_has(key)) return;
    FILE *f = fopen(ci_decline_path(), "a");
    if (!f) return;
    fprintf(f, "%s\n", key);
    fclose(f);
}

static int ci_mkdir_one(const char *path)
{
    if (mkdir(path, 0755) == 0) return 0;
    if (errno == EEXIST && ci_is_dir(path)) return 0;
    return -1;
}

static int ci_exists_exact(const char *root, const char *want)
{
    DIR *d = opendir(root);
    if (!d) return 0;
    struct dirent *e;
    int found = 0;
    while ((e = readdir(d)) != NULL)
        if (!strcmp(e->d_name, want)) { found = 1; break; }
    closedir(d);
    return found;
}

/* exFAT 大小写不敏感：挂载脚本可能先建了小写 saves/states/ports；
 * 空白卡确认后按“实际目录项拼写”把空的占位目录改为标准大写（改不了就沿用，不算失败）。 */
static void ci_fix_placeholder(const char *root, const char *upper, const char *lower)
{
    char up[512], lo[512];
    snprintf(up, sizeof(up), "%s/%s", root, upper);
    snprintf(lo, sizeof(lo), "%s/%s", root, lower);
    if (ci_exists_exact(root, upper)) return;
    if (ci_exists_exact(root, lower) && ci_is_dir(lo) && ci_dir_empty(lo)) {
        if (rmdir(lo) == 0) (void)ci_mkdir_one(up);
    }
}

static int ci_mkdir_track(const char *path, int *created)
{
    if (mkdir(path, 0755) == 0) { *created = 1; return 0; }
    if (errno == EEXIST && ci_is_dir(path)) { *created = 0; return 0; }
    return -1;
}

/* 创建模板目录；把本次“新建”的目录记录到 created[]（已存在的占位不记录，回滚时不动）。 */
static int ci_create_dirs(const char *root, char (*created)[512], int *ncreated, int maxc)
{
    char p[512];
    int err = 0;
#define CI_MKDIR(path) do { \
        int _made = 0; \
        if (ci_mkdir_track((path), &_made) != 0) { \
            fprintf(stderr, "z4os-cardinit: mkdir 失败 %s: %s\n", (path), strerror(errno)); \
            err++; \
        } else if (_made && *ncreated < maxc) { \
            snprintf(created[(*ncreated)++], 512, "%.*s", 511, (path)); \
        } \
    } while (0)
    for (unsigned i = 0; i < sizeof(CI_ROOTDIRS) / sizeof(CI_ROOTDIRS[0]); i++) {
        /* 旧挂载脚本的空小写 saves/states 占位：先当“已存在”沿用，成功后再改标准大写 */
        if (!strcmp(CI_ROOTDIRS[i], "SAVES") && !ci_exists_exact(root, "SAVES") && ci_exists_exact(root, "saves")) {
            char lp[512]; snprintf(lp, sizeof(lp), "%s/saves", root);
            if (ci_is_dir(lp) && ci_dir_empty(lp)) continue;
        }
        if (!strcmp(CI_ROOTDIRS[i], "STATES") && !ci_exists_exact(root, "STATES") && ci_exists_exact(root, "states")) {
            char lp[512]; snprintf(lp, sizeof(lp), "%s/states", root);
            if (ci_is_dir(lp) && ci_dir_empty(lp)) continue;
        }
        snprintf(p, sizeof(p), "%s/%s", root, CI_ROOTDIRS[i]);
        CI_MKDIR(p);
    }
    for (unsigned i = 0; i < sizeof(CI_ROMSYSTEMS) / sizeof(CI_ROMSYSTEMS[0]); i++) {
        snprintf(p, sizeof(p), "%s/ROM/%s", root, CI_ROMSYSTEMS[i]);
        CI_MKDIR(p);
    }
    snprintf(p, sizeof(p), "%s/ports/autoinstall", root);
    CI_MKDIR(p);
    snprintf(p, sizeof(p), "%s/portmaster-libs", root);
    CI_MKDIR(p);
    for (unsigned i = 0; i < sizeof(CI_PMLIBS) / sizeof(CI_PMLIBS[0]); i++) {
        snprintf(p, sizeof(p), "%s/portmaster-libs/%s", root, CI_PMLIBS[i]);
        CI_MKDIR(p);
    }
#undef CI_MKDIR
    return err ? -1 : 0;
}

static int ci_write_marker(const char *root)
{
    char p[512], ts[64];
    time_t t = time(NULL);
    struct tm tmv;
    localtime_r(&t, &tmv);
    strftime(ts, sizeof(ts), "%Y-%m-%dT%H:%M:%S%z", &tmv);
    snprintf(p, sizeof(p), "%s/%s", root, CI_MARKER);
    FILE *f = fopen(p, "wx");   /* O_EXCL：不覆盖已有文件（防误用/并发） */
    if (!f) return -1;
    fprintf(f, "{\"kind\":\"z4os-rom-card\",\"version\":1,\"layout\":\"v1\",\"created\":\"%s\",\"systems\":[", ts);
    for (unsigned i = 0; i < sizeof(CI_ROMSYSTEMS) / sizeof(CI_ROMSYSTEMS[0]); i++)
        fprintf(f, "%s\"%s\"", i ? "," : "", CI_ROMSYSTEMS[i]);
    fprintf(f, "]}\n");
    int bad = ferror(f);
    if (fclose(f) != 0) bad = 1;
    return bad ? -1 : 0;
}

static const char *const CI_README_FALLBACK =
    "游戏 ROM\n"
    "  /media/roms/ROM/<机种>/      例：gba/ psp/ nds/ sfc/\n"
    "\n"
    "BIOS        /media/roms/BIOS/\n"
    "SAVES       /media/roms/SAVES/       存档（多数由模拟器自动生成）\n"
    "STATES      /media/roms/STATES/      即时存档等状态\n"
    "MEDIA       /media/roms/MEDIA/       封面/截图原图\n"
    "\n"
    "Ports 游戏  /media/roms/ports/<游戏>/ + 同名 .sh 启动脚本\n"
    "            PortMaster 管理器已集成在系统（模拟器 → PortMaster）\n"
    "PortMaster 运行库 /media/roms/portmaster-libs/\n"
    "            libs/ libs.aarch64/ libs.armhf/ libs.x86_64/\n"
    "\n"
    "APPS        /media/roms/APPS/<应用>/  config.json + 启动脚本 + 图标\n"
    "\n"
    "提示：放入或修改文件后，重启前端生效\n";

static int ci_write_readme(const char *root)
{
    char p[512];
    snprintf(p, sizeof(p), "%s/%s", root, CI_README);
    char help[16384];
    size_t hn = 0;
    FILE *hf = fopen(CI_HELP_DEFAULT, "r");
    if (hf) {
        hn = fread(help, 1, sizeof(help) - 1, hf);
        help[hn] = 0;
        fclose(hf);
    }
    FILE *f = fopen(p, "wbx");   /* O_EXCL */
    if (!f) return -1;
    static const unsigned char bom[3] = { 0xEF, 0xBB, 0xBF };
    fwrite(bom, 1, 3, f);
    fprintf(f, "Z4OS 标准 ROM 卡（已初始化）\n");
    fprintf(f, "========================================\n");
    fprintf(f, "在电脑上：本文件所在位置就是 TF 卡根目录；在设备上：/media/roms/\n");
    fprintf(f, "下面路径里的 /media/roms/ 就是本卡根目录（例如 R:\\ROM\\gba\\）。\n");
    fprintf(f, "\n");
    if (hn > 0) fwrite(help, 1, hn, f);
    else fputs(CI_README_FALLBACK, f);
    fprintf(f, "\n\n");
    fprintf(f, "（本卡已由 Z4OS 初始化：请保留 .z4os-card 标记文件；\n");
    fprintf(f, "  已有内容的 TF 卡不会被 Z4OS 自动改写。）\n");
    int bad = ferror(f);
    if (fclose(f) != 0) bad = 1;
    return bad ? -1 : 0;
}

/* 创建并启用（重挂）标准目录；root 必须是真正要写的卡根。
 * 返回：0=创建+生效；1=目录已创建但 overlay 重挂失败（保留已写内容，需重启）；-1=失败并已回滚/未写。 */
static int ci_do_create(const char *root, const char *mode)
{
    if (!root || !root[0]) return -1;
    char mpath[512], rpath[512], created[CI_CREATED_MAX][512];
    int ncreated = 0;
    snprintf(mpath, sizeof(mpath), "%s/%s", root, CI_MARKER);
    snprintf(rpath, sizeof(rpath), "%s/%s", root, CI_README);

    /* 先写 marker/README（O_EXCL）。失败则一个目录都还没建，卡保持原样可重试。 */
    if (ci_write_marker(root) != 0) {
        fprintf(stderr, "z4os-cardinit: 写 %s 失败，未创建目录: %s\n", CI_MARKER, strerror(errno));
        toast_set(ui_tr("创建失败：无法写入 TF 卡"));
        return -1;
    }
    if (ci_write_readme(root) != 0) {
        fprintf(stderr, "z4os-cardinit: 写 README 失败，回滚 marker: %s\n", strerror(errno));
        (void)unlink(mpath);
        toast_set(ui_tr("创建失败：无法写入说明文件"));
        return -1;
    }
    if (ci_create_dirs(root, created, &ncreated, CI_CREATED_MAX) != 0) {
        for (int i = ncreated - 1; i >= 0; i--)
            if (rmdir(created[i]) != 0)
                fprintf(stderr, "z4os-cardinit: 回滚 rmdir 失败 %s: %s\n", created[i], strerror(errno));
        (void)unlink(mpath);
        (void)unlink(rpath);
        fprintf(stderr, "z4os-cardinit: 创建失败，已回滚 %d 个新目录 + marker/README（root=%s）\n", ncreated, root);
        toast_set(ui_tr("创建失败，已回滚（请检查 TF 卡后重试）"));
        return -1;
    }

    /* 成功后才做外观修正：旧挂载脚本建的空小写 saves/states → 标准大写（失败不影响功能） */
    ci_fix_placeholder(root, "SAVES", "saves");
    ci_fix_placeholder(root, "STATES", "states");
    sync();

    int remount_ok = 1;
    if (mode && !strcmp(mode, "overlay")) {
        int rc = system("systemctl restart z4os-romcard.service >/dev/null 2>&1");
        int rc2 = system("systemctl try-restart z4os-pmbind.service >/dev/null 2>&1");
        char dev[64], label[96], layout[32], m2[32];
        int li = ci_read_info(dev, sizeof(dev), label, sizeof(label), layout, sizeof(layout), m2, sizeof(m2));
        remount_ok = (rc == 0) && (li == 0) && !strcmp(layout, "z4os");
        fprintf(stderr, "z4os-cardinit: restart z4os-romcard rc=%d pmbind=%d after_layout=%s remount_ok=%d\n",
                rc, rc2, li == 0 ? layout : "(no-info)", remount_ok);
    }
    if (!remount_ok) {
        fprintf(stderr, "z4os-cardinit: 目录已创建但重挂失败（root=%s）；保留已写目录，请重启后生效\n", root);
        toast_set(ui_tr("目录已创建，但重挂载失败，请重启"));
        return 1;
    }
    fprintf(stderr, "z4os-cardinit: 标准目录已创建并生效 root=%s mode=%s\n", root, mode ? mode : "");
    P.rom_mounted = 1;
    snprintf(P.rom_layout, sizeof(P.rom_layout), "z4os");
    scan_library();
    toast_set(ui_tr("已创建 Z4OS 标准目录"));
    return 0;
}

static void ci_open_dialog(void)
{
    UiPagesState *ui = ui_pages_state();
    ui->cardinit_open = 1;
    ui->cardinit_sel = 0;
    s_phase = 2;
    dirty = 1;
    page_dirty = 1;
    fprintf(stderr, "z4os-cardinit: 弹确认框 root=%s mode=%s key=%s\n", s_root, s_mode, s_key);
}

void cardinit_tick(void)
{
    UiPagesState *ui = ui_pages_state();
    if (ui->cardinit_open) return;

    /* 调试：强制弹框（可配 Z4OS_CARDINIT_ROOT / AUTO） */
    if (!s_forced) {
        const char *force = getenv("Z4OS_CARDINIT");
        if (force && force[0]) {
            s_forced = 1;
            ci_real_root("", s_root, sizeof(s_root));
            s_mode[0] = 0;
            s_key[0] = 0;
            const char *aa = getenv("Z4OS_CARDINIT_AUTO");
            const char *root_env = getenv("Z4OS_CARDINIT_ROOT");
            if (aa && (!strcmp(aa, "create") || !strcmp(aa, "decline"))) {
                /* 自动模式仅限显式指定 Z4OS_CARDINIT_ROOT 的测试；绝不误写真卡 */
                if (!root_env || !root_env[0]) {
                    fprintf(stderr, "z4os-cardinit: AUTO=%s 需同时设 Z4OS_CARDINIT_ROOT，拒绝执行\n", aa);
                    s_phase = 1;
                    return;
                }
                if (!strcmp(aa, "create")) { s_phase = 1; (void)ci_do_create(s_root, s_mode); return; }
                s_phase = 1;
                return;
            }
            ci_open_dialog();
            return;
        }
    }
    if (s_phase) return;
    Uint32 now = SDL_GetTicks();
    if (now < s_next) return;
    s_next = now + 500;

    char dev[64], label[96], layout[32], mode[32];
    if (ci_read_info(dev, sizeof(dev), label, sizeof(label), layout, sizeof(layout), mode, sizeof(mode)) != 0) return;
    if (strcmp(layout, "empty") != 0) { s_phase = 1; return; }   /* z4os / ee / rocknix：绝不提示、不写 */
    if (!dev[0]) return;                                         /* 无卡 */
    ci_real_root(mode, s_root, sizeof(s_root));
    char mp[512];
    snprintf(mp, sizeof(mp), "%s/%s", s_root, CI_MARKER);
    if (access(mp, F_OK) == 0) { s_phase = 1; return; }
    if (!ci_root_is_empty_card(s_root)) {
        s_phase = 1;
        fprintf(stderr, "z4os-cardinit: 卡有内容，不修改（root=%s）\n", s_root);
        return;
    }
    snprintf(s_mode, sizeof(s_mode), "%s", mode);
    ci_identity(dev, label, s_key, sizeof(s_key));
    if (ci_declined_has(s_key)) { s_phase = 1; return; }

    const char *aa = getenv("Z4OS_CARDINIT_AUTO");
    const char *root_env = getenv("Z4OS_CARDINIT_ROOT");
    if (aa && root_env && root_env[0]) {   /* 自动模式仅测试用：必须显式 root */
        if (!strcmp(aa, "create")) {
            s_phase = 1;
            fprintf(stderr, "z4os-cardinit: [auto] 空卡创建 root=%s mode=%s\n", s_root, s_mode);
            (void)ci_do_create(s_root, s_mode);
            return;
        }
        if (!strcmp(aa, "decline")) {
            s_phase = 1;
            ci_declined_add(s_key);
            fprintf(stderr, "z4os-cardinit: [auto] 空卡记住不用 key=%s\n", s_key);
            return;
        }
    }
    ci_open_dialog();
}

void cardinit_activate(void)
{
    UiPagesState *ui = ui_pages_state();
    if (!ui->cardinit_open) return;
    int sel = ui->cardinit_sel;
    ui->cardinit_open = 0;
    s_phase = 1;
    if (sel == 0) {
        (void)ci_do_create(s_root, s_mode);
    } else {
        ci_declined_add(s_key);
        fprintf(stderr, "z4os-cardinit: 用户选择不用 key=%s\n", s_key);
    }
    dirty = 1;
    page_dirty = 1;
}

void cardinit_back(void)
{
    UiPagesState *ui = ui_pages_state();
    if (!ui->cardinit_open) return;
    ui->cardinit_open = 0;
    s_phase = 1;
    ci_declined_add(s_key);
    fprintf(stderr, "z4os-cardinit: 用户取消（不用）key=%s\n", s_key);
    dirty = 1;
    page_dirty = 1;
}
