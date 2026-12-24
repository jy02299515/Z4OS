/* wifi —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"

void hex_unescape(const char *s, char *out, size_t n)
{
    size_t o = 0;
    for (size_t i = 0; s[i] && o + 1 < n; ) {
        if (s[i] == '\\' && s[i + 1] == 'x' &&
            i + 3 < strlen(s) && isxdigit((unsigned char)s[i + 2]) && isxdigit((unsigned char)s[i + 3])) {
            int v = 0;
            for (int k = 2; k <= 3; k++) {
                char c = s[i + k];
                v = v * 16 + (c <= '9' ? c - '0' : (tolower((unsigned char)c) - 'a' + 10));
            }
            out[o++] = (char)v;
            i += 4;
        } else {
            out[o++] = s[i++];
        }
    }
    out[o] = 0;
}

/* SSID 兜底：含 \xNN 转义时解码，否则原样拷贝，并去首尾空白 */

void wifi_clean_ssid(const char *in, char *out, size_t n)
{
    if (in && strstr(in, "\\x")) hex_unescape(in, out, n);
    else snprintf(out, n, "%s", in ? in : "");
    size_t l = strlen(out);
    while (l && (out[l-1] == ' ' || out[l-1] == '\t' || out[l-1] == '\r' || out[l-1] == '\n')) out[--l] = 0;
}


void wifi_status_load(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    z4s_wifi->wifi_ssid[0] = 0; z4s_wifi->wifi_ip[0] = 0; z4s_wifi->wifi_state[0] = 0; z4s_wifi->wifi_signal[0] = 0;
    FILE *f = popen("z4wifi status 2>/dev/null", "r");
    if (f) {
        char line[192];
        while (fgets(line, sizeof(line), f)) {
            char *c = strchr(line, ':');
            if (!c) continue;
            *c = 0;
            char *k = line, *v = c + 1;
            while (*k == ' ' || *k == '\t') k++;
            size_t kl = strlen(k);
            while (kl && (k[kl-1] == ' ' || k[kl-1] == '\t')) k[--kl] = 0;
            while (*v == ' ' || *v == '\t') v++;
            size_t vl = strlen(v);
            while (vl && (v[vl-1] == '\n' || v[vl-1] == '\r' || v[vl-1] == ' ')) v[--vl] = 0;
            if (!strcmp(k, "开关")) z4s_wifi->wifi_switch_on = (strstr(v, "开") != NULL);
            else if (!strcmp(k, "ssid")) wifi_clean_ssid(v, z4s_wifi->wifi_ssid, sizeof(z4s_wifi->wifi_ssid));
            else if (!strcmp(k, "ip")) snprintf(z4s_wifi->wifi_ip, sizeof(z4s_wifi->wifi_ip), "%s", v);
            else if (!strcmp(k, "state")) snprintf(z4s_wifi->wifi_state, sizeof(z4s_wifi->wifi_state), "%s", v);
            else if (!strcmp(k, "signal")) snprintf(z4s_wifi->wifi_signal, sizeof(z4s_wifi->wifi_signal), "%s", v);
        }
        pclose(f);
    }
    z4s_wifi->wifi_status_t = SDL_GetTicks();
}

/* 确保 wlan0 up 且 wpa_supplicant 在跑（重启后可能没起来 → 扫描为空） */



void wifi_scan_start(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    /* 主线 z4wifi 负责网卡/supplicant/解码；前端只跑命令读结果 */
    if (system("sh -c 'z4wifi scan > /tmp/z4wifi_scan.txt 2>/dev/null' &") != 0) { }
    z4s_wifi->wifi_scanning = 1;
    z4s_wifi->wifi_scan_t0 = SDL_GetTicks();
    z4s_wifi->wifi_n = 0; z4s_wifi->wifi_sel = 0; z4s_wifi->wifi_top = 0;
    snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("正在扫描…"));
}


void wifi_scan_read(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    z4s_wifi->wifi_n = 0;
    FILE *f = fopen("/tmp/z4wifi_scan.txt", "r");
    if (f) {
        char line[256];
        while (fgets(line, sizeof(line), f)) {
            size_t l = strlen(line);
            while (l && (line[l-1] == '\n' || line[l-1] == '\r')) line[--l] = 0;
            if (!line[0]) continue;
            char *p1 = strchr(line, '|');
            if (!p1) continue;
            *p1 = 0;
            char *sig = p1 + 1;
            char *p2 = strchr(sig, '|');
            if (!p2) continue;
            *p2 = 0;
            char *flags = p2 + 1;
            int dup = 0;
            for (int i = 0; i < z4s_wifi->wifi_n; i++) if (!strcmp(z4s_wifi->wifi_aps[i].ssid, line)) { dup = 1; break; }
            if (dup || z4s_wifi->wifi_n >= WIFI_MAX) continue;
            wifi_clean_ssid(line, z4s_wifi->wifi_aps[z4s_wifi->wifi_n].ssid, sizeof(z4s_wifi->wifi_aps[0].ssid));
            z4s_wifi->wifi_aps[z4s_wifi->wifi_n].sig = atoi(sig);
            z4s_wifi->wifi_aps[z4s_wifi->wifi_n].enc = (strstr(flags, "open") || flags[0] == 'o') ? 0 : 1;
            z4s_wifi->wifi_n++;
        }
        fclose(f);
    }
    /* z4wifi scan 约 4 秒：还没结果就继续等（最多 12 秒），别急着判定为空 */
    if (z4s_wifi->wifi_n == 0 && SDL_GetTicks() - z4s_wifi->wifi_scan_t0 < 12000) {
        snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("仍在扫描…"));
        dirty = 1; page_dirty = 1;
        return;
    }
    z4s_wifi->wifi_scanning = 0;
    if (z4s_wifi->wifi_n == 0) snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("没扫到网络，按 A 重试"));
    else ui_fmt(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "找到 %d 个网络", z4s_wifi->wifi_n);
    dirty = 1; page_dirty = 1;
}




void wifi_connect(const char *ssid, const char *psk)
{
    WifiState *z4s_wifi = wifi_ctx();
    if (!ssid || !ssid[0]) {
        snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("SSID 为空"));
        dirty = 1; page_dirty = 1; return;
    }
    if (psk && psk[0] && strlen(psk) < 8) {
        snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("密码至少 8 位"));
        dirty = 1; page_dirty = 1; return;
    }
    int pfd[2];
    if (pipe(pfd) != 0) {
        snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("pipe 失败"));
        dirty = 1; page_dirty = 1; return;
    }
    pid_t pid = fork();
    if (pid == 0) {
        dup2(pfd[0], 0);
        close(pfd[0]); close(pfd[1]);
        execlp("z4wifi", "z4wifi", "connect", ssid, (char *)NULL);
        _exit(127);
    }
    close(pfd[0]);
    if (pid < 0) {
        close(pfd[1]);
        snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("无法启动 z4wifi"));
        dirty = 1; page_dirty = 1;
        return;
    }
    if (psk && psk[0]) {
        if (write(pfd[1], psk, strlen(psk)) < 0) { }
        if (write(pfd[1], "\n", 1) < 0) { }
    }
    close(pfd[1]);
    z4s_wifi->wifi_conn_pid = pid;
    z4s_wifi->wifi_connecting = 1;
    z4s_wifi->wifi_conn_t0 = SDL_GetTicks();
    z4s_wifi->wifi_poll_t0 = 0;
    snprintf(z4s_wifi->wifi_conn_ssid, sizeof(z4s_wifi->wifi_conn_ssid), "%s", ssid);
    ui_fmt(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "正在连接 %s …", ssid);
    dirty = 1; page_dirty = 1;
}


void net_state_load(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    if ((Sint32)(SDL_GetTicks() - z4s_wifi->net_hold_until) < 0) return;   /* 过渡期不查 */
    /* Wi-Fi：读「开关」行（系统侧持久状态） */
    z4s_wifi->net_wifi_on = 0;
    FILE *f = popen("z4wifi status 2>/dev/null", "r");
    if (f) {
        char line[192];
        while (fgets(line, sizeof(line), f)) {
            char *c = strchr(line, ':');
            if (!c) continue;
            *c = 0;
            char *k = line, *v = c + 1;
            while (*k == ' ' || *k == '\t') k++;
            size_t kl = strlen(k);
            while (kl && (k[kl-1] == ' ' || k[kl-1] == '\t')) k[--kl] = 0;
            while (*v == ' ' || *v == '\t') v++;
            size_t vl = strlen(v);
            while (vl && (v[vl-1] == '\n' || v[vl-1] == '\r' || v[vl-1] == ' ')) v[--vl] = 0;
            if (!strcmp(k, "开关")) z4s_wifi->net_wifi_on = (v[0] == '\xe5' && strstr(v, "开") != NULL);
            else if (!strcmp(k, "interface") && strstr(v, "up=yes")) z4s_wifi->net_wifi_on = 1; /* 兜底 */
        }
        pclose(f);
    }
    /* SSH：dropbear 服务状态 */
    z4s_wifi->net_ssh_on = 0;
    f = popen("systemctl is-active dropbear 2>/dev/null", "r");
    if (f) {
        char b[32] = "";
        if (fgets(b, sizeof(b), f)) { }
        pclose(f);
        z4s_wifi->net_ssh_on = (strncmp(b, "active", 6) == 0);
    }
    z4s_wifi->net_state_t = SDL_GetTicks();
}







/* ---- WifiConn / net 状态机 tick（原 app.c 主循环块 → wifi.c；行为逐行等价） ---- */
void net_pending_tick(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    /* 开关刚切换：持续重绘，让状态在 systemctl/z4wifi 落定后自然刷新 */
    if (z4s_wifi->net_pending) {
        if ((Sint32)(SDL_GetTicks() - z4s_wifi->net_pending_until) > 0) z4s_wifi->net_pending = 0;
        else { dirty = 1; page_dirty = 1; }
    }
}

void wifi_conn_tick(void)
{
    WifiState *z4s_wifi = wifi_ctx();
    /* Wi-Fi：扫描/连接期间保持重绘（否则要按键才会刷新列表） */
    if (z4s_wifi->wifi_open && z4s_wifi->wifi_scanning) dirty = 1;
    if (!z4s_wifi->wifi_connecting) return;
    dirty = 1;
    Uint32 nw = SDL_GetTicks();
    /* z4wifi connect 结束（成功或已回滚）→ 以退出码判定 */
    int cst = 0;
    pid_t cr = 0;
    if (z4s_wifi->wifi_conn_pid > 0) cr = waitpid(z4s_wifi->wifi_conn_pid, &cst, WNOHANG);
    if (z4s_wifi->wifi_conn_pid > 0 && cr == z4s_wifi->wifi_conn_pid) {
        z4s_wifi->wifi_conn_pid = 0;
        z4s_wifi->wifi_connecting = 0;
        wifi_status_load();
        int ok = (WIFEXITED(cst) && WEXITSTATUS(cst) == 0) &&
                 !strcmp(z4s_wifi->wifi_ssid, z4s_wifi->wifi_conn_ssid);
        if (ok) {
            ui_fmt(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "已连接 %s（%s）", z4s_wifi->wifi_ssid,
                     z4s_wifi->wifi_ip[0] ? z4s_wifi->wifi_ip : ui_tr("无 IP"));
        } else {
            /* 中性提示：不暴露兜底逻辑与旧网络信息（发布版没有回滚） */
            ui_fmt(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "连接 %s 失败", z4s_wifi->wifi_conn_ssid);
        }
        page_dirty = 1;
    } else if (nw - z4s_wifi->wifi_poll_t0 > 2000) {
        z4s_wifi->wifi_poll_t0 = nw;
        wifi_status_load();
    }
    if (z4s_wifi->wifi_connecting && nw - z4s_wifi->wifi_conn_t0 > 120000) {   /* z4wifi 失败回滚可能 60~90 秒 */
        z4s_wifi->wifi_connecting = 0;
        if (z4s_wifi->wifi_conn_pid > 0) { waitpid(z4s_wifi->wifi_conn_pid, NULL, WNOHANG); z4s_wifi->wifi_conn_pid = 0; }
        wifi_status_load();
        snprintf(z4s_wifi->wifi_msg, sizeof(z4s_wifi->wifi_msg), "%s", ui_tr("连接超时（系统仍在回滚，稍后看状态）"));
        page_dirty = 1;
    }
}
