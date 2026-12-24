/* ui_lang.c —— Z4OS 前端 UI 多语言（English-first；与核心选项词典完全独立）
 * 只改 UI 调用点：ui_tr()/ui_tr_ctx()/ui_fmt()；见 ui_lang.h 与 assets/i18n/README.md。 */
#include "ui_lang.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UI_LANG_MAX_ENTRIES 512
#define UI_LANG_CTX_MAX 48
#define UI_LANG_KEY_MAX 256
#define UI_LANG_VAL_MAX 512

typedef struct {
    char ctx[UI_LANG_CTX_MAX];   /* 空 = 通用 */
    char key[UI_LANG_KEY_MAX];   /* 源中文串（精确） */
    char val[UI_LANG_VAL_MAX];   /* 英文译文 */
} UiLangEntry;

static UiLangEntry g_ent[UI_LANG_MAX_ENTRIES];
static int g_nent;
static char g_active[UI_LANG_CODE_MAX] = "zh-CN";
static int g_loaded;

static void trim_ascii(char *s)
{
    if (!s) return;
    char *p = s;
    while (*p && isspace((unsigned char)*p)) p++;
    if (p != s) memmove(s, p, strlen(p) + 1);
    size_t n = strlen(s);
    while (n && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}

static void copy_str(char *dst, size_t n, const char *src)
{
    if (!n) return;
    size_t l = src ? strlen(src) : 0;
    if (l >= n) l = n - 1;
    if (l) memcpy(dst, src, l);
    dst[l] = 0;
}

int ui_lang_normalize(const char *in, char *out, size_t outsz)
{
    if (!out || outsz < 7) return 0;
    if (!in || !in[0]) return 0;
    if (!strcmp(in, "zh-CN") || !strcmp(in, "zh_CN") || !strcmp(in, "zh")) {
        copy_str(out, outsz, "zh-CN");
        return 1;
    }
    if (!strcmp(in, "en-US") || !strcmp(in, "en_US") || !strcmp(in, "en")) {
        copy_str(out, outsz, "en-US");
        return 1;
    }
    return 0;
}

int ui_lang_valid(const char *locale)
{
    char tmp[UI_LANG_CODE_MAX];
    return ui_lang_normalize(locale, tmp, sizeof tmp);
}

/* 读 en-US 词典。格式：UTF-8 一行一条 key=value；# 行首注释；空行忽略；
 * 按第一个 '=' 分割；key 可为 ctx|source；加载时去首尾空白；重复 key 保留第一条。
 * 不引入转义/多行（长文另文件）。 */
static void load_catalog(const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) {
        fprintf(stderr, "ui-lang: cannot load %s; fallback to zh-CN source strings\n", path);
        return;
    }
    char line[1024];
    int lineno = 0, bad = 0, dup = 0, full = 0, first = 1;
    while (fgets(line, sizeof line, f)) {
        lineno++;
        if (first) {
            first = 0;
            unsigned char *u = (unsigned char *)line;
            if (u[0] == 0xEF && u[1] == 0xBB && u[2] == 0xBF) memmove(line, line + 3, strlen(line + 3) + 1);
        }
        trim_ascii(line);
        if (!line[0] || line[0] == '#') continue;
        char *eq = strchr(line, '=');
        if (!eq) { bad++; continue; }
        *eq = 0;
        char *val = eq + 1;
        trim_ascii(line);
        trim_ascii(val);
        if (!line[0] || !val[0]) { bad++; continue; }

        char ctx[UI_LANG_CTX_MAX] = "";
        char *bar = strchr(line, '|');
        if (bar) {
            /* ctx|source=value：bar 前是 ctx，bar 后是源中文串 */
            *bar = 0;
            trim_ascii(line);
            trim_ascii(bar + 1);
            copy_str(ctx, sizeof ctx, line);
            memmove(line, bar + 1, strlen(bar + 1) + 1);
            trim_ascii(line);
            if (!line[0] || !ctx[0]) { bad++; continue; }
        }
        if (g_nent >= UI_LANG_MAX_ENTRIES) { full = 1; break; }
        int exists = 0;
        for (int i = 0; i < g_nent; i++) {
            if (!strcmp(g_ent[i].ctx, ctx) && !strcmp(g_ent[i].key, line)) { exists = 1; break; }
        }
        if (exists) { dup++; continue; }
        copy_str(g_ent[g_nent].ctx, sizeof g_ent[0].ctx, ctx);
        copy_str(g_ent[g_nent].key, sizeof g_ent[0].key, line);
        copy_str(g_ent[g_nent].val, sizeof g_ent[0].val, val);
        g_nent++;
    }
    fclose(f);
    if (bad) fprintf(stderr, "ui-lang: %s: skipped %d malformed/empty entries\n", path, bad);
    if (dup) fprintf(stderr, "ui-lang: %s: skipped %d duplicate keys (first kept)\n", path, dup);
    if (full) fprintf(stderr, "ui-lang: %s: catalog full at %d entries; rest ignored\n", path, UI_LANG_MAX_ENTRIES);
}

void ui_lang_init(const char *saved_lang, const char *env_override)
{
    ui_lang_shutdown();
    char chosen[UI_LANG_CODE_MAX] = "zh-CN";
    if (env_override && env_override[0]) {
        char tmp[UI_LANG_CODE_MAX];
        if (ui_lang_normalize(env_override, tmp, sizeof tmp)) {
            copy_str(chosen, sizeof chosen, tmp);
        } else {
            fprintf(stderr, "ui-lang: ignoring invalid Z4OS_LANG=%s\n", env_override);
        }
    }
    if (!strcmp(chosen, "zh-CN") && saved_lang && saved_lang[0]) {
        char tmp[UI_LANG_CODE_MAX];
        if (!(env_override && env_override[0] && ui_lang_valid(env_override)) &&
            ui_lang_normalize(saved_lang, tmp, sizeof tmp)) {
            copy_str(chosen, sizeof chosen, tmp);
        }
    }
    copy_str(g_active, sizeof g_active, chosen);

    if (!strcmp(g_active, "en-US")) {
        const char *dir = getenv("Z4OS_I18N_DIR");
        if (!dir || !dir[0]) dir = "/apps/assets/i18n";
        char path[512];
        snprintf(path, sizeof path, "%s/ui.en-US.txt", dir);
        load_catalog(path);
        g_loaded = g_nent > 0;
        fprintf(stderr, "ui-lang: active=en-US entries=%d%s\n", g_nent,
                g_loaded ? "" : " (fallback to zh-CN source strings)");
    } else {
        fprintf(stderr, "ui-lang: active=zh-CN (source strings)\n");
    }
}

const char *ui_lang_current(void) { return g_active; }
int ui_lang_is_en(void) { return !strcmp(g_active, "en-US"); }

static const char *find_plain(const char *zh)
{
    for (int i = 0; i < g_nent; i++)
        if (!g_ent[i].ctx[0] && !strcmp(g_ent[i].key, zh)) return g_ent[i].val;
    return NULL;
}

const char *ui_tr(const char *zh)
{
    if (!zh) return "";
    if (!g_loaded || !ui_lang_is_en()) return zh;
    const char *v = find_plain(zh);
    return v ? v : zh;
}

const char *ui_tr_ctx(const char *ctx, const char *zh)
{
    if (!zh) return "";
    if (!g_loaded || !ui_lang_is_en()) return zh;
    if (ctx && ctx[0]) {
        for (int i = 0; i < g_nent; i++)
            if (g_ent[i].ctx[0] && !strcmp(g_ent[i].ctx, ctx) && !strcmp(g_ent[i].key, zh)) return g_ent[i].val;
    }
    const char *v = find_plain(zh);
    return v ? v : zh;
}

int ui_fmt(char *out, size_t n, const char *zh_fmt, ...)
{
    if (!out || !n) return 0;
    const char *fmt = ui_tr(zh_fmt);
    va_list ap;
    va_start(ap, zh_fmt);
    int r = vsnprintf(out, n, fmt, ap);
    va_end(ap);
    return r;
}

void ui_lang_shutdown(void)
{
    memset(g_ent, 0, sizeof g_ent);
    g_nent = 0;
    g_loaded = 0;
    copy_str(g_active, sizeof g_active, "zh-CN");
}
