/* render —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 渲染拥有：背景/页纹理、预热标志、渲染指标（原 app.c 全局 → 收敛到 render.c 私有） */
static SDL_Texture *bgtex;
static SDL_Texture *page_tex;
static int g_prewarm;
static Uint32 g_present_ms, g_hud_ms, g_pagecopy_ms;
static int prewarm_n;                 /* 已预热的页数（原 app.c 全局 prewarm_done） */
int *render_prewarm_done_ptr(void) { return &prewarm_n; }

/* 截图钩子：只拍“真实帧”，预热帧不算；无卡页/普通页都要能拍 */
void maybe_shot(void)
{
    static int shot_done;
    if (g_prewarm || shot_done) return;
    const char *sp = getenv("Z4OS_SHOT");
    if (!sp || !sp[0]) return;
    SDL_Surface *s = SDL_CreateRGBSurfaceWithFormat(0, P.w, P.h, 32, SDL_PIXELFORMAT_ABGR8888);
    if (s) {
        if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ABGR8888, s->pixels, s->pitch) == 0)
            stbi_write_png(sp, P.w, P.h, 4, s->pixels, s->pitch);
        SDL_FreeSurface(s);
    }
    shot_done = 1;
    fprintf(stderr, "z4os-shell: shot -> %s\n", sp);
    /* 测试钩子：Z4OS_SHOT_EXIT=1 截图后走正常收尾退出（不裸 exit，避免 DRM/VT 半截） */
    if (getenv("Z4OS_SHOT_EXIT")) running = 0;
}

void render(void)
{
    Uint32 _t0 = SDL_GetTicks();
    tick++;
    if (!bgtex) bg_build();
    if (bgtex) { SDL_Rect full = { 0, 0, P.w, P.h }; SDL_RenderCopy(ren, bgtex, NULL, &full); }
    else { setc(C_BG); SDL_RenderClear(ren); }

    if (!P.rom_mounted && tab == 1 && ngames == 0) {
        hud_top(); hud_bottom();
        int cy = P.h / 2;
        card((R){ px(200), cy - px(90), P.w - px(400), px(180) }, px(16), C_CARD);
        text_ccy("未检测到 ROM 卡", P.w / 2, cy - px(40), 24, C_TXT);
        text_ccy("请把 TF2 插入，或检查 /media/roms 是否挂载", P.w / 2, cy + px(6), 15, C_DIM);
        text_ccy(P.rom_root, P.w / 2, cy + px(38), 13, C_DIM);
        maybe_shot();
        SDL_RenderPresent(ren);
        return;
    }

    {
        static int ltab = -99, lchip = -99, lgame = -99, lsearch = -99, lover = -99, lng = -99, lfav = -99;
        static int lpower = -99;
        if (power_open != lpower) { page_dirty = 1; lpower = power_open; }
        if (tab != ltab || sel_chip != lchip || grid_fr() != lgame || search_open != lsearch ||
            overlay != lover || ngames != lng || fav_count() != lfav) {
            page_dirty = 1;
            ltab = tab; lchip = sel_chip; lgame = grid_fr();             lover = overlay; lng = ngames; lfav = fav_count();
        }
        if (!page_tex)
            page_tex = SDL_CreateTexture(ren, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_TARGET, P.w, P.h);
        if (page_dirty && page_tex) {
            int _ra = -1, _ri = -1;
            nav_page_lock_set(0);
            if (nfocus > 0 && focus_idx < nfocus) { _ra = focus[focus_idx].act; _ri = focus[focus_idx].idx; }
            focus_reset();
            SDL_SetRenderTarget(ren, page_tex);
            SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
            SDL_SetRenderDrawColor(ren, 0, 0, 0, 0);
            SDL_RenderClear(ren);
            {
                if (tab == 0) page_home();
                else if (tab == 1) page_games();
                else if (tab == 2) page_apps();
                else if (tab == 3) { page_emu(); if (core_open) page_coreopts(); }
                else { page_other(); if (about_open) page_about(); if (sysinfo_open) page_sysinfo(); if (dirs_open) page_dirs(); if (input_test_open) page_input_test(); if (files_open) page_files(); if (viewer_open) page_viewer(); }
                if (overlay) { focus_reset(); page_settings(); }
                if (wifi_open) page_wifi();
            }
            if (_ra >= 0 && !nav_page_lock_get()) {
                int _t = focus_find(_ra, _ri);
                if (_t >= 0) focus_idx = _t;
            }
            SDL_SetRenderTarget(ren, NULL);
            SDL_SetTextureBlendMode(page_tex, SDL_BLENDMODE_BLEND);
            page_dirty = 0;
        }
        if (page_tex) { Uint32 _p1 = SDL_GetTicks(); SDL_Rect full = { 0, 0, P.w, P.h }; SDL_RenderCopy(ren, page_tex, NULL, &full); g_pagecopy_ms += SDL_GetTicks() - _p1; }
        if (power_open) { focus_reset(); page_power(); }
    }
    { Uint32 _h0 = SDL_GetTicks(); hud_top(); hud_bottom(); g_hud_ms += SDL_GetTicks() - _h0; }

    if (osk_open) osk_draw();
    if (tab == 1 && nfocus > 0 && focus_idx < nfocus && focus[focus_idx].act == 7) {
        int t = focus_find(7, sel_game);
        if (t >= 0 && t != focus_idx) focus_idx = t;
    }
    if (nfocus > 0 && focus_idx >= nfocus) focus_idx = 0;
    if (nfocus > 0 && !core_open && !about_open && !sysinfo_open && !input_test_open && !wifi_open && !dirs_open && !files_open && !viewer_open) {   /* 模态窗口（核心设置/关于）自己画高亮，否则焦点框会压上去 */
        R r = focus[focus_idx].r;
        int _fact = focus[focus_idx].act;
        if (_fact >= 20 && _fact <= 23) {
            /* 电源菜单：白色提亮（保持原样） */
            card_alpha(r, px(14), 0xffffff, 26);
        } else {
            int _rad = px(20);
            int _exp = px(3);
            if (_fact == 7 || _fact == 17) {
                /* 封面卡：焦点框与封面同心圆角 = 封面 cr + 外扩；外扩 2px 避免与卡边之间露 1px 黑线 */
                int _base = r.w;
                _exp = px(2);
                _rad = (int)(_base * 26.0f / 240.0f + 0.5f) + _exp;
            }
            r.x -= _exp; r.y -= _exp; r.w += _exp * 2; r.h += _exp * 2;
            card_border(r, _rad, C_ACC, 3);
        }
        if (overlay && setting_lock) {
            /* A 锁定的行：按 (act,idx) 反查当前帧的焦点矩形，提亮不随焦点移动消失 */
            int la = 12, li = setting_lock_idx;
            if (setting_lock_idx == 5) { la = 13; li = 0; }
            else if (setting_lock_idx == 6) { la = 14; li = 0; }
            else if (setting_lock_idx == 7) { la = 30; li = 0; }
            int lt = focus_find(la, li);
            if (lt >= 0) {
                R lr = focus[lt].r;
                card_alpha(lr, px(20), 0xffffff, 46);
                card_border(lr, px(20), C_LINE, 1);
            }
        }
    }
    draw_volume_osd();   /* 最后画：盖在焦点框之上，避免被遮挡 */

    /* 调试：Z4OS_SHOT_LOOP=/data/shot 时每 ~2s 写一张 shot_<n>.png（最多 20 张） */
    {
        static Uint32 loop_last;
        static int loop_n;
        const char *lp = getenv("Z4OS_SHOT_LOOP");
        if (lp && lp[0] && loop_n < 20 && SDL_GetTicks() - loop_last > 2000) {
            loop_last = SDL_GetTicks();
            char path[256];
            snprintf(path, sizeof(path), "%s_%02d.png", lp, loop_n++);
            SDL_Surface *ls = SDL_CreateRGBSurfaceWithFormat(0, P.w, P.h, 32, SDL_PIXELFORMAT_ABGR8888);
            if (ls) {
                if (SDL_RenderReadPixels(ren, NULL, SDL_PIXELFORMAT_ABGR8888, ls->pixels, ls->pitch) == 0)
                    stbi_write_png(path, P.w, P.h, 4, ls->pixels, ls->pitch);
                SDL_FreeSurface(ls);
                fprintf(stderr, "z4os-shell: loop shot -> %s\n", path);
            }
        }
    }
    maybe_shot();

    {
        Uint32 _dt = SDL_GetTicks() - _t0;
        if (_dt > 40) fprintf(stderr, "z4os-shell: slow render %ums tab=%d nfocus=%d ncards=%d\n", _dt, tab, nfocus, gfx_card_count());
    }
    if (!g_prewarm) { Uint32 _p0 = SDL_GetTicks(); SDL_RenderPresent(ren); g_present_ms += SDL_GetTicks() - _p0; }
    {
        static int first = 0;
        if (!first) {
            first = 1;
            prewarm_pages();
    fprintf(stderr, "z4os-shell: first frame presented (%dx%d)\n", P.w, P.h);
        }
    }
}



void bg_build(void)
{
    SDL_Surface *su = SDL_CreateRGBSurfaceWithFormat(0, P.w, P.h, 32, SDL_PIXELFORMAT_ARGB8888);
    if (!su) return;
    Uint32 *pix = su->pixels;
    int pitch = su->pitch / 4;
    for (int y = 0; y < P.h; y++) {
        float t = (float)y / (float)(P.h - 1);
        int r = (int)(0x12 * (1 - t) + 0x08 * t);
        int g = (int)(0x17 * (1 - t) + 0x0a * t);
        int b = (int)(0x24 * (1 - t) + 0x0e * t);
        for (int x = 0; x < P.w; x++) {
            /* 顶部中央柔光 */
            float dx = (float)(x - P.w / 2) / (float)P.w;
            float dy = (float)y / (float)P.h;
            float glow = 1.0f - (dx * dx * 2.4f + dy * dy * 1.2f);
            if (glow < 0) glow = 0;
            int add = (int)(glow * 15);
            int rr = r + add, gg = g + add, bb = b + add + 6;
            if (rr > 255) rr = 255;
            if (gg > 255) gg = 255;
            if (bb > 255) bb = 255;
            pix[y * pitch + x] = 0xff000000u | (rr << 16) | (gg << 8) | bb;
        }
    }
    bgtex = SDL_CreateTextureFromSurface(ren, su);
    SDL_FreeSurface(su);
}


/* 开机预热：把五个页面各渲染一次（不 present），让文字/卡片/封面纹理进缓存，
 * 之后切页首帧不再有 200~450ms 的冷启动卡顿。 */

/* 每轮空闲预热一页：不阻塞启动、不 present（不会闪屏） */

void prewarm_step(void)
{
    if (prewarm_done >= NTABS) return;
    int old_tab = tab, old_focus = focus_idx;
    tab = prewarm_done++;
    focus_reset();
    page_dirty = 1;
    g_prewarm = 1;
    render();
    g_prewarm = 0;
    tab = old_tab;
    focus_idx = old_focus;
    page_dirty = 1;
    dirty = 1;
    if (prewarm_done >= NTABS)
        fprintf(stderr, "z4os-shell: 五页预热完成（text 缓存 %d 条）\n", text_cache_count());
}

/* 兼容旧调用点：不再阻塞式预热 */

void prewarm_pages(void) { }


/* ---- 归属 API ---- */
void render_bg_reset(void)
{
    if (bgtex) { SDL_DestroyTexture(bgtex); bgtex = NULL; }
}

void render_metrics(GfxStats *st)
{
    if (!st) return;
    st->present_ms = g_present_ms;
    st->hud_ms = g_hud_ms;
    st->pagecopy_ms = g_pagecopy_ms;
}
