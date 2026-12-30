/*
 * osd_client.h — z4os 全局 OSD 守护（z4os-osd）的轻量客户端
 *
 * 守护进程：`z4os-osd --daemon`（常驻；由 UI / z4watch / z4run 用 osd_ensure_daemon() 拉起，
 * 单实例；监听 /run/z4os/osd.sock；自动监听 /data/config/volume；亮度 OSD 自动关联暂移除、bright 仅手动，并跨 sway 会话重连）。
 * 命令（一行一条，Unix SOCK_STREAM）：
 *   toast <save_ok|load_ok|no_state|save_fail|load_fail>   z4run 即时存档/读档反馈
 *   hint disc                                               多碟游戏启动提示（4s，换盘快捷键）
 *   discmenu <sel> <cur> <label1>\t<label2>...              换盘列表（z4run 控制；discmenu close 关闭）
 *   vol <0-100> | bright <0-100>                            显式显示（vol 平时看文件即可；bright 仅手动调用）
 *
 * 本头文件只含 static inline：z4os-ui / z4run / z4watch / z4os-osd 共用，避免重复实现。
 * 2026-12-23 v0.3.6（统一 OSD）。
 */
#ifndef Z4OS_OSD_CLIENT_H
#define Z4OS_OSD_CLIENT_H

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <errno.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <sys/stat.h>

#define Z4OS_OSD_SOCK_PATH "/run/z4os/osd.sock"

/* 连上守护 socket；失败 -1。 */
static inline int osd_client_connect(void)
{
    int fd = socket(AF_UNIX, SOCK_STREAM | SOCK_CLOEXEC, 0);
    if (fd < 0) return -1;
    struct sockaddr_un a;
    memset(&a, 0, sizeof(a));
    a.sun_family = AF_UNIX;
    snprintf(a.sun_path, sizeof(a.sun_path), "%s", Z4OS_OSD_SOCK_PATH);
    if (connect(fd, (struct sockaddr *)&a, sizeof(a)) != 0) {
        close(fd);
        return -1;
    }
    return fd;
}

static inline int osd_available(void)
{
    int fd = osd_client_connect();
    if (fd < 0) return 0;
    close(fd);
    return 1;
}

/* 发送一行命令（自动补 \n）；成功 0 / 失败 -1。 */
static inline int osd_send(const char *cmd)
{
    if (!cmd || !cmd[0]) return -1;
    int fd = osd_client_connect();
    if (fd < 0) return -1;
    size_t len = strlen(cmd);
    size_t off = 0;
    int ok = 0;
    while (off < len) {
        ssize_t w = write(fd, cmd + off, len - off);
        if (w <= 0) { if (errno == EINTR) continue; break; }
        off += (size_t)w;
    }
    if (off == len && write(fd, "\n", 1) == 1) ok = 1;
    close(fd);
    return ok ? 0 : -1;
}

/* 确保全局 OSD 守护在跑：已可连接则直接 1；sway 栈且 /apps/frontend/z4os-osd 存在时
 * 双 fork 拉起 `z4os-osd --daemon`（脱离 UI/游戏会话），等它就绪；失败 0。
 * 非 sway（kmsdrm 回退）不启动 → 调用方保留原有内嵌 OSD。 */
static inline int osd_ensure_daemon(void)
{
    if (osd_available()) return 1;
    const char *stack = getenv("Z4OS_STACK");
    if (!stack || strcmp(stack, "sway") != 0) return 0;
    if (access("/apps/frontend/z4os-osd", X_OK) != 0) return 0;
    const char *wd = getenv("WAYLAND_DISPLAY");
    if (!wd || !wd[0]) return 0;

    pid_t p = fork();
    if (p < 0) return 0;
    if (p == 0) {
        setsid();
        pid_t p2 = fork();
        if (p2 > 0) _exit(0);
        if (p2 < 0) _exit(127);
        int lf = open("/data/logs/osd.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf < 0) lf = open("/tmp/z4os-osd.log", O_WRONLY | O_CREAT | O_APPEND, 0644);
        if (lf >= 0) { dup2(lf, 1); dup2(lf, 2); if (lf > 2) close(lf); }
        execl("/apps/frontend/z4os-osd", "z4os-osd", "--daemon", (char *)NULL);
        _exit(127);
    }
    int st = 0;
    waitpid(p, &st, 0);
    for (int i = 0; i < 20; i++) {
        if (osd_available()) return 1;
        usleep(50000);
    }
    return 0;
}

#endif /* Z4OS_OSD_CLIENT_H */
