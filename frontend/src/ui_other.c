/* ui_other —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_other(void)
{
    const char *items[][2] = {
        { "系统信息", "版本与硬件" },
        { "目录帮助", "文件放哪里" },
        { "按键测试", "手柄按键与摇杆" },
        { "关于",     "开源协议与声明" },
        { "文件管理", "ROM 卡文件" },
        { "eMMC 工具", "写入/备份系统" },
    };
    int cols = 4, gap = px(12), x0 = px(28), y0 = px(82);
    int cw = (P.w - px(56) - (cols - 1) * gap) / cols;
    int ch = px(88);
    int nitems = (int)(sizeof(items) / sizeof(items[0]));
    for (int i = 0; i < nitems; i++) {
        int c = i % cols, r = i / cols;
        R t = { x0 + c * (cw + gap), y0 + r * (ch + gap), cw, ch };
        if (t.y + t.h > P.h - px(66)) break;
        shadow(t, px(20), px(8), 110);
        card(t, px(20), C_CARD);
        card_border(t, px(20), 0x2a3242, 1);
        R ico = { t.x + px(14), t.y + px(14), px(38), px(38) };
        card(ico, px(8), C_CARD2);
        const char *title = ui_tr(items[i][0]);
        const char *sub = ui_tr(items[i][1]);
        char ch1[8];
        int cl = utf8_len((unsigned char)title[0]);
        if (cl > 6) cl = 6;
        if (cl < 1) cl = 1;
        memcpy(ch1, title, cl);
        ch1[cl] = 0;
        text_ccy(ch1, ico.x + ico.w / 2, ico.y + ico.h / 2, 18, C_ACC);
        text(title, t.x + px(64), t.y + px(20), 14, C_TXT);
        text(sub, t.x + px(64), t.y + px(44), 10, C_DIM);
        if (focus_is(19, i)) card_border(t, px(20), C_ACC, 2);
        reg(t, 19, i);
    }
}

/* 待机时间选项（分钟）；0 = 永不待机。沿用旧的 0..3 索引含义，把「永不」放最后 */

/* 把设置同步给系统空闲管理（策略在 z4os-idle，前端只写阈值） */



/* 扫描 coreopts.txt 里的 [sys] 段名 */
/* 核心短名（磁贴显示，过长的精简）：按机种给 */
