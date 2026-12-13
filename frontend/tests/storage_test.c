#include "z4os.h"
#include <utime.h>
static void mk(const char *p, int size, long mt)
{
    FILE *f = fopen(p, "wb");
    if (!f) return;
    for (int i = 0; i < size; i++) fputc('x', f);
    fclose(f);
    struct utimbuf u = { mt, mt };
    utime(p, &u);
}
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    (void)!system("rm -rf /tmp/sttest && mkdir -p /tmp/sttest");
    for (int i = 0; i < 10; i++) {
        char p[128];
        snprintf(p, sizeof(p), "/tmp/sttest/f%02d.bin", i);
        mk(p, 100, 1000000 + i);     /* 越早越小 */
    }
    storage_trim_dir("/tmp/sttest", 500, 200, 0, 0);
    int left = 0;
    DIR *d = opendir("/tmp/sttest");
    struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] != '.') left++;
    }
    if (d) closedir(d);
    printf("left=%d (expect 2)\n", left);
    (void)!system("rm -rf /tmp/sttest");
    return left == 2 ? 0 : 1;
}
