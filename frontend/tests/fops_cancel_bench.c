#include "z4os.h"
#include <pthread.h>
static int rc;
static void *worker(void *a)
{
    (void)a;
    rc = fops_copy_p("/media/roms/._z4c_src.bin", "/media/roms/._z4c_dst.bin", NULL, NULL);
    return NULL;
}
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    (void)!system("rm -f /media/roms/._z4c_src.bin /media/roms/._z4c_dst.bin");
    FILE *f = fopen("/media/roms/._z4c_src.bin", "wb");
    if (!f) { puts("src fail"); return 1; }
    if (fseek(f, 512L * 1024 * 1024 - 1, SEEK_SET) != 0) { }
    fputc(0, f); fclose(f);
    fops_cancel = 0;
    pthread_t th;
    if (pthread_create(&th, NULL, worker, NULL) != 0) { puts("thread fail"); return 1; }
    SDL_Delay(3000);
    fops_cancel = 1;
    pthread_join(th, NULL);
    printf("cancel rc=%d (expect -2)\n", rc);
    int exists = (access("/media/roms/._z4c_dst.bin", F_OK) == 0);
    fops_delete("/media/roms/._z4c_dst.bin");
    fops_delete("/media/roms/._z4c_src.bin");
    printf("dst exists after copy=%d (before cleanup)\n", exists);
    return (rc == -2) ? 0 : 1;
}
