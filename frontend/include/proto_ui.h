#ifndef Z4OS_PROTO_UI_H
#define Z4OS_PROTO_UI_H
/* ui 域函数原型（由 z4os.h 统一包含；依赖 z4os.h 中的类型） */
const char *core_label(const char *sys);
const char *sys_label(const char *sys);
int focus_is(int act, int idx);
int grid_fr(void);
int grid_nav(int dx, int dy);
int home_row(const char *label, int y, int fav_mode, int act);
void about_load(void);
void coreopts_index_scan(void);
void coreopts_load(const char *sys);
void coreopts_reset(void);
void coreopts_save(void);
void coreopts_step(int dir);
void dirs_load(void);
void fs_usage(const char *path, char *out, size_t n);
void storage_trim_dir(const char *dir, unsigned long long max_bytes, unsigned long long low_bytes,
                      int max_files, int low_files);
void storage_trim_all(void);
int fops_isdir(const char *path);
int fops_mkdir(const char *path);
int fops_delete(const char *path);
int fops_rename(const char *from, const char *to);
int fops_copy(const char *src, const char *dst);
int fops_move(const char *src, const char *dst);
int fops_copy_p(const char *src, const char *dst, FopsProg cb, void *ud);
int fops_move_p(const char *src, const char *dst, FopsProg cb, void *ud);
void human_size(unsigned long long b, char *out, size_t n);
void page_about(void);
void page_apps(void);
void page_coreopts(void);
void page_dirs(void);
void page_files(void);
int viewer_open_path(const char *path);
void viewer_close(void);
void viewer_nav(int dx, int dy);
void viewer_page(int dir);
void page_viewer(void);
int viewer_is_text(void);
void files_open_at(const char *dir);
void files_open_root(void);
void files_close(void);
void files_activate(void);
void files_back(void);
void files_nav(int dx, int dy);
void files_menu_key(void);
void files_new_folder(void);
void files_progtest(void);
void files_tick(void);
extern volatile int fops_cancel;
void files_root_step(int d);
void files_osk_done(void);
void page_emu(void);
void page_games(void);
void page_home(void);
void page_input_test(void);
void page_other(void);
void page_power(void);
void page_search(void);
void search_open_osk(void);
void search_apply(const char *s);
void page_settings(void);
void page_sysinfo(void);
void page_wifi(void);
void setting_slider(R area, const char *label, int value, int focused, int act, int idx);
void tile_scrollbar(int gy, int h, int rows, int top);

#endif
