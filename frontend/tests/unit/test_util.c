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

/* 严格 UTF-8 校验（测试用；拒绝超长/代理区/越界/截断） */
static int utf8_ok(const char *s)
{
    const unsigned char *p = (const unsigned char *)s;
    while (*p) {
        if (*p < 0x80) { p++; continue; }
        unsigned char c = *p; size_t n;
        if (c >= 0xC2 && c <= 0xDF) { n = 2; if (p[1] < 0x80 || p[1] > 0xBF) return 0; }
        else if (c >= 0xE0 && c <= 0xEF) {
            n = 3; unsigned char b = p[1];
            if (b < 0x80 || b > 0xBF) return 0;
            if (c == 0xE0 && b < 0xA0) return 0;
            if (c == 0xED && b > 0x9F) return 0;
            if (p[2] < 0x80 || p[2] > 0xBF) return 0;
        } else if (c >= 0xF0 && c <= 0xF4) {
            n = 4; unsigned char b = p[1];
            if (b < 0x80 || b > 0xBF) return 0;
            if (c == 0xF0 && b < 0x90) return 0;
            if (c == 0xF4 && b > 0x8F) return 0;
            if (p[2] < 0x80 || p[2] > 0xBF || p[3] < 0x80 || p[3] > 0xBF) return 0;
        } else return 0;
        p += n;
    }
    return 1;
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

    /* 非法 UTF-8（GBK 路径字节）：逐个替换为 U+FFFD，输出必须是合法 UTF-8 JSON 字符串 */
    n = zu_json_escape(o, sizeof o, "\xC4\xE3\xBA\xC3");          /* GBK "你好" */
    CHECK(n == 12);
    CHECK(!strcmp(o, "\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD\xEF\xBF\xBD"));
    CHECK(utf8_ok(o));

    /* 混合：ASCII + 合法 UTF-8（中）+ 非法字节 + ASCII */
    n = zu_json_escape(o, sizeof o, "A\xE4\xB8\xAD\xC4\xE3z");
    CHECK(n == 1 + 3 + 6 + 1);
    CHECK(!strcmp(o, "A\xE4\xB8\xAD\xEF\xBF\xBD\xEF\xBF\xBDz"));
    CHECK(utf8_ok(o));

    /* 截断序列 / 超长编码 / 代理区 / >U+10FFFF：都不得原样透传 */
    n = zu_json_escape(o, sizeof o, "\xE4\xB8");
    CHECK(n == 6 && !strcmp(o, "\xEF\xBF\xBD\xEF\xBF\xBD") && utf8_ok(o));
    n = zu_json_escape(o, sizeof o, "\xC0\xAF");
    CHECK(n == 6 && !strcmp(o, "\xEF\xBF\xBD\xEF\xBF\xBD") && utf8_ok(o));
    n = zu_json_escape(o, sizeof o, "\xED\xA0\x80");
    CHECK(n == 9 && utf8_ok(o));
    n = zu_json_escape(o, sizeof o, "\xF4\x90\x80\x80");
    CHECK(n == 12 && utf8_ok(o));

    /* 合法 4 字节 UTF-8 原样通过 */
    n = zu_json_escape(o, sizeof o, "\xF0\x9F\x98\x80");
    CHECK(n == 4 && !strcmp(o, "\xF0\x9F\x98\x80") && utf8_ok(o));

    /* 非法字节替换也需要空间：tiny 放不下就置空并返回所需长度 */
    char tiny2[3] = "zz";
    n = zu_json_escape(tiny2, sizeof tiny2, "\xC4");
    CHECK(n == 3 && tiny2[0] == 0);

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
