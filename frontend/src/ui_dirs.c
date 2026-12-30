/* ui_dirs —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void dirs_load(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (z4s_ui->dirs_n >= 0) return;
    z4s_ui->dirs_n = 0;
    /* en-US：优先英文目录帮助（独立长文文件）；缺则回退中文 dirs.txt；再缺走内置中文 fallback */
    FILE *f = NULL;
    if (ui_lang_is_en()) f = fopen("/apps/assets/i18n/dirs.en-US.txt", "r");
    if (!f) f = fopen("/apps/assets/help/dirs.txt", "r");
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
            "TF 卡目录（设备上 /media/roms/ 即 TF 卡根）",
            "",
            "游戏 ROM",
            "  /media/roms/ROM/<机种>/",
            "  机种：psp psx ps2 fc sfc gb gbc gba nds 3ds n64 ngc",
            "        wii md saturn dc fbneo flash rpgmk ons krkr renpy wolf",
            "  NGC 目录 ROM/ngc/，WII 目录 ROM/wii/（两者共用 Dolphin）",
            "  例：ROM/gba/  ROM/psp/  ROM/renpy/  ROM/ngc/",
            "",
            "游戏封面",
            "  /media/roms/ROM/<机种>/media/",
            "  文件名与 ROM 同名（.png / .jpg）",
            "  也认 images/ 、covers/ 或直接放机种目录",
            "",
            "BIOS",
            "  /media/roms/BIOS/        模拟器固件（PS1/PSP/DC/Saturn 等需要时）",
            "",
            "SAVES / STATES",
            "  /media/roms/SAVES/       存档（多数由模拟器自动生成，可按机种/核心）",
            "  /media/roms/STATES/      即时存档等状态文件（可在文件管理浏览）",
            "",
            "MEDIA",
            "  /media/roms/MEDIA/       封面/截图原图",
            "",
            "Ports 游戏（PortMaster 移植）",
            "  /media/roms/ports/<游戏名>/",
            "  目录里放启动脚本（.sh 或与目录同名的可执行）",
            "  /media/roms/ports/autoinstall/  PortMaster 自动安装包投放（可选）",
            "  PortMaster 管理器已集成在系统：「模拟器 → PortMaster」，无需放卡上",
            "",
            "PortMaster 运行库",
            "  /media/roms/portmaster-libs/",
            "  libs/  libs.aarch64/  libs.armhf/  libs.x86_64/",
            "",
            "软件入口（APPS）",
            "  /media/roms/APPS/<应用名>/",
            "  config.json（label / launch / needs / icon）",
            "  加启动脚本 + 图标文件",
            "",
            "图标与占位封面",
            "  机种/模拟器图标：/apps/assets/icons/<名字>.png",
            "  占位封面池：    /apps/assets/covers/pool/",
            "  机种兜底封面：  /apps/assets/covers/fallback/<机种>.png",
            "",
            "提示",
            "  首次插入空白 TF 卡会询问是否创建 Z4OS 标准目录；",
            "  已有内容的卡不会被修改。",
            "  放入或修改文件后，重启前端生效",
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
    text_b(ui_tr("目录帮助"), p.x + px(28), p.y + px(22), 20, C_TXT);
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
    text(ui_tr("↑↓ 滚动   B 返回"), p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
    char fr[32];
    snprintf(fr, sizeof(fr), "%d/%d", z4s_ui->dirs_top + 1, z4s_ui->dirs_n);
    text_cy(fr, p.x + p.w - px(28) - text_w(fr, 12), p.y + p.h - px(30), 12, C_DIM);
}



