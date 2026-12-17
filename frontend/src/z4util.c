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

size_t zu_json_escape(char *out, size_t n, const char *s)
{
    if (!s) s = "";
    size_t need = 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        unsigned char c = *p;
        if (c == '"' || c == '\\' || c == '\b' || c == '\f' || c == '\n' || c == '\r' || c == '\t') need += 2;
        else if (c < 0x20) need += 6;             /* \u00XX */
        else need += 1;
    }
    if (n == 0) return need;
    if (need >= n) { out[0] = 0; return need; }
    size_t w = 0;
    static const char hex[] = "0123456789abcdef";
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        unsigned char c = *p;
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
