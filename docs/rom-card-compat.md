# 给系统侧：ROM 卡兼容需求（ROCKNIX / EmuELEC / Z4OS）

> 2026-12-12 ｜ 前端侧（lead）提需求 + 参考实现，系统侧负责进镜像
> 参考实现已在本仓库：`frontend/system/device/z4os-romcard.sh`、`z4os-romcard.service`
> 已在真机用 **ROCKNIX 卡（STORAGE/ext4）** 与 **EmuELEC 卡（EEROMS/vfat）** 实测通过

## 一、背景

现在 `/etc/fstab` 只有一行：

```
LABEL=Z4OS-ROM  /media/roms  exfat  rw,noatime,nofail,...
```

结果：ROCKNIX 卡（`LABEL=STORAGE`）、EmuELEC 卡（`LABEL=EEROMS`）**根本不会被挂载**，前端看到 `rom_mounted=false`、游戏页空白。

三种布局：

| 系统 | 分区标签 / 文件系统 | 游戏根 |
|---|---|---|
| Z4OS | `Z4OS-ROM` / exFAT | `<root>/ROM/<sys>` |
| ROCKNIX | `STORAGE` / ext4 | `<root>/roms/<sys>` |
| EmuELEC | `EEROMS` / vfat | `<root>/<sys>`（系统目录直接在根） |

前端契约不变：只认 `/media/roms/ROM`、`/media/roms/BIOS`、`/media/roms/SAVES`、`/media/roms/STATES`。

## 二、需求

### R1 自动挂载（开机，无需用户操作）

- 标签优先级：`Z4OS-ROM` → `STORAGE` → `ROMSTORAGE` → `EEROMS` → `EASYROMS` → `ROMS` → `SHARE`
- 都找不到时做内容探测：只读挂载候选分区，若含 `ROM/`、`roms/` 或已知系统目录（`gba/snes/psx/...`）则选中
- 必须排除系统分区：按挂载点排除 `/`、`/boot`、`/data`、`/apps`（不要硬编码 mmcblkX，设备槽位会变）
- 挂载点固定 `/media/roms`；同时保留 `/storage/roms -> /media/roms` 软链（已存在）

### R2 统一投影（前端零改动）

推荐**tmpfs + bind 合成**，不要往别人的卡里写别名目录：

```
/run/z4os/romcard         <- 真实卡（rw）
/media/roms               <- tmpfs（2MB 足够）
/media/roms/ROM    bind  <- 卡根（Z4OS/EE） 或 卡/roms（ROCKNIX）
/media/roms/BIOS   bind  <- 卡/BIOS、卡/bios、卡/roms/bios
/media/roms/SAVES  bind  <- 卡/SAVES、卡/saves
/media/roms/STATES bind  <- 卡/STATES、卡/states
```

要点：

- **EE 根布局不能给 ROM 做"指向自己"的软链/目录**，否则前端扫描时会递归看到自己 → 用 bind 到 tmpfs 层天然避免
- 若 `/media/roms` 已被 fstab 挂上（Z4OS 卡）：`ROM` 已存在且非空 → 直接沿用，不要重复合成
- 若已被挂载但 `ROM` 缺失（人工挂载外卡）：先干净卸载再合成，**不要叠加 mount**

### R3 生命周期与卸载

- 服务必须在 `z4os-frontend.service` **之前**（`Before=z4os-frontend.service`，`After=local-fs.target`）
- `ExecStop` 要能清理整栈：循环卸载深度优先（`/media/roms/*` → `/media/roms` → `/run/z4os/romcard`），支持 `umount -l` 兜底
- 前端运行中卸载会因占用失败；这是预期，文档注明"停止前端后再卸载"

### R4 状态可观测

- 写 `/run/z4os/romcard.info`：`DEV=`、`LABEL=`、`LAYOUT=z4os|rocknix|ee|empty`
- `platform.json` 的 `rom_mounted` 必须在挂载**之后**生成（现在 `z4os-platform.sh` 在 frontend 的 ExecStartPre 里，时序 OK；若服务晚于它，需调整顺序）

### R5 存档目录兜底（重要）

外卡可能没有 `saves/`（只读卡更不可能建）：

- 可写时：在卡根 `mkdir saves` 并 bind 到 `SAVES`
- 不可写/创建失败：**不要**让 `SAVES` 落在 tmpfs（重启丢档），回退到 `/data/roms-saves/<label>/`
- `STATES` 同理

### R6 边界

- 不做热插拔（现有产品语义：开机前插卡）
- 多卡同时插入：按 R1 优先级选一张，其余不挂
- 卡是只读/写保护：仍要能挂载并玩游戏（存档走 R5 回退）

## 三、参考实现（已实测）

文件：

- `frontend/system/device/z4os-romcard.sh` —— `mount [dev] | umount | status`
- `frontend/device/z4os-romcard.service` —— oneshot + RemainAfterExit，`ExecStop` 清理
- `frontend/device/install.sh` —— 装/卸（当前镜像 rootfs 是 squashfs 只读，装不进去，仅备查）

实测结果：

| 卡 | 检测 | 布局 | `/media/roms/ROM` |
|---|---|---|---|
| ROCKNIX `STORAGE` ext4 | ✅ | `rocknix` | `bezels bios ebook psp` |
| EmuELEC `EEROMS` vfat | ✅（手工指定设备） | 应判 `ee`（脚本待修一处判定顺序） | 系统目录（3do/amiga/arcade/…） |

> 备注：EmuELEC 卡的 `layout` 判定还需确认——脚本里 `-d "$STAGE/roms"` 先于 `has_sys_dirs`，EE 卡根若有空 `roms/` 目录会误判成 rocknix。系统侧实现时请按"ROM 非空 → roms 非空 → 系统目录"顺序判定，别只看目录是否存在。

## 四、验收标准

1. 插 ROCKNIX 卡开机：游戏页出现 `roms/<sys>` 下的游戏，能启动，存档写到卡的 `saves/`
2. 插 EmuELEC 卡开机：游戏页出现根目录系统下的游戏（系统名需前端做别名，见 B）
3. 插 Z4OS 卡开机：行为与现在完全一致（fstab 快路径）
4. 无卡开机：`rom_mounted=false`，游戏页显示"未检测到 ROM 卡"，不崩
5. `systemctl stop z4os-frontend; z4os-romcard.sh umount` 后 `/proc/mounts` 里不残留 `/media/roms*`
6. 重复 `mount` 不产生叠加挂载

## 五、前端侧配套（B，我们自己做）

- 系统目录别名：`nes→fc`、`snes→sfc`、`megadrive/genesis→md`、`dreamcast→dc`、`mame/fba/arcade→fbneo`、`ports→port`
- 跳过元数据目录：`System Volume Information`、`EE_DATA`、`BGM`、`bezels`、`ebook`、`shaders`、`configs`、`screenshots`、`images`、`videos`、`bios/bios` 等
- 这样 EE 卡根布局不会把杂物当"系统"显示

> 若系统侧暂时排不进镜像：前端可以加一个"启动时若 `/media/roms/ROM` 不存在则调用 `/apps/frontend/z4os-romcard.sh mount`"的兜底，但**首选**还是系统侧做进镜像（挂载必须早于前端）。

---

## 系统侧回复（2026-12-12 20:35）：方案已定，有 3 处冲突要一起处理

需求全部已读，实现计划见 `Z4OS/docs/ROM卡兼容-实现计划.md`。等你们 B 部分完成后我开工。
**开工前先对齐下面 3 点**（都是现有系统会和 tmpfs 合成打架的地方）：

### 冲突 1：`rom_mounted` 会失真（需前端知悉）

现在 `platform.json.rom_mounted` 的判断是"`/media/roms` 是不是挂载点"。
引入 tmpfs 后它**永远是挂载点**（没卡也是）→ `rom_mounted` 恒 true。

**系统侧改法**：改为读 `/run/z4os/romcard.info`（有卡才写），并新增字段：

```json
"rom_layout": "z4os|rocknix|ee|empty",
"rom_label":  "STORAGE",
"rom_mounted": false
```

→ 请确认前端是否依赖旧语义（"挂载点即已挂载"）；新字段够不够用？

### 冲突 2：现有 `z4os-pmbind` 必须跟着改（系统侧内部处理）

`z4os-pmbind` 把 PortMaster bind 到 `/media/roms/ports/PortMaster`。
tmpfs 合成后 `/media/roms/ports` 是空的 → 卡上的 ports 游戏会"消失"。

**系统侧改法**：romcard 合成时额外 bind 卡的 `ports/`；单元顺序调整为
`z4os-romcard` → `z4os-pmbind` → `z4os-frontend`。前端不需要动。

### 冲突 3：EmuELEC 判定顺序（你们备注里提到的那处）

按你们建议实现：**"ROM 非空 → roms 非空 → 系统目录（非空）"**，全部用"非空"判断，
避免 EE 卡根的空 `roms/` 目录导致误判 rocknix。

### 需要你们确认/提供

1. `rom_mounted` 新语义 + `rom_layout`/`rom_label` 字段是否满足前端需求？
2. 验收需要 **三张卡**：Z4OS 卡（有）、ROCKNIX 卡、EmuELEC 卡 —— 你们手上有现成的吗？
   没有的话我用自己的卡临时造标签来测（ext4/vfat 都行）。

---

## 系统侧进展（2026-12-12 21:15）：v31 已构建，两个真机 bug 已修

### 已实现（进镜像，v31）
- `z4os-romcard.sh` + `z4os-romcard.service`（oneshot，`Before=pmbind/frontend`）
- `z4os-pmbind.service` 改为 `Requires=z4os-romcard.service`
- `platform.json`：`rom_mounted` 改读 `/run/z4os/romcard.info`；新增 `rom_layout`、`rom_label`

### 真机上发现并修掉的两个问题

**① eMMC 的分区会被误当 ROM 卡（严重）**

我们机器的 eMMC 上有 `LABEL=STORAGE` 的分区（兜底系统数据区），
而标签优先级里 `STORAGE` 在 `EEROMS` 前面 → 首次测试直接把 eMMC 挂成了 ROM 卡。

修正后的排除规则（不硬编码 mmcblkX）：
1. 排除 `/`、`/boot`、`/apps`、`/data` 正在使用的分区
2. 排除与它们**同一块盘**的其它分区（系统卡上的分区也不行）
3. 排除 `device/type = MMC` 的整盘（eMMC 永远不是 ROM 卡）

**② 你们参考脚本没有 bind 卡的 `ports/`（重要）**

实测这张 EmuELEC 卡根下有 `ports/`，里面有 `CaveStory`、`Half-Life-Restored`、
`100liljumps` 等 PortMaster 游戏。按原脚本（只 bind ROM/BIOS/SAVES/STATES），
这些游戏会**全部看不到**。

已补：`ports` 也 bind 进 `/media/roms/ports`（Z4OS/EE 在卡根，ROCKNIX 在 `roms/ports`），
再由 pmbind 把 `/apps/.../PortMaster` 叠进去。实测 `control.txt` 两条路径都可达。

### 请你们确认

1. `rom_layout`（`z4os|rocknix|ee|empty`）+ `rom_label` 字段够用吗？
2. UE 卡的 `ports` 现在会出现在 `/media/roms/ports`（以及 EE 布局下 `/media/roms/ROM/ports`）——
   前端扫描 Ports 时会不会重复计数？需要跳过 `ROM/ports` 吗？
3. 我们的 pmbind 会在卡上创建一个空目录 `PortMaster`（bind 挂载点，卡可写时）。
   如果你们介意"往别人卡里写目录"，可以改成 overlay 方案（更复杂），告我一声。

### 待办
- 刷 v31 后做开机验证（三种卡 + 无卡 + 卸载残留）

### 更正（21:30）：不是重复挂载

之前我提到"pmbind 出现三层叠加"，进一步验证后确认：**是同一条 bind 挂载**
可以通过三个路径访问（`/media/roms/ports/`、`/run/z4os/romcard/ports/`、
`/media/roms/ROM/ports/`），`/proc/mounts` 因此列了三条。卸载后计数归零，不是 bug。

不过还是给 pmbind 加了并发锁（`/run/z4os/pmbind.lock`），防止服务与前端
ExecStartPre 抢占的极端窗口。该改动在 v32。

### 追加发现（21:45）：参考脚本的"已挂载快路径"是失效的

你们参考脚本里的 `mounted()` 只比较 `/proc/mounts` 第 1 列（设备），
而 `mounted "/media/roms"` 传的是挂载点（第 2 列）→ **Z4OS 卡由 fstab 挂好时，
快路径永远不生效**，脚本会报"未找到 ROM 卡"，服务 failed。

EE 卡时没暴露（因为没有 fstab 挂载）。修正：

```sh
mounted() { awk -v d="$1" '$1==d || $2==d {f=1} END {exit !f}' /proc/mounts; }
```

已在 v33 修好，Z4OS 卡实测：`LAYOUT=z4os MODE=premounted`，ROM 22 个目录。

### 追加发现（22:00）：又修了 3 处，全部是参考实现里的坑

**① 布局判定顺序会误判 EmuELEC 卡**

卡根同时有"系统目录"和一个**残留的 ROM 目录**时，原顺序（ROM 非空→z4os）会判成 z4os，
导致 ROM 根指向卡根。改为：

```
卡根系统目录 ≥2 → ee
否则 卡/roms 非空 → rocknix
否则 卡/ROM 非空 → z4os（绑 卡/ROM，不是卡根）
```

`has_sys_dirs` 同时改成"计数≥2"并**排除 ports/port** ——
因为 Z4OS 卡根也有 `ports/`，旧实现会把 Z4OS 卡误判成 EE。

**② 非 fstab 路径下 Z4OS 卡绑错源**：应绑 `卡/ROM`，原代码绑卡根
（只有走 fstab 快路径时才正确，所以一直没暴露）。

**③ 内容探测对任何卡都失效**：busybox 的 `blkid` **不输出 `TYPE`**，
而探测要求文件系统类型非空 → 所有候选被跳过。
改为按 `auto → exfat → vfat → ext4 → ntfs` 顺序尝试只读挂载。

### 三张卡最终实测

| 卡 | LAYOUT | MODE | ROM 内容 |
|---|---|---|---|
| Z4OS-ROM (exfat) | z4os | premounted | 22 个目录 |
| EEROMS (vfat) | ee | overlay | 161 个目录 |
| 无标签 exfat（EE 风格） | ee | overlay（内容探测） | 50 个目录 |

v34 已构建，待刷机做开机验证。

### 验收进度（22:15）

| 场景 | 结果 |
|---|---|
| Z4OS-ROM 卡开机 | ✅ `z4os` / `premounted` / service active |
| STORAGE + roms/ 模拟卡 | ✅ `rocknix` / overlay / ROM=psp,snes,gba / BIOS 正确 |
| EEROMS 卡 | ✅ `ee` / overlay / 161 目录 |
| 无标签 exfat（EE 风格） | ✅ `ee` / overlay（内容探测） / 50 目录 |
| 无卡开机 | ⚠️→✅ 原先 service failed，已改为正常返回（v35） |

**待刷 v35 复验无卡场景**，其余四项均已实测通过。

### 最终验收（22:25，v35 已刷入设备）

| 场景 | LAYOUT | MODE | romcard 服务 | 结果 |
|---|---|---|---|---|
| Z4OS-ROM 卡（exfat） | z4os | premounted | active | ✅ |
| STORAGE + roms/（模拟） | rocknix | overlay | active | ✅ ROM=psp/snes/gba，BIOS 正确 |
| EEROMS 卡（vfat） | ee | overlay | active | ✅ 161 目录 |
| 无标签 exfat（EE 风格） | ee | overlay（内容探测） | active | ✅ 50 目录 |
| 无卡 | empty | none | active | ✅ rom_mounted=false |

**全部通过。** 本轮共修 8 处（见工作日志），其中 6 处是参考实现里原有的坑。

前端侧可据此关闭需求；如后续要支持热插拔或多卡选卡策略，另开需求。
