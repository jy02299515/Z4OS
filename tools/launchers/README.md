# Z4OS launchers（KMS 组自有 launcher 的 tracked canonical 源；7 个 launcher + 共用库）

> 2026-12-24 新增。配合 Moonlight per-model 配置机制化 + 统一显示栈判断。
> **只改这里，再运行 `sync-to-apps.sh` 同步到 `apps/emulators/`**；`apps/` 是 `.gitignore` 的运行时/发布载荷。CI/提交前跑 `sh tools/launchers/sync-to-apps.sh --check`，防源/载荷漂移。

## 目录（tracked canonical）

```
tools/launchers/
  README.md
  sync-to-apps.sh             canonical → apps/emulators 复制 / --check / --list
  lib/z4os-stack.sh           7 launcher 共用：Z4OS_STACK → SDL_VIDEODRIVER
  lib/z4os-saves.sh           3DS/DC/SS/Dolphin 即时存档共用：有卡→ROM 卡软链 / 无卡→/data
  moonlight/
    moonlight-config.sh       Moonlight 配置 seed/migrate + 按 platform screen.w/h 派生 /run
    moonlight.conf.in         **无 width/height** 的模板（首次 seed /data/moonlight/moonlight.conf）
    run.sh                    规范 Moonlight 启动器（调用共享栈库 + config helper + z4watch）
    z4os-app/run.sh           软入口 stub：exec /apps/emulators/moonlight/run.sh
  ons/run.sh, ons.sh
  krkr2/run.sh
  nds2/run.sh
  renpy/run.sh
  tests/
    test-stack.sh             Z4OS_STACK 映射 / 回退 / renpy 覆盖
    test-saves.sh             存档切卡：有卡迁移/软链/幂等、无卡回落、断链修复
    test-moonlight-config.sh  迁移/派生/幂等/换屏/缺 platform/自定义保留
    test-launchers.sh         source lib、无内联 Z4OS_STACK if、stub、sh -n
    test-soft-entry.sh        host 集成：内置 Moonlight 唯一 + 旧卡精确 Moonlight skip + 旧卡 PortMaster 保留（需已 build host frontend + sudo；无权限自动 SKIP）
```

映射（`sync-to-apps.sh` 逐字节同步，`apps/emulators/<rel>` 对应 `tools/launchers/<rel>`）：
`lib/z4os-stack.sh`、`lib/z4os-saves.sh`、`ons/run.sh`、`ons.sh`、`krkr2/run.sh`、`nds2/run.sh`、`moonlight/run.sh`、`moonlight/z4os-app/run.sh`、`moonlight/moonlight-config.sh`、`moonlight/etc/moonlight.conf.in`、`renpy/run.sh`。

> 另外：3DS/DC/SS/Wii/PS2 的 tracked 参考副本在 `system/device/launchers/run_{azahar,flycast,ymir,wii,ps2}.sh`，当前与 `apps/emulators/` 逐字节一致；改对应 apps 版后请同步该副本（`z4os-saves.sh` 也被这些 launcher source）。

**已退役**：`apps/emulators/moonlight/etc/moonlight.conf`（旧的固定 1024×768 全局默认）不再打包。设备上旧文件由 Moonlight 首次运行的 helper 迁移到 `/data/moonlight/moonlight.conf` 并留 `.legacy.bak` 后才可移除；`sync-to-apps.sh --check` 会报告它若仍在 apps 载荷中。

## 共享栈契约（`lib/z4os-stack.sh`）

- 权威：supervisor 通过 `Z4OS_STACK` 传入的真实栈名。
  - `sway | wayland | wayland-input | cage` → `SDL_VIDEODRIVER=wayland`
  - `kms | kmsdrm | weston | 其它` → `SDL_VIDEODRIVER=kmsdrm`
  - `Z4OS_STACK` 未设置时，兜底读 `/run/z4os/platform.json` 的 `video_mode`（`wayland`→wayland、其它→kmsdrm）。
- **注意**：`platform.json` 的 `video_mode` 是归一化值（sway/cage/wayland 都写 `"wayland"`），不能当活跃栈名；`video_modes` 仅为能力列表。本批不要求新增 `platform.stack`。
- 7 个 launcher：`ons/run.sh`、`ons.sh`、`krkr2/run.sh`、`nds2/run.sh`、`moonlight/run.sh` 调 `z4os_stack_sdl_video`；`renpy/run.sh` 用 `z4os_stack_is_wayland` 且保留 `Z4OS_RENPY_VIDEO` 显式覆盖优先；`moonlight/z4os-app/run.sh` 为 stub（间接用同一路径）。

## 存档切卡契约（`lib/z4os-saves.sh`）

- 3DS（Azahar）、DC（Flycast）、SS（Ymir）、Dolphin 即时存档（StateSaves）共用：`z4os_save_link <内部路径> <卡上路径> [标签]`。
- 有卡（`platform.json` `rom_mounted=true` 且 `/media/roms/SAVES` 存在）：首次把内部已有内容搬到卡（`cp -a`，失败退回 `cp -r`；都失败保留内部不切），内部路径变成指向卡目录的软链（幂等）；无卡：拆软链、内部建真实目录，新存档回落 `/data`（卡上旧数据不动）。
- ROM 卡是 exFAT 不能建软链：软链建在内部 ext4 指向卡目录（同 Dolphin GC/Wii、PS2 memcards/sstates）。
- 调用点：3DS `SAVES/3ds/data`、DC `SAVES/dc/data`、SS `SAVES/saturn/ymir`、Dolphin `SAVES/dolphin/states`；PS2/Dolphin GC/Wii 仍走各自原有切换逻辑。
- 旧 libretro 时代的 `SAVES/dc/*.srm`、`SAVES/saturn/*.srm` 是历史存档，现独立版不读取；不要删，保留在卡上。
- 测试：`sh tools/launchers/tests/test-saves.sh`（`Z4OS_PLATFORM_JSON`/`Z4OS_SAVES_ROOT` 为 host 测试钩子）。

## Moonlight per-model 配置

- **模板**：`moonlight.conf.in`（无 width/height）；打包不再带某机型默认分辨率。
- **用户配置**：`/data/moonlight/moonlight.conf`
  - 首次 `--ensure`/`--seed`：若 `/apps/emulators/moonlight/etc/moonlight.conf` 尚存 → **先迁移**到 `/data`（保留 address/fps/bitrate/app 等自定义；去掉旧 width/height）并复制原样到 `/data/moonlight/moonlight.conf.legacy.bak`；否则从模板 seed。**不依赖部署顺序**。
  - 之后 helper **绝不改写**用户文件（`--ensure` 只读它）。
- **每次启动派生**：`/run/z4os/moonlight.conf` = 用户配置去掉 width/height + 托管 `width = screen.w`、`height = screen.h`（读 `/run/z4os/platform.json`）。
  - 原子写（tmp+mv）；输入相同 → 字节/mtime 不变（`cmp` 相同不重写）。
  - 换机型/换卡：`/run` 每次按当前 platform 重建；用户 `/data` 配置不动。
  - `platform.json` 缺失或 `screen.w/h` 非法：打印明确 WARNING，回退复制用户配置原样为生效配置（**不注入 1024×768**）；`/data` 也不写。
- **只派生 width/height**；fps=30 / bitrate=2500 / FEC 等调优与用户自定义保留。`Z4OS_MOONLIGHT_CONF` 可覆盖生效配置路径（调试/测试）。
- **迁移部署顺序**：先部署新 helper/run.sh（旧 `etc/moonlight.conf` 尚在）→ 首次运行/`--ensure` 完成迁移与 `.legacy.bak` → 之后旧 `etc/moonlight.conf` 可移除（本载荷已不打包）。旧 AIS 634B / NGP 283B / XF 人工 1280×720 配置均由现场首次运行保留自定义键。

## 软入口（frontend 内置）

- `frontend/src/apps_scan.c::scan_softs()` 新增内置 **Moonlight** 条目：`label="Moonlight"`, `sub="PC 串流"`, `script="/apps/emulators/moonlight/run.sh"`, `needs="kms"`, `icon="/apps/emulators/moonlight/z4os-app/icon.jpg"`。
- `scan_apps_dir("/media/roms/APPS")`：**仅当内置 Moonlight 已注册、且旧卡条目 label 精确等于 `Moonlight`** 才跳过并 log；旧卡 `PortMaster`/`OldBits` 等与内置同名条目**不参与抑制、保持原并存行为**；其它 APPS 不误伤；旧 `/media/roms/APPS/Moonlight/run.sh` 无论多旧**永不执行**；旧目录不删。`tests/test-soft-entry.sh` 专测此回归。
- 软入口模板 `apps/emulators/moonlight/z4os-app/`（config.json/icon.jpg/run.sh stub）；内置条目不再依赖 ROM 卡外部文件，也无需写卡/挂载/同步。

## 测试 / 同步

```sh
sh tools/launchers/tests/test-stack.sh
sh tools/launchers/tests/test-saves.sh
sh tools/launchers/tests/test-moonlight-config.sh
sh tools/launchers/tests/test-launchers.sh
sh tools/launchers/tests/test-soft-entry.sh   # 可选：需已 build frontend/app 与 sudo；否则 SKIP
sh tools/launchers/sync-to-apps.sh --check
```

`tests/test-moonlight-config.sh` 覆盖：旧配置迁移+备份、用户键保留、1024×768 与 1280×720 派生、幂等（md5/mtime）、换 platform 重派生、用户手写 width/height 被覆盖但用户文件不动、platform 缺失/非法警告回退且不注入 1024、新装模板 seed、`--seed` 不渲染/不改用户、legacy 备份不被后续覆盖。

## 部署/法务备注

- 本目录为自有脚本/工具的 tracked canonical（GPL-3.0，与 Z4OS 一致）；`apps/emulators/` 为发布载荷副本。
- 系统侧无需改 supervisor / platform.json（`Z4OS_STACK` 已由 supervisor 传入；`video_mode` 仅兜底）；如未来要纯 platform 区分 sway/cage，可另议 `stack` 字段。
- 历史 README/发布说明中“XF 手工改 1280×720 / 软入口要用 sway 条件脚本”的口径由本批替代。
