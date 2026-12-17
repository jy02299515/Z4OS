/* i18n_state.h —— 核心选项中文键值表/加载状态（2026-12-17 从 app.c 全局收敛；i18n.c 持有） */
#ifndef I18N_STATE_H
#define I18N_STATE_H

typedef struct {
    char zh_kkey[MAX_ZH][256];
    char zh_kval[MAX_ZH][64];
    int  n_zh_k;
    char zh_vkey[MAX_ZH][256];
    char zh_vval[MAX_ZH][48];
    int  n_zh_v;
    int  zh_loaded;
} I18nState;

I18nState *i18n_state(void);

#endif
