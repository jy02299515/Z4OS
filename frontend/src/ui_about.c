/* ui_about —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_about(void)
{
    about_load();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);      /* 与核心设置窗口同尺寸 */
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b("关于 Z4OS", p.x + px(28), p.y + px(22), 20, C_TXT);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    int top = p.y + px(78), bottom = p.y + p.h - px(54);
    int row_h = (bottom - top) / ABOUT_ROWS;
    for (int i = 0; i < ABOUT_ROWS; i++) {
        int idx = about_top + i;
        if (idx >= about_n) break;
        text(about_lines[idx], p.x + px(28), top + i * row_h, 12, 0xc9d2e0);
    }
    text("↑↓ 滚动   B 返回", p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
    char fr[32];
    snprintf(fr, sizeof(fr), "%d/%d", about_top + 1, about_n);
    text_cy(fr, p.x + p.w - px(28) - text_w(fr, 12), p.y + p.h - px(30), 12, C_DIM);
}



void about_load(void)
{
    if (about_n >= 0) return;
    about_n = 0;
    FILE *f = fopen("/apps/assets/legal/about.txt", "r");
    if (f) {
        char line[160];
        while (about_n < ABOUT_MAX && fgets(line, sizeof(line), f)) {
            size_t l = strlen(line);
            while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
            snprintf(about_lines[about_n], sizeof(about_lines[0]), "%s", line);
            about_n++;
        }
        fclose(f);
    }
    if (about_n == 0) {
        static const char *def[] = {
            "Z4OS 前端 0.2.4",
            "",
            "本前端为 Z4OS 的图形界面，不含任何游戏 ROM、BIOS 或固件。",
            "这些文件均由用户在自有设备上自行准备。",
            "",
            "开源协议：见项目仓库 LICENSE（拟定 GPLv3）。",
            "第三方组件与声明：见 THIRD-PARTY-NOTICES。",
            "",
            "商标声明：PlayStation、Nintendo、SEGA 等为其各自",
            "所有者的商标；本项目与其无隶属关系，仅作兼容性说明。",
            "",
            "系统镜像包含厂商专有的 GPU 用户态驱动（Mali），",
            "该二进制不在本项目的开源许可范围内。",
        };
        for (unsigned i = 0; i < sizeof(def)/sizeof(def[0]); i++) {
            snprintf(about_lines[about_n], sizeof(about_lines[0]), "%s", def[i]);
            about_n++;
        }
    }
}

/* wpa_cli 输出里的非 ASCII 会写成 \xNN，转回 UTF-8 */
