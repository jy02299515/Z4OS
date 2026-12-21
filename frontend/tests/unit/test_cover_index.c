/* test_cover_index —— 封面索引：目录优先级/扩展名优先级/大小写/缓存/根目录 */
#include "cover_index.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

static int fails;
#define CHECK(c) do { if (!(c)) { fprintf(stderr, "FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static void touch(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (f) { fputs("x", f); fclose(f); }
}

int main(void)
{
    char root[] = "/tmp/z4os_cover_index_test_XXXXXX";
    if (!mkdtemp(root)) { perror("mkdtemp"); return 1; }
    char p[600];
    snprintf(p, sizeof p, "%s/media", root); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/images", root); mkdir(p, 0755);
    snprintf(p, sizeof p, "%s/covers", root); mkdir(p, 0755);

    /* foo: media/foo.jpg 胜过 images/foo.png 与根 foo.png（目录优先级优先） */
    snprintf(p, sizeof p, "%s/media/foo.jpg", root); touch(p);
    snprintf(p, sizeof p, "%s/images/foo.png", root); touch(p);
    snprintf(p, sizeof p, "%s/foo.png", root); touch(p);
    /* bar: 只在 images（大写扩展名）→ 应命中 */
    snprintf(p, sizeof p, "%s/images/bar.PNG", root); touch(p);
    /* baz: images 下 png 与 jpg 都有 → png 优先 */
    snprintf(p, sizeof p, "%s/images/baz.jpg", root); touch(p);
    snprintf(p, sizeof p, "%s/images/baz.png", root); touch(p);
    /* cov: 只在 covers → 命中 */
    snprintf(p, sizeof p, "%s/covers/cov.jpg", root); touch(p);
    /* rootonly: 只在根目录 → 命中 */
    snprintf(p, sizeof p, "%s/rootonly.png", root); touch(p);
    /* mixed: 大小写不敏感匹配 */
    snprintf(p, sizeof p, "%s/images/Mixed.PNG", root); touch(p);
    /* 非图片忽略 */
    snprintf(p, sizeof p, "%s/notimg.png.bak", root); touch(p);

    char out[600];
    cover_index_reset();

    CHECK(cover_index_lookup(root, "foo", out, sizeof out) && strstr(out, "/media/foo.jpg"));
    CHECK(cover_index_lookup(root, "bar", out, sizeof out) && strstr(out, "/images/bar.PNG"));
    CHECK(cover_index_lookup(root, "baz", out, sizeof out) && strstr(out, "/images/baz.png"));
    CHECK(cover_index_lookup(root, "cov", out, sizeof out) && strstr(out, "/covers/cov.jpg"));
    CHECK(cover_index_lookup(root, "rootonly", out, sizeof out) && strstr(out, "/rootonly.png"));
    CHECK(cover_index_lookup(root, "mixed", out, sizeof out) && strstr(out, "/Mixed.PNG"));
    CHECK(cover_index_lookup(root, "MIXED", out, sizeof out) && strstr(out, "/Mixed.PNG"));
    CHECK(!cover_index_lookup(root, "notimg", out, sizeof out));
    CHECK(!cover_index_lookup(root, "missing", out, sizeof out));
    CHECK(!cover_index_lookup(root, "", out, sizeof out));
    /* 越界输出缓冲：不写爆、返回 0 */
    char tiny[4];
    CHECK(!cover_index_lookup(root, "foo", tiny, sizeof tiny));

    cover_index_reset();
    /* 清缓存后重建仍正确 */
    CHECK(cover_index_lookup(root, "baz", out, sizeof out) && strstr(out, "/images/baz.png"));

    /* 清理 */
    const char *clean[] = { "media/foo.jpg", "images/foo.png", "foo.png", "images/bar.PNG",
                            "images/baz.jpg", "images/baz.png", "covers/cov.jpg",
                            "rootonly.png", "images/Mixed.PNG", "notimg.png.bak" };
    for (unsigned i = 0; i < sizeof clean / sizeof clean[0]; i++) {
        snprintf(p, sizeof p, "%s/%s", root, clean[i]); unlink(p);
    }
    snprintf(p, sizeof p, "%s/media", root); rmdir(p);
    snprintf(p, sizeof p, "%s/images", root); rmdir(p);
    snprintf(p, sizeof p, "%s/covers", root); rmdir(p);
    rmdir(root);

    if (fails) { fprintf(stderr, "test_cover_index: %d FAILED\n", fails); return 1; }
    printf("test_cover_index: OK\n");
    return 0;
}
