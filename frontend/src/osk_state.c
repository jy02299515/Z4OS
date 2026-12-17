/* osk_state.c —— 虚拟键盘（OSK）状态（原 app.c 全局 → 本模块私有；无 SDL 依赖）
 * 实例零初始化，与旧 app.c 定义一致：osk_open/layer/focus/len/purpose=0、text 空、布局表 0。 */
#include "osk_state.h"

static OskState OS;

OskState *osk_state(void) { return &OS; }
