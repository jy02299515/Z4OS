/*
 * z4os-dtbselect — Z4OS 机型（DTB）选择器
 *
 * 读 /boot/extlinux/extlinux.conf，列出各 LABEL 的 MENU LABEL，
 * 选一个后改写该文件的 DEFAULT 行。重启后 U-Boot sysboot 会按 DEFAULT
 * 选到对应 label 的 FDT。
 *
 * 用法：
 *   z4os-dtbselect                 # 交互菜单，默认路径 /boot/extlinux/extlinux.conf
 *   z4os-dtbselect <path>          # 交互菜单，指定 config
 *   z4os-dtbselect --set <label> [path]   # 非交互（脚本/SSH 用）
 *   z4os-dtbselect --list [path]         # 只列出
 *
 * 静态编译、只依赖 libc。
 */
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_ITEMS 32

struct item {
	char label[128];
	char menu[200];
};

static char *read_all(const char *path, size_t *outsz)
{
	FILE *f = fopen(path, "rb");
	char *buf;
	long n;

	if (!f) {
		fprintf(stderr, "无法打开 %s: %s\n", path, strerror(errno));
		return NULL;
	}
	fseek(f, 0, SEEK_END);
	n = ftell(f);
	fseek(f, 0, SEEK_SET);
	if (n < 0) {
		fclose(f);
		return NULL;
	}
	buf = malloc((size_t)n + 1);
	if (!buf) {
		fclose(f);
		return NULL;
	}
	if (fread(buf, 1, (size_t)n, f) != (size_t)n) {
		fprintf(stderr, "读取 %s 失败\n", path);
		free(buf);
		fclose(f);
		return NULL;
	}
	buf[n] = 0;
	fclose(f);
	if (outsz)
		*outsz = (size_t)n;
	return buf;
}

static char *trim(char *s)
{
	char *e;

	while (*s && isspace((unsigned char)*s))
		s++;
	e = s + strlen(s);
	while (e > s && isspace((unsigned char)e[-1]))
		*--e = 0;
	return s;
}

static int parse_items(const char *text, struct item *items, char *cur,
		       size_t cursz)
{
	char *copy = strdup(text);
	char *line, *save = NULL;
	int n = 0;
	int have = 0;

	cur[0] = 0;
	if (!copy)
		return 0;
	for (line = strtok_r(copy, "\n", &save); line;
	     line = strtok_r(NULL, "\n", &save)) {
		char *t = trim(line);

		if (strncmp(t, "DEFAULT", 7) == 0 && isspace((unsigned char)t[7])) {
			char *v = trim(t + 7);
			snprintf(cur, cursz, "%s", v);
			continue;
		}
		if (strncmp(t, "LABEL", 5) == 0 && isspace((unsigned char)t[5])) {
			if (n < MAX_ITEMS) {
				memset(&items[n], 0, sizeof(items[n]));
				snprintf(items[n].label, sizeof(items[n].label),
					 "%s", trim(t + 5));
				have = 1;
				n++;
			}
			continue;
		}
		if (have && strncmp(t, "MENU LABEL", 10) == 0 &&
		    isspace((unsigned char)t[10])) {
			snprintf(items[n - 1].menu, sizeof(items[n - 1].menu),
				 "%s", trim(t + 10));
		} else if (have && strncmp(t, "MENU", 4) == 0) {
			/* 其他 MENU 指令（MENU TITLE 等）忽略 */
		}
	}
	free(copy);
	return n;
}

/* 把第一条 DEFAULT 行改成 "DEFAULT <label>"（保留换行符风格） */
static char *apply_default(const char *text, const char *label)
{
	const char *p = text;
	const char *ls = NULL, *le = NULL;
	size_t n, need;
	char *out;

	while (*p) {
		const char *eol = strchr(p, '\n');
		const char *q = p;
		const char *line_end = eol ? eol : p + strlen(p);

		while (q < line_end && (*q == ' ' || *q == '\t'))
			q++;
		if ((size_t)(line_end - q) >= 7 &&
		    strncmp(q, "DEFAULT", 7) == 0 &&
		    (q + 7 == line_end || isspace((unsigned char)q[7]))) {
			ls = p;
			le = eol ? eol : line_end;
			break;
		}
		if (!eol)
			break;
		p = eol + 1;
	}
	if (!ls) {
		/* 没有 DEFAULT 行 → 追加在末尾 */
		size_t tl = strlen(text);
		int addnl = (tl && text[tl - 1] != '\n');
		need = tl + (size_t)addnl + 9 + strlen(label) + 1 + 1;
		out = malloc(need);
		if (!out)
			return NULL;
		snprintf(out, need, "%s%sDEFAULT %s\n", text,
			 addnl ? "\n" : "", label);
		return out;
	}
	n = (size_t)(le - ls);
	need = strlen(text) - n + 8 + strlen(label) + 2 + 1;
	out = malloc(need);
	if (!out)
		return NULL;
	{
		size_t pre = (size_t)(ls - text);
		memcpy(out, text, pre);
		if (le > ls && le[-1] == '\r')
			sprintf(out + pre, "DEFAULT %s\r\n", label);
		else
			sprintf(out + pre, "DEFAULT %s\n", label);
		strcpy(out + strlen(out), le + (le < text + strlen(text) && *le == '\n' ? 1 : 0));
	}
	return out;
}

static int write_file(const char *path, const char *text)
{
	FILE *f = fopen(path, "wb");

	if (!f) {
		fprintf(stderr, "写 %s 失败: %s\n", path, strerror(errno));
		return -1;
	}
	if (fwrite(text, 1, strlen(text), f) != strlen(text) || fclose(f) != 0) {
		fprintf(stderr, "写 %s 失败\n", path);
		return -1;
	}
	return 0;
}

int main(int argc, char **argv)
{
	const char *path = "/boot/extlinux/extlinux.conf";
	const char *setlabel = NULL;
	int listonly = 0;
	int i;
	FILE *f;
	char *text, *cur = NULL;
	struct item items[MAX_ITEMS];
	int n;

	for (i = 1; i < argc; i++) {
		if (!strcmp(argv[i], "--set") && i + 1 < argc) {
			setlabel = argv[++i];
		} else if (!strcmp(argv[i], "--list")) {
			listonly = 1;
		} else if (argv[i][0] != '-') {
			path = argv[i];
		}
	}

	text = read_all(path, NULL);
	if (!text)
		return 1;
	{
		char curbuf[128];
		n = parse_items(text, items, curbuf, sizeof(curbuf));
		cur = strdup(curbuf);
	}
	if (n <= 0) {
		fprintf(stderr, "%s 里没找到 LABEL\n", path);
		return 1;
	}

	if (listonly) {
		for (i = 0; i < n; i++)
			printf("%2d) %s%s   [%s]\n", i + 1,
			       items[i].menu[0] ? items[i].menu : items[i].label,
			       (cur && !strcmp(cur, items[i].label)) ? "  *" : "",
			       items[i].label);
		return 0;
	}

	if (setlabel) {
		for (i = 0; i < n; i++)
			if (!strcmp(items[i].label, setlabel))
				break;
		if (i == n) {
			fprintf(stderr, "没有这个 LABEL: %s\n", setlabel);
			return 1;
		}
		goto do_apply;
	}

	for (;;) {
		char ans[64];
		int k;

		printf("\nZ4OS 启动机型选择  (%s)\n", path);
		printf("当前 DEFAULT: %s\n\n", cur ? cur : "(无)");
		for (i = 0; i < n; i++)
			printf("  %d) %s%s  [%s]\n", i + 1,
			       items[i].menu[0] ? items[i].menu : items[i].label,
			       (cur && !strcmp(cur, items[i].label)) ? "  ← 当前" : "",
			       items[i].label);
		printf("  0) 退出\n\n请输入编号: ");
		fflush(stdout);
		if (!fgets(ans, sizeof(ans), f = stdin))
			return 0;
		k = atoi(ans);
		if (k == 0)
			return 0;
		if (k < 1 || k > n) {
			printf("无效编号，重新输入。\n");
			continue;
		}
		setlabel = items[k - 1].label;
		if (cur && !strcmp(cur, setlabel)) {
			printf("\n已经是 %s，不用改。\n", setlabel);
			continue;
		}
		break;
	}

do_apply:;
	{
		char *nt = apply_default(text, setlabel);
		if (!nt) {
			fprintf(stderr, "内存不足\n");
			return 1;
		}
		if (write_file(path, nt) != 0)
			return 1;
		printf("已设置 DEFAULT = %s\n重启后生效。\n", setlabel);
		free(nt);
	}
	return 0;
}