/* coreopts —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void common_load(void)
{
    CoreState *z4s_core = core_state();
    if (z4s_core->n_common >= 0) return;
    z4s_core->n_common = 0;
    FILE *f = fopen("/apps/emulators/conf/coreopts_common.txt", "r");
    if (!f) return;
    char line[96];
    while (fgets(line, sizeof(line), f) && z4s_core->n_common < MAX_COPT) {
        size_t l = strlen(line);
        while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
        if (!line[0] || line[0] == '#') continue;
        snprintf(z4s_core->common_keys[z4s_core->n_common++], sizeof(z4s_core->common_keys[0]), "%s", line);
    }
    fclose(f);
}


int copt_is_common(const char *k)
{
    CoreState *z4s_core = core_state();
    for (int i = 0; i < z4s_core->n_common; i++)
        if (!strcmp(z4s_core->common_keys[i], k)) return 1;
    return 0;
}


void coreopts_visible(void)
{
    CoreState *z4s_core = core_state();
    common_load();
    z4s_core->n_copt_vis = 0;
    for (int i = 0; i < z4s_core->ncopts; i++) {
        int is_disp = (z4s_core->copts[i].key[0] == '@');
        if (z4s_core->core_view == 0) {
            if (is_disp) z4s_core->copt_vis[z4s_core->n_copt_vis++] = i;          /* 通用：只显示收敛项 */
        } else {
            if (!is_disp) z4s_core->copt_vis[z4s_core->n_copt_vis++] = i;         /* 核心：全部核心选项 */
        }
    }
}

/* 核心选项中文词典（/apps/emulators/conf/coreopts_zh.txt：K:key=中文 / V:value=中文） */

