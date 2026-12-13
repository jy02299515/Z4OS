#include "z4os.h"
#include <assert.h>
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
    puts("fileops OK");
    return 0;
}
