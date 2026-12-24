/* ui_files —— 文件管理器（只在 ROM 卡内操作） */
#include "z4os.h"
#include <pthread.h>

#define FM_ROOT   "/media/roms"
#define FM_DIRN   4
#define FM_ROWS   10
#define FM_MAXN   2048
#define FM_PATH   512

typedef struct {
    char name[224];
    unsigned char kind;   /* 0 文件 / 1 目录 / 2 上级 */
    unsigned long long size;
} FmEnt;

static const char *FM_DIRS[FM_DIRN] = { "ROM", "BIOS", "SAVES", "STATES" };

static FmEnt fm_ent[FM_MAXN];
static int   fm_n, fm_sel, fm_top;
static char  fm_cwd[FM_PATH];
static int   fm_root_sel;
static int   fm_menu;         /* 0 关 / 1 操作菜单 */
static int   fm_menu_sel;
static int   fm_confirm;      /* 0 关 / 1 删除确认 */
static int   fm_mode;         /* 0 浏览 / 1 复制到… / 2 移动到… */
static char  fm_pending[FM_PATH];
static int   fm_pending_dir;

static void fm_load(void);
static void fm_fit(char *out, size_t n, const char *in, int maxw, int size);


static int fm_prog_active;                 /* 仅主线程访问 */
/* 进度快照：工作线程只在持锁时写；主线程渲染/取数时持锁读（不再跨线程裸读全局） */
static pthread_mutex_t fm_prog_mu = PTHREAD_MUTEX_INITIALIZER;
static unsigned long long fm_prog_done, fm_prog_total;
static char fm_prog_name[256];
static pthread_t fm_th;
/* 线程间标志用 C11 原子（volatile 不保证原子性/内存序）：
 * worker 写 rc(relaxed) 后 release 发布 done；主线程 acquire 看到 done 再 join/读 rc。
 * fm_thread_move/src/dst 只在 pthread_create 前写、join 后读（create/join 自带同步）。 */
static atomic_int fm_thread_done, fm_thread_rc, fm_cancel_req, fm_prog_dirty;
static int fm_thread_running, fm_thread_move;   /* 仅主线程读写 */
static char fm_thread_src[FM_PATH], fm_thread_dst[FM_PATH];

static void fm_draw_progress(int move)
{
    R panel = { (P.w - px(620)) / 2, (P.h - px(230)) / 2, px(620), px(230) };
    shadow(panel, px(18), px(10), 140);
    card(panel, px(18), 0x151922);
    card_border(panel, px(18), C_LINE, 2);

    text_b(ui_tr(move ? "正在移动" : "正在复制"), panel.x + px(28), panel.y + px(22), 18, C_TXT);

    unsigned long long done, totalv;
    char pname[256];
    pthread_mutex_lock(&fm_prog_mu);
    done = fm_prog_done; totalv = fm_prog_total;
    snprintf(pname, sizeof(pname), "%s", fm_prog_name);
    pthread_mutex_unlock(&fm_prog_mu);

    char fit[256];
    fm_fit(fit, sizeof(fit), pname[0] ? pname : ui_tr("正在统计大小…"), panel.w - px(56), 12);
    text(fit, panel.x + px(28), panel.y + px(62), 12, C_DIM);

    unsigned long long total = totalv ? totalv : 1;
    int pct = (int)(done * 100 / total);
    if (pct > 100) pct = 100;
    R track = { panel.x + px(28), panel.y + px(102), panel.w - px(56), px(18) };
    card(track, px(9), C_CARD2);
    if (pct > 0) {
        R fill = { track.x, track.y, track.w * pct / 100, track.h };
        if (fill.w < px(18)) fill.w = px(18);
        card(fill, px(9), C_ACC);
    }

    char sz[96];
    if (totalv == 0) snprintf(sz, sizeof(sz), "%s", ui_tr("准备中…"));
    else {
        char a[24], b[24];
        human_size(done, a, sizeof(a));
        human_size(totalv, b, sizeof(b));
        snprintf(sz, sizeof(sz), "%.20s / %.20s   %d%%", a, b, pct);
    }
    text(sz, panel.x + px(28), panel.y + px(132), 12, C_DIM);
    const char *warn = ui_tr("请勿关机或拔卡");
    text(warn, panel.x + panel.w - px(28) - text_w(warn, 11),
         panel.y + px(132), 11, C_DIM);
}


static void fm_prog_cb(const char *name, unsigned long long done, unsigned long long total, void *ud)
{
    (void)ud;
    /* 工作线程：只写锁保护的进度快照 + 原子置脏；绝不碰 UI 状态（dirty/page_dirty/last_input） */
    pthread_mutex_lock(&fm_prog_mu);
    fm_prog_done = done;
    if (total) fm_prog_total = total;
    if (name && name[0]) snprintf(fm_prog_name, sizeof(fm_prog_name), "%.200s", zu_base(name));
    pthread_mutex_unlock(&fm_prog_mu);
    atomic_store_explicit(&fm_prog_dirty, 1, memory_order_release);
}


static int fm_name_ok(const char *s)
{
    if (!s || !s[0]) return 0;
    if (!strcmp(s, ".") || !strcmp(s, "..")) return 0;
    if (strlen(s) > 180) return 0;
    for (const unsigned char *p = (const unsigned char *)s; *p; p++) {
        if (*p == '/' || *p < 0x20) return 0;
    }
    return 1;
}


static int fm_cmp(const void *a, const void *b)
{
    const FmEnt *x = a, *y = b;
    int xd = (x->kind != 0), yd = (y->kind != 0);
    if (xd != yd) return yd - xd;                 /* 目录/上级在前 */
    return strcasecmp(x->name, y->name);
}


static void fm_add(const char *name, int kind, unsigned long long size)
{
    if (fm_n >= FM_MAXN) return;
    snprintf(fm_ent[fm_n].name, sizeof(fm_ent[fm_n].name), "%.200s", name);
    fm_ent[fm_n].kind = (unsigned char)kind;
    fm_ent[fm_n].size = size;
    fm_n++;
}


static void fm_load(void)
{
    fm_n = 0;
    fm_sel = 0;
    fm_top = 0;
    if (strcmp(fm_cwd, FM_ROOT) != 0) fm_add("..", 2, 0);

    DIR *d = opendir(fm_cwd);
    if (d) {
        struct dirent *e;
        while ((e = readdir(d)) && fm_n < FM_MAXN) {
            if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
            if (e->d_name[0] == '.') continue;    /* 隐藏文件不显示 */
            char p[FM_PATH];
            zu_join(p, sizeof(p), fm_cwd, e->d_name);
            struct stat st;
            if (lstat(p, &st) != 0) continue;
            if (S_ISDIR(st.st_mode)) fm_add(e->d_name, 1, 0);
            else fm_add(e->d_name, 0, (unsigned long long)st.st_size);
        }
        closedir(d);
    } else {
        toast_set(ui_tr("目录打不开，已返回上级"));
        char tmp[FM_PATH];
        snprintf(tmp, sizeof(tmp), "%s", fm_cwd);
        char *s = strrchr(tmp, '/');
        if (s && s != tmp) *s = 0;
        snprintf(fm_cwd, sizeof(fm_cwd), "%s", tmp);
        fm_n = 0;
        if (strcmp(fm_cwd, FM_ROOT) != 0) fm_add("..", 2, 0);
    }
    qsort(fm_ent, (size_t)fm_n, sizeof(fm_ent[0]), fm_cmp);
    if (fm_mode) {
        while (fm_sel < fm_n && fm_ent[fm_sel].kind == 0) fm_sel++;
        if (fm_sel >= fm_n) {
            fm_sel = fm_n ? fm_n - 1 : 0;
            while (fm_sel > 0 && fm_ent[fm_sel].kind == 0) fm_sel--;
        }
    }
}


static void fm_sel_visible(void)
{
    if (fm_sel < 0) fm_sel = 0;
    if (fm_sel >= fm_n) fm_sel = fm_n ? fm_n - 1 : 0;
    if (fm_sel < fm_top) fm_top = fm_sel;
    if (fm_sel >= fm_top + FM_ROWS) fm_top = fm_sel - FM_ROWS + 1;
    if (fm_top < 0) fm_top = 0;
}


static void fm_pick_entry(int i, char *out, size_t n, int *kind)
{
    out[0] = 0;
    *kind = -1;
    if (i < 0 || i >= fm_n) return;
    zu_join(out, n, fm_cwd, fm_ent[i].name);
    *kind = fm_ent[i].kind;
}


void files_open_at(const char *dir)
{
    UiPagesState *z4s_ui = ui_pages_state();
    fm_mode = 0;
    fm_menu = 0;
    fm_confirm = 0;
    snprintf(fm_cwd, sizeof(fm_cwd), "%s", (dir && zu_in_root(dir, FM_ROOT)) ? dir : FM_ROOT);
    z4s_ui->files_open = 1;
    fm_load();
    page_dirty = 1;
    dirty = 1;
}


unsigned files_ui_fp(void)
{
    unsigned h = 2166136261u;
    h = (h ^ (unsigned)fm_sel) * 16777619u;
    h = (h ^ (unsigned)fm_top) * 16777619u;
    h = (h ^ (unsigned)fm_mode) * 16777619u;
    h = (h ^ (unsigned)fm_menu) * 16777619u;
    h = (h ^ (unsigned)fm_menu_sel) * 16777619u;
    h = (h ^ (unsigned)fm_confirm) * 16777619u;
    return h;
}


void files_open_root(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    fm_mode = 0;
    fm_menu = 0;
    fm_confirm = 0;
    fm_root_sel = 0;
    snprintf(fm_cwd, sizeof(fm_cwd), "%s", FM_ROOT);
    z4s_ui->files_open = 1;
    fm_load();
    page_dirty = 1;
    dirty = 1;
}


void files_close(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    z4s_ui->files_open = 0;
    fm_menu = 0;
    fm_confirm = 0;
    fm_mode = 0;
    page_dirty = 1;
    dirty = 1;
}


void files_root_step(int d)
{
    if (fm_thread_running) return;
    fm_root_sel = (fm_root_sel + d + FM_DIRN) % FM_DIRN;
    snprintf(fm_cwd, sizeof(fm_cwd), "%s/%s", FM_ROOT, FM_DIRS[fm_root_sel]);
    struct stat st;
    if (lstat(fm_cwd, &st) != 0) snprintf(fm_cwd, sizeof(fm_cwd), "%s", FM_ROOT);
    fm_mode = 0;
    fm_menu = 0;
    fm_confirm = 0;
    fm_load();
    page_dirty = 1;
    dirty = 1;
}


static void fm_enter(void)
{
    if (fm_n == 0) return;
    char p[FM_PATH];
    int kind;
    fm_pick_entry(fm_sel, p, sizeof(p), &kind);
    if (kind == 2 || kind == 1) {
        if (!zu_in_root(p, FM_ROOT)) return;
        snprintf(fm_cwd, sizeof(fm_cwd), "%s", p);
        fm_load();
        page_dirty = 1;
        dirty = 1;
    } else if (kind == 0) {
        if (viewer_open_path(p)) { page_dirty = 1; dirty = 1; return; }
        char sz[32];
        human_size(fm_ent[fm_sel].size, sz, sizeof(sz));
        char msg[160];
        snprintf(msg, sizeof(msg), "%s · %s", fm_ent[fm_sel].name, sz);
        toast_set(msg);
        dirty = 1;
    }
}


static void fm_start_copy(int move)
{
    if (fm_n == 0) return;
    char p[FM_PATH];
    int kind;
    fm_pick_entry(fm_sel, p, sizeof(p), &kind);
    if (kind < 0 || kind == 2) { toast_set(ui_tr("不能复制这个位置")); return; }
    snprintf(fm_pending, sizeof(fm_pending), "%s", p);
    fm_pending_dir = (kind == 1);
    fm_mode = move ? 2 : 1;
    fm_menu = 0;
    fm_load();
    toast_set(ui_tr(move ? "选择目标目录，X 确认移动" : "选择目标目录，X 确认复制"));
    page_dirty = 1;
    dirty = 1;
}


static void *fm_copy_worker(void *arg)
{
    (void)arg;
    int rc = fm_thread_move ? fops_move_p(fm_thread_src, fm_thread_dst, fm_prog_cb, NULL)
                            : fops_copy_p(fm_thread_src, fm_thread_dst, fm_prog_cb, NULL);
    atomic_store_explicit(&fm_thread_rc, rc, memory_order_relaxed);       /* 先写私有结果 */
    atomic_store_explicit(&fm_thread_done, 1, memory_order_release);       /* 再发布完成 */
    return NULL;
}


void files_tick(void)
{
    if (!fm_thread_running) return;
    if (atomic_load_explicit(&fm_cancel_req, memory_order_relaxed))
        atomic_store_explicit(&fops_cancel, 1, memory_order_relaxed);
    if (atomic_exchange_explicit(&fm_prog_dirty, 0, memory_order_acquire)) {
        /* 进度有更新：由主线程统一置 UI 脏标志 */
        page_dirty = 1; dirty = 1; last_input = SDL_GetTicks();
    }
    if (!atomic_load_explicit(&fm_thread_done, memory_order_acquire)) return;

    pthread_join(fm_th, NULL);
    fm_thread_running = 0;
    fm_prog_active = 0;
    int rc = atomic_load_explicit(&fm_thread_rc, memory_order_relaxed);
    if (rc == -2) {
        fops_delete(fm_thread_dst);        /* 清理半截文件/目录 */
        toast_set(ui_tr("已取消复制"));
    } else if (rc == 0) {
        if (fm_thread_move) fops_delete(fm_thread_src);
        toast_set(ui_tr(fm_thread_move ? "已移动" : "已复制"));
    } else {
        toast_set(ui_tr("操作失败（空间不足或卡被拔出）"));
    }
    atomic_store(&fops_cancel, 0);
    atomic_store(&fm_cancel_req, 0);
    fm_mode = 0;
    fm_pending[0] = 0;
    fm_load();
    page_dirty = 1;
    dirty = 1;
}


static void fm_copy_here(void)
{
    if (fm_mode == 0 || !fm_pending[0]) return;
    if (fm_thread_running) return;
    char dst[FM_PATH];
    zu_join(dst, sizeof(dst), fm_cwd, zu_base(fm_pending));
    if (!strcmp(dst, fm_pending)) { toast_set(ui_tr("源和目标是同一个位置")); return; }
    if (fm_pending_dir) {
        size_t pl = strlen(fm_pending);
        if (!strncmp(dst, fm_pending, pl) && (dst[pl] == '/' || dst[pl] == 0)) {
            toast_set(ui_tr("不能复制/移动到自身目录里"));
            return;
        }
    }

    snprintf(fm_thread_src, sizeof(fm_thread_src), "%s", fm_pending);
    snprintf(fm_thread_dst, sizeof(fm_thread_dst), "%s", dst);
    fm_thread_move = (fm_mode == 2);
    atomic_store(&fm_thread_done, 0);
    atomic_store(&fm_thread_rc, 0);
    atomic_store(&fm_cancel_req, 0);
    atomic_store(&fops_cancel, 0);
    atomic_store(&fm_prog_dirty, 0);
    pthread_mutex_lock(&fm_prog_mu);
    fm_prog_done = 0;
    fm_prog_total = 0;
    fm_prog_name[0] = 0;
    pthread_mutex_unlock(&fm_prog_mu);
    if (pthread_create(&fm_th, NULL, fm_copy_worker, NULL) != 0) {
        toast_set(ui_tr("无法启动复制线程"));
        return;
    }
    fm_thread_running = 1;
    fm_prog_active = 1;
    page_dirty = 1;
    dirty = 1;
}


static void fm_start_rename(void)
{
    OskState *z4s_osk = osk_state();
    if (fm_n == 0) return;
    char p[FM_PATH];
    int kind;
    fm_pick_entry(fm_sel, p, sizeof(p), &kind);
    if (kind < 0 || kind == 2) return;
    snprintf(fm_pending, sizeof(fm_pending), "%s", p);
    snprintf(z4s_osk->text, sizeof(z4s_osk->text), "%s", fm_ent[fm_sel].name);
    z4s_osk->len = (int)strlen(z4s_osk->text);
    z4s_osk->open = 1;
    z4s_osk->layer = 0;
    z4s_osk->focus_key = 100;
    z4s_osk->purpose = 12;
    fm_menu = 0;
    page_dirty = 1;
    dirty = 1;
}


static void fm_start_mkdir(void)
{
    OskState *z4s_osk = osk_state();
    if (fm_mode) return;
    z4s_osk->text[0] = 0;
    z4s_osk->len = 0;
    z4s_osk->open = 1;
    z4s_osk->layer = 0;
    z4s_osk->focus_key = 100;
    z4s_osk->purpose = 13;
    fm_menu = 0;
    page_dirty = 1;
    dirty = 1;
}


void files_progtest(void)
{
    fm_mode = 0;
    fm_prog_active = 1;
    pthread_mutex_lock(&fm_prog_mu);
    fm_prog_done = 12345678ULL;
    fm_prog_total = 45678901ULL;
    snprintf(fm_prog_name, sizeof(fm_prog_name), "SEVEN DAYS Strange Locked-Room Life.ISO");
    pthread_mutex_unlock(&fm_prog_mu);
    page_dirty = 1;
    dirty = 1;
}


void files_new_folder(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (!z4s_ui->files_open) return;
    if (fm_thread_running) return;
    fm_start_mkdir();
}


void files_osk_done(void)
{
    OskState *z4s_osk = osk_state();
    UiPagesState *z4s_ui = ui_pages_state();
    if (!z4s_ui->files_open) return;
    if (z4s_osk->purpose == 12) {
        char dst[FM_PATH];
        zu_join(dst, sizeof(dst), fm_cwd, z4s_osk->text);
        if (!fm_name_ok(z4s_osk->text)) toast_set(ui_tr("名字不合法"));
        else if (!strcmp(dst, fm_pending)) toast_set(ui_tr("名字没有变化"));
        else toast_set(ui_tr(fops_rename(fm_pending, dst) == 0 ? "已重命名" : "重命名失败"));
    } else if (z4s_osk->purpose == 13) {
        char dst[FM_PATH];
        zu_join(dst, sizeof(dst), fm_cwd, z4s_osk->text);
        if (!fm_name_ok(z4s_osk->text)) toast_set(ui_tr("名字不合法"));
        else toast_set(ui_tr(fops_mkdir(dst) == 0 ? "已新建文件夹" : "新建失败（可能已存在）"));
    }
    z4s_osk->purpose = 0;
    fm_load();
    page_dirty = 1;
    dirty = 1;
}


static void fm_delete_now(void)
{
    int rc = fops_delete(fm_pending);
    toast_set(ui_tr(rc == 0 ? "已删除" : "删除失败（文件可能被占用）"));
    fm_confirm = 0;
    fm_menu = 0;
    fm_load();
    page_dirty = 1;
    dirty = 1;
}


static void fm_menu_run(int i)
{
    switch (i) {
    case 0: fm_start_copy(0); break;
    case 1: fm_start_copy(1); break;
    case 2: fm_start_rename(); break;
    case 3:
        if (fm_n == 0) return;
        {
            char p[FM_PATH];
            int kind;
            fm_pick_entry(fm_sel, p, sizeof(p), &kind);
            if (kind < 0 || kind == 2) return;
            snprintf(fm_pending, sizeof(fm_pending), "%s", p);
        }
        fm_confirm = 1;
        fm_menu = 0;
        page_dirty = 1;
        dirty = 1;
        break;
    case 4: fm_start_mkdir(); break;
    default: fm_menu = 0; page_dirty = 1; dirty = 1; break;
    }
}


void files_menu_key(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (!z4s_ui->files_open) return;
    if (fm_thread_running) return;
    if (fm_confirm) return;
    if (fm_menu) {
        fm_menu = 0;
        page_dirty = 1;
        dirty = 1;
        return;
    }
    if (fm_mode) { fm_copy_here(); return; }
    fm_menu = 1;
    fm_menu_sel = 0;
    page_dirty = 1;
    dirty = 1;
}


void files_activate(void)
{
    if (fm_thread_running) return;
    if (fm_confirm) { fm_delete_now(); return; }
    if (fm_menu) { fm_menu_run(fm_menu_sel); return; }
    if (fm_mode) { fm_enter(); return; }
    fm_enter();
}


void files_back(void)
{
    if (fm_thread_running) {
        atomic_store(&fm_cancel_req, 1);
        atomic_store(&fops_cancel, 1);
        toast_set(ui_tr("正在取消…"));
        dirty = 1;
        return;
    }
    if (fm_confirm) {
        fm_confirm = 0;
    } else if (fm_menu) {
        fm_menu = 0;
    } else if (fm_mode) {
        fm_mode = 0;
        fm_pending[0] = 0;
        fm_load();
    } else if (strcmp(fm_cwd, FM_ROOT) != 0) {
        char tmp[FM_PATH];
        snprintf(tmp, sizeof(tmp), "%s", fm_cwd);
        char *s = strrchr(tmp, '/');
        if (s && s != tmp) *s = 0;
        snprintf(fm_cwd, sizeof(fm_cwd), "%s", tmp);
        fm_load();
    } else {
        files_close();
        return;
    }
    page_dirty = 1;
    dirty = 1;
}


void files_nav(int dx, int dy)
{
    (void)dx;
    if (fm_confirm) return;
    if (fm_menu) {
        if (dy) {
            fm_menu_sel += dy;
            if (fm_menu_sel < 0) fm_menu_sel = 0;
            if (fm_menu_sel > 5) fm_menu_sel = 5;
        }
        page_dirty = 1;
        dirty = 1;
        return;
    }
    if (dy) {
        fm_sel += dy;
        if (fm_mode) {
            while (fm_sel >= 0 && fm_sel < fm_n && fm_ent[fm_sel].kind == 0) fm_sel += dy;
            if (fm_sel < 0) fm_sel = 0;
            if (fm_sel >= fm_n) fm_sel = fm_n ? fm_n - 1 : 0;
        }
        fm_sel_visible();
        page_dirty = 1;
        dirty = 1;
    }
}


/* ---------------- 绘制 ---------------- */

static void fm_fit(char *out, size_t n, const char *in, int maxw, int size)
{
    snprintf(out, n, "%s", in);
    if (text_w(out, size) <= maxw) return;
    size_t len = strlen(out);
    while (len > 0 && text_w(out, size) > maxw) {
        do { len--; } while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80);
        out[len] = 0;
    }
    if (len + 3 < n) strcat(out, "…");
    if (text_w(out, size) > maxw && len > 0) {
        do { len--; } while (len > 0 && ((unsigned char)out[len] & 0xC0) == 0x80);
        out[len] = 0;
        if (len + 3 < n) strcat(out, "…");
    }
}


static void fm_line(Uint32 col, int x1, int y1, int x2, int y2)
{
    SDL_SetRenderDrawColor(ren, (col >> 16) & 0xff, (col >> 8) & 0xff, col & 0xff, 255);
    SDL_RenderDrawLine(ren, x1, y1, x2, y2);
    SDL_RenderDrawLine(ren, x1 + 1, y1, x2 + 1, y2);
}


static void fm_icon_folder(int x, int y, Uint32 col)
{
    R tab_r  = { x + 2, y + 2, px(10), px(7) };
    R body = { x + 1, y + 6, px(22), px(15) };
    card_border(tab_r, px(2), col, px(1));
    card_border(body, px(3), col, px(2));
}


static void fm_icon_file(int x, int y, Uint32 col)
{
    R body = { x + 4, y + 2, px(16), px(21) };
    card_border(body, px(2), col, px(2));
    fm_line(col, x + 12, y + 3, x + 12, y + 9);
    fm_line(col, x + 12, y + 9, x + 19, y + 9);
    fm_line(col, x + 7, y + 14, x + 17, y + 14);
    fm_line(col, x + 7, y + 18, x + 17, y + 18);
}


static void fm_draw_row(R row, const FmEnt *e, int focused)
{
    if (focused) {
        card(row, px(10), C_CARD2);
        card_border(row, px(10), C_ACC, 2);
    }
    int iy = row.y + (row.h - px(24)) / 2;
    if (e->kind) fm_icon_folder(row.x + px(14), iy, C_ACC);
    else fm_icon_file(row.x + px(14), iy, 0x9aa4b8);

    char name[224], fit[224];
    snprintf(name, sizeof(name), "%s", e->name);
    fm_fit(fit, sizeof(fit), name, row.w - px(150), 15);
    text_cy(fit, row.x + px(52), row.y + row.h / 2, 15, focused ? C_TXT : 0xd6dcea);

    if (e->kind == 0) {
        char sz[32];
        human_size(e->size, sz, sizeof(sz));
        text_cy(sz, row.x + row.w - px(18) - text_w(sz, 11), row.y + row.h / 2, 11, C_DIM);
    }
}


void page_files(void)
{
    UiPagesState *z4s_ui = ui_pages_state();
    if (!z4s_ui->files_open) return;

    SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(ren, 0, 0, 0, 170);
    SDL_Rect full = { 0, 0, P.w, P.h };
    SDL_RenderFillRect(ren, &full);

    int pw = px(760), ph = px(512);
    R p = { (P.w - pw) / 2, (P.h - ph) / 2, pw, ph };
    shadow(p, px(18), px(10), 120);
    card(p, px(18), 0x151922);
    card_border(p, px(18), C_LINE, 2);

    text_b(ui_tr("文件管理"), p.x + px(28), p.y + px(20), 20, C_TXT);

    char path[FM_PATH + 32];
    if (!strcmp(fm_cwd, FM_ROOT)) {
        snprintf(path, sizeof(path), "%s", ui_tr("ROM 卡"));
    } else {
        const char *rel = fm_cwd + strlen(FM_ROOT);
        while (*rel == '/') rel++;
        ui_fmt(path, sizeof(path), "ROM 卡 / %s", rel);
    }
    char fitp[FM_PATH + 32];
    fm_fit(fitp, sizeof(fitp), path, p.w - px(320), 12);
    text(fitp, p.x + px(28), p.y + px(48), 12, C_DIM);

    int count = fm_n - (strcmp(fm_cwd, FM_ROOT) != 0 ? 1 : 0);
    char cnt[32];
    ui_fmt(cnt, sizeof(cnt), "%d 项", count);
    text(cnt, p.x + p.w - px(28) - text_w(cnt, 12), p.y + px(48), 12, C_DIM);

    rectv((R){ p.x + px(20), p.y + px(70), p.w - px(40), 1 }, C_LINE);

    int top = p.y + px(80), bottom = p.y + p.h - px(44);
    int rh = (bottom - top) / FM_ROWS;
    for (int i = 0; i < FM_ROWS; i++) {
        int idx = fm_top + i;
        if (idx >= fm_n) break;
        if (fm_mode && fm_ent[idx].kind == 0) continue;   /* 选目标目录时只显示目录 */
        R row = { p.x + px(16), top + i * rh + px(2), p.w - px(32), rh - px(4) };
        fm_draw_row(row, &fm_ent[idx], idx == fm_sel);
    }
    if (fm_n == 0) {
        text_cy(ui_tr("（空目录）"), p.x + px(28), top + rh / 2, 14, C_DIM);
    }

    char foot[160];
    if (fm_mode) {
        ui_fmt(foot, sizeof(foot), "X %s到此   B 取消", ui_tr(fm_mode == 2 ? "移动" : "复制"));
    } else {
        ui_fmt(foot, sizeof(foot), "L1 / R1 切换 ROM / BIOS / SAVES / STATES");
    }
    text(foot, p.x + px(28), p.y + p.h - px(30), 12, C_DIM);

    if (fm_menu) {
        const char *items[] = { "复制", "移动", "重命名", "删除", "新建文件夹", "取消" };
        R m = { p.x + p.w - px(300), p.y + px(76), px(272), px(6 * 44 + 16) };
        shadow(m, px(16), px(8), 120);
        card(m, px(14), 0x1b2230);
        card_border(m, px(14), C_LINE, 2);
        for (int i = 0; i < 6; i++) {
            R r = { m.x + px(8), m.y + px(8) + i * px(44), m.w - px(16), px(40) };
            if (i == fm_menu_sel) { card(r, px(8), C_CARD2); card_border(r, px(8), C_ACC, 2); }
            text_cy(ui_tr(items[i]), r.x + px(14), r.y + r.h / 2, 14, i == fm_menu_sel ? C_TXT : 0xd6dcea);
        }
    }

    if (fm_prog_active) fm_draw_progress(fm_mode == 2);

    if (fm_confirm) {
        SDL_SetRenderDrawBlendMode(ren, SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(ren, 0, 0, 0, 150);
        SDL_Rect full = { 0, 0, P.w, P.h };
        SDL_RenderFillRect(ren, &full);
        int cw = px(520), chh = px(220);
        R c = { (P.w - cw) / 2, (P.h - chh) / 2, cw, chh };
        shadow(c, px(18), px(10), 130);
        card(c, px(18), 0x151922);
        card_border(c, px(18), C_ACC, 2);
        text_b(ui_tr("删除"), c.x + px(26), c.y + px(20), 18, C_TXT);
        char nm[240];
        fm_fit(nm, sizeof(nm), zu_base(fm_pending), c.w - px(52), 14);
        text(nm, c.x + px(26), c.y + px(70), 14, C_TXT);
        text(ui_tr(fm_pending_dir ? "目录及其中所有文件都会被删除，不可恢复" : "文件将被删除，不可恢复"),
             c.x + px(26), c.y + px(102), 12, C_AMBER);
        text(ui_tr("A 确认删除    B 取消"), c.x + px(26), c.y + chh - px(36), 13, C_DIM);
    }
}
