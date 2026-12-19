/* z4util.c —— 纯逻辑工具实现（无 SDL / 无全局依赖，可主机单测） */
#include "z4util.h"
#include <stdio.h>
#include <string.h>

size_t zu_sh_quote(char *out, size_t n, const char *s)
{
    if (!s) s = "";
    size_t need = 2;                              /* 首尾单引号 */
    for (const unsigned char *p = (const unsigned char *)s; *p; p++)
        need += (*p == '\'') ? 4 : 1;             /* '\'' = 4 字符 */
    if (n == 0) return need;
    if (need >= n) { out[0] = 0; return need; }   /* 放不下 → 置空，避免半截脚本 */
    size_t w = 0;
    out[w++] = '\'';
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '\'') {
            out[w++] = '\''; out[w++] = '\\'; out[w++] = '\''; out[w++] = '\'';
        } else {
            out[w++] = (char)*p;
        }
    }
    out[w++] = '\'';
    out[w] = 0;
    return need;
}

/* 合法 UTF-8 序列长度（1..4）；非法返回 0。
 * 严格校验：拒绝超长编码、代理区 U+D800..DFFF、>U+10FFFF；避免把非法字节原样写进 JSON。 */
static size_t zu_utf8_seq(const unsigned char *p)
{
    unsigned char c = p[0];
    if (c < 0x80) return 1;
    if (c >= 0xC2 && c <= 0xDF)
        return (p[1] >= 0x80 && p[1] <= 0xBF) ? 2 : 0;
    if (c >= 0xE0 && c <= 0xEF) {
        unsigned char b = p[1];
        if (b < 0x80 || b > 0xBF) return 0;
        if (c == 0xE0 && b < 0xA0) return 0;      /* 超长编码 */
        if (c == 0xED && b > 0x9F) return 0;      /* 代理区 */
        return (p[2] >= 0x80 && p[2] <= 0xBF) ? 3 : 0;
    }
    if (c >= 0xF0 && c <= 0xF4) {
        unsigned char b = p[1];
        if (b < 0x80 || b > 0xBF) return 0;
        if (c == 0xF0 && b < 0x90) return 0;      /* 超长编码 */
        if (c == 0xF4 && b > 0x8F) return 0;      /* > U+10FFFF */
        return (p[2] >= 0x80 && p[2] <= 0xBF && p[3] >= 0x80 && p[3] <= 0xBF) ? 4 : 0;
    }
    return 0;
}

size_t zu_json_escape(char *out, size_t n, const char *s)
{
    static const char replacement[] = "\xEF\xBF\xBD";   /* U+FFFD：非法 UTF-8 字节的合法表示 */
    if (!s) s = "";
    const unsigned char *p0 = (const unsigned char *)s;
    size_t need = 0;
    /* 第一遍：计算输出字节数（含非法字节 → 3 字节 U+FFFD） */
    for (const unsigned char *p = p0; *p; ) {
        unsigned char c = *p;
        if (c < 0x80) {
            if (c == '"' || c == '\\' || c == '\b' || c == '\f' || c == '\n' || c == '\r' || c == '\t') need += 2;
            else if (c < 0x20) need += 6;             /* \u00XX */
            else need += 1;
            p++;
        } else {
            size_t L = zu_utf8_seq(p);
            if (L) { need += L; p += L; }
            else { need += 3; p++; }                  /* 非法字节 → U+FFFD */
        }
    }
    if (n == 0) return need;
    if (need >= n) { out[0] = 0; return need; }
    size_t w = 0;
    static const char hex[] = "0123456789abcdef";
    for (const unsigned char *p = p0; *p; ) {
        unsigned char c = *p;
        if (c >= 0x80) {
            size_t L = zu_utf8_seq(p);
            if (L) {
                memcpy(out + w, p, L); w += L; p += L;
            } else {
                memcpy(out + w, replacement, 3); w += 3; p++;
            }
            continue;
        }
        switch (c) {
        case '"':  out[w++] = '\\'; out[w++] = '"';  break;
        case '\\': out[w++] = '\\'; out[w++] = '\\'; break;
        case '\b': out[w++] = '\\'; out[w++] = 'b';  break;
        case '\f': out[w++] = '\\'; out[w++] = 'f';  break;
        case '\n': out[w++] = '\\'; out[w++] = 'n';  break;
        case '\r': out[w++] = '\\'; out[w++] = 'r';  break;
        case '\t': out[w++] = '\\'; out[w++] = 't';  break;
        default:
            if (c < 0x20) {
                out[w++] = '\\'; out[w++] = 'u'; out[w++] = '0'; out[w++] = '0';
                out[w++] = hex[c >> 4]; out[w++] = hex[c & 15];
            } else {
                out[w++] = (char)c;
            }
            break;
        }
        p++;
    }
    out[w] = 0;
    return need;
}

void zu_join(char *out, size_t n, const char *dir, const char *name)
{
    if (n == 0) return;
    if (!name) name = "";
    if (!strcmp(name, "..")) {
        size_t l = strlen(dir);
        while (l > 0 && dir[l - 1] != '/') l--;
        if (l > 1) l--;                                  /* 去掉末尾 '/' */
        if (l == 0) { snprintf(out, n, "%s", dir); return; } /* 上层传根时保持原样 */
        if (l >= n) l = n - 1;
        memcpy(out, dir, l);
        out[l] = 0;
        return;
    }
    size_t dl = strlen(dir), nl = strlen(name);
    if (dl + nl + 2 > n) {
        if (n <= 2) { out[0] = 0; return; }
        nl = n - dl - 2;
    }
    memcpy(out, dir, dl);
    out[dl] = '/';
    memcpy(out + dl + 1, name, nl);
    out[dl + 1 + nl] = 0;
}

const char *zu_base(const char *p)
{
    if (!p) return "";
    const char *s = strrchr(p, '/');
    return s ? s + 1 : p;
}

int zu_in_root(const char *p, const char *root)
{
    if (!p || !root) return 0;
    size_t rl = strlen(root);
    if (strncmp(p, root, rl) != 0) return 0;
    return (p[rl] == 0 || p[rl] == '/');
}
