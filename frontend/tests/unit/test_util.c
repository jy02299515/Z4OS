/* test_util.c —— z4util 纯逻辑单测：shell 单引号转义 / JSON 转义 / 路径拼接 */
#include "z4util.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void test_sh_quote(void)
{
    char o[256];
    size_t n = zu_sh_quote(o, sizeof o, "abc");
    CHECK(n == 5); CHECK(!strcmp(o, "'abc'"));

    n = zu_sh_quote(o, sizeof o, "");
    CHECK(n == 2); CHECK(!strcmp(o, "''"));

    /* 单引号 → '\'' */
    n = zu_sh_quote(o, sizeof o, "a'b");
    CHECK(n == 8); CHECK(!strcmp(o, "'a'\\''b'"));

    /* $ ` " \ 在单引号内都是字面量，不转义 */
    n = zu_sh_quote(o, sizeof o, "$HOME `id` \"x\" \\");
    CHECK(n == 18); CHECK(!strcmp(o, "'$HOME `id` \"x\" \\'"));

    /* 仅单引号 */
    n = zu_sh_quote(o, sizeof o, "'");
    CHECK(n == 6); CHECK(!strcmp(o, "''\\'''"));

    /* 换行原样保留（单引号内合法） */
    n = zu_sh_quote(o, sizeof o, "x\ny");
    CHECK(n == 5); CHECK(!strcmp(o, "'x\ny'"));

    /* 缓冲不够 → out 置空，返回所需长度 */
    char tiny[4] = "zzz";
    n = zu_sh_quote(tiny, sizeof tiny, "abc");
    CHECK(n == 5); CHECK(tiny[0] == 0);
    /* 恰好够（need = n-1） */
    char exact[6];
    n = zu_sh_quote(exact, sizeof exact, "abc");
    CHECK(n == 5); CHECK(!strcmp(exact, "'abc'"));
    /* n=0 不写内存 */
    CHECK(zu_sh_quote(NULL, 0, "abc") == 5);
}

static void test_json_escape(void)
{
    char o[256];
    size_t n = zu_json_escape(o, sizeof o, "a\"b\\c");
    CHECK(n == 7); CHECK(!strcmp(o, "a\\\"b\\\\c"));

    n = zu_json_escape(o, sizeof o, "\n\t\r\b\f");
    CHECK(n == 10); CHECK(!strcmp(o, "\\n\\t\\r\\b\\f"));

    n = zu_json_escape(o, sizeof o, "\x01\x1f");
    CHECK(n == 12); CHECK(!strcmp(o, "\\u0001\\u001f"));

    /* UTF-8 原样通过 */
    n = zu_json_escape(o, sizeof o, "中国/游戏.gb");
    CHECK(!strcmp(o, "中国/游戏.gb"));

    n = zu_json_escape(o, sizeof o, "");
    CHECK(n == 0); CHECK(o[0] == 0);

    char tiny[4] = "zzz";
    n = zu_json_escape(tiny, sizeof tiny, "a\"b");
    CHECK(n == 4); CHECK(tiny[0] == 0);
    CHECK(zu_json_escape(NULL, 0, "abc") == 3);
}

static void test_paths(void)
{
    char o[128];
    zu_join(o, sizeof o, "/media/roms/ROM", "game.gb");
    CHECK(!strcmp(o, "/media/roms/ROM/game.gb"));

    zu_join(o, sizeof o, "/media/roms/ROM", "..");
    CHECK(!strcmp(o, "/media/roms"));

    zu_join(o, sizeof o, "/media/roms", "..");
    CHECK(!strcmp(o, "/media"));

    zu_join(o, sizeof o, "/", "..");
    CHECK(!strcmp(o, "/"));

    zu_join(o, sizeof o, "/media/roms/ROM", "a b 中文.gba");
    CHECK(!strcmp(o, "/media/roms/ROM/a b 中文.gba"));

    CHECK(!strcmp(zu_base("/a/b/c.gb"), "c.gb"));
    CHECK(!strcmp(zu_base("/a/b/"), ""));
    CHECK(!strcmp(zu_base("plain"), "plain"));
    CHECK(!strcmp(zu_base(NULL), ""));

    CHECK(zu_in_root("/media/roms", "/media/roms") == 1);
    CHECK(zu_in_root("/media/roms/ROM/x", "/media/roms") == 1);
    CHECK(zu_in_root("/media/roms2/x", "/media/roms") == 0);
    CHECK(zu_in_root("/media", "/media/roms") == 0);
    CHECK(zu_in_root(NULL, "/media/roms") == 0);
    CHECK(zu_in_root("/media/roms/x", NULL) == 0);
}

int main(void)
{
    test_sh_quote();
    test_json_escape();
    test_paths();
    if (fails) { printf("test_util: %d FAILED\n", fails); return 1; }
    printf("test_util: OK\n");
    return 0;
}
