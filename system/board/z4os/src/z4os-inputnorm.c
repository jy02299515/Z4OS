/*
 * z4os-inputnorm —— per-model evdev input normalization
 *
 * One canonical input contract for the frontend and game ports:
 *   z4os-gamepad : same button/axis codes as the NGP45H "retrogame_joypad"
 *                  (BTN 304-318, DPAD 544-547, ABS_X/Y/RX/RY)
 *   z4os-keys    : a keyboard device that only emits KEY_ESC(1) for "back"
 *
 * Why: the same logical button can have a different kernel driver/evdev
 * layout on another model. Pocket AIS (rk3562-joystick) differs from
 * NGP45H (rocknix-joypad) in exactly two places:
 *   - "back" button:  BTN_TRIGGER_HAPPY1(704)  instead of KEY_ESC(1)
 *   - L2/R2 triggers: ABS_Z(2)/ABS_RZ(5) analog instead of
 *                     BTN_TL2(312)/BTN_TR2(313) keys
 * Everything else (A/B/X/Y, shoulders, SELECT/START/HOME, L3/R3,
 * DPAD, sticks) already uses the same codes as NGP45H.
 *
 * The daemon:
 *   - reads /proc/device-tree/model and selects a profile
 *   - grabs the model's raw input device so nobody else sees its
 *     non-canonical codes
 *   - re-emits canonical events through uinput
 *
 * Adding another model later = add one row to profiles[] (model
 * substring + source device name + the codes that need translating).
 *
 * No dependencies besides libc + kernel headers. Compiled static.
 */
#define _GNU_SOURCE
#include <dirent.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/ioctl.h>
#include <sys/stat.h>
#include <sys/sysmacros.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <linux/input.h>
#include <linux/uinput.h>

#define PAD_NAME  "retrogame_joypad"
#define KEYS_NAME "z4os-keys"

/* ------------------------------------------------------------------ */
/* Per-model profile table                                             */
/* ------------------------------------------------------------------ */
struct model_profile {
	const char *model_substr; /* substring of /proc/device-tree/model */
	const char *src_name;     /* input device name (device/name) */
	int back_key;             /* code that means "back" (-> KEY_ESC), 0 = none */
	int has_trigger_abs;      /* 1: ABS_Z / ABS_RZ are L2/R2 analog */
};

static const struct model_profile profiles[] = {
	{ "Pocket AIS", "rk3562-joystick", BTN_TRIGGER_HAPPY1, 1 },
	/* XF55H (2026-12-23): same rk3562-joystick driver as AIS; axes report
	 * full -32767..32767 (scaled to canon +/-1800 below), L2/R2 are
	 * ABS_Z/ABS_RZ via l2_r2_abs, KEY_FN->BTN_TRIGGER_HAPPY1 is "back". */
	{ "Xifan XF55H", "rk3562-joystick", BTN_TRIGGER_HAPPY1, 1 },
};

/* Canonical NGP45H retrogame_joypad key set (17 codes, in ascending order).
 * Keep this EXACT: SDL derives its button index from the ascending BTN code
 * order, so adding BTN_C(306)/BTN_Z(309) would shift X/Y/etc indices. */
static const int pad_keys[] = {
	304, 305, 307, 308, 310, 311, 312, 313, 314, 315, 316, 317, 318,
	544, 545, 546, 547,
};
#define CANON_ABS_MIN (-1800)
#define CANON_ABS_MAX 1800
/* 2026-12-29: 虚拟 uinput 的 fuzz/flat 必须为 0。内核 input_handle_abs_event 的
 * defuzz 会把回中的小变化按 3/4、1/2 往旧值拉，|新-旧| 小于 fuzz 时最终丢事件：
 * 实测 AIS 虚拟 pad 回中后 ABS_Y 卡在 -43（fuzz=54）→ 游戏里一直飘。
 * 死区已在用户态做（CANON_ABS_DEADZONE 216），虚拟设备不需要内核 fuzz/flat。 */
#define CANON_ABS_FUZZ 0
#define CANON_ABS_FLAT 0

/* 2026-12-26 统一摇杆死区：与 NGP45H rocknix-joypad adc_deadzone=0xd8 / max 1800 (=12%) 对齐 */
#define CANON_ABS_DEADZONE 216

/* ------------------------------------------------------------------ */
/* small helpers                                                       */
/* ------------------------------------------------------------------ */
static volatile sig_atomic_t g_stop;

static int read_text_file(const char *path, char *buf, size_t bufsz);

/* Physical node hiding ------------------------------------------------
 * SDL 2.30.12 enumerates /dev/input/event* directly; clearing the udev
 * ID_INPUT_JOYSTICK property does NOT hide the grabbed source pad from
 * it (empirically verified 2026-12-22).  After EVIOCGRAB succeeds we
 * unlink the physical event/js nodes: our open fd keeps working, SDL
 * only sees the virtual retrogame_joypad.  Recreate via mknod from
 * /sys/class/input/<name>/dev on start and again on exit.
 */
static char g_event_node[64];
static char g_event_name[32];
static char g_js_node[64];
static char g_js_name[32];
static unsigned g_event_maj, g_event_min, g_js_maj, g_js_min;
static int g_event_hidden, g_js_hidden;

static int dev_numbers(const char *sysname, unsigned *maj, unsigned *min)
{
	char p[128], buf[64];

	snprintf(p, sizeof(p), "/sys/class/input/%s/dev", sysname);
	if (read_text_file(p, buf, sizeof(buf)) < 0)
		return -1;
	return sscanf(buf, "%u:%u", maj, min) == 2 ? 0 : -1;
}

static void make_node(const char *path, unsigned maj, unsigned min, mode_t mode)
{
	struct stat st;

	if (!path || !*path)
		return;
	if (stat(path, &st) == 0)
		return;
	if (mknod(path, S_IFCHR | mode, makedev(maj, min)) == 0) {
		chmod(path, mode);
		chown(path, 0, 0);
	}
}

static int find_js_by_name(const char *want, char *out, size_t outsz)
{
	DIR *d = opendir("/sys/class/input");
	struct dirent *de;

	if (!d)
		return -1;
	while ((de = readdir(d)) != NULL) {
		char p[256], name[128];
		FILE *f;
		size_t l;

		if (strncmp(de->d_name, "js", 2) != 0)
			continue;
		snprintf(p, sizeof(p), "/sys/class/input/%s/device/name",
			 de->d_name);
		f = fopen(p, "rb");
		if (!f)
			continue;
		if (!fgets(name, sizeof(name), f)) {
			fclose(f);
			continue;
		}
		fclose(f);
		l = strlen(name);
		while (l && (name[l - 1] == '\n' || name[l - 1] == '\r'))
			name[--l] = 0;
		if (strstr(name, want)) {
			snprintf(out, outsz, "/dev/input/%s", de->d_name);
			closedir(d);
			return 0;
		}
	}
	closedir(d);
	return -1;
}


static void on_signal(int sig)
{
	(void)sig;
	g_stop = 1;
}

static int read_text_file(const char *path, char *buf, size_t bufsz)
{
	FILE *f = fopen(path, "rb");
	size_t n;

	if (!f)
		return -1;
	n = fread(buf, 1, bufsz - 1, f);
	fclose(f);
	buf[n] = 0;
	return 0;
}

/* Find /dev/input/eventN whose device/name contains `want`.
 * Returns 0 and fills out on success, -1 if none. */
static int find_event_by_name(const char *want, char *out, size_t outsz)
{
	DIR *d = opendir("/sys/class/input");
	struct dirent *de;

	if (!d)
		return -1;
	while ((de = readdir(d)) != NULL) {
		char p[256], name[128];
		FILE *f;
		size_t l;

		if (strncmp(de->d_name, "event", 5) != 0)
			continue;
		snprintf(p, sizeof(p), "/sys/class/input/%s/device/name",
			 de->d_name);
		f = fopen(p, "rb");
		if (!f)
			continue;
		if (!fgets(name, sizeof(name), f)) {
			fclose(f);
			continue;
		}
		fclose(f);
		l = strlen(name);
		while (l && (name[l - 1] == '\n' || name[l - 1] == '\r'))
			name[--l] = 0;
		if (strstr(name, want)) {
			snprintf(out, outsz, "/dev/input/%s", de->d_name);
			closedir(d);
			return 0;
		}
	}
	closedir(d);
	return -1;
}

static int emit_ev(int fd, unsigned int type, unsigned int code, int value)
{
	struct input_event ev;

	memset(&ev, 0, sizeof(ev));
	ev.type = type;
	ev.code = code;
	ev.value = value;
	return write(fd, &ev, sizeof(ev)) == (ssize_t)sizeof(ev) ? 0 : -1;
}

/* integer sqrt (avoid -lm; v <= 1800^2*2) */
static int canon_isqrt(long v)
{
	long x, y;
	if (v <= 0) return 0;
	x = v; y = (x + 1) / 2;
	while (y < x) { x = y; y = (x + v / x) / 2; }
	return (int)x;
}

/* ------------------------------------------------------------------ */
/* uinput device creation                                              */
/* ------------------------------------------------------------------ */
static int set_abs(int fd, int code, int minimum, int maximum, int fuzz,
		   int flat)
{
	struct uinput_abs_setup as;

	memset(&as, 0, sizeof(as));
	as.code = code;
	as.absinfo.minimum = minimum;
	as.absinfo.maximum = maximum;
	as.absinfo.fuzz = fuzz;
	as.absinfo.flat = flat;
	as.absinfo.value = 0;
	if (ioctl(fd, UI_SET_ABSBIT, code) < 0)
		return -1;
	if (ioctl(fd, UI_ABS_SETUP, &as) < 0)
		return -1;
	return 0;
}

static int create_uinput(const char *name, int with_pad)
{
	int fd, i;
	struct uinput_setup us;

	fd = open("/dev/uinput", O_WRONLY | O_NONBLOCK);
	if (fd < 0) {
		fprintf(stderr, "z4os-inputnorm: open /dev/uinput: %s\n",
			strerror(errno));
		return -1;
	}

	ioctl(fd, UI_SET_EVBIT, EV_KEY);
	if (with_pad) {
		ioctl(fd, UI_SET_EVBIT, EV_ABS);
		for (i = 0; i < sizeof(pad_keys) / sizeof(pad_keys[0]); i++)
			ioctl(fd, UI_SET_KEYBIT, pad_keys[i]);
		set_abs(fd, ABS_X, CANON_ABS_MIN, CANON_ABS_MAX,
			CANON_ABS_FUZZ, CANON_ABS_FLAT);
		set_abs(fd, ABS_Y, CANON_ABS_MIN, CANON_ABS_MAX,
			CANON_ABS_FUZZ, CANON_ABS_FLAT);
		set_abs(fd, ABS_RX, CANON_ABS_MIN, CANON_ABS_MAX,
			CANON_ABS_FUZZ, CANON_ABS_FLAT);
		set_abs(fd, ABS_RY, CANON_ABS_MIN, CANON_ABS_MAX,
			CANON_ABS_FUZZ, CANON_ABS_FLAT);
	} else {
		ioctl(fd, UI_SET_KEYBIT, KEY_ESC);
	}

	memset(&us, 0, sizeof(us));
	snprintf(us.name, sizeof(us.name), "%s", name);
	if (with_pad) {
		/* Same identity as NGP45H retrogame_joypad (from its DT:
		 * joypad-vendor/product/revision) so SDL GUID matches too. */
		us.id.bustype = BUS_USB; /* 0x03 */
		us.id.vendor = 0x484b;
		us.id.product = 0x1101;
		us.id.version = 0x0100;
	} else {
		us.id.bustype = BUS_USB;
		us.id.vendor = 0x1209;
		us.id.product = 0x0002;
		us.id.version = 1;
	}
	if (ioctl(fd, UI_DEV_SETUP, &us) < 0 ||
	    ioctl(fd, UI_DEV_CREATE) < 0) {
		fprintf(stderr, "z4os-inputnorm: uinput create '%s': %s\n",
			name, strerror(errno));
		close(fd);
		return -1;
	}
	return fd;
}

/* ------------------------------------------------------------------ */
/* systemd readiness (Type=notify)                                     */
/* ------------------------------------------------------------------ */
static void notify_ready(void)
{
	const char *sock = getenv("NOTIFY_SOCKET");
	struct sockaddr_un sa;
	int fd;

	if (!sock || !*sock)
		return;
	fd = socket(AF_UNIX, SOCK_DGRAM | SOCK_CLOEXEC, 0);
	if (fd < 0)
		return;
	memset(&sa, 0, sizeof(sa));
	sa.sun_family = AF_UNIX;
	if (sock[0] == '@') {
		/* abstract socket: leading NUL, rest of the name */
		strncpy(sa.sun_path + 1, sock + 1, sizeof(sa.sun_path) - 2);
	} else {
		strncpy(sa.sun_path, sock, sizeof(sa.sun_path) - 1);
	}
	if (sendto(fd, "READY=1\n", 8, 0, (struct sockaddr *)&sa,
		   sizeof(sa)) < 0)
		fprintf(stderr, "z4os-inputnorm: notify failed: %s\n",
			strerror(errno));
	close(fd);
}

/* ------------------------------------------------------------------ */
/* main                                                                */
/* ------------------------------------------------------------------ */
int main(void)
{
	char model[256] = {0};
	const struct model_profile *prof = NULL;
	char srcpath[128];
	int src = -1, pad = -1, keys = -1;
	unsigned int i;
	struct input_absinfo zi, ri;
	int zmin = 0, zmax = 32767, rmin = 0, rmax = 32767;
	int z_on, z_off, r_on, r_off;
	int tl2 = 0, tr2 = 0;
	struct sigaction sa;

	/* 1. which model are we on? profile table decides whether to run */
	read_text_file("/proc/device-tree/model", model, sizeof(model));
	for (i = 0; i < sizeof(profiles) / sizeof(profiles[0]); i++) {
		if (strstr(model, profiles[i].model_substr)) {
			prof = &profiles[i];
			break;
		}
	}
	if (!prof) {
		fprintf(stderr, "z4os-inputnorm: model '%s' - no profile, idle\n",
			model);
		notify_ready();
		for (;;)
			pause();
	}
	fprintf(stderr, "z4os-inputnorm: model '%s' src '%s' profile active\n",
		model, prof->src_name);

	/* 2. wait for the source input device (up to ~30 s at boot) */
	for (i = 0; i < 150; i++) {
		if (find_event_by_name(prof->src_name, srcpath,
				       sizeof(srcpath)) == 0)
			break;
		usleep(200 * 1000);
	}
	if (i == 150) {
		fprintf(stderr, "z4os-inputnorm: source '%s' not found\n",
			prof->src_name);
		return 1;
	}
	/* source node may have been unlinked by a previous run: recreate it
	 * from the sysfs dev number before opening. */
	snprintf(g_event_node, sizeof(g_event_node), "%s", srcpath);
	{
		const char *b = strrchr(srcpath, '/');
		snprintf(g_event_name, sizeof(g_event_name), "%s", b ? b + 1 : srcpath);
	}
	if (dev_numbers(g_event_name, &g_event_maj, &g_event_min) == 0)
		make_node(g_event_node, g_event_maj, g_event_min, 0600);
	if (find_js_by_name(prof->src_name, g_js_node, sizeof(g_js_node)) == 0) {
		const char *b = strrchr(g_js_node, '/');
		snprintf(g_js_name, sizeof(g_js_name), "%s", b ? b + 1 : g_js_node);
		if (dev_numbers(g_js_name, &g_js_maj, &g_js_min) == 0)
			make_node(g_js_node, g_js_maj, g_js_min, 0660);
		else
			g_js_node[0] = 0;
	}
	src = open(srcpath, O_RDONLY);
	if (src < 0) {
		fprintf(stderr, "z4os-inputnorm: open %s: %s\n", srcpath,
			strerror(errno));
		return 1;
	}

	if (prof->has_trigger_abs) {
		if (ioctl(src, EVIOCGABS(ABS_Z), &zi) == 0) {
			zmin = zi.minimum;
			zmax = zi.maximum;
		}
		if (ioctl(src, EVIOCGABS(ABS_RZ), &ri) == 0) {
			rmin = ri.minimum;
			rmax = ri.maximum;
		}
	}
	/* hysteresis: press > 60%, release < 40% */
	z_on = zmin + (zmax - zmin) * 6 / 10;
	z_off = zmin + (zmax - zmin) * 4 / 10;
	r_on = rmin + (rmax - rmin) * 6 / 10;
	r_off = rmin + (rmax - rmin) * 4 / 10;

	/* 3. virtual devices */
	pad = create_uinput(PAD_NAME, 1);
	keys = create_uinput(KEYS_NAME, 0);
	if (pad < 0 || keys < 0) {
		if (pad >= 0)
			close(pad);
		if (keys >= 0)
			close(keys);
		close(src);
		return 1;
	}

	/* everything from here gets the canonical codes via uinput */
	if (ioctl(src, EVIOCGRAB, 1) < 0) {
		fprintf(stderr, "z4os-inputnorm: EVIOCGRAB: %s\n",
			strerror(errno));
	} else {
		/* hide the grabbed physical nodes from SDL/native evdev users */
		if (g_event_node[0] && unlink(g_event_node) == 0)
			g_event_hidden = 1;
		if (g_js_node[0] && unlink(g_js_node) == 0)
			g_js_hidden = 1;
		fprintf(stderr,
			"z4os-inputnorm: hidden physical nodes: %s%s%s\n",
			g_event_hidden ? g_event_name : "(event not hidden)",
			g_js_hidden ? " + " : "",
			g_js_hidden ? g_js_name : "");
	}
	fprintf(stderr,
		"z4os-inputnorm: ready src=%s pad=%s keys=%s (back=%d)\n",
		srcpath, PAD_NAME, KEYS_NAME, prof->back_key);
	notify_ready();

	memset(&sa, 0, sizeof(sa));
	sa.sa_handler = on_signal;
	sigaction(SIGTERM, &sa, NULL);
	sigaction(SIGINT, &sa, NULL);

	/* 2026-12-26: 统一摇杆死区状态 — canonical X,Y,RX,RY（未加死区输入值 / 上次发出值） */
	int a_in[4] = { 0, 0, 0, 0 };
	int a_out[4] = { 0, 0, 0, 0 };

	for (;;) {
		struct input_event ev;
		ssize_t n = read(src, &ev, sizeof(ev));

		if (n != (ssize_t)sizeof(ev)) {
			if (n < 0 && errno == EINTR) {
				if (g_stop)
					break;
				continue;
			}
			fprintf(stderr,
				"z4os-inputnorm: source read ended (%zd errno=%d)\n",
				n, errno);
			break;
		}
		if (g_stop)
			break;

		switch (ev.type) {
		case EV_KEY:
			if (prof->back_key && ev.code == (unsigned)prof->back_key) {
				/* canonical "back" = KEY_ESC(1), as on NGP45H */
				emit_ev(keys, EV_KEY, KEY_ESC,
					ev.value ? 1 : 0);
				break;
			}
			if (ev.code >= 304 && ev.code <= 318)
				emit_ev(pad, EV_KEY, ev.code, ev.value);
			else if (ev.code >= 544 && ev.code <= 547)
				emit_ev(pad, EV_KEY, ev.code, ev.value);
			break;

		case EV_ABS:
			if (ev.code == ABS_X || ev.code == ABS_Y ||
			    ev.code == ABS_RX || ev.code == ABS_RY) {
				/* source range is -32767..32767; canonical
				 * (NGP45H) range is -1800..1800 */
				/* 2026-12-26: 径向死区 216 (~12%) + scaled radial，和 NGP45H
				 * rocknix-joypad 的一致；X/Y、RX/RY 成对算、成对发。 */
				int slot = (ev.code == ABS_X) ? 0 :
					   (ev.code == ABS_Y) ? 1 :
					   (ev.code == ABS_RX) ? 2 : 3;
				int base = slot & 2;      /* 0: X/Y, 2: RX/RY */
				int x, y, mag, ox, oy;
				long vv;
				a_in[slot] = (int)((long)ev.value * CANON_ABS_MAX / 32767);
				x = a_in[base]; y = a_in[base + 1];
				vv = (long)x * x + (long)y * y;
				mag = canon_isqrt(vv);
				if (mag <= CANON_ABS_DEADZONE) {
					ox = 0; oy = 0;
				} else {
					ox = (int)((((long)CANON_ABS_MAX * x / mag) *
					      (mag - CANON_ABS_DEADZONE)) /
					     (CANON_ABS_MAX - CANON_ABS_DEADZONE));
					oy = (int)((((long)CANON_ABS_MAX * y / mag) *
					      (mag - CANON_ABS_DEADZONE)) /
					     (CANON_ABS_MAX - CANON_ABS_DEADZONE));
				}
				/* 和 driver 一样最后 clamp 到 [-1800,1800]（缩放后可能略超） */
				if (ox > CANON_ABS_MAX) ox = CANON_ABS_MAX;
				else if (ox < CANON_ABS_MIN) ox = CANON_ABS_MIN;
				if (oy > CANON_ABS_MAX) oy = CANON_ABS_MAX;
				else if (oy < CANON_ABS_MIN) oy = CANON_ABS_MIN;
				if (ox != a_out[base]) {
					a_out[base] = ox;
					emit_ev(pad, EV_ABS, base == 0 ? ABS_X : ABS_RX, ox);
				}
				if (oy != a_out[base + 1]) {
					a_out[base + 1] = oy;
					emit_ev(pad, EV_ABS, base == 0 ? ABS_Y : ABS_RY, oy);
				}
			} else if (prof->has_trigger_abs &&
				   ev.code == ABS_Z) {
				int on = tl2;
				if (ev.value >= z_on)
					on = 1;
				else if (ev.value <= z_off)
					on = 0;
				if (on != tl2) {
					tl2 = on;
					emit_ev(pad, EV_KEY, BTN_TL2, tl2);
				}
			} else if (prof->has_trigger_abs &&
				   ev.code == ABS_RZ) {
				int on = tr2;
				if (ev.value >= r_on)
					on = 1;
				else if (ev.value <= r_off)
					on = 0;
				if (on != tr2) {
					tr2 = on;
					emit_ev(pad, EV_KEY, BTN_TR2, tr2);
				}
			}
			break;

		case EV_SYN:
			emit_ev(pad, EV_SYN, SYN_REPORT, 0);
			emit_ev(keys, EV_SYN, SYN_REPORT, 0);
			break;

		default:
			break;
		}
	}

	ioctl(src, EVIOCGRAB, 0);
	/* give the physical nodes back (systemd restart / normal stop) */
	if (g_event_hidden)
		make_node(g_event_node, g_event_maj, g_event_min, 0600);
	if (g_js_hidden)
		make_node(g_js_node, g_js_maj, g_js_min, 0660);
	ioctl(pad, UI_DEV_DESTROY);
	ioctl(keys, UI_DEV_DESTROY);
	close(pad);
	close(keys);
	close(src);
	return 0;
}
