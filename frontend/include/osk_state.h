/* osk_state.h —— 虚拟键盘（OSK）状态（2026-12-17 从 app.c 全局收敛）
 *
 * 归属：osk_state.c 持有唯一 static 实例，跨模块经 osk_state() 访问。
 * 字段：开关/层/焦点/输入缓冲/用途，以及每帧由 osk.c 计算的按键布局表（rect/nkey）。
 * 迁移期兼容：z4os.h 末尾宏把旧名 osk_* 映射到 osk_state()->字段；
 * 新代码请直接写 osk_state()->open 等。
 */
#ifndef OSK_STATE_H
#define OSK_STATE_H

#include "z4types.h"

#ifndef OSK_NROWS
#define OSK_NROWS 4
#endif

typedef struct {
    int  open;                 /* OSK 是否打开 */
    int  layer;                /* 0=字母 1=符号/数字 */
    int  focus_key;            /* 当前焦点键（≥100 = 功能键）——不能叫 focus：z4os.h 里 focus 是 NavState 宏 */
    char text[160];            /* 输入缓冲（UTF-8） */
    int  len;                  /* 当前光标后字节数（= strlen(text)） */
    int  purpose;              /* 0=搜索 1=Wi-Fi 密码 13=新建文件夹/重命名 … */
    R    rect[OSK_NROWS][16];  /* 每帧计算：每个键的矩形（osk.c 写 / osk 绘制与命中读） */
    int  nkey[OSK_NROWS];      /* 每帧计算：每行键数 */
} OskState;

/* 唯一实例（osk_state.c 内 static）；返回可读写指针。 */
OskState *osk_state(void);

#endif
