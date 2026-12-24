/* test_ui_lang.c — UI 语言包（独立于 coreopts i18n.c）加载/回退/上下文/格式/边界 */
#include "ui_lang.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void write_catalog(const char *dir, const char *body)
{
    char p[512];
    snprintf(p, sizeof p, "%s/ui.en-US.txt", dir);
    FILE *f = fopen(p, "wb");
    if (!f) { printf("FAIL cannot write %s\n", p); fails++; return; }
    fwrite(body, 1, strlen(body), f);
    fclose(f);
}

int main(void)
{
    char dir[] = "/tmp/z4os-i18n-test-XXXXXX";
    if (!mkdtemp(dir)) { printf("FAIL mkdtemp\n"); return 1; }
    setenv("Z4OS_I18N_DIR", dir, 1);
    unsetenv("Z4OS_LANG");

    char out[8];
    /* normalize / valid */
    CHECK(ui_lang_normalize("en", out, sizeof out) && !strcmp(out, "en-US"));
    CHECK(ui_lang_normalize("en_US", out, sizeof out) && !strcmp(out, "en-US"));
    CHECK(ui_lang_normalize("zh", out, sizeof out) && !strcmp(out, "zh-CN"));
    CHECK(ui_lang_normalize("zh-CN", out, sizeof out) && !strcmp(out, "zh-CN"));
    CHECK(!ui_lang_normalize("fr-FR", out, sizeof out));
    CHECK(!ui_lang_normalize("", out, sizeof out));
    CHECK(!ui_lang_normalize(NULL, out, sizeof out));
    CHECK(ui_lang_valid("en-US") && ui_lang_valid("zh-CN") && !ui_lang_valid("en-GB"));

    const char *cat =
        "# comment\n"
        "设置=Settings\n"
        "收藏=Favorites\n"
        "home.favorites|收藏=Favorites\n"
        "hud.action.favorite|收藏=Favorite\n"
        "共 %d 个=%d total\n"
        "搜索「%s」：%d 个=Search \"%s\": %d\n"
        "音量 %d%%=Volume %d%%\n"
        "no eq line\n"
        "=no key\n"
        "emptyval=\n"
        "收藏=DuplicateIgnored\n";
    write_catalog(dir, cat);

    /* default zh-CN: source strings, no lookup */
    ui_lang_init("zh-CN", NULL);
    CHECK(!strcmp(ui_lang_current(), "zh-CN"));
    CHECK(!ui_lang_is_en());
    CHECK(!strcmp(ui_tr("设置"), "设置"));
    CHECK(!strcmp(ui_tr_ctx("hud.action.favorite", "收藏"), "收藏"));

    /* en-US: plain / ctx / fallback */
    ui_lang_init("en-US", NULL);
    CHECK(!strcmp(ui_lang_current(), "en-US"));
    CHECK(ui_lang_is_en());
    CHECK(!strcmp(ui_tr("设置"), "Settings"));
    CHECK(!strcmp(ui_tr("收藏"), "Favorites"));                 /* first duplicate kept */
    CHECK(!strcmp(ui_tr_ctx("home.favorites", "收藏"), "Favorites"));
    CHECK(!strcmp(ui_tr_ctx("hud.action.favorite", "收藏"), "Favorite"));
    CHECK(!strcmp(ui_tr_ctx("unknown.ctx", "收藏"), "Favorites")); /* ctx miss -> plain */
    CHECK(!strcmp(ui_tr_ctx("", "设置"), "Settings"));
    CHECK(!strcmp(ui_tr("不存在的词条"), "不存在的词条"));          /* missing -> source */
    CHECK(!strcmp(ui_tr(NULL), ""));
    CHECK(!strcmp(ui_tr("no eq line"), "no eq line"));           /* malformed skipped */
    CHECK(!strcmp(ui_tr("emptyval"), "emptyval"));               /* empty value = missing */

    char buf[128];
    CHECK(ui_fmt(buf, sizeof buf, "共 %d 个", 7) > 0 && !strcmp(buf, "7 total"));
    CHECK(ui_fmt(buf, sizeof buf, "搜索「%s」：%d 个", "Mario", 2) > 0 && !strcmp(buf, "Search \"Mario\": 2"));
    CHECK(ui_fmt(buf, sizeof buf, "音量 %d%%", 50) > 0 && !strcmp(buf, "Volume 50%"));
    CHECK(ui_fmt(buf, sizeof buf, "未收录模板 %d", 3) > 0 && !strcmp(buf, "未收录模板 3"));
    CHECK(ui_fmt(buf, 4, "共 %d 个", 12345) > 0 && !strcmp(buf, "123")); /* truncation safe */
    CHECK(ui_fmt(NULL, 10, "共 %d 个", 1) == 0);

    /* env precedence: valid env > saved; invalid env ignored */
    ui_lang_init("zh-CN", "en");
    CHECK(!strcmp(ui_lang_current(), "en-US") && !strcmp(ui_tr("设置"), "Settings"));
    ui_lang_init("en-US", "zh-CN");
    CHECK(!strcmp(ui_lang_current(), "zh-CN") && !strcmp(ui_tr("设置"), "设置"));
    ui_lang_init("en-US", "fr-FR");
    CHECK(!strcmp(ui_lang_current(), "en-US") && !strcmp(ui_tr("设置"), "Settings"));
    ui_lang_init("fr-FR", NULL);
    CHECK(!strcmp(ui_lang_current(), "zh-CN") && !strcmp(ui_tr("设置"), "设置"));  /* bad saved -> default */

    /* BOM + CRLF + whitespace trimming + ctx-only key */
    write_catalog(dir,
        "\xEF\xBB\xBF设置=Settings\r\n"
        "  首页  =  Home  \r\n"
        "only.ctx|只有上下文=Context only\r\n"
        "only.ctx|只有上下文=Ignored dup\r\n");
    ui_lang_init("en-US", NULL);
    CHECK(!strcmp(ui_tr("设置"), "Settings"));
    CHECK(!strcmp(ui_tr("首页"), "Home"));
    CHECK(!strcmp(ui_tr("只有上下文"), "只有上下文"));  /* ctx-only not plain */
    CHECK(!strcmp(ui_tr_ctx("only.ctx", "只有上下文"), "Context only"));

    /* missing catalog dir -> active stays en-US but all strings fall back to source */
    setenv("Z4OS_I18N_DIR", "/tmp/z4os-i18n-does-not-exist-xyz", 1);
    ui_lang_init("en-US", NULL);
    CHECK(!strcmp(ui_lang_current(), "en-US"));
    CHECK(!strcmp(ui_tr("设置"), "设置"));
    CHECK(ui_fmt(buf, sizeof buf, "共 %d 个", 2) > 0 && !strcmp(buf, "共 2 个"));
    setenv("Z4OS_I18N_DIR", dir, 1);

    /* shutdown resets */
    ui_lang_init("en-US", NULL);
    CHECK(!strcmp(ui_tr("设置"), "Settings"));
    ui_lang_shutdown();
    CHECK(!strcmp(ui_lang_current(), "zh-CN") && !ui_lang_is_en());
    CHECK(!strcmp(ui_tr("设置"), "设置"));

    char p[512];
    snprintf(p, sizeof p, "%s/ui.en-US.txt", dir);
    unlink(p);
    rmdir(dir);

    if (fails) { printf("test_ui_lang: %d FAILED\n", fails); return 1; }
    printf("test_ui_lang: OK\n");
    return 0;
}
