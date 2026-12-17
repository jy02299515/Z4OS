/* test_wifi_state.c —— WifiState 初值/独立性检查（wifi_state.c；WifiConn 状态归属） */
#define Z4OS_NO_COMPAT_MACROS   /* 直接访问结构体字段，不被旧名宏干扰；经 z4os.h 拿全类型 */
#include "z4os.h"
#include <stdio.h>
#include <string.h>

static int fails;
#define CHECK(c) do { if (!(c)) { printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); fails++; } } while (0)

int main(int argc, char **argv)
{
    (void)argc; (void)argv;
    WifiState *w = wifi_ctx();
    CHECK(w != NULL);
    CHECK(wifi_ctx() == w);                         /* 唯一实例 */

    /* 初值：与旧 app.c 定义一致（wifi=-1、wifi_switch_on=1、其余 0/空串） */
    CHECK(w->wifi == -1);
    CHECK(w->wifi_switch_on == 1);
    CHECK(w->wifi_n == 0 && w->wifi_sel == 0 && w->wifi_top == 0 && w->wifi_open == 0);
    CHECK(w->wifi_scanning == 0 && w->wifi_scan_t0 == 0);
    CHECK(w->wifi_ssid[0] == 0 && w->wifi_ip[0] == 0 && w->wifi_msg[0] == 0);
    CHECK(w->wifi_state[0] == 0 && w->wifi_signal[0] == 0 && w->wifi_status_t == 0);
    CHECK(w->wifi_pending[0] == 0 && w->net_wifi_on == 0 && w->net_ssh_on == 0);
    CHECK(w->net_pending == 0 && w->net_pending_until == 0 && w->net_hold_until == 0 && w->net_state_t == 0);
    CHECK(w->wifi_connecting == 0 && w->wifi_conn_t0 == 0 && w->wifi_poll_t0 == 0);
    CHECK(w->wifi_conn_ssid[0] == 0 && w->wifi_conn_pid == 0);

    /* 连接状态机字段写入/读回 */
    w->wifi = 1;
    snprintf(w->wifi_ssid, sizeof(w->wifi_ssid), "HomeNet");
    snprintf(w->wifi_ip, sizeof(w->wifi_ip), "203.0.113.50");
    snprintf(w->wifi_state, sizeof(w->wifi_state), "已连接");
    snprintf(w->wifi_signal, sizeof(w->wifi_signal), "78");
    w->wifi_connecting = 1;
    w->wifi_conn_t0 = 111;
    w->wifi_poll_t0 = 222;
    w->wifi_conn_pid = 4321;
    snprintf(w->wifi_conn_ssid, sizeof(w->wifi_conn_ssid), "HomeNet");
    CHECK(wifi_ctx()->wifi == 1);
    CHECK(!strcmp(wifi_ctx()->wifi_ssid, "HomeNet"));
    CHECK(!strcmp(wifi_ctx()->wifi_ip, "203.0.113.50"));
    CHECK(!strcmp(wifi_ctx()->wifi_state, "已连接"));
    CHECK(wifi_ctx()->wifi_connecting == 1 && wifi_ctx()->wifi_conn_t0 == 111);
    CHECK(wifi_ctx()->wifi_poll_t0 == 222 && wifi_ctx()->wifi_conn_pid == 4321);
    CHECK(!strcmp(wifi_ctx()->wifi_conn_ssid, "HomeNet"));

    /* 扫描列表 UI 状态独立 */
    w->wifi_n = 2;
    w->wifi_aps[0].sig = -50;
    w->wifi_aps[1].sig = -70;
    w->wifi_sel = 1;
    w->wifi_top = 0;
    w->wifi_open = 1;
    w->wifi_scanning = 1;
    CHECK(wifi_ctx()->wifi_n == 2 && wifi_ctx()->wifi_aps[0].sig == -50 && wifi_ctx()->wifi_aps[1].sig == -70);
    CHECK(wifi_ctx()->wifi_sel == 1 && wifi_ctx()->wifi_open == 1 && wifi_ctx()->wifi_scanning == 1);

    /* 改连接字段不影响列表 / 开关，反之亦然 */
    w->wifi_open = 0;
    w->wifi_switch_on = 0;
    CHECK(wifi_ctx()->wifi == 1 && wifi_ctx()->wifi_connecting == 1 && wifi_ctx()->wifi_conn_pid == 4321);
    CHECK(wifi_ctx()->net_wifi_on == 0 && wifi_ctx()->net_ssh_on == 0);

    if (fails) { printf("test_wifi_state: %d FAILED\n", fails); return 1; }
    printf("test_wifi_state: OK\n");
    return 0;
}
