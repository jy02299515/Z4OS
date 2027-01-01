/* ui_about —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void page_about(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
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
    text_b(ui_tr("关于 Z4OS"), p.x + px(28), p.y + px(22), 20, C_TXT);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    int top = p.y + px(78), bottom = p.y + p.h - px(54);
    int row_h = (bottom - top) / ABOUT_ROWS;
    for (int i = 0; i < ABOUT_ROWS; i++) {
        int idx = z4s_ui->about_top + i;
        if (idx >= z4s_ui->about_n) break;
        text(z4s_ui->about_lines[idx], p.x + px(28), top + i * row_h, 12, 0xc9d2e0);
    }
    text(ui_tr("↑↓ 滚动   B 返回"), p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
    char fr[32];
    snprintf(fr, sizeof(fr), "%d/%d", z4s_ui->about_top + 1, z4s_ui->about_n);
    text_cy(fr, p.x + p.w - px(28) - text_w(fr, 12), p.y + p.h - px(30), 12, C_DIM);
}



void about_load(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (z4s_ui->about_n >= 0) return;
    z4s_ui->about_n = 0;
    /* en-US：优先英文长文文件（与短 UI 词典同目录但独立文件）；缺则回退中文 about.txt；再缺走内置中文 fallback */
    FILE *f = NULL;
    if (ui_lang_is_en()) f = fopen("/apps/assets/i18n/about.en-US.txt", "r");
    if (!f) f = fopen("/apps/assets/legal/about.txt", "r");
    if (f) {
        char line[160];
        while (z4s_ui->about_n < ABOUT_MAX && fgets(line, sizeof(line), f)) {
            size_t l = strlen(line);
            while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
            snprintf(z4s_ui->about_lines[z4s_ui->about_n], sizeof(z4s_ui->about_lines[0]), "%s", line);
            z4s_ui->about_n++;
        }
        fclose(f);
    }
    if (z4s_ui->about_n == 0) {
        static const char *def[] = {
            "Z4OS 0.4.5",
            "================================================",
            "",
            "本前端是 Z4OS 的图形界面，负责启动游戏、模拟器与软件。",
            "它不包含任何游戏 ROM、BIOS 或主机固件；这些文件均由用户",
            "在自有设备上自行准备，仅存放于用户存储卡。",
            "",
            "开源协议",
            "------------------------------------------------",
            "· 项目代码：GPL-3.0（全文见仓库 LICENSE）",
            "· 前端第三方：SDL2 / SDL2_ttf（zlib）、stb_image /",
            "  stb_image_write（MIT / Public Domain）、libdrm（MIT）、",
            "  思源黑体 Noto Sans SC Medium 500（SIL OFL 1.1）、",
            "  文泉驿正黑（回退，GPLv2 + 字体嵌入例外）、",
            "  DejaVu（Bitstream Vera）",
            "· 完整第三方清单、许可证全文与对应源码/补丁：",
            "  见源码仓库 legal/THIRD-PARTY-NOTICES.md 与",
            "  legal/SOURCE-OFFER.md",
            "",
            "模拟器与核心（随发行载荷提供，各自遵循其许可）",
            "------------------------------------------------",
            "· 模拟器：PPSSPP、ARMSX2（GPL-3.0）、Dolphin、DSperate、",
            "  Ruffle、Ren'Py、KrKr2、ONScripter、PortMaster、",
            "  Azahar / Flycast / Ymir（AppImage，GPL）等",
            "· libretro 核心：FBNeo、FCEUmm、Gambatte、Genesis Plus GX、",
            "  mGBA、mkxp-z、Mupen64Plus-Next、PCSX-ReARMed、Snes9x 等",
            "· 注意：FBNeo、Genesis Plus GX、Snes9x 等采用 non-commercial",
            "  许可，仅限非商业使用",
            "· 全部模拟器二进制随发行载荷 /apps/emulators 提供；",
            "  无需额外自备 AppImage（wiliwili 等 Ports 应用除外）",
            "· 每个组件的版本、许可与源码来源见 legal/COMPONENT-MANIFEST.tsv",
            "",
            "厂商二进制",
            "------------------------------------------------",
            "系统镜像包含 GPU 用户态驱动（Mali）与部分厂商固件，属",
            "厂商专有二进制，不在本项目开源许可范围内；本仓库不含",
            "系统镜像。",
            "",
            "商标声明",
            "------------------------------------------------",
            "PlayStation、Nintendo、SEGA 等名称与标识为其各自所有者的",
            "商标。本项目与上述公司无隶属关系，相关名称仅用于兼容性",
            "说明，不使用其官方标识或素材。",
            "",
            "素材声明",
            "------------------------------------------------",
            "模拟器图标与无封面占位图均为本项目自制（AI 辅助生成后人工",
            "调整），不含任何现有作品的角色、标识或可识别元素。",
            "",
            "存档与金手指",
            "------------------------------------------------",
            "游戏存档、金手指数据库由用户自行准备，不随本项目分发。",
            "",
        };
        for (unsigned i = 0; i < sizeof(def)/sizeof(def[0]); i++) {
            snprintf(z4s_ui->about_lines[z4s_ui->about_n], sizeof(z4s_ui->about_lines[0]), "%s", def[i]);
            z4s_ui->about_n++;
        }
    }
}

/* wpa_cli 输出里的非 ASCII 会写成 \xNN，转回 UTF-8 */
