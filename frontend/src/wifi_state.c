/* wifi_state.c —— WiFi/网络状态（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 初值与旧 app.c 定义一致：wifi=-1、wifi_switch_on=1、其余 0。 */
#include "z4os.h"

static WifiState WS;

WifiState *wifi_ctx(void)
{
    static int inited;
    if (!inited) { inited = 1; WS.wifi = -1; WS.wifi_switch_on = 1; }
    return &WS;
}
