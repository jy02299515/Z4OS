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
void human_size(unsigned long long b, char *out, size_t n);
void page_about(void);
void page_apps(void);
void page_coreopts(void);
void page_dirs(void);
void page_emu(void);
void page_games(void);
void page_home(void);
void page_input_test(void);
void page_other(void);
void page_power(void);
void page_search(void);
void page_settings(void);
void page_sysinfo(void);
void page_wifi(void);
void setting_slider(R area, const char *label, int value, int focused, int act, int idx);
void tile_scrollbar(int gy, int h, int rows, int top);

#endif
