/* json —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

int json_int(const char *s, const char *key, int def)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(s, pat);
    if (!p) return def;
    p = strchr(p + strlen(pat), ':');
    if (!p) return def;
    return atoi(p + 1);
}

void json_str(const char *s, const char *key, char *out, int n)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(s, pat);
    out[0] = 0;
    if (!p) return;
    p = strchr(p + strlen(pat), ':');
    if (!p) return;
    p = strchr(p, '"');
    if (!p) return;
    const char *e = strchr(p + 1, '"');
    if (!e) return;
    int len = (int)(e - p - 1);
    if (len >= n) len = n - 1;
    memcpy(out, p + 1, len);
    out[len] = 0;
}

int json_bool(const char *s, const char *key, int def)
{
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(s, pat);
    if (!p) return def;
    p = strchr(p + strlen(pat), ':');
    if (!p) return def;
    p++;
    while (*p == ' ') p++;
    if (!strncmp(p, "true", 4)) return 1;
    if (!strncmp(p, "false", 5)) return 0;
    return def;
}

void json_str_of(const char *buf, const char *key, char *out, size_t n)
{
    out[0] = 0;
    char pat[48];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(buf, pat);
    if (!p) return;
    p = strchr(p + strlen(pat), ':');
    if (!p) return;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    size_t i = 0;
    if (*p == '"') {                     /* 带引号的字符串值 */
        p++;
        while (*p && *p != '"' && i + 1 < n) out[i++] = *p++;
    } else {                             /* 裸值（数字/布尔），读到 , } 或空白为止 */
        while (*p && *p != ',' && *p != '}' && *p != ' ' && *p != '\n' && i + 1 < n)
            out[i++] = *p++;
    }
    out[i] = 0;
}


int json_int_of(const char *buf, const char *key, int def)
{
    char pat[48];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(buf, pat);
    if (!p) return def;
    p = strchr(p + strlen(pat), ':');
    if (!p) return def;
    p++;
    while (*p == ' ' || *p == '"') p++;
    if (*p < '0' || *p > '9') return def;
    return atoi(p);
}

/* @key → json 字段名（新增通用设置项时只改这张表 + 注入表） */

int json_field(const char *buf, const char *key, char *out, size_t n)
{
    out[0] = 0;
    if (!buf || !buf[0]) return 0;
    char pat[64];
    snprintf(pat, sizeof(pat), "\"%s\"", key);
    const char *p = strstr(buf, pat);
    if (!p) return 0;
    p = strchr(p + strlen(pat), ':');
    if (!p) return 0;
    p++;
    while (*p == ' ' || *p == '\t') p++;
    if (*p != '"') return 0;
    p++;
    const char *q = strchr(p, '"');
    if (!q) return 0;
    size_t len = (size_t)(q - p);
    if (len >= n) len = n - 1;
    memcpy(out, p, len);
    out[len] = 0;
    return 1;
}

/* 找启动脚本：config.launch → launch.sh → 目录内第一个 .sh */
