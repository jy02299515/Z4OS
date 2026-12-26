/* sysfs —— 拆分自 z4os-shell 单文件 */
#include "z4os.h"
#include "sys_state.h"

int read_int_file(const char *path)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    int v = -1;
    if (fscanf(f, "%d", &v) != 1) v = -1;
    fclose(f);
    return v;
}

int read_has(const char *path, const char *needle)
{
    FILE *f = fopen(path, "r");
    if (!f) return -1;
    char b[128] = { 0 };
    size_t n = fread(b, 1, sizeof(b) - 1, f);
    fclose(f);
    if (!n) return -1;
    return strstr(b, needle) ? 1 : 0;
}

/* 充电判定：优先 current_now 符号，只有 0/读不到时回退 status。
 * 实测（2026-12-26）：NGP 未充电时 battery/status 仍报 "Charging"、ac/online 仍为 1，
 * 但 current_now=-498000（放电）；AIS 充电时 status=Charging、current_now=+1425000。
 * 因此不能只信 status/ac；电流 <0 一律视为未充电，>0 视为充电。
 * status 回退包含 Charging/Full（满电插电时电流可能为 0）。 */
static int battery_charging_now(int *cur_out)
{
    int cur = read_int_file("/sys/class/power_supply/battery/current_now");
    if (cur_out) *cur_out = cur;
    if (cur > 0) return 1;
    if (cur < 0) return 0;
    return read_has("/sys/class/power_supply/battery/status", "Charging") == 1 ||
           read_has("/sys/class/power_supply/battery/status", "Full") == 1;
}

void refresh_status(void)
{
    SysState *z4s_sys = sys_state();
    WifiState *z4s_wifi = wifi_ctx();
    int nb = read_int_file("/sys/class/power_supply/battery/capacity");
    int cur = -1;
    int nc = battery_charging_now(&cur);
    int nw = read_has("/sys/class/net/wlan0/operstate", "up");
    if (nb != z4s_sys->battery || nc != z4s_sys->charging || nw != z4s_wifi->wifi) {
        fprintf(stderr, "z4os-shell: status b=%d c=%d cur=%d w=%d (was %d/%d/%d)\n",
                nb, nc, cur, nw, z4s_sys->battery, z4s_sys->charging, z4s_wifi->wifi);
        z4s_sys->battery = nb;
        z4s_sys->charging = nc;
        z4s_wifi->wifi = nw;
        dirty = 1;
    }
}



void sysfs_write_str(const char *path, const char *val)
{
    FILE *f = fopen(path, "w");
    if (!f) return;
    fputs(val, f);
    fclose(f);
}




/* ---- 电池/充电状态归属（原 app.c 的 battery / charging → sysfs.c 私有） ---- */
static SysState SY = { -1, 0 };
SysState *sys_state(void) { return &SY; }
