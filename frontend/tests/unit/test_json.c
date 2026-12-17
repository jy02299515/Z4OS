/* test_json.c —— JSON 读取函数单测（json.c） */
#include "z4os.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    const char *cfg =
        "{\"audio_out\": 1, \"rgb_fx\": 2, \"ssh_plain\": true, \"ssh_disabled\": false,"
        " \"rom\": \"/media/roms/ROM/gb/测试 游戏.gb\", \"empty\": \"\","
        " \"neg\": -5, \"text\": \"hello world\", \"zero\": 0}";
    char out[128];

    /* json_int */
    CHECK(json_int(cfg, "audio_out", 9) == 1);
    CHECK(json_int(cfg, "rgb_fx", 9) == 2);
    CHECK(json_int(cfg, "zero", 9) == 0);
    CHECK(json_int(cfg, "missing", 9) == 9);
    CHECK(json_int("", "x", 7) == 7);
    CHECK(json_int("{\"x\": 42}", "x", 0) == 42);

    /* json_str */
    json_str(cfg, "rom", out, sizeof out);
    CHECK(!strcmp(out, "/media/roms/ROM/gb/测试 游戏.gb"));
    json_str(cfg, "empty", out, sizeof out);
    CHECK(out[0] == 0);
    json_str(cfg, "text", out, sizeof out);
    CHECK(!strcmp(out, "hello world"));
    strcpy(out, "unchanged");
    json_str(cfg, "missing", out, sizeof out);
    CHECK(out[0] == 0);                         /* 找不到时清零 */
    char small[4] = "zzz";
    json_str(cfg, "text", small, sizeof small);
    CHECK(!strcmp(small, "hel"));                /* 截断且 NUL 结尾 */

    /* json_bool */
    CHECK(json_bool(cfg, "ssh_plain", 0) == 1);
    CHECK(json_bool(cfg, "ssh_disabled", 1) == 0);
    CHECK(json_bool(cfg, "missing", 5) == 5);
    CHECK(json_bool("{\"b\": true}", "b", 0) == 1);
    CHECK(json_bool("{\"b\": false}", "b", 1) == 0);

    /* json_str_of：带引号 / 裸值 */
    json_str_of(cfg, "rom", out, sizeof out);
    CHECK(!strcmp(out, "/media/roms/ROM/gb/测试 游戏.gb"));
    json_str_of(cfg, "audio_out", out, sizeof out);
    CHECK(!strcmp(out, "1"));
    json_str_of(cfg, "ssh_plain", out, sizeof out);
    CHECK(!strcmp(out, "true"));
    json_str_of(cfg, "empty", out, sizeof out);
    CHECK(out[0] == 0);
    strcpy(out, "unchanged");
    json_str_of(cfg, "missing", out, sizeof out);
    CHECK(out[0] == 0);
    char small2[4] = "zzz";
    json_str_of(cfg, "text", small2, sizeof small2);
    CHECK(!strcmp(small2, "hel"));

    /* json_int_of：带引号数字 / 裸数字 / 负数 */
    CHECK(json_int_of(cfg, "audio_out", 9) == 1);
    CHECK(json_int_of(cfg, "rgb_fx", 9) == 2);
    CHECK(json_int_of(cfg, "zero", 9) == 0);
    CHECK(json_int_of(cfg, "neg", 9) == 9);      /* 现有语义：负数不识别 → 默认值 */
    CHECK(json_int_of(cfg, "missing", 9) == 9);
    CHECK(json_int_of("{\"n\": \"123\"}", "n", 0) == 123);
    CHECK(json_int_of("{\"n\": 456}", "n", 0) == 456);

    /* json_field：只要带引号字符串；返回 1/0 */
    CHECK(json_field(cfg, "rom", out, sizeof out) == 1);
    CHECK(!strcmp(out, "/media/roms/ROM/gb/测试 游戏.gb"));
    CHECK(json_field(cfg, "text", out, sizeof out) == 1);
    CHECK(!strcmp(out, "hello world"));
    CHECK(json_field(cfg, "empty", out, sizeof out) == 1);
    CHECK(out[0] == 0);
    CHECK(json_field(cfg, "audio_out", out, sizeof out) == 0);  /* 裸数字不是字段字符串 */
    CHECK(json_field(cfg, "missing", out, sizeof out) == 0);
    CHECK(json_field(NULL, "x", out, sizeof out) == 0);
    CHECK(json_field("", "x", out, sizeof out) == 0);

    /* platform.json 的 input 子对象：gamepad / power / volume 三个路径 */
    const char *plat =
        "{\"contract\": 21, \"screen\": {\"w\": 1024, \"h\": 768},"
        " \"input\": { \"gamepad\": \"/dev/input/event3\", \"power\": \"/dev/input/by-path/platform-pwrkey-event\", \"volume\": \"/dev/input/event2\" },"
        " \"led\": [\"power:blue\", \"power:red\"], \"battery\": \"/sys/class/power_supply/battery\"}";
    CHECK(json_field(plat, "power", out, sizeof out) == 1);
    CHECK(!strcmp(out, "/dev/input/by-path/platform-pwrkey-event"));
    CHECK(json_field(plat, "volume", out, sizeof out) == 1);
    CHECK(!strcmp(out, "/dev/input/event2"));
    CHECK(json_field(plat, "gamepad", out, sizeof out) == 1);
    CHECK(!strcmp(out, "/dev/input/event3"));
    /* 没有 input 字段时（旧 platform.json）应返回 0，调用方保留默认值 */
    CHECK(json_field("{\"screen\":{\"w\":1024}}", "power", out, sizeof out) == 0);

    if (fails) { printf("test_json: %d FAILED\n", fails); return 1; }
    printf("test_json: OK\n");
    return 0;
}
