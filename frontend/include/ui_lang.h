/* ui_lang.h —— Z4OS 前端 UI 多语言（独立于核心选项词典 i18n.c / coreopts_zh.txt）
 *
 * 设计：
 *   - UI 语言包：/apps/assets/i18n/ui.en-US.txt（tracked 源 frontend/assets/i18n/，由
 *     tools/i18n/sync-to-apps.sh 同步）；当前仅 en-US 有文件，zh-CN 直接使用源码中文。
 *   - key = UI 源中文串（精确匹配）；value = 英文。可选 ctx|source 上下文覆盖。
 *   - 只在 UI 调用点显式调用 ui_tr()/ui_tr_ctx()/ui_fmt()；不要改 text 层全局查表，
 *     以免误译游戏名/文件名/SSID/阅读器内容/核心选项。
 *   - 纯 C、无 SDL 依赖，便于主机单测；状态在本模块内。
 */
#ifndef UI_LANG_H
#define UI_LANG_H

#include <stddef.h>

#define UI_LANG_CODE_MAX 8

/* 归一化 locale（zh / zh-CN / zh_CN -> "zh-CN"；en / en-US / en_US -> "en-US"）。
 * 成功返回 1 并写入 out；非法/容量不足返回 0。 */
int ui_lang_normalize(const char *in, char *out, size_t outsz);
int ui_lang_valid(const char *locale);

/* 初始化：优先级 有效 env_override（Z4OS_LANG）> 已保存 saved_lang > 默认 zh-CN。
 * 活动语言 zh-CN 时直接返回源中文（不读词典）；en-US 时读
 * ${Z4OS_I18N_DIR:-/apps/assets/i18n}/ui.en-US.txt，失败/缺失则回退中文源。 */
void ui_lang_init(const char *saved_lang, const char *env_override);

const char *ui_lang_current(void);     /* "zh-CN" / "en-US" */
int ui_lang_is_en(void);               /* 1 = en-US 活动 */

/* 查 UI 词条：未命中/非英文活动语言 → 返回源中文 zh（绝不返回 key ID/空白）。 */
const char *ui_tr(const char *zh);
/* 先查 ctx|source，再回退 source；ctx 为空时等同 ui_tr。 */
const char *ui_tr_ctx(const char *ctx, const char *zh);

/* 翻译 printf 模板后再格式化（参数顺序/类型必须与中文模板一致）。返回 vsnprintf 结果。 */
int ui_fmt(char *out, size_t n, const char *zh_fmt, ...);

/* 测试/重载用：清空已加载词典并恢复 zh-CN。 */
void ui_lang_shutdown(void);

#endif /* UI_LANG_H */
