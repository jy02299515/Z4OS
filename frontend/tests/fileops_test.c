#include "z4os.h"
#include <assert.h>
static unsigned long long g_done, g_total;
static int g_calls;
static void cb_prog(const char *name, unsigned long long done, unsigned long long total, void *ud)
{
    (void)name; (void)ud;
    g_done = done; g_total = total; g_calls++;
}


int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    (void)!system("rm -rf /tmp/fmtest && mkdir -p /tmp/fmtest/src/sub");
    FILE *f = fopen("/tmp/fmtest/src/a.txt", "w"); fprintf(f, "hello"); fclose(f);
    f = fopen("/tmp/fmtest/src/sub/b.bin", "wb"); for (int i = 0; i < 100000; i++) fputc(i & 0xff, f); fclose(f);

    assert(fops_copy("/tmp/fmtest/src", "/tmp/fmtest/dst") == 0);
    assert(fops_isdir("/tmp/fmtest/dst/sub") == 1);
    struct stat st; assert(stat("/tmp/fmtest/dst/sub/b.bin", &st) == 0 && st.st_size == 100000);
    assert(fops_rename("/tmp/fmtest/dst/a.txt", "/tmp/fmtest/dst/a2.txt") == 0);
    assert(fops_move("/tmp/fmtest/dst/a2.txt", "/tmp/fmtest/a3.txt") == 0);
    assert(fops_mkdir("/tmp/fmtest/newdir") == 0);
    assert(fops_delete("/tmp/fmtest/dst") == 0);
    assert(!fops_isdir("/tmp/fmtest/dst"));
    /* 进度回调：总大小/完成量应一致，且至少回调一次 */
    {
        g_done = 0; g_total = 0; g_calls = 0;
        int rc2 = fops_copy_p("/tmp/fmtest/src", "/tmp/fmtest/dst2", cb_prog, NULL);
        assert(rc2 == 0);
        assert(g_calls > 0 && g_total > 0 && g_done == g_total);
        assert(fops_delete("/tmp/fmtest/dst2") == 0);
        puts("progress OK");
    }
    puts("fileops OK");
    return 0;
}
