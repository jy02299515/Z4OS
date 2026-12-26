#ifndef Z4OS_PROTO_DATA_H
#define Z4OS_PROTO_DATA_H
/* data 域函数原型（由 z4os.h 统一包含；依赖 z4os.h 中的类型） */
Copt *disp_opt(const char *key);
SDL_Texture *icon_fill_tex(const char *path);
const char *detect_engine(const char *path);
const char *disp_json_key(const char *k);
const char *disp_label_of(const char *key);
const char *disp_val_of(const char *key, const char *val);
const char *zh_key(const char *k);
const char *zh_val(const char *v);
int chip_ok(int i);
int ci_contains(const char *hay, const char *needle);
int cmp_games(const void *a, const void *b);
int cmp_str(const void *a, const void *b);
int copt_is_common(const char *k);
int dir_has_ext(const char *dir, const char *ext);
int dir_has_file(const char *dir, const char *name);
int fav_find(const char *rom);
int has_rom_ext(const char *name);
int json_bool(const char *s, const char *key, int def);
int json_field(const char *buf, const char *key, char *out, size_t n);
int json_int(const char *s, const char *key, int def);
int json_int_of(const char *buf, const char *key, int def);
int read_has(const char *path, const char *needle);
int read_int_file(const char *path);
int sys_count(int i);
int sys_rank(const char *sys);
void add_disc_dir(const char *sysdir, const char *sys, const char *dname);
void add_game(const char *sysdir, const char *sys, const char *fname);
void add_game_dir(const char *sysdir, const char *sys, const char *dname);
void add_game_ex(const char *sysdir, const char *sys, const char *fname, int check_size);
void add_game_scan(const char *sysdir, const char *sys, const char *fname, int have_size, long long size);
extern const unsigned short GBK_UNI[23940];
int utf8_valid(const char *s);
void utf8_display(const char *in, char *out, size_t n);
extern const unsigned char PY_INIT[27648];
int search_match(const char *name, const char *q);
void add_port_dir(const char *dir, const char *dirname, const char *sys);
void add_port_script(const char *script, const char *stem, const char *base);
void build_index(void);
void check_stack_error(void);
void common_load(void);
void coreopts_visible(void);
void disp_load(const char *sys);
void disp_save(const char *sys);
void fav_toggle_focused(void);
void favs_load(void);
void favs_save(void);
void json_str(const char *s, const char *key, char *out, int n);
void json_str_of(const char *buf, const char *key, char *out, size_t n);
void launch_script(const char *script, const char *needs);
void launch_script_as(const char *script, const char *needs, const char *id, const char *system);
void load_platform(void);
void parse_gamelist(const char *path);
/* 扫描后自动补全 gamelist：只追加缺失条目，已有 name/image/内容不改；Z4OS_GAMELIST_AUTO=0 关闭 */
void gamelist_auto_add(const char *sysdir, const char *gl_path, int first_game, int last_game);
void port_find_script(const char *dir, const char *launch, char *out, size_t n);
void recent_load(void);
void recent_push(const char *rom);
void recent_save(void);
void refilter(void);
void refresh_status(void);
void scan_apps_dir(const char *base);
void scan_library(void);
void scan_port_dirs(const char *base, const char *sys, const char **skip);
void scan_softs(void);
void scan_sys_dir(const char *dir, const char *sys, int depth);
void session_load(void);
void session_save(void);
/* 退出游戏/应用后回进入前焦点（同一次 boot 的 return_focus 快照；见 src/return_focus.c） */
void return_focus_save(void);
void return_focus_restore(void);
int  return_focus_apply(void);
void soft_add(const char *label, const char *sub, const char *script, const char *needs);
void sysfs_write_str(const char *path, const char *val);
void xml_tag(const char *s, const char *end, const char *tag, char *out, int n);
void zh_load(void);
void zh_strip(char *s);

const char *canon_sys(const char *name);

#endif
