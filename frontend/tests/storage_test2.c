#include "z4os.h"
#include <utime.h>
static void mk(const char *p, long size, long mt)
{
    FILE *f = fopen(p, "wb");
    if (!f) return;
    if (fseek(f, size - 1, SEEK_SET) == 0) fputc(0, f);
    fclose(f);
    struct utimbuf u = { mt, mt };
    utime(p, &u);
}
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    (void)!system("rm -rf /tmp/st2 && mkdir -p /tmp/st2");
    mk("/tmp/st2/a.bin", 20L*1024*1024, 100);
    mk("/tmp/st2/b.bin", 10L*1024*1024, 200);
    mk("/tmp/st2/c.bin", 4L*1024*1024, 300);
    storage_trim_dir("/tmp/st2", 32ULL*1024*1024, 16ULL*1024*1024, 0, 0);
    long long left = 0;
    DIR *d = opendir("/tmp/st2");
    struct dirent *e;
    while (d && (e = readdir(d))) {
        if (e->d_name[0] == '.') continue;
        char p[128]; struct stat st;
        snprintf(p, sizeof(p), "/tmp/st2/%s", e->d_name);
        if (stat(p, &st) == 0) left += st.st_size;
    }
    if (d) closedir(d);
    printf("left bytes=%lld (expect ~14MB)\n", left/1024/1024);
    (void)!system("rm -rf /tmp/st2");
    return 0;
}
