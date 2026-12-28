/* game_sort —— 游戏列表机种内排序键（按首字母）
 *
 * 背景（2026-12-29）：游戏页“全部”原来机种内用 strcmp(name) 排，中文按 UTF-8
 * 码位序（如 三国志/三目童子/中东战争/人间兵器/兔宝宝…），看起来像首字母却完全
 * 不是拼音顺序。现改为：
 *   - 数字 0-9 在前，英文 A-Z 忽略大小写；
 *   - 中文用既有 PY_INIT（拼音首字母，与搜索一致）；
 *   - 同一个首字母下按整名的首字母序列继续细分（超级魂斗罗 cjhdl 在 超级马里奥
 *     兄弟 cjmlaxd 之前；同音字最后按原名兜底）；
 *   - 标点/空白（含中文标点、全角符号）跳过；表外汉字/假名等归到 '~'（字母之后）。
 * 纯 C、无 SDL 依赖，主机单测 tests/unit/test_game_sort.c 直接覆盖。 */
#include "game_sort.h"
#include <string.h>
#include <strings.h>

extern const unsigned char PY_INIT[27648];

/* 非 ASCII 标点/符号：找首字母时跳过（不把《》★ 等当成首字母）。 */
static int cp_is_punct(unsigned cp)
{
    return (cp >= 0x00A0 && cp <= 0x00BF) ||
           (cp >= 0x2000 && cp <= 0x206F) ||
           (cp >= 0x2190 && cp <= 0x2BFF) ||   /* 箭头/数学符号/★☆♪ 等 */
           (cp >= 0x3000 && cp <= 0x303F) ||
           (cp >= 0x1F000 && cp <= 0x1FAFF) || /* emoji */
           (cp >= 0xFE30 && cp <= 0xFE4F) ||
           (cp >= 0xFF00 && cp <= 0xFF0F) ||
           (cp >= 0xFF1A && cp <= 0xFF20) ||
           (cp >= 0xFF3B && cp <= 0xFF40) ||
           (cp >= 0xFF5B && cp <= 0xFF65);
}

size_t game_name_key(const char *name, char *out, size_t cap)
{
    size_t o = 0;
    if (!cap) return 0;
    const unsigned char *p = (const unsigned char *)(name ? name : "");
    while (*p) {
        unsigned cp;
        int len;
        if (*p < 0x80) { cp = *p; len = 1; }
        else if ((*p & 0xE0) == 0xC0) { cp = *p & 0x1F; len = 2; }
        else if ((*p & 0xF0) == 0xE0) { cp = *p & 0x0F; len = 3; }
        else if ((*p & 0xF8) == 0xF0) { cp = *p & 0x07; len = 4; }
        else { p++; continue; }
        if (len > 1) {
            int bad = 0;
            for (int i = 1; i < len; i++) {
                if (!p[i] || (p[i] & 0xC0) != 0x80) { bad = 1; break; }
                cp = (cp << 6) | (p[i] & 0x3F);
            }
            if (bad) { p++; continue; }
        }
        int k = -1;
        if (cp < 0x80) {
            if (cp >= '0' && cp <= '9') k = (int)cp;
            else if (cp >= 'a' && cp <= 'z') k = (int)cp;
            else if (cp >= 'A' && cp <= 'Z') k = (int)cp - 'A' + 'a';
            /* 其它 ASCII 标点/空白：跳过 */
        } else if (cp >= 0x3400 && cp <= 0x9FFF) {
            unsigned char v = PY_INIT[cp - 0x3400];
            if (v >= 1 && v <= 26) k = 'a' + v - 1;
            else if (o == 0) k = '~';      /* 表外汉字：排字母之后 */
        } else if (!cp_is_punct(cp) && o == 0) {
            k = '~';                        /* 假名/谚文等未知字母：排字母之后 */
        }
        if (k >= 0 && o + 1 < cap) out[o++] = (char)k;
        p += len;
    }
    if (o == 0 && cap > 1) out[o++] = '~';
    out[o] = 0;
    return o;
}

int game_name_cmp(const char *a, const char *b)
{
    char ka[256], kb[256];
    if (!a) a = "";
    if (!b) b = "";
    game_name_key(a, ka, sizeof ka);
    game_name_key(b, kb, sizeof kb);
    int c = strcmp(ka, kb);
    if (c) return c;
    c = strcasecmp(a, b);
    if (c) return c;
    return strcmp(a, b);
}
