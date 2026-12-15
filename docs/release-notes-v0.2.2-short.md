# Z4OS v0.2.2（短版 Release Notes）

## 中文

v0.2.2：16:9 宽屏适配（1280×720）。

- **网格卡片按可用高度封顶**：游戏页、首页最近/收藏、软件页、模拟器页在 1280 宽时不再把第 2/3 行压到底栏下面
- **宽屏多一列**：游戏页 4→5 列（每屏 10 个），首页 5→6 列，软件/模拟器方块 5→6 列；4:3（1024×768）保持不变
- 宽屏下网格水平居中
- 调试：`Z4OS_RES=1280x720` + SDL offscreen 可在本地出 16:9 截图

## English

v0.2.2: 16:9 widescreen support (1280×720).

- **Grid tiles capped by available height**: games page, home (recent/favourites), apps and emulators no longer push their 2nd/3rd row under the bottom bar at 1280 wide
- **One extra column on wide screens**: games 4→5 (10 per page), home 5→6, app/emulator tiles 5→6; 4:3 (1024×768) unchanged
- Grids are horizontally centred on wide screens
- Debug: `Z4OS_RES=1280x720` + SDL offscreen renders 16:9 screenshots locally
