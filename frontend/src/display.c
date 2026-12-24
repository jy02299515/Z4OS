/* display —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

const char *disp_label_of(const char *key)
{
    if (!strcmp(key, "@scale")) return ui_tr("显示模式");
    if (!strcmp(key, "@filter")) return ui_tr("缩放过滤");
    if (!strcmp(key, "@overlay")) return ui_tr("显示滤镜");
    if (!strcmp(key, "@alpha")) return ui_tr("滤镜强度");
    if (!strcmp(key, "@afill")) return ui_tr("音频延迟");
    if (!strcmp(key, "@asamp")) return ui_tr("音频缓冲");
    if (!strcmp(key, "@asave")) return ui_tr("自动存档");
    if (!strcmp(key, "@state")) return ui_tr("即时存档");
    if (!strcmp(key, "@swapab")) return ui_tr("AB 反向");
    if (!strcmp(key, "@swapxy")) return ui_tr("XY 反向");
    if (!strcmp(key, "@stick")) return ui_tr("左摇杆");
    if (!strcmp(key, "@hotkey")) return ui_tr("快捷键");
    return key;
}

/* 显示项的值用中文展示（存储仍是英文 token，launch.sh/z4run 认英文） */

const char *disp_val_of(const char *key, const char *val)
{
    if (!strcmp(key, "@scale")) {
        if (!strcmp(val, "integer")) return ui_tr("倍数缩放");
        if (!strcmp(val, "fit") || !strcmp(val, "full")) return ui_tr("全屏显示");
        if (!strcmp(val, "stretch")) return ui_tr("拉伸填满");
    } else if (!strcmp(key, "@filter")) {
        if (!strcmp(val, "linear")) return ui_tr("线性缩放");
        if (!strcmp(val, "nearest")) return ui_tr("像素点缩放");
    } else if (!strcmp(key, "@overlay")) {
        if (!strcmp(val, "none")) return ui_tr("关闭");
        if (!strcmp(val, "scanline")) return ui_tr("扫描线");
        if (!strcmp(val, "lcd")) return ui_tr("液晶网格");
        if (!strcmp(val, "crt")) return ui_tr("显像管");
    } else if (!strcmp(key, "@afill")) {
        if (!strcmp(val, "20")) return ui_tr("低延迟");
        if (!strcmp(val, "40")) return ui_tr("标准");
        if (!strcmp(val, "80")) return ui_tr("高（更稳）");
    } else if (!strcmp(key, "@asamp")) {
        if (!strcmp(val, "1024")) return ui_tr("小");
        if (!strcmp(val, "2048")) return ui_tr("中");
        if (!strcmp(val, "4096")) return ui_tr("大");
    } else if (!strcmp(key, "@state") || !strcmp(key, "@swapab") ||
               !strcmp(key, "@swapxy") || !strcmp(key, "@stick")) {
        if (!strcmp(val, "1")) return ui_tr("开");
        if (!strcmp(val, "0")) return ui_tr("关");
    } else if (!strcmp(key, "@asave")) {
        if (!strcmp(val, "0")) return ui_tr("关闭");
        if (!strcmp(val, "60")) return ui_tr("每 1 分钟");
        if (!strcmp(val, "120")) return ui_tr("每 2 分钟");
    }
    return val;
}


Copt *disp_opt(const char *key)
{
    CoreState *z4s_core = core_state();
    for (int i = 0; i < z4s_core->ncopts && i < 13; i++)
        if (!strcmp(z4s_core->copts[i].key, key)) return &z4s_core->copts[i];
    return NULL;
}


const char *disp_json_key(const char *k)
{
    static const struct { const char *k, *j; } jm[] = {
        { "@scale",  "scale" },        { "@filter", "filter" },
        { "@overlay","overlay" },      { "@alpha",  "overlay_alpha" },
        { "@afill",  "audio_fill_ms" },{ "@asamp",  "audio_samples" },
        { "@asave",  "sram_autosave" },{ "@state",  "state_hotkey" },
        { "@swapab", "swap_ab" },      { "@swapxy", "swap_xy" },
        { "@stick",  "stick_as_dpad" },
    };
    for (unsigned i = 0; i < sizeof(jm) / sizeof(jm[0]); i++)
        if (!strcmp(k, jm[i].k)) return jm[i].j;
    return k[0] == '@' ? k + 1 : k;
}


void disp_load(const char *sys)
{
    CoreState *z4s_core = core_state();
    char buf[1024] = "";
    char path[200];
    snprintf(path, sizeof(path), "/data/config/emulators/%s.json", sys);
    FILE *f = fopen(path, "r");
    if (f) { if (!fgets(buf, sizeof(buf), f)) buf[0] = 0; fclose(f); }
    if (!buf[0]) {
        snprintf(path, sizeof(path), "/data/config/display.json");
        f = fopen(path, "r");
        if (f) { if (!fgets(buf, sizeof(buf), f)) buf[0] = 0; fclose(f); }
    }
    if (!buf[0]) return;
    /* 遍历所有 @ 项：先按字符串取，取不到再按数字取 */
    for (int i = 0; i < z4s_core->ncopts; i++) {
        if (z4s_core->copts[i].key[0] != '@') continue;
        const char *jk = disp_json_key(z4s_core->copts[i].key);
        char v[24];
        json_str_of(buf, jk, v, sizeof(v));
        if (v[0]) {
            if (!strcmp(z4s_core->copts[i].key, "@scale") &&
                (!strcmp(v, "full") || !strcmp(v, "stretch")))
                snprintf(z4s_core->copts[i].cur, sizeof(z4s_core->copts[i].cur), "fit");   /* 旧值迁移 */
            else
                snprintf(z4s_core->copts[i].cur, sizeof(z4s_core->copts[i].cur), "%s", v);
        } else {
            int nv = json_int_of(buf, jk, -1);
            if (nv >= 0) snprintf(z4s_core->copts[i].cur, sizeof(z4s_core->copts[i].cur), "%d", nv);
        }
    }
}


void disp_save(const char *sys)
{
    CoreState *z4s_core = core_state();
    mkdir("/data/config/emulators", 0755);
    char path[200];
    snprintf(path, sizeof(path), "/data/config/emulators/%s.json", sys);
    FILE *f = fopen(path, "w");
    if (!f) return;
    int first = 1;
    fputc('{', f);
    for (int i = 0; i < z4s_core->ncopts; i++) {
        if (z4s_core->copts[i].key[0] != '@') continue;
        if (!first) fputc(',', f);
        first = 0;
        fprintf(f, "\"%s\":\"%s\"", disp_json_key(z4s_core->copts[i].key), z4s_core->copts[i].cur);
    }
    fprintf(f, "}\n");
    fclose(f);
}


