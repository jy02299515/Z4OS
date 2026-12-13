#include "z4os.h"
#include <time.h>
static Uint32 last_t;
static unsigned long long max_gap;
static int calls;
static void cb(const char *n, unsigned long long d, unsigned long long t, void *u)
{
    (void)n; (void)d; (void)t; (void)u;
    Uint32 now = SDL_GetTicks();
    if (last_t && now - last_t > max_gap) max_gap = now - last_t;
    last_t = now; calls++;
}
int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    const char *src = "/media/roms/._z4src.bin";
    const char *dst = "/media/roms/._z4dst.bin";
    (void)!system("rm -f /media/roms/._z4src.bin /media/roms/._z4dst.bin");
    FILE *f = fopen(src, "wb");
    if (!f) { puts("open src fail"); return 1; }
    if (fseek(f, 256L * 1024 * 1024 - 1, SEEK_SET) != 0) { }
    fputc(0, f); fclose(f);
    Uint32 t0 = SDL_GetTicks();
    last_t = t0; max_gap = 0; calls = 0;
    int rc = fops_copy_p(src, dst, cb, NULL);
    Uint32 ms = SDL_GetTicks() - t0;
    printf("rc=%d total=%u ms  max_gap=%llu ms  calls=%d\n", rc, ms, max_gap, calls);
    (void)!system("rm -f /media/roms/._z4src.bin /media/roms/._z4dst.bin");
    return rc;
}
