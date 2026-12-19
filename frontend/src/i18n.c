/* i18n —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "i18n_state.h"

void zh_strip(char *s)
{
    size_t l = strlen(s);
    while (l && (s[l-1] == '\n' || s[l-1] == '\r')) s[--l] = 0;
}


void zh_load(void)
{
    I18nState *z4s_i18n = i18n_state();
    if (z4s_i18n->zh_loaded) return;
    z4s_i18n->zh_loaded = 1;
    FILE *f = fopen("/apps/emulators/conf/coreopts_zh.txt", "r");
    if (!f) return;
    char line[256];
    while (fgets(line, sizeof(line), f)) {
        zh_strip(line);
        if (line[0] == '#' || !line[0]) continue;
        int is_key = (line[0] == 'K' && line[1] == ':');
        int is_val = (line[0] == 'V' && line[1] == ':');
        if (!is_key && !is_val) continue;
        char *eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0;
        const char *kk = line + 2;
        if (is_key && z4s_i18n->n_zh_k < MAX_ZH) {
            ccpy(z4s_i18n->zh_kkey[z4s_i18n->n_zh_k], sizeof(z4s_i18n->zh_kkey[0]), kk);
            snprintf(z4s_i18n->zh_kval[z4s_i18n->n_zh_k], sizeof(z4s_i18n->zh_kval[0]), "%s", eq + 1);
            z4s_i18n->n_zh_k++;
        } else if (is_val && z4s_i18n->n_zh_v < MAX_ZH) {
            ccpy(z4s_i18n->zh_vkey[z4s_i18n->n_zh_v], sizeof(z4s_i18n->zh_vkey[0]), kk);
            snprintf(z4s_i18n->zh_vval[z4s_i18n->n_zh_v], sizeof(z4s_i18n->zh_vval[0]), "%s", eq + 1);
            z4s_i18n->n_zh_v++;
        }
    }
    fclose(f);
    fprintf(stderr, "z4os-shell: 选项词典 %d 项名 / %d 值\n", z4s_i18n->n_zh_k, z4s_i18n->n_zh_v);
}


const char *zh_key(const char *k)
{
    I18nState *z4s_i18n = i18n_state();
    for (int i = 0; i < z4s_i18n->n_zh_k; i++)
        if (!strcmp(z4s_i18n->zh_kkey[i], k)) return z4s_i18n->zh_kval[i];
    return NULL;
}


const char *zh_val(const char *v)
{
    I18nState *z4s_i18n = i18n_state();
    for (int i = 0; i < z4s_i18n->n_zh_v; i++)
        if (!strcmp(z4s_i18n->zh_vkey[i], v)) return z4s_i18n->zh_vval[i];
    return NULL;
}

/* ---------------- 显示项（宿主级：缩放 / 过滤 / 叠加层） ----------------
 * 与核心无关，由 z4run 渲染层生效；存 /data/config/emulators/<sys>.json，
 * launch.sh 读成 --scale/--filter/--overlay 参数。全局默认 /data/config/display.json。
 */

/* ---- i18n 状态归属（原 app.c 的 zh_* → i18n.c 私有） ---- */
static I18nState IS;
I18nState *i18n_state(void) { return &IS; }
