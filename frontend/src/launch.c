/* launch —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void launch_game(int idx)
{
    LibraryState *z4s_lib = library_state();
    if (idx < 0 || idx >= z4s_lib->ngames) { toast_set(ui_tr("没有可启动的游戏")); return; }
    Game *g = &z4s_lib->games[idx];
    /* 启动用「识别出的引擎」，显示分类用所在目录（两者可不同，比如 r18 目录里放 mkxp 游戏） */
    const char *lsys = (g->eng[0]) ? g->eng : g->sys;
    char json[4096], sh[4096], emu[320];
    char jrom[4096], qrom[2600], rom_u8[2048];
    /* launch.json 必须是严格 UTF-8 JSON：rom 字段用显示用 UTF-8（GBK 自动转码）；
     * 真正启动仍用 launch.sh 里 zu_sh_quote(g->rom) 的原始字节路径。 */
    utf8_display(g->rom, rom_u8, sizeof(rom_u8));
    if (zu_json_escape(jrom, sizeof(jrom), rom_u8) >= sizeof(jrom) ||
        zu_sh_quote(qrom, sizeof(qrom), g->rom) >= sizeof(qrom)) {
        toast_set(ui_tr("路径过长，无法启动")); return;
    }
    /* Ports / APPS：直接执行目录里的启动脚本（不走 launch.sh 的统一入口） */
    if (!strcmp(lsys, "port")) {
        const char *nd = (g->needs_hint[0]) ? g->needs_hint : "wayland";
        snprintf(json, sizeof(json),
                 "{\"id\":\"port\",\"system\":\"port\",\"needs\":\"%s\",\"rom\":\"%.3200s\"}\n",
                 nd, jrom);
        /* PortMaster 移植游戏：需要 PM 环境 + 它自带的 bash（镜像无 /bin/bash）+ ALSA 音频。
         * 实测：kms 栈下 gptokeyb/mono/FNA3D 都正常；wayland 下 FNA3D 拿不到 GL。 */
        snprintf(sh, sizeof(sh),
                 "#!/bin/sh\n"
                 "T=/apps/emulators/portmaster\n"
                 "export controlfolder=$T/PortMaster\n"
                 "export HOME=/data/portmaster\n"
                 "export XDG_DATA_HOME=$HOME/share\n"
                 "export PATH=\"$T/runtime/bin:$PATH\"\n"
                 "export LD_LIBRARY_PATH=\"$T/runtime/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}\"\n"
                 "export SDL_AUDIODRIVER=alsa\n"
                 "mkdir -p \"$HOME\" \"$XDG_DATA_HOME\" 2>/dev/null\n"
                 "exec \"$T/runtime/bin/bash\" %.2200s\n", qrom);
        char tmp2[64];
        snprintf(tmp2, sizeof(tmp2), "/data/config/launch.json.tmp.%d", (int)getpid());
        int fd2 = open(tmp2, O_WRONLY | O_CREAT | O_TRUNC, 0644);
        if (fd2 >= 0) { if (write(fd2, json, strlen(json)) < 0) {} close(fd2); rename(tmp2, "/data/config/launch.json"); }
        snprintf(tmp2, sizeof(tmp2), "/data/config/launch.sh.tmp.%d", (int)getpid());
        fd2 = open(tmp2, O_WRONLY | O_CREAT | O_TRUNC, 0755);
        if (fd2 >= 0) {
            if (write(fd2, sh, strlen(sh)) < 0) {}
            close(fd2); chmod(tmp2, 0755); rename(tmp2, "/data/config/launch.sh");
        }
        if (access(g->rom, X_OK) != 0) { toast_set(ui_tr("启动脚本不可执行")); return; }
        return_focus_save();
        recent_push(g->rom);
        session_save();
        cpu_boost_for_game();
        gpu_ddr_boost();
        paint_splash();
        SDL_Quit();
        _exit(200);
    }
    snprintf(emu, sizeof(emu), "/apps/emulators/launch.sh");
    const char *gpu = gpu_of_sys(lsys);
    fprintf(stderr, "z4os-shell: launch sys=%s gpu=%s\n", lsys, gpu ? gpu : "(default)");
    if (gpu)
        snprintf(json, sizeof(json), "{\"id\":\"%s\",\"system\":\"%s\",\"needs\":\"%s\",\"gpu\":\"%s\",\"rom\":\"%.3200s\"}\n",
                 lsys, lsys, need_of_sys(lsys), gpu, jrom);
    else
        snprintf(json, sizeof(json), "{\"id\":\"%s\",\"system\":\"%s\",\"needs\":\"%s\",\"rom\":\"%.3200s\"}\n",
                 lsys, lsys, need_of_sys(lsys), jrom);
    snprintf(sh, sizeof(sh), "#!/bin/sh\nexec \"%s\" %s %.2200s\n", emu, lsys, qrom);

    char tmp[64];
    snprintf(tmp, sizeof(tmp), "/data/config/launch.json.tmp.%d", (int)getpid());
    int fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    if (fd >= 0) { if (write(fd, json, strlen(json)) < 0) {} close(fd); rename(tmp, "/data/config/launch.json"); }
    snprintf(tmp, sizeof(tmp), "/data/config/launch.sh.tmp.%d", (int)getpid());
    fd = open(tmp, O_WRONLY | O_CREAT | O_TRUNC, 0755);
    if (fd >= 0) {
        if (write(fd, sh, strlen(sh)) < 0) {}
        close(fd); chmod(tmp, 0755); rename(tmp, "/data/config/launch.sh");
    }
    if (access(emu, X_OK) != 0) {
        toast_set(ui_tr("该平台模拟器未安装（launch.sh 已写好）"));
        return;
    }
    return_focus_save();
    recent_push(g->rom);    /* 记录"最近游玩" */
    session_save();
    cpu_boost_for_game();   /* 游戏期间 CPU governor 拉满 */
    gpu_ddr_boost();        /* 游戏期间 GPU/DDR 锁满频（新基线调频失效的兜底） */
    paint_splash();         /* 先铺过渡帧，DRM 释放瞬间就是这张图 */
    SDL_Quit();
    _exit(200);
}



const char *need_of_sys(const char *sys)
{
    /* 显示栈需求：优先读 /apps/emulators/conf/<sys>.conf 的 NEEDS=（单一事实来源），
     * 读不到再回退到内置表。取值：kms | wayland(cage，含 Xwayland) | weston | x11(=weston)。 */
    static char buf[16];
    char path[128];
    snprintf(path, sizeof(path), "/apps/emulators/conf/%s.conf", sys);
    FILE *f = fopen(path, "r");
    if (f) {
        char line[160];
        while (fgets(line, sizeof(line), f)) {
            char *q = strstr(line, "NEEDS=");
            if (!q) continue;
            q += 6;
            int n = 0;
            while (*q && *q != '\n' && *q != '\r' && *q != ' ' && n < (int)sizeof(buf) - 1)
                buf[n++] = *q++;
            buf[n] = 0;
            fclose(f);
            if (!strcmp(buf, "kms") || !strcmp(buf, "wayland") ||
                !strcmp(buf, "weston") || !strcmp(buf, "x11"))
                return buf;
            break;
        }
        fclose(f);
    }
    if (!strcmp(sys, "nwjs")) return "wayland";
    if (!strcmp(sys, "psp")) return "wayland";
    if (!strcmp(sys, "dc")) return "wayland";
    if (!strcmp(sys, "n64")) return "wayland";
    if (!strcmp(sys, "saturn")) return "wayland";
    return "kms";
}

/* 读取 conf 里的 GPU=<档位>（g24p0 | g29p1 | g29p1-11），
 * 写进 launch.json 的 "gpu" 字段，由 supervisor 按档位切 Mali 驱动。 */


const char *gpu_of_sys(const char *sys)
{
    static char buf[24];
    char path[128];
    snprintf(path, sizeof(path), "/apps/emulators/conf/%s.conf", sys);
    FILE *f = fopen(path, "r");
    if (!f) return NULL;
    char line[160];
    while (fgets(line, sizeof(line), f)) {
        char *q = strstr(line, "GPU=");
        if (!q) continue;
        q += 4;
        int n = 0;
        while (*q && *q != '\n' && *q != '\r' && *q != ' ' && n < (int)sizeof(buf) - 1)
            buf[n++] = *q++;
        buf[n] = 0;
        fclose(f);
        if (!strcmp(buf, "g24p0") || !strcmp(buf, "g29p1") || !strcmp(buf, "g29p1-11"))
            return buf;
        return NULL;
    }
    fclose(f);
    return NULL;
}



