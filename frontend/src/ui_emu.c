/* ui_emu —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

/* 2026-12-27：核心选项值列表分隔符。旧 coreopts.txt 用 ','，多词值会被误拆成 token（"(Easiest)"、"GB" 等），
 * 选中后 cur 匹配不到原列表 → 回不去。新数据用 ASCII US(\x1f) 分隔完整值（值本身可含逗号，
 * 如 "TWB64 272 - Gold, Silver, and Bronze"）；这里兼容两种格式。 */
static char copt_val_sep(const char *vals)
{
    return strchr(vals, '\x1f') ? '\x1f' : ',';
}

static int copt_val_member(const Copt *c, const char *v)
{
    if (!c->vals[0]) return 1;
    if (!v || !v[0]) return 0;
    char tmp[3200];
    snprintf(tmp, sizeof(tmp), "%s", c->vals);
    char sep = copt_val_sep(tmp);
    char *p = tmp;
    while (p && *p) {
        char *e = strchr(p, sep);
        if (e) *e = 0;
        if (!strcmp(p, v)) return 1;
        p = e ? e + 1 : NULL;
    }
    return 0;
}

const char *core_label(const char *sys)
{
    static const struct { const char *k, *v; } lm[] = {
        {"dc","flycast"},{"psx","pcsx"},{"n64","mupen64"},{"sfc","snes9x"},
        {"md","genplus"},{"gb","gambatte"},{"gbc","gambatte"},{"gba","mgba"},
        {"saturn","ymir"},{"3ds","azahar"},{"fc","fceumm"},{"fbneo","fbneo"},{"rpgmk","easyrpg"},
    };
    for (unsigned i = 0; i < sizeof(lm)/sizeof(lm[0]); i++)
        if (!strcasecmp(sys, lm[i].k)) return lm[i].v;
    return sys;
}

/* 机种显示名（窗口标题/磁贴）：dc→DC、psx→PS1、fbneo→街机 … */

const char *sys_label(const char *sys)
{
    static const struct { const char *k, *v; } sm[] = {
        {"dc","DC"},{"psx","PS1"},{"n64","N64"},{"sfc","SFC"},{"md","MD"},
        {"gb","GB"},{"gba","GBA"},{"gbc","GBC"},{"saturn","Saturn"},
        {"fc","FC"},{"3ds","3DS"},{"fbneo","街机"},{"rpgmk","RPGMK"},{"wolf","WOLF"},
        {"wii","WII"},{"ngc","NGC"},
    };
    for (unsigned i = 0; i < sizeof(sm)/sizeof(sm[0]); i++)
        if (!strcasecmp(sys, sm[i].k)) return sm[i].v;
    return sys;
}

/* 当前焦点是否停在这个 (act, idx) 上（磁贴高亮用；sel_* 只在按 A 时更新，不能拿来画高亮） */

int focus_is(int act, int idx)
{
    NavState *z4s_nav = nav_state();
    if (z4s_nav->focus_idx < 0 || z4s_nav->focus_idx >= z4s_nav->nfocus) return 0;
    return z4s_nav->focus[z4s_nav->focus_idx].act == act && z4s_nav->focus[z4s_nav->focus_idx].idx == idx;
}


void coreopts_index_scan(void)
{
    CoreState *z4s_core = core_state();
    common_load();
    z4s_core->n_copt_sys = 0;
    FILE *f = fopen("/apps/emulators/conf/coreopts.txt", "r");
    if (!f) return;
    char line[1024];
    int cur = -1;
    while (fgets(line, sizeof(line), f) && z4s_core->n_copt_sys < 32) {
        if (line[0] == '[') {
            char *e = strchr(line, ']');
            cur = -1;
            if (e) {
                *e = 0;
                /* rpgmk 的 314 项基本是游戏文件列表，不给用户改 */
                if (!strcasecmp(line + 1, "rpgmk")) continue;
                ccpy(z4s_core->copts_index[z4s_core->n_copt_sys], sizeof(z4s_core->copts_index[0]), line + 1);
                z4s_core->copt_tot[z4s_core->n_copt_sys] = 0;
                z4s_core->copt_com[z4s_core->n_copt_sys] = 0;
                cur = z4s_core->n_copt_sys;
                z4s_core->n_copt_sys++;
            }
            continue;
        }
        if (cur >= 0 && line[0] && line[0] != '#' && strchr(line, '|')) {
            char key[64];
            size_t k = 0;
            while (line[k] && line[k] != '|' && k < sizeof(key) - 1) { key[k] = line[k]; k++; }
            key[k] = 0;
            z4s_core->copt_tot[cur]++;
            if (copt_is_common(key)) z4s_core->copt_com[cur]++;
        }
    }
    fclose(f);
}



void coreopts_load(const char *sys)
{
    CoreState *z4s_core = core_state();
    int copt_repaired = 0;
    z4s_core->ncopts = 0;
    /* 调用方可能直接传 core_sys（如 reset）→ 源与目标同一块内存，snprintf 是 UB：
     * 先拷到临时缓冲再写回。 */
    {
        char tmp[16];
        snprintf(tmp, sizeof(tmp), "%s", sys);
        snprintf(z4s_core->core_sys, sizeof(z4s_core->core_sys), "%s", tmp);
    }
    FILE *f = fopen("/apps/emulators/conf/coreopts.txt", "r");
    if (!f) return;
    char line[4096];   /* gambatte_gb_palette_twb64_* 单行最长 ~3005 字符（原 1024 截断） */
    int in = 0;
    while (fgets(line, sizeof(line), f) && z4s_core->ncopts < MAX_COPT) {
        size_t l = strlen(line);
        while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
        if (line[0] == '[') {
            char sec[1024];
            ccpy(sec, sizeof(sec), line + 1);
            char *rb = strchr(sec, ']');
            if (rb) *rb = 0;
            in = !strcasecmp(sec, sys);
            continue;
        }
        if (!in || !line[0]) continue;
        char *b1 = strchr(line, '|');
        if (!b1) continue;
        *b1 = 0;
        char *b2 = strchr(b1 + 1, '|');
        if (b2) *b2 = 0;                 /* 先截断，默认值里不能带上可选值列表 */
        {   /* 去重：dump 里同一 key 可能出现多次 */
            int dup = 0;
            for (int i = 0; i < z4s_core->ncopts; i++)
                if (!strcmp(z4s_core->copts[i].key, line)) { dup = 1; break; }
            if (dup) continue;
        }
        Copt *c = &z4s_core->copts[z4s_core->ncopts];
        snprintf(c->key, sizeof(c->key), "%s", line);
        snprintf(c->def, sizeof(c->def), "%s", b1 + 1);
        snprintf(c->vals, sizeof(c->vals), "%s", b2 ? b2 + 1 : "");
        ccpy(c->cur, sizeof(c->cur), c->def);
        z4s_core->ncopts++;
    }
    fclose(f);
    for (int i = 0; i < z4s_core->ncopts; i++) z4s_core->copts[i].common = copt_is_common(z4s_core->copts[i].key);
    /* 读用户覆盖 */
    char p2[128];
    snprintf(p2, sizeof(p2), "/data/config/coreopts/%s.conf", sys);
    f = fopen(p2, "r");
    if (f) {
        while (fgets(line, sizeof(line), f)) {
            size_t l = strlen(line);
            while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
            char *eq = strchr(line, '=');
            if (!eq || line[0] == '#') continue;
            *eq = 0;
            int found_key = 0;
            for (int i = 0; i < z4s_core->ncopts; i++)
                if (!strcasecmp(z4s_core->copts[i].key, line)) {
                    snprintf(z4s_core->copts[i].cur, sizeof(z4s_core->copts[i].cur), "%s", eq + 1);
                    found_key = 1;
                    break;
                }
            if (!found_key) copt_repaired = 1;   /* 旧版/已移除选项（如 fbneo 旧 1941 dip）→ 加载末尾 coreopts_save() 清理 */
        }
        fclose(f);
    }
    /* 2026-12-27：旧数据把多词值拆碎后，用户可能保存过旧 token（如 '(Easiest)'、'GB'）。新值表里不存在这类值，
     * 回退默认并在本函数末尾 coreopts_save() 重存一次；否则会一直卡在非法值（回不去）。 */
    for (int i = 0; i < z4s_core->ncopts; i++) {
        Copt *c = &z4s_core->copts[i];
        if (c->vals[0] && !copt_val_member(c, c->cur)) {
            snprintf(c->cur, sizeof(c->cur), "%s", c->def);
            copt_repaired = 1;
        }
    }
    /* 通用设置项置顶：显示(4) + 音频(2) + 存档(1)，与核心选项无关 */
    {
        static const struct { const char *key, *def, *vals; } disp_rows[] = {
            { "@scale", "fit",    "fit,integer" },
            { "@filter","linear", "linear,nearest" },
            { "@overlay","none",  "none,scanline,lcd,crt" },
            { "@alpha", "40",     "0,10,20,30,40,50,60,70,80,90,100" },
            { "@afill", "40",     "20,40,80" },
            { "@asamp", "2048",   "1024,2048,4096" },
            { "@state", "1",      "1,0" },
            { "@swapab", "0",     "0,1" },
            { "@swapxy", "0",     "0,1" },
            { "@stick",  "1",     "0,1" },
        };
        const int nd = (int)(sizeof(disp_rows) / sizeof(disp_rows[0]));
        if (z4s_core->ncopts + nd <= MAX_COPT) {
            for (int i = z4s_core->ncopts - 1; i >= 0; i--) z4s_core->copts[i + nd] = z4s_core->copts[i];
            memset(&z4s_core->copts[0], 0, sizeof(Copt) * (size_t)nd);
            for (int i = 0; i < nd; i++) {
                snprintf(z4s_core->copts[i].key, sizeof(z4s_core->copts[i].key), "%s", disp_rows[i].key);
                snprintf(z4s_core->copts[i].def, sizeof(z4s_core->copts[i].def), "%s", disp_rows[i].def);
                snprintf(z4s_core->copts[i].vals, sizeof(z4s_core->copts[i].vals), "%s", disp_rows[i].vals);
                snprintf(z4s_core->copts[i].cur, sizeof(z4s_core->copts[i].cur), "%s", disp_rows[i].def);
                z4s_core->copts[i].common = 1;
            }
            z4s_core->ncopts += nd;
            /* 调试：Z4OS_COPT_PAD=N 追加 N 个假项，用于验证长列表滚动 */
            {
                const char *pad = getenv("Z4OS_COPT_PAD");
                int np = (pad && pad[0]) ? atoi(pad) : 0;
                for (int i = 0; i < np && z4s_core->ncopts < MAX_COPT - 1; i++) {
                    Copt *d = &z4s_core->copts[z4s_core->ncopts];
                    memset(d, 0, sizeof(*d));
                    snprintf(d->key, sizeof(d->key), "@pad%d", i + 1);
                    snprintf(d->def, sizeof(d->def), "1");
                    snprintf(d->vals, sizeof(d->vals), "1,2,3");
                    snprintf(d->cur, sizeof(d->cur), "1");
                    d->common = 1;
                    z4s_core->ncopts++;
                }
            }
            disp_load(z4s_core->core_sys);
            /* N64 需要模拟摇杆，不提供「左摇杆→十字键」 */
            if (!strcasecmp(z4s_core->core_sys, "n64")) {
                for (int i = 0; i < z4s_core->ncopts; i++) {
                    if (!strcmp(z4s_core->copts[i].key, "@stick")) {
                        for (int j = i; j < z4s_core->ncopts - 1; j++) z4s_core->copts[j] = z4s_core->copts[j + 1];
                        z4s_core->ncopts--;
                        break;
                    }
                }
            }
        }
    }
    if (copt_repaired) coreopts_save();   /* 仅当旧非法值被回退时重存（幂等） */
    coreopts_visible();
}

/* 恢复本机种默认：删掉覆盖文件并重新加载 */

void coreopts_reset(void)
{
    CoreState *z4s_core = core_state();
    char p2[160];
    snprintf(p2, sizeof(p2), "/data/config/coreopts/%s.conf", z4s_core->core_sys);
    unlink(p2);
    {
        char p3[200];
        snprintf(p3, sizeof(p3), "/data/config/emulators/%s.json", z4s_core->core_sys);
        unlink(p3);
    }
    char sysname[16];
    snprintf(sysname, sizeof(sysname), "%s", z4s_core->core_sys);
    coreopts_load(sysname);
    z4s_core->core_sel = 0; z4s_core->core_top = 0;
    toast_set(ui_tr("已恢复本机种默认"));
    dirty = 1; page_dirty = 1;
}


void coreopts_save(void)
{
    CoreState *z4s_core = core_state();
    char dir[96], p2[160];
    snprintf(dir, sizeof(dir), "/data/config/coreopts");
    mkdir(dir, 0755);
    snprintf(p2, sizeof(p2), "%s/%s.conf", dir, z4s_core->core_sys);
    FILE *f = fopen(p2, "w");
    if (f) {
        for (int i = 0; i < z4s_core->ncopts; i++) {
            if (z4s_core->copts[i].key[0] == '@') continue;     /* 显示项不写进核心选项文件 */
            fprintf(f, "%s=%s\n", z4s_core->copts[i].key, z4s_core->copts[i].cur);
        }
        fclose(f);
    }
    disp_save(z4s_core->core_sys);
}

/* 在可选值里前后切换 */

void coreopts_step(int dir)
{
    CoreState *z4s_core = core_state();
    if (z4s_core->core_sel < 0 || z4s_core->core_sel >= z4s_core->n_copt_vis) return;
    Copt *c = &z4s_core->copts[z4s_core->copt_vis[z4s_core->core_sel]];
    if (!c->vals[0]) return;
    char tmp[3200];
    snprintf(tmp, sizeof(tmp), "%s", c->vals);
    /* 必须容纳完整值列表：
     * - fbneo-cpu-speed-adjust / analog-speed ~104 值（25..400%），旧 items[64] 在 88% 截断；
     * - gambatte GB 调色板（TWB64 3 等）最多 ~560 值（值列表 ~2956 字符），故 1024 项/3200 缓冲。 */
    char *items[1024];
    int n = 0;
    char *p = tmp;
    char sep = copt_val_sep(tmp);
    while (p && *p && n < 1024) {
        items[n++] = p;
        char *comma = strchr(p, sep);
        if (comma) { *comma = 0; p = comma + 1; } else break;
    }
    int idx = -1;
    for (int i = 0; i < n; i++)
        if (!strcmp(items[i], c->cur)) { idx = i; break; }
    if (idx < 0) {   /* 当前值不在列表（旧数据/被改坏）：先尝试回默认，避免永远卡在第 0 项 */
        for (int i = 0; i < n; i++)
            if (!strcmp(items[i], c->def)) { idx = i; break; }
    }
    if (idx < 0) idx = 0;
    else idx = (idx + (dir > 0 ? 1 : n - 1)) % n;
    snprintf(c->cur, sizeof(c->cur), "%s", items[idx]);
    coreopts_save();
    if (!strcmp(c->key, "@state") && !strcmp(c->cur, "1"))
        toast_set_ms(ui_tr("SELECT+L2 存档 / SELECT+R2 读档"), 2000);
}

/* 核心设置界面 */

void page_coreopts(void)
{
    CoreState *z4s_core = core_state();
    /* 盖一层暗背景 + 居中窗口（与设置页同风格） */
    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);

    char title[64];
    ui_fmt(title, sizeof(title), "%s 设置", ui_tr(sys_label(z4s_core->core_sys)));
    text_b(title, p.x + px(28), p.y + px(22), 20, C_TXT);
    char cnt[64];
    ui_fmt(cnt, sizeof(cnt), "%d 项 · %s", z4s_core->n_copt_vis,
             ui_tr(z4s_core->core_view == 0 ? "通用设置" : "核心设置"));
    text_cy(cnt, p.x + p.w - px(28) - text_w(cnt, 13), p.y + px(34), 13, C_DIM);
    rectv((R){ p.x + px(20), p.y + px(62), p.w - px(40), 1 }, C_LINE);

    const char *hint = ui_tr("A 确认   B 返回   X 通用/核心   Y 恢复默认");
    if (z4s_core->n_copt_vis == 0) {
        text(ui_tr("该机种没有常用项 —— 按 X 显示全部选项"), p.x + px(28), p.y + px(110), 15, C_DIM);
        text(hint, p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
        return;
    }

    int top = p.y + px(78);
    int bottom = p.y + p.h - px(54);
    int row_h = (bottom - top) / COPT_ROWS;
    if (row_h > px(36)) row_h = px(36);

    /* 滚动位置钳制：项数不足一屏时强制回到顶部，避免残留 core_top 造成空页 */
    if (z4s_core->n_copt_vis <= COPT_ROWS) z4s_core->core_top = 0;
    else {
        int max_top = z4s_core->n_copt_vis - COPT_ROWS;
        if (z4s_core->core_top > max_top) z4s_core->core_top = max_top;
        if (z4s_core->core_top < 0) z4s_core->core_top = 0;
    }
    if (z4s_core->core_sel < z4s_core->core_top) z4s_core->core_top = z4s_core->core_sel;
    if (z4s_core->core_sel >= z4s_core->core_top + COPT_ROWS) z4s_core->core_top = z4s_core->core_sel - COPT_ROWS + 1;

    for (int i = 0; i < COPT_ROWS; i++) {
        int vi = z4s_core->core_top + i;
        if (vi >= z4s_core->n_copt_vis) break;
        int idx = z4s_core->copt_vis[vi];
        R r = { p.x + px(24), top + i * row_h, p.w - px(48), row_h - px(4) };
        int foc = (vi == z4s_core->core_sel);
        int lck = (foc && z4s_core->core_lock);
        if (lck) {
            card(r, px(10), C_CARD2);
            rectv((R){ r.x + px(3), r.y + px(6), px(3), r.h - px(12) }, C_ACC);
        } else if (foc) {
            card_alpha(r, px(10), 0xffffff, 20);   /* 只是焦点：淡提示 */
        }
        zh_load();
        /* en-US：核心项名/值显示核心英文原文（不经过 coreopts_zh 词典）；zh-CN 维持原行为 */
        const char *zk = (z4s_core->copts[idx].key[0] == '@') ? disp_label_of(z4s_core->copts[idx].key)
                                                     : (ui_lang_is_en() ? NULL : zh_key(z4s_core->copts[idx].key));
        static char fallback[80];
        const char *lbl = zk;
        if (!lbl) {
            const char *k = z4s_core->copts[idx].key;
            const char *us = strchr(k, '_');
            if (us && us[1]) k = us + 1;
            snprintf(fallback, sizeof(fallback), "%s", k);
            for (char *q = fallback; *q; q++) if (*q == '_') *q = ' ';
            lbl = fallback;
        }
        text_cy(lbl, r.x + px(14), r.y + r.h / 2, 14, foc ? C_TXT : C_DIM);

        const char *zv = (z4s_core->copts[idx].key[0] == '@')
                             ? disp_val_of(z4s_core->copts[idx].key, z4s_core->copts[idx].cur)
                             : (ui_lang_is_en() ? NULL : zh_val(z4s_core->copts[idx].cur));
        const char *v = zv ? zv : z4s_core->copts[idx].cur;
        int vw = text_w(v, 14);
        int changed = strcmp(z4s_core->copts[idx].cur, z4s_core->copts[idx].def) != 0;
        unsigned vc = changed ? 0xffc46b : 0x8e99ae;
        if (lck) vc = C_ACC;
        text_cy(v, r.x + r.w - px(14) - vw, r.y + r.h / 2, 14, vc);
    }

    /* 右侧细滚动条：仅当项数超过一屏时出现 */
    if (z4s_core->n_copt_vis > COPT_ROWS) {
        int sbx = p.x + p.w - px(10);
        int sby = top, sbh = bottom - top;
        rectv_a((R){ sbx, sby, px(3), sbh }, 0xffffff, 16);
        int thumb = sbh * COPT_ROWS / z4s_core->n_copt_vis;
        if (thumb < px(24)) thumb = px(24);
        int tpos = sby + (sbh - thumb) * z4s_core->core_top / (z4s_core->n_copt_vis - COPT_ROWS);
        rectv((R){ sbx, tpos, px(3), thumb }, 0x3f4a63);
    }

    char fr[48];
    snprintf(fr, sizeof(fr), "%d/%d", z4s_core->core_sel + 1, z4s_core->n_copt_vis);
    text_cy(fr, p.x + p.w - px(28) - text_w(fr, 12), p.y + p.h - px(34), 12, C_DIM);
    text(hint, p.x + px(28), p.y + p.h - px(34), 13, C_DIM);
}

/* 网格页右侧细滚动条（与游戏页同款：3px 轨道 + 滑块） */

void tile_scrollbar(int gy, int h, int rows, int top)
{
    if (rows <= TILE_ROWS) return;
    int sbx = P.w - px(9);
    rectv_a((R){ sbx, gy, px(3), h }, 0xffffff, 16);
    int thumb = h * TILE_ROWS / rows;
    if (thumb < px(24)) thumb = px(24);
    int tpos = gy + (h - thumb) * top / (rows - TILE_ROWS);
    rectv((R){ sbx, tpos, px(3), thumb }, 0x3f4a63);
}


void page_emu(void)
{
    NavState *z4s_nav = nav_state();
    UiPagesState *z4s_ui = ui_pages_state();
    CoreState *z4s_core = core_state();
    if (z4s_core->n_copt_sys < 0) coreopts_index_scan();
    const int total = NEMUS + z4s_core->n_copt_sys;

    int x0 = px(32), gap = px(16), rowgap = px(22);
    int cols = tile_cols();
    int tw = (P.w - px(72) - (cols - 1) * gap) / cols;
    int th = tw;
    int y0 = px(78);
    text(ui_tr("模拟器设置选项"), x0, y0, 15, C_DIM);
    y0 += px(34);
    {
        int avail = P.h - px(56) - px(8) - y0;
        int max_th = (avail - (TILE_ROWS - 1) * rowgap) / TILE_ROWS;
        if (max_th < 60) max_th = 60;
        if (th > max_th) { th = max_th; tw = th; }
        int gwid = cols * tw + (cols - 1) * gap;
        int area = P.w - px(64);
        if (area > gwid) x0 = px(32) + (area - gwid) / 2;
    }

    int rows = (total + cols - 1) / cols;
    if (rows < 1) rows = 1;
    if (z4s_ui->emu_top > rows - TILE_ROWS) z4s_ui->emu_top = rows - TILE_ROWS;
    if (z4s_ui->emu_top < 0) z4s_ui->emu_top = 0;
    int sel_row = z4s_nav->sel_emu / cols;
    if (sel_row < z4s_ui->emu_top) z4s_ui->emu_top = sel_row;
    if (sel_row > z4s_ui->emu_top + TILE_ROWS - 1) z4s_ui->emu_top = sel_row - TILE_ROWS + 1;
    if (z4s_ui->emu_top > rows - TILE_ROWS) z4s_ui->emu_top = rows - TILE_ROWS;
    if (z4s_ui->emu_top < 0) z4s_ui->emu_top = 0;

    for (int r = z4s_ui->emu_top; r < z4s_ui->emu_top + TILE_ROWS && r < rows; r++) {
        for (int c = 0; c < cols; c++) {
            int i = r * cols + c;
            if (i >= total) break;
            R g = { x0 + c * (tw + gap), y0 + (r - z4s_ui->emu_top) * (th + rowgap), tw, th };
            int sel = focus_is(18, i);

            shadow(g, px(20), px(8), 110);
            card(g, px(20), sel ? C_CARD2 : 0x1b2231);

            const char *line1, *line2;
            if (i < NEMUS) { line1 = EMUS[i].sub; line2 = EMUS[i].label; }
            else { line1 = ui_tr(sys_label(z4s_core->copts_index[i - NEMUS])); line2 = core_label(z4s_core->copts_index[i - NEMUS]); }

            char ip[160];
            const char *key = (i < NEMUS) ? EMUS[i].label : z4s_core->copts_index[i - NEMUS];
            if (i < NEMUS) {
                /* 模拟器：先试机种名小写（psp.png / ps2.png / nds.png），再试名称 */
                char low[32];
                snprintf(low, sizeof(low), "%s", EMUS[i].sub);
                for (char *q = low; *q; q++) if (*q >= 'A' && *q <= 'Z') *q = (char)(*q - 'A' + 'a');
                snprintf(ip, sizeof(ip), "/apps/assets/icons/%s.png", low);
                if (access(ip, R_OK) != 0) snprintf(ip, sizeof(ip), "/apps/assets/icons/%s.png", key);
            } else {
                snprintf(ip, sizeof(ip), "/apps/assets/icons/%s.png", key);
            }
            SDL_Texture *it = icon_fill_tex(ip);
            if (it) {
                SDL_Rect d = { g.x, g.y, g.w, g.h };
                SDL_RenderCopy(ren, it, NULL, &d);
                /* 底部两行：上机种、下核心名（与无图标卡一致） */
                gradient_scrim(g, 150);
                int w1 = text_w(line1, 13);
                int w2 = text_w(line2, 14);
                text(line1, g.x + (g.w - w1) / 2, g.y + g.h - px(52), 13, 0xd0d8e6);
                text(line2, g.x + (g.w - w2) / 2, g.y + g.h - px(30), 14, 0xf2f6ff);
            } else {
                gradient_scrim(g, 120);
                int w1 = text_w(line1, 13);
                int w2 = text_w(line2, 14);
                text(line1, g.x + (g.w - w1) / 2, g.y + g.h - px(52), 13, sel ? C_ACC : 0x9aa6b8);
                text(line2, g.x + (g.w - w2) / 2, g.y + g.h - px(30), 14, sel ? C_TXT : 0xcfe6ff);
            }
            card_border(g, px(20), sel ? C_ACC : 0x2a3242, sel ? 2 : 1);
            reg(g, 18, i);
        }
    }
    tile_scrollbar(y0, TILE_ROWS * th + (TILE_ROWS - 1) * rowgap, rows, z4s_ui->emu_top);
    int we = nav_want_take(NAV_WANT_EMU);
    if (we >= 0) {
        nav_page_lock_set(1);
        int t = focus_find(18, we);
        if (t >= 0) z4s_nav->focus_idx = t;
    }
}


int grid_nav(int dx, int dy)
{
    NavState *z4s_nav = nav_state();
    CoreState *z4s_core = core_state();
    LibraryState *z4s_lib = library_state();
    if (z4s_nav->nfocus <= 0) return 0;
    int act = z4s_nav->focus[z4s_nav->focus_idx].act;
    int is_emu;
    if (z4s_nav->tab == 3 && act == 18) is_emu = 1;
    else if (z4s_nav->tab == 2 && act == 9) is_emu = 0;
    else return 0;

    int total = is_emu ? (NEMUS + z4s_core->n_copt_sys) : z4s_lib->nsofts;
    int cur = is_emu ? z4s_nav->sel_emu : z4s_nav->sel_tile;
    int cols = tile_cols();
    int ni = cur;
    if (dx) {
        ni = cur + dx;
        if (ni / cols != cur / cols) return 1;   /* 横向不跨行 */
    } else if (dy) {
        ni = cur + dy * cols;
    }
    if (ni < 0 || ni >= total || ni == cur) return 1;
    if (is_emu) { z4s_nav->sel_emu = ni; nav_want_set(NAV_WANT_EMU, ni); }
    else { z4s_nav->sel_tile = ni; nav_want_set(NAV_WANT_SOFT, ni); }
    dirty = 1; page_dirty = 1; last_input = SDL_GetTicks();
    return 1;
}




