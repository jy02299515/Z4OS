/* z4types.h —— 基础几何/焦点类型（原 z4os.h 内定义；2026-12-17 拆出以便 NavState 持有 Focus 数组）
 * 无 SDL 依赖：R 为逻辑像素矩形，Focus 为一次渲染帧里注册的焦点项。 */
#ifndef Z4TYPES_H
#define Z4TYPES_H

typedef struct { int x, y, w, h; } R;
typedef struct { R r; int act; int idx; } Focus;

#endif
