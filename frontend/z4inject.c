/* z4inject —— 用 uinput 注入按键（自动化测试用）
 *
 * 用法：
 *   z4inject key <名字> [hold_ms]
 *   z4inject chord <名字1> <名字2> [hold_ms]     # 同时按（可多个）
 *   z4inject pad <BTN_名字> [hold_ms]            # 手柄按键，如 BTN_TL / BTN_START
 *   z4inject padchord <名字1> <名字2> ...        # 手柄组合键
 *
 * 键盘名字用 evdev 名称（小写）：p, f9, escape, return ...
 * 例：z4inject key p 100 ; z4inject chord p f9 100 ; z4inject padchord BTN_TL BTN_START 200
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <fcntl.h>
#include <unistd.h>
#include <linux/uinput.h>
#include <linux/input-event-codes.h>

static int fd = -1;

static int keycode_of(const char *n)
{
    struct { const char *n; int c; } tab[] = {
        {"escape",KEY_ESC},{"esc",KEY_ESC},{"return",KEY_ENTER},{"enter",KEY_ENTER},
        {"up",KEY_UP},{"down",KEY_DOWN},{"left",KEY_LEFT},{"right",KEY_RIGHT},
        {"space",KEY_SPACE},{"tab",KEY_TAB},{"backspace",KEY_BACKSPACE},
        {"p",KEY_P},{"o",KEY_O},{"f1",KEY_F1},{"f2",KEY_F2},{"f3",KEY_F3},{"f4",KEY_F4},
        {"f5",KEY_F5},{"f6",KEY_F6},{"f7",KEY_F7},{"f8",KEY_F8},{"f9",KEY_F9},{"f10",KEY_F10},
        {"a",KEY_A},{"b",KEY_B},{"x",KEY_X},{"y",KEY_Y},{"l",KEY_L},{"m",KEY_M},{"e",KEY_E},{"q",KEY_Q},
        {"volumeup",KEY_VOLUMEUP},{"volumedown",KEY_VOLUMEDOWN},
        {0,0}
    };
    for (int i = 0; tab[i].n; i++) if (!strcasecmp(n, tab[i].n)) return tab[i].c;
    return -1;
}

static int btn_of(const char *n)
{
    struct { const char *n; int c; } tab[] = {
        {"BTN_SOUTH",BTN_SOUTH},{"BTN_EAST",BTN_EAST},{"BTN_NORTH",BTN_NORTH},{"BTN_WEST",BTN_WEST},
        {"BTN_TL",BTN_TL},{"BTN_TR",BTN_TR},{"BTN_TL2",BTN_TL2},{"BTN_TR2",BTN_TR2},
        {"BTN_SELECT",BTN_SELECT},{"BTN_START",BTN_START},{"BTN_MODE",BTN_MODE},
        {"BTN_THUMBL",BTN_THUMBL},{"BTN_THUMBR",BTN_THUMBR},
        {"BTN_DPAD_UP",BTN_DPAD_UP},{"BTN_DPAD_DOWN",BTN_DPAD_DOWN},
        {"BTN_DPAD_LEFT",BTN_DPAD_LEFT},{"BTN_DPAD_RIGHT",BTN_DPAD_RIGHT},
        {0,0}
    };
    for (int i = 0; tab[i].n; i++) if (!strcasecmp(n, tab[i].n)) return tab[i].c;
    return -1;
}

static void emit(int type, int code, int val)
{
    struct input_event ev = {0};
    ev.type = type; ev.code = code; ev.value = val;
    if (write(fd, &ev, sizeof(ev)) < 0) perror("write");
}

static void sync_ev(void)
{
    struct input_event ev = {0};
    ev.type = EV_SYN; ev.code = SYN_REPORT; ev.value = 0;
    write(fd, &ev, sizeof(ev));
}

static int setup(const char *name, int pad)
{
    fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
    if (fd < 0) { perror("open /dev/uinput"); return -1; }
    if (pad) {
        ioctl(fd, UI_SET_EVBIT, EV_KEY);
        int btns[] = { BTN_SOUTH, BTN_EAST, BTN_NORTH, BTN_WEST, BTN_TL, BTN_TR,
                       BTN_TL2, BTN_TR2, BTN_SELECT, BTN_START, BTN_MODE,
                       BTN_THUMBL, BTN_THUMBR, BTN_DPAD_UP, BTN_DPAD_DOWN,
                       BTN_DPAD_LEFT, BTN_DPAD_RIGHT };
        for (unsigned i = 0; i < sizeof(btns)/sizeof(btns[0]); i++) ioctl(fd, UI_SET_KEYBIT, btns[i]);
        ioctl(fd, UI_SET_EVBIT, EV_ABS);
        ioctl(fd, UI_SET_ABSBIT, ABS_X); ioctl(fd, UI_SET_ABSBIT, ABS_Y);
    } else {
        ioctl(fd, UI_SET_EVBIT, EV_KEY);
        for (int k = 1; k < 256; k++) ioctl(fd, UI_SET_KEYBIT, k);
    }
    struct uinput_setup us = {0};
    us.id.bustype = BUS_USB;
    us.id.vendor = 0x1234; us.id.product = 0x5678;
    snprintf(us.name, UINPUT_MAX_NAME_SIZE, "%s", name);
    if (ioctl(fd, UI_DEV_SETUP, &us) < 0) { perror("UI_DEV_SETUP"); return -1; }
    if (ioctl(fd, UI_DEV_CREATE) < 0) { perror("UI_DEV_CREATE"); return -1; }
    usleep(120000);
    return 0;
}

static void teardown(void)
{
    if (fd >= 0) { ioctl(fd, UI_DEV_DESTROY); close(fd); }
}

/* 脚本模式：先建好设备（让目标程序启动时枚举到），再按时间点发键
 * 用法：z4inject script <kbd|pad> <总秒数> <t1:键1[+键2],t2:键3,...>
 * 例：  z4inject script kbd 30 "14:p,16:f9"      # 14 秒时按 p，16 秒时按 f9 */
static int script_mode(int is_pad, int total, const char *plan)
{
    if (setup(is_pad ? "z4inject-pad" : "z4inject-kbd", is_pad) != 0) { teardown(); return 1; }
    /* 解析计划 */
    struct { int t; int codes[4]; int n; } steps[32];
    int nsteps = 0;
    char buf[512];
    snprintf(buf, sizeof(buf), "%s", plan);
    char *save = NULL;
    for (char *tok = strtok_r(buf, ",", &save); tok && nsteps < 32; tok = strtok_r(NULL, ",", &save)) {
        char *colon = strchr(tok, ':');
        if (!colon) continue;
        *colon = 0;
        steps[nsteps].t = atoi(tok);
        steps[nsteps].n = 0;
        char *sv2 = NULL;
        for (char *k = strtok_r(colon + 1, "+", &sv2); k && steps[nsteps].n < 4; k = strtok_r(NULL, "+", &sv2)) {
            int c = is_pad ? btn_of(k) : keycode_of(k);
            if (c < 0) { fprintf(stderr, "未知键 %s\n", k); continue; }
            steps[nsteps].codes[steps[nsteps].n++] = c;
        }
        nsteps++;
    }
    int t = 0;
    printf("  script: %d 个时间点, 总长 %d 秒\n", nsteps, total);
    fflush(stdout);
    while (t < total) {
        for (int i = 0; i < nsteps; i++) {
            if (steps[i].t == t) {
                for (int j = 0; j < steps[i].n; j++) emit(EV_KEY, steps[i].codes[j], 1);
                sync_ev();
                printf("  t=%d 按下 (%d 键)\n", t, steps[i].n);
                fflush(stdout);
                usleep(150000);
                for (int j = steps[i].n - 1; j >= 0; j--) emit(EV_KEY, steps[i].codes[j], 0);
                sync_ev();
            }
        }
        sleep(1);
        t++;
    }
    teardown();
    return 0;
}

int main(int argc, char **argv)
{
    if (argc >= 5 && !strcmp(argv[1], "script")) {
        int is_pad2 = !strcmp(argv[2], "pad");
        return script_mode(is_pad2, atoi(argv[3]), argv[4]);
    }
    if (argc < 3) {
        fprintf(stderr,
          "用法:\n"
          "  z4inject key <名字> [hold_ms]\n"
          "  z4inject chord <名字...> [hold_ms]\n"
          "  z4inject pad <BTN_名字...> [hold_ms]\n");
        return 2;
    }
    int hold = 120;
    /* 最后一个参数若是纯数字就是 hold_ms */
    if (argc > 3 && atoi(argv[argc-1]) > 0 && strspn(argv[argc-1], "0123456789") == strlen(argv[argc-1]))
        hold = atoi(argv[--argc]);

    int is_pad = !strcmp(argv[1], "pad");
    int is_chord = !strcmp(argv[1], "chord");
    if (!is_pad && !is_chord && strcmp(argv[1], "key")) {
        fprintf(stderr, "未知模式 %s\n", argv[1]);
        return 2;
    }
    if (setup(is_pad ? "z4inject-pad" : "z4inject-kbd", is_pad) != 0) { teardown(); return 1; }

    int codes[8], n = 0;
    int start = 2;
    for (int i = start; i < argc && n < 8; i++) {
        int c = is_pad ? btn_of(argv[i]) : keycode_of(argv[i]);
        if (c < 0) { fprintf(stderr, "未知键 %s\n", argv[i]); teardown(); return 2; }
        codes[n++] = c;
    }
    for (int i = 0; i < n; i++) emit(EV_KEY, codes[i], 1);
    sync_ev();
    usleep(hold * 1000);
    for (int i = n - 1; i >= 0; i--) emit(EV_KEY, codes[i], 0);
    sync_ev();
    usleep(80000);
    teardown();
    return 0;
}
