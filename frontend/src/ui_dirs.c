/* ui_dirs —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void dirs_load(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (z4s_ui->dirs_n >= 0) return;
    z4s_ui->dirs_n = 0;
    FILE *f = fopen("/apps/assets/help/dirs.txt", "r");
    if (f) {
        char line[160];
        while (z4s_ui->dirs_n < 200 && fgets(line, sizeof(line), f)) {
            size_t l = strlen(line);
            while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
            snprintf(z4s_ui->dirs_lines[z4s_ui->dirs_n], sizeof(z4s_ui->dirs_lines[0]), "%s", line);
            z4s_ui->dirs_n++;
        }
        fclose(f);
    }
    if (z4s_ui->dirs_n == 0) {
        static const char *def[] = {
            "游戏 ROM      /media/roms/ROM/<机种>/",
            "              例：ROM/sfc/、ROM/psx/、ROM/gba/",
            "",
            "游戏封面      /media/roms/ROM/<机种>/media/",
            "              文件名与 ROM 同名（.png/.jpg）",
            "              也可放 images/ covers/ 子目录",
            "",
            "Ports 游戏    /media/roms/ports/<游戏>/",
            "              目录里放启动脚本（.sh 或同名可执行）",
            "",
            "软件(APPS)    /media/roms/APPS/<应用>/",
            "              config.json（label/launch/needs/icon）",
            "              + 启动脚本 + 图标",
            "",
            "机种/模拟器图标 /apps/assets/icons/<名字>.png",
            "占位封面池      /apps/assets/covers/pool/",
            "占位封面池      /apps/assets/covers/pool/（20 张，按 ROM 哈希分配）",
        };
        for (unsigned i = 0; i < sizeof(def)/sizeof(def[0]); i++) {
            snprintf(z4s_ui->dirs_lines[z4s_ui->dirs_n], sizeof(z4s_ui->dirs_lines[0]), "%s", def[i]);
            z4s_ui->dirs_n++;
        }
    }
}


void page_dirs(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    dirs_load();
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);
    text_b("目录帮助", p.x + px(28), p.y + px(22), 20, C_TXT);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    int top = p.y + px(78), bottom = p.y + p.h - px(54);
    int rows = 13;
    int row_h = (bottom - top) / rows;
    for (int i = 0; i < rows; i++) {
        int idx = z4s_ui->dirs_top + i;
        if (idx >= z4s_ui->dirs_n) break;
        Uint32 col = (z4s_ui->dirs_lines[idx][0] == ' ') ? 0xb9c2d4 : 0xe6ecf7;
        text(z4s_ui->dirs_lines[idx], p.x + px(28), top + i * row_h, 12, col);
    }
    text("↑↓ 滚动   B 返回", p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
    char fr[32];
    snprintf(fr, sizeof(fr), "%d/%d", z4s_ui->dirs_top + 1, z4s_ui->dirs_n);
    text_cy(fr, p.x + p.w - px(28) - text_w(fr, 12), p.y + p.h - px(30), 12, C_DIM);
}



