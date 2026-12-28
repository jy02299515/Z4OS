/* test_game_sort.c —— 游戏列表“机种内按首字母”排序单测（纯逻辑） */
#include "game_sort.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

static int qcmp(const void *a, const void *b)
{
    const char *const *pa = (const char *const *)a;
    const char *const *pb = (const char *const *)b;
    return game_name_cmp(*pa, *pb);
}

static void test_keys(void)
{
    char k[256];
    game_name_key("超级马里奥兄弟", k, sizeof k); CHECK(!strcmp(k, "cjmlaxd"));
    game_name_key("超级魂斗罗", k, sizeof k); CHECK(!strcmp(k, "cjhdl"));
    game_name_key("爱的小屋", k, sizeof k); CHECK(!strcmp(k, "adxw"));
    game_name_key("阿拉丁", k, sizeof k); CHECK(!strcmp(k, "ald"));
    game_name_key("兵蜂", k, sizeof k); CHECK(!strcmp(k, "bf"));
    game_name_key("冰山登山者", k, sizeof k); CHECK(!strcmp(k, "bsdsz"));
    game_name_key("赤色要塞", k, sizeof k); CHECK(!strcmp(k, "csys"));
    game_name_key("打空气", k, sizeof k); CHECK(!strcmp(k, "dkq"));
    game_name_key("三国志 中原之霸者", k, sizeof k); CHECK(!strcmp(k, "sgzzyzbz"));
    game_name_key("1941反击战", k, sizeof k); CHECK(!strcmp(k, "1941fjz"));
    game_name_key("the_question", k, sizeof k); CHECK(!strcmp(k, "thequestion"));
    game_name_key("GTA2", k, sizeof k); CHECK(!strcmp(k, "gta2"));
    game_name_key("《塞尔达》", k, sizeof k); CHECK(!strcmp(k, "sed"));
    game_name_key("_the_question", k, sizeof k); CHECK(!strcmp(k, "thequestion"));
    game_name_key("★1941", k, sizeof k); CHECK(!strcmp(k, "1941"));
    game_name_key("", k, sizeof k); CHECK(!strcmp(k, "~"));
    game_name_key("あいう", k, sizeof k); CHECK(!strcmp(k, "~"));
}

static void test_cmp(void)
{
    /* 英文忽略大小写、数字在字母前 */
    CHECK(game_name_cmp("apple", "Banana") < 0);
    CHECK(game_name_cmp("Banana", "Cherry") < 0);
    CHECK(game_name_cmp("1941", "25pacman") < 0);
    CHECK(game_name_cmp("25pacman", "apple") < 0);
    CHECK(game_name_cmp("alpha", "ALPHA") != 0);       /* 同键不同大小写：确定性兜底 */
    /* 中文按拼音首字母，而不是 Unicode 码位 */
    CHECK(game_name_cmp("爱的小屋", "阿拉丁") < 0);     /* adxw < ald */
    CHECK(game_name_cmp("兵蜂", "冰山登山者") < 0);     /* bf < bs */
    CHECK(game_name_cmp("超级魂斗罗", "超级马里奥兄弟") < 0); /* cjhdl < cjmlaxd */
    CHECK(game_name_cmp("赤色要塞", "超级魂斗罗") > 0); /* csys > cjhdl */
    CHECK(game_name_cmp("打空气", "赤色要塞") > 0);
    CHECK(game_name_cmp("三国志 中原之霸者", "打空气") > 0); /* s > d（旧码位序会排在前面） */
    CHECK(game_name_cmp("《塞尔达》", "超级马里奥兄弟") > 0);
    CHECK(game_name_cmp("★1941", "apple") < 0);
    CHECK(game_name_cmp("the_question", "RenarisSaga") > 0);
    CHECK(game_name_cmp("あいう", "zelda") > 0);
    CHECK(game_name_cmp(NULL, "") == 0);
}

static void test_sort(void)
{
    const char *in[] = {
        "三国志 中原之霸者", "爱的小屋", "阿拉丁", "兵蜂", "冰山登山者",
        "超级魂斗罗", "超级马里奥兄弟", "赤色要塞", "打空气", "1941反击战",
        "apple", "Banana", "the_question", "RenarisSaga", "Katagiri1",
        "EclipseKnight", "GTA2"
    };
    const char *want[] = {
        "1941反击战", "爱的小屋", "阿拉丁", "apple",
        "Banana", "兵蜂", "冰山登山者",
        "超级魂斗罗", "超级马里奥兄弟", "赤色要塞", "打空气",
        "EclipseKnight", "GTA2", "Katagiri1", "RenarisSaga",
        "三国志 中原之霸者", "the_question"
    };
    size_t n = sizeof in / sizeof in[0];
    qsort(in, n, sizeof in[0], qcmp);
    for (size_t i = 0; i < n; i++) {
        if (strcmp(in[i], want[i]) != 0) {
            printf("FAIL sort[%zu]: got %s want %s\n", i, in[i], want[i]);
            fails++;
        }
    }
}

int main(void)
{
    test_keys();
    test_cmp();
    test_sort();
    if (fails) { printf("FAILED: %d\n", fails); return 1; }
    printf("ALL GAME SORT TESTS PASSED\n");
    return 0;
}
