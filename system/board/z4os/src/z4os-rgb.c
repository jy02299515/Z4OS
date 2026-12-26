/*
 * z4os-rgb —— 摇杆 WS2812 RGB 灯（用户态 spidev 工具）
 *
 * 硬件 / 协议（与 ROCKNIX 兜底系统 /usr/bin/ws2812-common 的实测参数一致）：
 *   RK3562 SPI0 (ff220000) -> /dev/spidev0.0 -> 8 颗 WS2812（GRB，每颗 24 bit）
 *   spi mode 0, 8 bit/word, 8 MHz, 每帧 192 字节（8 x 24）
 *   每个 WS2812 位 -> 1 个 SPI 字节：1 -> 0xFC, 0 -> 0xC0
 *   （2026-12-15 用 ROCKNIX 的二进制 --device /dev/spidev0.0 实测点亮）
 *
 * v2 (2026-12-15)：多灯效 + 亮度 + 持久化配置
 *
 * 用法：
 *   z4os-rgb set off                关灯并持久化
 *   z4os-rgb set on                 = set rainbow
 *   z4os-rgb set rainbow            彩虹流光 + 呼吸（默认灯效）
 *   z4os-rgb set breath [RRGGBB]    单色呼吸（默认色 #ff5c7c 主题粉）
 *   z4os-rgb set static RRGGBB      静态单色
 *   z4os-rgb bright 0-100           亮度（修改并立即生效）
 *   z4os-rgb status                 输出 JSON（mode/bright/color/running）
 *   z4os-rgb list                   列出可用灯效
 *   z4os-rgb boot                   开机：读配置并应用（systemd 调）
 *   z4os-rgb stop                   停灯效 + 清灯，不改配置（systemd ExecStop 调）
 *
 * 持久化：/data/config/rgb.conf      mode=... / color=RRGGBB / bright=0-100
 * 兼容：  /data/config/rgb_mode      旧占位开关（0/1）；只在 rgb.conf 不存在时读
 * 守护：  /run/z4os/rgb.pid          灯效后台进程 pid（30fps）
 */
#define _GNU_SOURCE
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <math.h>
#include <time.h>
#include <sys/ioctl.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <linux/spi/spidev.h>
#include <sys/wait.h>
#include <termios.h>

#define SPIDEV_PATH   "/dev/spidev0.0"
#define PIDFILE       "/run/z4os/rgb.pid"
#define CONF_PATH     "/data/config/rgb.conf"
#define OLD_MODE_PATH "/data/config/rgb_mode"

/* AIS: 灯环是 UART MCU（/dev/ttyS1，9600 8N1），不是 WS2812 spidev。
 * UART 协议自写实现（不再依赖 AisOS 的 mcu_led 二进制）。 */
#define MCU_TTY      "/dev/ttyS1"
#define VCCLED_PATH  "/sys/kernel/debug/regulator/vcc-led/enable"

#define LED_N         8
#define LED_BYTES     24
#define FRAME_LEN     (LED_N * LED_BYTES)   /* 192 */
#define SPI_SPEED_HZ  8000000
#define SPI_DELAY_US  50
#define EFFECT_FPS    30

enum { MODE_OFF = 0, MODE_RAINBOW, MODE_BREATH, MODE_STATIC, MODE_COUNT };
static const char *MODE_NAMES[MODE_COUNT] = { "off", "rainbow", "breath", "static" };

typedef struct {
    int mode;
    unsigned char r, g, b;
    int bright;                 /* 0..100 */
} RgbConf;

static RgbConf g_conf;
static volatile sig_atomic_t g_stop;

static void on_signal(int sig) { (void)sig; g_stop = 1; }

static double mono_sec(void)
{
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}

static int spi_open(void)
{
    int fd = open(SPIDEV_PATH, O_RDWR);
    if (fd < 0) {
        fprintf(stderr, "z4os-rgb: open %s: %s\n", SPIDEV_PATH, strerror(errno));
        return -1;
    }
    unsigned char mode = SPI_MODE_0;
    unsigned char bits = 8;
    unsigned int speed = SPI_SPEED_HZ;
    if (ioctl(fd, SPI_IOC_WR_MODE, &mode) < 0 ||
        ioctl(fd, SPI_IOC_WR_BITS_PER_WORD, &bits) < 0 ||
        ioctl(fd, SPI_IOC_WR_MAX_SPEED_HZ, &speed) < 0) {
        fprintf(stderr, "z4os-rgb: spidev config: %s\n", strerror(errno));
        close(fd);
        return -1;
    }
    return fd;
}

static int spi_write(int fd, const unsigned char *frame, int len)
{
    struct spi_ioc_transfer tr;
    memset(&tr, 0, sizeof(tr));
    tr.tx_buf = (unsigned long)frame;
    tr.len = (unsigned int)len;
    tr.speed_hz = SPI_SPEED_HZ;
    tr.delay_usecs = SPI_DELAY_US;
    tr.bits_per_word = 8;
    if (ioctl(fd, SPI_IOC_MESSAGE(1), &tr) < 0) {
        fprintf(stderr, "z4os-rgb: SPI message: %s\n", strerror(errno));
        return -1;
    }
    return 0;
}

/* 每颗灯：GRB 顺序，每 bit 展开成 1 个 SPI 字节（1->0xFC, 0->0xC0） */
static void frame_set_led(unsigned char *frame, int i, unsigned char r,
                          unsigned char g, unsigned char b)
{
    unsigned char *p = frame + i * LED_BYTES;
    unsigned char c[3] = { g, r, b };
    int ch, bit;
    for (ch = 0; ch < 3; ch++) {
        for (bit = 7; bit >= 0; bit--)
            *p++ = ((c[ch] >> bit) & 1) ? 0xFC : 0xC0;
    }
}

static void frame_black(unsigned char *frame)
{
    int i;
    /* 注意：不能用 memset 0 —— 全 0 SPI 字节只是长低电平（reset），
     * WS2812 不会更新，保留上次颜色。必须用编码后的“0 位”(0xC0) 发全黑帧。 */
    for (i = 0; i < LED_N; i++) frame_set_led(frame, i, 0, 0, 0);
}

static void hsv_to_rgb(float h, float s, float v,
                       unsigned char *r, unsigned char *g, unsigned char *b)
{
    float hh, f, p, q, t, rr, gg, bb;
    int i;
    h = fmodf(h, 1.0f);
    if (h < 0) h += 1.0f;
    hh = h * 6.0f;
    i = (int)hh;
    f = hh - i;
    p = v * (1.0f - s);
    q = v * (1.0f - s * f);
    t = v * (1.0f - s * (1.0f - f));
    switch (i % 6) {
    case 0: rr = v; gg = t; bb = p; break;
    case 1: rr = q; gg = v; bb = p; break;
    case 2: rr = p; gg = v; bb = t; break;
    case 3: rr = p; gg = q; bb = v; break;
    case 4: rr = t; gg = p; bb = v; break;
    default: rr = v; gg = p; bb = q; break;
    }
    *r = (unsigned char)(rr * 255.0f + 0.5f);
    *g = (unsigned char)(gg * 255.0f + 0.5f);
    *b = (unsigned char)(bb * 255.0f + 0.5f);
}

static void clear_leds(void)
{
    int fd = spi_open();
    unsigned char zero[FRAME_LEN];
    if (fd < 0) return;
    frame_black(zero);
    spi_write(fd, zero, FRAME_LEN);
    close(fd);
}

static pid_t pid_read(void)
{
    FILE *f = fopen(PIDFILE, "r");
    long p = 0;
    if (!f) return -1;
    if (fscanf(f, "%ld", &p) != 1) p = 0;
    fclose(f);
    return (pid_t)p;
}

static int pid_alive(pid_t p)
{
    if (p <= 1) return 0;
    if (kill(p, 0) == 0) return 1;
    return errno == EPERM;
}

static void effect_stop(void)
{
    pid_t p = pid_read();
    int i;
    if (pid_alive(p)) {
        kill(p, SIGTERM);
        for (i = 0; i < 100 && pid_alive(p); i++)
            usleep(10000);
        if (pid_alive(p)) kill(p, SIGKILL);
    }
    unlink(PIDFILE);
}

/* 按 g_conf 渲染一帧（t = 灯效开始后的秒数） */
static void render_frame(unsigned char *frame, double t, const RgbConf *c)
{
    float br = (float)c->bright / 100.0f;
    int i;
    if (c->mode == MODE_RAINBOW) {
        float breath = 0.5f - 0.5f * cosf((float)(t * 2.0 * M_PI / 3.2));
        float v = (0.20f + 0.70f * breath) * br;
        for (i = 0; i < LED_N; i++) {
            float hue = (float)(t * 0.06) + (float)i / LED_N;
            unsigned char r, g, b;
            hsv_to_rgb(hue, 1.0f, v, &r, &g, &b);
            frame_set_led(frame, i, r, g, b);
        }
    } else if (c->mode == MODE_BREATH) {
        float breath = 0.5f - 0.5f * cosf((float)(t * 2.0 * M_PI / 3.2));
        float k = (0.15f + 0.85f * breath) * br;
        unsigned char r = (unsigned char)(c->r * k);
        unsigned char g = (unsigned char)(c->g * k);
        unsigned char b = (unsigned char)(c->b * k);
        for (i = 0; i < LED_N; i++) frame_set_led(frame, i, r, g, b);
    } else {                                    /* MODE_STATIC */
        unsigned char r = (unsigned char)(c->r * br);
        unsigned char g = (unsigned char)(c->g * br);
        unsigned char b = (unsigned char)(c->b * br);
        for (i = 0; i < LED_N; i++) frame_set_led(frame, i, r, g, b);
    }
}

static void effect_loop(int fd, const RgbConf *conf)
{
    unsigned char frame[FRAME_LEN];
    RgbConf c = *conf;
    double t0 = mono_sec();
    int i;
    for (;;) {
        double t;
        if (g_stop) break;
        t = mono_sec() - t0;
        render_frame(frame, t, &c);
        if (spi_write(fd, frame, FRAME_LEN) < 0) break;
        usleep(1000000 / EFFECT_FPS);
    }
    frame_black(frame);
    spi_write(fd, frame, FRAME_LEN);
    (void)i;
}

static int effect_start(void)
{
    pid_t p;
    int fd, dn;
    FILE *f;

    effect_stop();

    p = fork();
    if (p < 0) {
        fprintf(stderr, "z4os-rgb: fork: %s\n", strerror(errno));
        return -1;
    }
    if (p > 0) return 0;                     /* parent returns */

    setsid();
    dn = open("/dev/null", O_RDWR);
    if (dn >= 0) {
        dup2(dn, 0); dup2(dn, 1); dup2(dn, 2);
        if (dn > 2) close(dn);
    }
    signal(SIGTERM, on_signal);
    signal(SIGINT, on_signal);
    signal(SIGHUP, SIG_IGN);

    fd = spi_open();
    if (fd < 0) _exit(1);

    f = fopen(PIDFILE, "w");
    if (f) { fprintf(f, "%d\n", (int)getpid()); fclose(f); }

    effect_loop(fd, &g_conf);
    close(fd);
    unlink(PIDFILE);
    _exit(0);
}

/* ---- 配置 ---- */

static int hex_to_rgb(const char *s, unsigned char *r, unsigned char *g, unsigned char *b)
{
    unsigned int v;
    char *end;
    if (s[0] == '#') s++;
    if (strlen(s) != 6) return -1;
    v = (unsigned int)strtoul(s, &end, 16);
    if (*end) return -1;
    *r = (unsigned char)((v >> 16) & 0xFF);
    *g = (unsigned char)((v >> 8) & 0xFF);
    *b = (unsigned char)(v & 0xFF);
    return 0;
}

static int mode_lookup(const char *name)
{
    int i;
    for (i = 0; i < MODE_COUNT; i++)
        if (!strcmp(name, MODE_NAMES[i])) return i;
    return -1;
}

static void conf_default(RgbConf *c)
{
    c->mode = MODE_OFF;
    c->r = 0xFF; c->g = 0x5C; c->b = 0x7C;   /* 主题粉 #ff5c7c */
    c->bright = 100;
}

static void conf_load(void)
{
    FILE *f;
    conf_default(&g_conf);
    f = fopen(CONF_PATH, "r");
    if (f) {
        char line[160];
        while (fgets(line, sizeof(line), f)) {
            char *eq = strchr(line, '=');
            char *end;
            if (!eq) continue;
            *eq = 0;
            end = eq + 1 + strlen(eq + 1);
            while (end > eq + 1 && (end[-1] == '\n' || end[-1] == '\r' || end[-1] == ' '))
                *--end = 0;
            if (!strcmp(line, "mode")) {
                int m = mode_lookup(eq + 1);
                if (m >= 0) g_conf.mode = m;
            } else if (!strcmp(line, "color")) {
                unsigned char r, g, b;
                if (hex_to_rgb(eq + 1, &r, &g, &b) == 0) {
                    g_conf.r = r; g_conf.g = g; g_conf.b = b;
                }
            } else if (!strcmp(line, "bright")) {
                int v = atoi(eq + 1);
                if (v < 0) v = 0;
                if (v > 100) v = 100;
                g_conf.bright = v;
            }
        }
        fclose(f);
        return;
    }
    /* 兼容旧占位开关：/data/config/rgb_mode（0/1） */
    f = fopen(OLD_MODE_PATH, "r");
    if (f) {
        int v = 0;
        if (fscanf(f, "%d", &v) == 1 && v == 1) g_conf.mode = MODE_RAINBOW;
        fclose(f);
    }
}

static void conf_save(void)
{
    char tmp[256];
    FILE *f;
    snprintf(tmp, sizeof(tmp), "%s.tmp.%d", CONF_PATH, (int)getpid());
    f = fopen(tmp, "w");
    if (!f) {
        fprintf(stderr, "z4os-rgb: write %s: %s\n", tmp, strerror(errno));
        return;
    }
    fprintf(f, "mode=%s\ncolor=%02x%02x%02x\nbright=%d\n",
            MODE_NAMES[g_conf.mode], g_conf.r, g_conf.g, g_conf.b, g_conf.bright);
    fclose(f);
    rename(tmp, CONF_PATH);
}


/* ---- AIS 灯环（UART MCU）：有 ttyS1 + vcc-led 且无 spidev 的机型走这里 ---- */
static int mcu_backend(void)
{
    if (access(SPIDEV_PATH, F_OK) == 0) return 0;
    if (access(MCU_TTY, F_OK) == 0 && access(VCCLED_PATH, F_OK) == 0) return 1;
    return 0;
}

static void file_write_str(const char *path, const char *s)
{
    int fd = open(path, O_WRONLY);
    if (fd < 0) return;
    if (write(fd, s, strlen(s)) < 0) {}
    close(fd);
}

static int vccled_get(void)
{
    FILE *f = fopen(VCCLED_PATH, "r");
    int v = -1;
    if (!f) return -1;
    if (fscanf(f, "%d", &v) != 1) v = -1;
    fclose(f);
    return v;
}

/* 注意：每次写 "1" 都会 regulator_enable() 累加 enable_count（实测叠到 140+ 次才降回 0）；
 * 必须像 AisOS 的 mcu_led_ctrl.sh 一样先读状态，只在变化时才写。 */
static void vccled_set(int on)
{
    if (vccled_get() == on) return;
    file_write_str(VCCLED_PATH, on ? "1" : "0");
}

/* 自写 UART 下发（不依赖外部 mcu_led 二进制，2026-12-26）
 * AIS 灯环 MCU：/dev/ttyS1，B9600 8N1；每条命令 = 单字节重复 count 次、每次间隔 3ms。
 *   init:      0x22 (34) x6   （= AisOS mcu_led init 12 6 的字节）
 *   bri N:     51-N x6        （N=1..3 → 50/49/48；实测 MCU 只 3 档亮度）
 *   chgmode M: M x6           （1..7 常亮组合, 8 流动, 17..24 呼吸, 9 关）
 */
static int mcu_uart_send(unsigned char byte, int count)
{
    int fd, i, st = 0;
    struct termios options;

    fd = open(MCU_TTY, O_WRONLY | O_NOCTTY | O_NONBLOCK);
    if (fd < 0) return -1;
    if (tcgetattr(fd, &options) < 0) { close(fd); return -1; }
    cfsetospeed(&options, B9600);
    options.c_cflag &= ~PARENB;
    options.c_cflag &= ~CSTOPB;
    options.c_cflag &= ~CSIZE;
    options.c_cflag |= CS8;
    options.c_cflag |= CREAD;
    if (tcsetattr(fd, TCSANOW, &options) < 0) st = -1;

    for (i = 0; st == 0 && i < count; i++) {
        if (write(fd, &byte, 1) != 1) { st = -1; break; }
        usleep(3000);
    }
    close(fd);
    return st;
}

/* AisOS mcu_led_ctrl.sh 的 chgmode 编号: 1=G 2=B 3=R 4=G+B 5=R+G 6=B+R 7=R+B+G */
static int mcu_color_code(void)
{
    int m = 0;
    if (g_conf.g >= 64) m |= 1;
    if (g_conf.b >= 64) m |= 2;
    if (g_conf.r >= 64) m |= 4;
    switch (m) {
        case 1: return 1;
        case 2: return 2;
        case 4: return 3;
        case 3: return 4;
        case 5: return 5;
        case 6: return 6;
        case 7: return 7;
        default: return 0;
    }
}

static void mcu_clear(void)
{
    vccled_set(0);
    mcu_uart_send(9, 6);
}

static void mcu_apply(void)
{
    int code;
    if (g_conf.mode == MODE_OFF) { mcu_clear(); return; }
    vccled_set(1);
    mcu_uart_send(0x22, 6);
    /* 2026-12-26: AIS 的亮度是 mcu_led bri N (N=1..9) → 发 51-N = 50..42；
     * 实测 9 最亮、1 最暗（差别不大）。N>9 会落到模式区（bri 30→21=呼吸）禁止。
     * MCU brightness: map our 0..100 → bri 1..9 (9 brightest). */
    /* 实测 (2026-12-26): MCU 只有 3 档亮度 —— bri 1/2/3 有区别，4..9 同最亮。
     * 用户手动测: 5%→1 档, 10%→2 档, 20%→3 档(最亮), 再往上无变化。
     * 所以 0..100 分三段映射到 1..3: 0-33→1, 34-66→2, 67-100→3。 */
    {
        int n = 1 + (g_conf.bright * 3) / 100;
        if (n < 1) n = 1;
        if (n > 3) n = 3;
        mcu_uart_send((unsigned char)(51 - n), 6);
    }
    if (g_conf.mode == MODE_RAINBOW) {
        code = 8;                       /* LED_SCROLLING */
    } else if (g_conf.mode == MODE_BREATH) {
        code = mcu_color_code();
        code = code ? 16 + code : 24;    /* 17..23 单色呼吸；24 LED_BREATH */
    } else {
        code = mcu_color_code();
        code = code ? code : 3;          /* MODE_STATIC */
    }
    mcu_uart_send((unsigned char)code, 6);
}

static void apply_conf(void)
{
    effect_stop();
    if (mcu_backend()) { mcu_apply(); return; }
    if (g_conf.mode == MODE_OFF) {
        clear_leds();
        return;
    }
    effect_start();
}

/* ---- 杂项 ---- */

static int parse_bright(const char *s)
{
    char *end;
    long v = strtol(s, &end, 10);
    if (*end || end == s) return -1;
    if (v < 0) v = 0;
    if (v > 100) v = 100;
    return (int)v;
}

static void usage(void)
{
    fprintf(stderr,
            "usage: z4os-rgb set off|on|rainbow|breath [RRGGBB]|static RRGGBB\n"
            "       z4os-rgb bright 0-100 | status | list | boot | stop\n");
}

int main(int argc, char **argv)
{
    if (argc < 2) { usage(); return 2; }

    if (!strcmp(argv[1], "boot")) {
        conf_load();
        apply_conf();
        return 0;
    }
    if (!strcmp(argv[1], "stop")) {
        effect_stop();
        if (mcu_backend()) mcu_clear(); else clear_leds();
        return 0;
    }
    if (!strcmp(argv[1], "status")) {
        conf_load();
        printf("{\"mode\":\"%s\",\"bright\":%d,\"color\":\"%02x%02x%02x\",\"running\":%s}\n",
               MODE_NAMES[g_conf.mode], g_conf.bright, g_conf.r, g_conf.g, g_conf.b,
               (mcu_backend() ? (g_conf.mode != MODE_OFF) : pid_alive(pid_read())) ? "true" : "false");
        return 0;
    }
    if (!strcmp(argv[1], "list")) {
        int i;
        for (i = 0; i < MODE_COUNT; i++) puts(MODE_NAMES[i]);
        return 0;
    }
    if (!strcmp(argv[1], "bright")) {
        int v;
        if (argc < 3) { usage(); return 2; }
        v = parse_bright(argv[2]);
        if (v < 0) { usage(); return 2; }
        conf_load();
        g_conf.bright = v;
        conf_save();
        apply_conf();
        return 0;
    }
    if (!strcmp(argv[1], "set")) {
        if (argc < 3) { usage(); return 2; }
        conf_load();
        if (!strcmp(argv[2], "off")) {
            g_conf.mode = MODE_OFF;
        } else if (!strcmp(argv[2], "on") || !strcmp(argv[2], "rainbow")) {
            g_conf.mode = MODE_RAINBOW;
        } else if (!strcmp(argv[2], "breath")) {
            g_conf.mode = MODE_BREATH;
            if (argc >= 4) {
                unsigned char r, g, b;
                if (hex_to_rgb(argv[3], &r, &g, &b) < 0) { usage(); return 2; }
                g_conf.r = r; g_conf.g = g; g_conf.b = b;
            }
        } else if (!strcmp(argv[2], "static")) {
            unsigned char r, g, b;
            if (argc < 4 || hex_to_rgb(argv[3], &r, &g, &b) < 0) { usage(); return 2; }
            g_conf.mode = MODE_STATIC;
            g_conf.r = r; g_conf.g = g; g_conf.b = b;
        } else {
            usage(); return 2;
        }
        conf_save();
        apply_conf();
        return 0;
    }
    usage();
    return 2;
}