# PS2 / ARMSX2 设置固化（大屏 / 全屏 / 手柄）

> 目的：`/data`（eMMC 快照/系统更新）回退时，ARMSX2 的 `PCSX2.ini` 会回到首次向导默认（无大屏、窗口化、键盘映射）。本目录把这三类设置固化在 `/apps/emulators/ps2/` + payload，启动时自动恢复；**其他设置不强制**。

## 固化内容（`ps2-fixed-settings.ini`）
- `[UI]` `StartBigPictureMode = true`（大屏）
- `[UI]` `StartFullscreen = true` + `[EmuCore/GS]` `FullscreenMode = true`（全屏）
- `[Pad1]` `Type = DualShock2` + 全套 `SDL-0/...` 手柄映射（AIS/NGP/XF 的 SDL 手柄编号均为 0；不改其他 Pad/键盘段）

## 机制（`run_ps2.sh`，每次启动）
1. `$INI=/data/ps2-home/.config/ARMSX2/inis/PCSX2.ini` 缺失、或 `SetupWizardIncomplete = true`、或无 `StartBigPictureMode` 键（=被重置/首次向导默认）→ 用 `/apps/emulators/ps2/PCSX2.ini.template` 重建（模板 = NGP45H 验证过的 PS2 大屏好配置 `3464144c…`；含 `Bios=../../../../media/roms/BIOS/ps2`、`MemoryCards/Savestates` 到 `/media/roms/SAVES/ps2`、语言 zh-CN、手柄映射等）。
2. **无论是否重建**，都调用 `ps2-apply-fixed-settings.sh` 把上述大屏/全屏/手柄三组键写回（幂等；其他键/注释/顺序保留；缺键插入对应 section）。
3. 之后原有逻辑：`Z4OS_PS2_RENDERER` 显式覆盖（仅调试）、无卡时 MemoryCards/Savestates 回退 `/data`、`z4watch` 启动。
4. `Z4OS_PS2_CONFIG_ONLY=1`：只做上面的配置恢复/写回后退出（不启动 ARMSX2），用于自检。

## 文件
- `PCSX2.ini.template` — 通用默认模板（NGP45H `3464144c…`；不含任何机器专属密钥）
- `ps2-fixed-settings.ini` — 三组固化键 overlay
- `ps2-apply-fixed-settings.sh` — POSIX sh+awk 合并器（BusyBox 可用；幂等）
- 部署路径：`/apps/emulators/ps2/`（`apps-payload.txt` 已列三个文件）；launcher `system/device/launchers/run_ps2.sh` → `/apps/emulators/ps2/run.sh`

## 更新方式
改 `ps2-fixed-settings.ini` 即可（下一批 payload/部署生效）；若模板更新，替换 `PCSX2.ini.template`（md5 记于 `ps2-config/README-记录.md`）。用户其他设置（非这三组）一旦改过并正常退出，下次启动不会被模板覆盖（仅 overlay 三组写回）。
