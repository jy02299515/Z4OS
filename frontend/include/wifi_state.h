/* wifi_state.h —— WiFi/网络 UI 与连接状态（2026-12-17 从 app.c 全局收敛，最后一批）
 *
 * 归属：wifi_state.c 持有唯一 static 实例；wifi.c 的 WiFi 函数与 app.c/UI 用局部指针 wifi_ctx() 访问（兼容宏已删）。
 * 连接状态机（wifi_conn_tick / net_pending_tick）在 wifi.c，行为与原 app.c 主循环逐行等价。
 */
#ifndef WIFI_STATE_H
#define WIFI_STATE_H

#ifndef WIFI_MAX
#define WIFI_MAX 24
#endif

typedef struct {
    int wifi;                     /* 网络状态：-1 未知 / 0 断 / 1 连（原 app.c int wifi=-1） */
    WifiAp wifi_aps[WIFI_MAX];
    int wifi_n, wifi_sel, wifi_top, wifi_open;
    int wifi_scanning;
    Uint32 wifi_scan_t0;
    char wifi_ssid[64], wifi_ip[32], wifi_msg[128];
    char wifi_state[32], wifi_signal[32];
    Uint32 wifi_status_t;
    char wifi_pending[64];
    int net_wifi_on, net_ssh_on;
    int net_pending;
    Uint32 net_pending_until;
    Uint32 net_hold_until;
    int wifi_switch_on;
    Uint32 net_state_t;
    int wifi_connecting;
    Uint32 wifi_conn_t0, wifi_poll_t0;
    char wifi_conn_ssid[64];
    pid_t wifi_conn_pid;
} WifiState;

WifiState *wifi_ctx(void);

#endif
