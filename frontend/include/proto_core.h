#ifndef Z4OS_PROTO_CORE_H
#define Z4OS_PROTO_CORE_H
/* core 域函数原型（由 z4os.h 统一包含；依赖 z4os.h 中的类型） */
const char *gpu_of_sys(const char *sys);
const char *need_of_sys(const char *sys);
int cx_of(R r);
int cy_of(R r);
int focus_find(int act, int idx);
int main(int argc, char **argv);
void activate(void);
void ccpy(char *dst, size_t n, const char *src);
void cycle_system(int d);
void focus_reset(void);
void go_back(void);
void jump_chips(void);
void launch_game(int idx);
int nav(int dx, int dy);   /* 返回 1 = 焦点移动了（用于移动音效）；原 nav_moved 全局已移除 */
void reg(R r, int act, int idx);
void tab_focus_sync(void);

#endif
