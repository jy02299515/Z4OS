> **2026-12-24 更新（系统内入口 + 源码位置）**
> - **首选入口：其他 → eMMC 工具**（`/apps/emmc-install/run.sh`，`needs=kms`，`id/system=emmc`；由 frontend `launch_script_as()` 写入 launch.json，supervisor 特例放行 kms）。不再依赖 ROM 卡 `APPS/Z4OS-EMMC-Install/`；单卡机型（AIS）也可用。
> - **规范源码在本目录 `tools/emmc-install/`**（tracked，GPL-3.0）：`src/`（含 emmc_gpt.c / z4os_emmc_install.c / tests）、`build.sh`、`README.md`、`run.sh`、`config.json`、`icon.jpg`。`apps/emmc-install/` 是运行时/发布载荷（含编译产物 `z4os-emmc-install` 与 `validation/`；其 src/README 为同步副本）。
> - 构建：`bash tools/emmc-install/build.sh` → 输出 `apps/emmc-install/z4os-emmc-install`（`OUT=` 可覆盖）。
> - **`run.sh` 日志/控制台在冻结期间只写 `/run/z4os`（tmpfs）**：工具日志 `/run/z4os/emmc-install.log`、console `/run/z4os/emmc-install.console.log`；解冻 + `/boot` remount rw 后才复制到 `/data/logs/emmc-install.log` 并把 console 追加 `/data/logs/game.log`（2026-12-24 晚修复：不能写 `/data`，否则工具 FIFREEZE 后自己写日志死锁）。
> - **AIS 扩展 TF 卡**：GPT 校验放宽——标准 4 分区 + 布局区外附加分区（p5 `Z4OS-ROM`）允许；克隆时过滤额外分区，eMMC 目标仍只有 boot/system/apps/data 4 分区；布局区内未知分区仍拒。

# Z4OS eMMC 工具（写入 / 备份 / 还原）— 系统内「其他 → eMMC 工具」

内置 eMMC 的兜底快照工具，**主界面 3 个选项**：
1. **写入系统到 EMMC** —— 把当前 TF Z4OS 完整写入内置 eMMC 作为兜底快照（整盘回读校验 + eMMC 尺寸 GPT 适配）
2. **备份 EMMC 系统到 ROM 卡** —— 把 eMMC 内**原系统整盘**（任意系统/分区布局）备份成 ROM 卡镜像（SHA-256 校验）
3. **还原备份系统** —— 把 ROM 卡整盘镜像原样写回 eMMC（要求容量与备份完全一致）
工具随系统集成在 `/apps/emmc-install/`：前端 **其他 → eMMC 工具** 为首选入口（`launch_script_as()` 写 `id/system=emmc, needs=kms`，supervisor 特例走 kms 栈）。
不再依赖 ROM 卡 `APPS/Z4OS-EMMC-Install/`；旧的 ROM 卡 APPS 软入口若仍存在会被软件页扫描到（兼容，但**非主路径**，可删除）。

> **定位：eMMC = TF 系统的兜底快照。** 以后日常修改/启动仍在 **TF 系统卡** 上进行（插着 TF 时会优先从 TF 启动）；eMMC 只用于**兜底/验收**（当前 eMMC 是 2026-12-19 23:24 验收成功的 TF 快照）。**TF 上的后续修改不会自动同步到 eMMC**——需要刷新兜底时，插着 TF 启动并再运行本工具即可。

> 参考实现：`rf45-emmc-full-install-20261117`（RF45/EmuELEC 同类工具）——
> 这里按 Z4OS 的 4 分区布局（boot / system / apps / data）与无 Python 的 Buildroot 环境重写为纯 C + SDL2 KMSDRM UI。

## 多机型（V67 / Pocket AIS 输入归一化）

- V67 起系统侧 `z4os-inputnorm` 把 Pocket AIS 的 `rk3562-joystick` 归一化成与 NGP45H 一致的虚拟 `retrogame_joypad`（同键码/同 ID/同轴；AIS 上 event3）+ `z4os-keys`（KEY_ESC 返回键，event4）；`platform.json` 给出 `input.gamepad/power/volume`（AIS：event3/event0/event1）。
- 本工具**输入路径优先读 `/run/z4os/platform.json` 的 `input.gamepad`**（缺省 event3、再 fallback event2），不写死节点；A/B/方向键码与 NGP45H 相同 → 两个机型通用。
- **V67 TF 布局**：TF 卡（如 60,698,624 扇区）上 GPT 只描述 3.77GiB 标准布局（备份 GPT 在 LBA 7,733,247；卡其余空间不在 GPT 内）。工具已同时兼容旧"整卡 GPT"与 V67 紧凑 GPT；克隆/回读固定 3.77GiB。

---

## 用法（主界面 3 选项）

进入前端 **其他 → eMMC 工具**（首选系统内入口；旧 ROM 卡 APPS 软入口仍兼容但非主路径；旧称「写入 eMMC」）→ 出现主界面（标题下无说明；底部 A 进入 / B 退出）：`① 写入系统到 EMMC / ② 备份 EMMC 系统到 ROM 卡 / ③ 还原备份系统`。
**十字键上下选择，A 进入，B 返回前端**（在子页面 B 返回主菜单）。

> 三个任务都要求：**从 TF 系统卡启动**（eMMC 离线）、**插好 ROM 卡**、**接上外接电源**；预检页实时显示电源/容量/检查结果（未接外接电源时 A 不可用，接上后自动变绿）。
> 正式开始前：**按 A 进入确认页 → 再次按 A 上膛 → 按住 A 1.5 秒**（提前松开或按 B 取消）。

### ① 写入系统到 EMMC（TF → eMMC，Z4OS 兜底快照）
1. 主菜单选 **① 写入系统到 EMMC** → 预检页（源 = 当前 TF Z4OS；目标 = 内置 eMMC）
2. **按 A → 再次确认 → 按住 A 1.5 秒**开始写入
3. 6 阶段：验证系统 → 冻结数据 → 写入 eMMC → 刷新缓存 → 整盘校验 → 适配并检查 GPT；全程真实进度，不可取消
4. 成功后：eMMC 即成为 TF 系统的**兜底快照**。**日常继续用 TF 卡启动与修改**（插 TF 自动优先 TF）；需要验收/兜底时才 **A 关机 → 拔 TF 系统卡 → 开机从 eMMC 启动**（ROM 卡可保留）；按 B 返回主菜单
5. TF 后续修改**不会自动同步** eMMC；刷新兜底时插 TF 启动再跑一次 ①（全量写入+校验）
6. 失败：B 返回主菜单（TF 未被修改）；**不要从 eMMC 启动**，保持 TF，可重跑 ①

### ② 备份 EMMC 系统到 ROM 卡（通用整盘镜像，原 EMMC 任意系统）
1. 插着 TF 启动（eMMC 离线；**不要从 eMMC 启动**），插好 ROM 卡、接外接电源
2. 主菜单选 **② 备份 EMMC 系统到 ROM 卡** → 确认页显示 eMMC 实际容量、备份文件、已有备份、ROM 可用空间
3. **按 A → 再次确认 → 按住 A 1.5 秒**开始
4. 5 阶段：验证系统 → 读取 EMMC 并写入备份 → 校验备份 → 写入元数据 → 完成检查
5. 成功后：`/media/roms/EMMC-BACKUP/emmc-system.img` + `emmc-system.info`（format v2：bytes/emmc_sectors/sha256/created）
   - 备份到 **eMMC 整盘原始字节**：任意系统 / GPT / MBR / 分区布局都能备份（不要求是 Z4OS，不解析分区表）
   - 先写 `.tmp` → 回读 SHA-256 校验 → 写元数据 → 全部通过才替换旧备份；**失败/中止旧备份保持不变**，临时文件清理
   - 旧备份存在时需同时容纳新旧备份（ROM 卡剩余空间需 ≥ 新备份 + 旧备份 + 256MiB）
6. 成功后 A 返回主菜单 / B 返回前端；备份在 ROM 卡上，可拷到 PC 保存

### ③ 还原备份系统（ROM 卡整盘镜像 → eMMC，任意原系统）
1. 插着 TF 启动（eMMC 离线），插好带备份的 ROM 卡、接外接电源
2. 主菜单选 **③ 还原备份系统** → 确认页显示备份文件/时间/大小（bytes·源 eMMC 扇区）、目标 eMMC 容量、SHA-256 校验说明
3. **按 A → 再次确认 → 按住 A 1.5 秒**开始
4. 6 阶段：验证系统 → 校验备份 → 写入 eMMC → 刷新缓存 → 整盘校验 → 完成检查
5. **安全判据**：
   - 备份元数据完整、备份文件大小 == bytes、**备份 SHA-256 与元数据一致**（不通过绝不写 eMMC）
   - **当前 eMMC 容量必须与备份源 eMMC 扇区数完全一致**（整盘 raw 镜像原样写回，不重排 GPT/分区表；容量不同直接拒绝，绝不冒险）
   - `O_RDWR|O_EXCL` 独占 eMMC；整盘写入 → `fsync`+`BLKFLSBUF` → **回读整盘 SHA-256 与备份一致** → 才成功
6. 成功后：eMMC 已还原为备份系统（原系统全部内容，逐字节一致），**TF 未被修改**；可 **A 关机 → 拔 TF → 从 eMMC 启动验证/兜底**；B 返回主菜单

> 三个任务：写入/校验期间**不能取消**（只有断电/致命 I/O/信号才会中止）；页面提示不要断电、不要拔卡。
> 页面进度来自**实际读取/写入/回读字节数**，`fsync` 等落盘等待超过 3 秒会显示"设备仍在处理 I/O…已 N 秒未更新进度"，不伪造进度、不跳 100%。

---

## 它会写什么 / 覆盖什么

- **源**：当前启动的 TF 系统卡 `/dev/mmcblk1`（完整 4 分区，包括 `apps` 已装模拟器与 `data` 设置/存档）。
- **目标**：内置 eMMC `/dev/mmcblk0`，**容量 ≥ 7,733,248 扇区（3776 MiB）即可**——不要求恰好 4G；更大的 eMMC（8G/16G/32G/64G…）同样支持。
- **克隆容量**：3,959,422,976 字节（7,733,248 扇区 = Z4OS 标准布局范围，含引导区、主 GPT、4 个分区与 data）。更大 eMMC 只写这个标准分区范围，**多余空间不动、不分区**；GPT 的备份表/尺寸按实际 eMMC 容量重建到实际盘尾。
- **eMMC 内现有系统与全部数据（无论原来是什么系统）会被完整覆盖、无法恢复**（页面有明确警告 + 按 A 1.5 秒确认）。
- **TF 系统卡不会被修改**（只读它做源；写入期间会短暂冻结 `/data`、`/apps` 并把 `/boot` 挂成只读，结束后恢复）。
- **运行期日志位置**：工具 FIFREEZE `/data` `/apps` 期间，日志与 stdout/stderr **只在 `/run/z4os`**（tmpfs）：`/run/z4os/emmc-install.log`（工具）、`/run/z4os/emmc-install.console.log`（run.sh+工具输出）。**退出/中止并解冻成功后**，run.sh 才复制到 `/data/logs/emmc-install.log`、`/data/logs/emmc-install.console.log` 并把 console 追加到 `/data/logs/game.log`。
  - 写 eMMC 期间 **绝不能**把日志/控制台放 `/data` 或 `/apps`：工具冻结它们后写日志会卡在 `PHASE=1 冻结源数据`（D 状态 `vfs_write/percpu_rwsem_wait`，eMMC 尚未写）。旧 ROM 卡日志在卡上（不被冻结）所以历史版本未暴露；系统内入口改到 `/data` 后暴露，已修复。
  - 若中途直接断电/强制重启，`/run` 日志会丢；`/data` 的副本只在正常退出/中止解冻后生成——以 `/data/logs/emmc-install.log` 或 `/data/logs/emmc-install.console.log` 为准；按 A 关机时 / 克隆后的 eMMC `/data` 可能没有本次日志（克隆发生在日志生成之前）。

### 目标分区布局（eMMC，GPT）

| 分区 | 起始 LBA | 大小 | 文件系统 | 用途 |
|---|---|---|---|---|
| p1 boot | 24576 | 128 MiB | FAT32 | `Image` / dtbs / extlinux |
| p2 system | 286720 | 1152 MiB | squashfs | 只读根 |
| p3 apps | 2646016 | 1792 MiB | ext4 | 模拟器 / 前端 |
| p4 data | 6316032 | 691 MiB | ext4 | 用户数据（存档/配置） |

TF 的 4 个分区正好排到 eMMC 的 `last_usable = 7,733,214`；所以数据布局不变，只需把 GPT 的备份表/尺寸字段改成 eMMC 尺寸。

---

## 备份 / 还原（通用整盘镜像）与三任务的区别

| 任务 | 源 | 目标 | 要求 eMMC 内容 | 是否改 eMMC |
|---|---|---|---|---|
| ① 写入系统到 EMMC | TF Z4OS（标准 4 分区） | eMMC（≥ 3776MiB） | 任意（会被覆盖） | 是（整盘写 3.77GiB + GPT 适配） |
| ② 备份 EMMC 系统到 ROM 卡 | eMMC 整盘（`/dev/mmcblk0` 全部容量） | ROM 卡 `EMMC-BACKUP/emmc-system.img` | **任意系统/布局** | 否（只读） |
| ③ 还原备份系统 | ROM 卡整盘镜像 | eMMC 整盘（**容量必须与备份一致**） | 被备份覆盖 | 是（整盘 raw 写回） |

- **镜像格式（备份）**：完整读取 eMMC 全部扇区（`sectors × 512` 字节；本机 3,959,422,976 字节 / 3.69GiB），**不含** eMMC 独立硬件分区 `mmcblk0boot0/boot1`（通常为空/未使用；本工具不读写它们）。
- **元数据** `/media/roms/EMMC-BACKUP/emmc-system.info`：`format=z4os-emmc-backup-v2`、`bytes=`、`emmc_sectors=`、`sha256=`、`created=`。
- **单备份槽**：新备份成功后才替换旧备份；还原总是使用当前这一份。
- **为什么还原要求容量完全一致**：备份是任意系统的整盘镜像（GPT/MBR/引导区/分区表原样）；不同容量 eMMC 的备份/还原若强行重排分区表，可能让原系统无法启动。因此容量不同直接拒绝（提示备份来自 N 扇区、当前 M 扇区），绝不写。
- **备份大小 = eMMC 实际容量**：更大的 eMMC（8G/16G/32G/64G…）备份文件相应更大，请确保 ROM 卡空间足够（预检/子进程都会检查；空间不足明确拒绝，不写半份）。
- **备份/还原不要求 eMMC 是 Z4OS 布局**：可在其他机器的原系统（如 ROCKNIX 等）上先用 ② 备份原 EMMC，再 ① 写入 Z4OS 作为兜底；要回到原系统时 ③ 还原。①（写入 Z4OS）仍只支持标准 Z4OS 4 分区 TF → eMMC。

## 保护措施（重点）

### A. 写入前：宁可拒绝，不半成功

- **当前系统身份**：`/` 必须是 `/dev/mmcblk1p2`，`/boot`=`mmcblk1p1`、`/apps`=`mmcblk1p3`、`/data`=`mmcblk1p4`；已从 eMMC 启动时拒绝（提示"不能再写 eMMC，请从 TF 启动"）；不是标准 TF Z4OS 布局时拒绝。
- **目标身份**：必须是 `/dev/mmcblk0`，存在 eMMC 的 `mmcblk0boot0/boot1`；**容量 ≥ 7,733,248 扇区（3776 MiB）**（小于最小值拒绝；更大的 eMMC 支持：只克隆标准 3776 MiB 布局范围，GPT 按实际容量重建到实际盘尾，剩余空间不分区）；非只读；不与源同盘。源 TF 也只需 ≥ 该布局范围（不要求源比目标大）。
- **目标空闲**：不被挂载（`/proc/mounts`）、不作 swap（`/proc/swaps`）、无内核 holder（`/sys/block/mmcblk0/holders`）、无其它进程打开（扫描 `/proc/*/fd`）。写入时再以 `open(O_RDWR|O_EXCL)` 独占打开（内核级拒绝挂载/占用）。
- **源 GPT 校验（2026-12-24 放宽）**：保护性 MBR（0xEE+55AA）、主 GPT 头 CRC、备份 GPT 头 CRC、备份 entries 与主表**逐字节相同**、磁盘 GUID 一致、first/last usable 与 TF 实际尺寸匹配、备份 GPT 确实在 TF 盘尾；`boot/system/apps/data` 四个系统分区仍**严格**（必须全在、不重名、起止/大小符合 Z4OS 标准；系统分区改名/改大小/缺失都拒绝）。**布局区外（`first >= Z4OS_LAYOUT_SECTORS`=7,733,248）允许额外分区**（如 **AIS 扩展 TF 卡**：原标准 4 分区 + 盘尾 p5 `Z4OS-ROM`，GPT 备份/`last_usable` 挪到盘尾），这些额外分区不参与克隆；**布局区内未知/重叠分区仍拒绝**。克隆到 eMMC 前会**过滤额外分区条目**（清零并重算 entries CRC）→ eMMC 目标 GPT 仍只有 4 个系统分区（见 C.3/回读校验）。
- **源 TF GPT 支持三种布局**：① 旧版整卡 GPT（备份在 TF 盘尾）；② **V67+ 紧凑 3.77GiB GPT**（`backup_lba=7,733,247 / last_usable=7,733,214`，备份在布局尾；TF 卡其余空间不在 GPT 内、不使用）；③ **AIS 扩展 TF 卡**（标准 4 分区 + 布局区外 p5 `Z4OS-ROM`；GPT 备份/`last_usable` 在盘尾）。克隆/回读固定 3.77GiB；额外分区不写入 eMMC。
- **外部电源**：必须 `ac/online=1` 或 `usb/online=1`；预检页每 300ms 刷新（插电后自动可用）；上膛通过后 spawn 子进程前**再次检查**；子进程写前**第三次检查**。
- **双确认 + 按住 A 1.5 秒**才真正开始；默认不会因为误触 A 直接写。
- **单实例锁** `/tmp/z4os-emmc-install.lock`（pid 归属；持有者已死则自动清死锁；绝不删活进程的锁）。
- **预检与写入之间再复验**：子进程在冻结前重新跑完整预检（源 GPT/目标/占用/电源/独占打开），防预检后状态变化。

### B. 写入中：源稳定、单一写者、可恢复

- **独占目标** `O_RDWR|O_EXCL`；写前用 `BLKGETSIZE64` 再次核对 3,959,422,976 字节、`BLKROGET` 确认非只读。
- **源冻结**：先 `sync()`，再 `ioctl(FIFREEZE)` 冻结 `/data`、`/apps`（TF 的 p4/p3），`/boot`(vfat) 不支持冻结 → `mount -o remount,ro /boot`；`/` 本身 squashfs 只读。这样整个写入 + 回读校验期间源数据不变、不会产生"复制到一半被改"。
  - 任何退出路径（成功/失败/中止/信号/父进程死亡）都会解冻并恢复 `/boot` 为 rw；`run.sh` 的 `trap EXIT` 再做一次兜底解冻。
- **父 UI 进程 + 子安装进程**：子进程 `prctl(PR_SET_PDEATHSIG, SIGTERM)`；父进程死亡/被杀 → 子进程收 SIGTERM → 中止并解冻；父进程正常退出前等待/回收子进程。UI 写入期间不响应 A/B 取消（避免误触造成半写入）。
- **真实进度与落盘提示**：4 MiB 分块 `pread`/`pwrite`，每块更新已写字节数/速度/耗时；`fsync` 等阻塞期间 UI 仍动（独立子进程），>3 秒无进度会显示"设备仍在处理 I/O…"。
- **断电监控**：写入/校验期间持续读 `ac/usb online` 与电池；外接电源丢失会立刻显示红色警告并写日志（继续写入，不中途放弃——中途放弃只会留下未完成的 eMMC）。预检/上膛/子进程启动前无外接电源则直接拒绝。
- **失败/中止语义**：任何 I/O 错误、短读短写、校验不一致、解冻失败都走失败页；失败页明确提示"eMMC 可能未完成，请勿从 eMMC 启动，保持 TF 卡，可重新运行本工具"。**绝不把失败报成成功**。
- **不依赖外部命令做关键写入**：复制/校验/GPT 全在本进程内完成（无 python/dd/cmp 子进程依赖）；只用 `/bin/mount` 做 /boot 只读重挂与 `fsfreeze` 做 run.sh 兜底解冻。

### C. 写入后：真正的成功判据

1. `fsync(eMMC)` → `sync()` → **`ioctl(BLKFLSBUF)` 丢弃目标块设备缓存**（保证接下来回读来自 eMMC 介质，而不是内存缓存）。
2. **整盘回读比对**：重新读 TF 与 eMMC 各 3,959,422,976 字节做 `memcmp`（不只比分区、不只看进度到 100%）；不一致会报**具体字节偏移 + 扇区号**并失败。任何 I/O 错误也失败。
3. **eMMC 尺寸的 GPT 重建**（只在整盘比对通过后做）：
   - 保留源 MBR 引导区字节与磁盘签名；重写保护性 MBR（0xEE，start=1，size=target_sectors-1，保留 0..445 引导代码与 440..443 磁盘签名）。
   - 主 GPT：只保留 `boot/system/apps/data` 4 个系统分区 entries（布局区外附加分区如 AIS p5 ROM 清零；分区 GUID/类型/属性/名字原样）与磁盘 GUID，改 `backup_lba=target-1`、`last_usable=target-34`、`entries_crc`（过滤后重算）并重算头 CRC。
   - 在 eMMC 末尾写入备份 entries（target-33 起）与备份 GPT 头（target-1），条目与主表（过滤后的 4 分区）完全一致。
4. **回读校验目标 GPT/MBR**：生成的 MBR 与预期逐字节一致、主/备 GPT 头 CRC 正确、entries 与**过滤后的源 4 分区**逐字节一致且 CRC 正确、磁盘 GUID/分区 GUID 未变、4 分区起止正确、`last_usable=target-34`、备份 entries 与主表一致。全部通过才显示"写入完成"。
5. **成功页**：明确下一步（A 关机 → 拔 TF 系统卡 → 开机从 eMMC 启动），并提醒 eMMC 原有系统与数据已被覆盖、TF 卡可留作救援盘。

### D. 备份 / 还原的保护

- **备份**：仅 TF 启动（eMMC 离线）；eMMC 未被挂载/swap/holder/其它进程占用、非只读；只读打开 eMMC（`O_RDONLY`），**不修改 eMMC**；先写 `emmc-system.img.tmp`，回读 SHA-256 与读取数据一致、元数据落盘后，才 rename 替换旧备份（失败保留旧备份、清理临时文件）；空间不足/ROM 卡不可写/电源缺失直接拒绝。
- **还原**：仅 TF 启动（eMMC 离线）；`O_RDWR|O_EXCL` 独占 eMMC；先校验备份元数据、文件大小、**备份 SHA-256**（不通过**不写 eMMC**）；要求 eMMC 容量与备份完全一致；整盘写 → `fsync`+`sync`+`BLKFLSBUF` → **回读整盘 SHA-256** 与备份一致；任何失败明确提示"eMMC 可能未完成，勿从 eMMC 启动，保持 TF 卡可重试"；**绝不把失败报成功**。
- **不冻结 TF**（备份/还原只读 ROM 卡/eMMC，不读 TF 数据分区）：TF 系统无需冻结；eMMC 全程离线、不在挂载状态。
- 三个任务共用：AC 三处检查+运行中监控、双确认+按住 A 1.5s、单实例锁、子进程 `PR_SET_PDEATHSIG`、失败不报成功、全程日志。

### 失败/异常后的恢复

- **任何失败/中止**：TF 系统卡都未被修改，继续插着 TF 就能正常启动 Z4OS；保持 TF 插入（会优先从 TF 启动），重新运行本工具即可重试（从头全量写入+校验，不依赖 eMMC 之前的状态）。
- 若中断后怀疑 `/data` 仍冻结、`/boot` 只读：重启一次即可（内核会清掉冻结状态），或手动：
  ```sh
  fsfreeze --unfreeze /data; fsfreeze --unfreeze /apps
  mount -o remount,rw /boot
  ```
  `run.sh` 在工具退出后会自动做这些。
- **不要**在失败/未校验完成后拔掉 TF 卡去从 eMMC 启动；eMMC 可能只有半份数据。

---

## 验证记录（见 `apps/emmc-install/validation/`；2026-12-24 前的记录为历史——当时工具在 ROM 卡 APPS、日志在工具目录；现行入口/日志见上）

- **GPT 模块 host 测试**（真实 TF GPT 头/尾 + 合成源镜像 → 重建 → 回读）：`GPT_TEST_PASS`；`sgdisk -v` 输出 **No problems found**；4 分区与源一致；篡改主 GPT 后的负例被拒绝（`NEG_CRC_OK`）。
- **GPT 放宽 host 测试（2026-12-24）**：用 v79 真实 GPT 合成 **AIS 扩展卡**源（8,000,000 扇区；4 标准分区 + p5 `Z4OS-ROM` start 7,733,248→7,999,966；备份 GPT/`last_usable` 在盘尾）→ `CHECK_SOURCE_OK`/`BUILD_TARGET_OK`/`CHECK_TARGET_OK`/`NEG_CRC_OK`/`GPT_TEST_PASS`；目标 entries **仅 4 分区**（boot/system/apps/data）、CRC 正确；目标 `7,733,248` 扇区（3.77GiB）也 PASS；4 分区源回归 PASS；布局区内未知分区（p5 start 7,000,000）→ `CHECK_SOURCE_FAIL: GPT 出现未知分区（第 5 项，位于 Z4OS 系统布局区内）`。
- **AIS 扩展 TF 卡真机 `--check`（2026-12-24，新二进制）**：`PREFLIGHT_OK src=/dev/mmcblk1 sectors=244277248 dst=/dev/mmcblk0 sectors=7733248 gpt=Z4OS-4part`；`gpt=OK partitions=boot,system,apps,data entries=128 entry_size=128 crc=7a914d54`；`source_gpt_backup=OK primary==backup entries`；`target_idle=OK`；`RESULT=READY`（旧版因 p5 未知分区失败）。
- **保护原语真机实测**（不动数据）：eMMC `O_RDWR|O_EXCL` 打开成功、`BLKGETSIZE64`=3,959,422,976、`BLKROGET`=0、`BLKFLSBUF`=0；`FIFREEZE/FITHAW` 对 `/data`、`/apps` 成功；`/boot remount ro/rw` 成功。
- **真机 `--check`**：`root=mmcblk1p2/boot=p1/apps=p3/data=p4`、源 GPT 与备份一致（entries=128/crc=f8bd816e）、目标 7,733,248 扇区（当前机 eMMC）、未挂载/未占用、电源 READY → `RESULT=READY`。
- **通用性（更大 eMMC）**：host 测试用 **59.5 GiB 目标（124,735,488 扇区，比源 TF 还大）**重建成功 → 回读校验 PASS、`sgdisk -v` 无问题、4 分区不变、剩余 55.8 GiB 空闲；过小目标（7,000,000 扇区）被正确拒绝；UI 增加 `01b-preflight-ok-large-emmc` 预览。
- **真实 KMS 窗口冒烟**：`Z4OS_EMMC_SHOT` 在 kmsdrm 下渲染预检页并保存 BMP（`validation/kms-preflight-live.*`）。
- **界面全状态预览**：`--preview` 生成 **23 张** BMP：主菜单（有/无备份）、写入确认/大 eMMC 确认/无电源/上膛/写入/落盘等待/校验/失败/致命/成功、备份确认（3.69GiB 与 8G eMMC 示例）/还原确认、备份运行/成功/失败、还原运行/成功/失败/无备份致命；见 `validation/*.png`。
- **SHA-256 host 测试**：`test_sha256: OK`（空串 / abc / 长向量 / 1M 个 a）；`validation/sha256-host-test.log`
- **v3 真实备份（2026-12-20 00:05–00:14，TF 启动、eMMC 离线）**：整盘 3,959,422,976 字节 → ROM 卡 `/media/roms/EMMC-BACKUP/emmc-system.img` + `.info`；`BACKUP_COPY_DONE` 445,824ms；回读 SHA-256 一致（`acdb4dd1…`）；`BACKUP_SUCCESS`；`UI exit code=0`；日志 `validation/backup-test.log`、摘要 `backup-test-summary.txt`。通用整盘镜像：不解析 GPT、不限定 Z4OS 布局。
- **v3 真实还原（2026-12-20 00:18–00:28，同一份备份）**：`RESTORE_SUCCESS` 00:28:06；备份 SHA-256 校验 104s → 写 eMMC 338,263ms → 回读校验；独立 `sha256sum /dev/mmcblk0` == 备份 SHA `acdb4dd1…`；GPT 4 分区不变；`UI exit code=0`；前端恢复 active。日志 `validation/restore-test.log`、摘要 `restore-test-summary.txt`。还原为整盘 raw 写回（任意原系统；要求容量一致；不重建 GPT）；本次写回内容与当前 eMMC 相同（v55 快照），未重复拔 TF 冷启动。
- ✅ **真实写入 + 拔 TF 冷启动验收成功（2026-12-19 23:16–23:24）**：
  - 安装日志：`validation/acceptance-emmc-install.log`（完整）、`acceptance-summary.txt`
  - 时间：`INSTALL_CHILD` 23:16:59 开始 → `COPY_DONE` 23:22:31（331,980 ms，3,959,422,976 字节）→ `VERIFY_DONE` 23:24:12（72,827 ms，整盘回读一致）→ `INSTALL_SUCCESS` → 23:24:16 关机
  - 冷启动：`/boot/z4os-boot.log` 显示 `boot=/dev/mmcblk0p1 → 挂载 /dev/mmcblk0p2 → switch_root -> /dev/mmcblk0p2`；/ = `mmcblk0p2`、/boot=p1、/apps=p3、/data=p4；TF 系统卡已拔，ROM 卡在 `mmcblk2p1`；前端 active
  - eMMC GPT：4 分区起止/大小与源一致，磁盘 GUID `6363bc3d-…` 保留；`--check` 从 eMMC 启动时正确拒绝（`当前系统是从内置 eMMC 启动的…`，`check_rc=1`）
  - （历史）完整安装日志当时在 ROM 卡 `APPS/Z4OS-EMMC-Install/emmc-install.log`；本次验收后已把真实日志复制到 eMMC `/data/logs/emmc-install.log`。**2026-12-24 起**工具日志在冻结期间写 `/run/z4os/emmc-install.log`，退出/解冻后复制到 `/data/logs/emmc-install.log`（不再写 ROM 卡工具目录）。
- **日志位置说明（现行）**：完整安装日志以当前 TF 的 `/data/logs/emmc-install.log`（正常退出后生成）+ `/data/logs/emmc-install.console.log` 为准；运行中在 `/run/z4os/`；按 A 关机时 / 克隆后的 eMMC `/data` 可能没有本次日志（克隆发生在日志生成之前）。

---

## 文件

**规范源码（tracked，GPL-3.0）：`tools/emmc-install/`**
```
tools/emmc-install/
  README.md            本文件
  build.sh             交叉构建脚本（默认输出 apps/emmc-install/z4os-emmc-install；OUT= 可覆盖）
  run.sh               系统内启动脚本（/apps/emmc-install/run.sh；KMS 环境；冻结期间日志仅在 /run/z4os，解冻后复制到 /data/logs；兜底解冻）
  config.json          （保留）旧 APPS 软入口/元数据：label=eMMC 工具, needs=kms
  icon.jpg             （保留）旧 APPS 软入口图标；系统内「其他」页不使用图标
  src/
    z4os_emmc_install.c   UI/保护/三任务/复制/校验
    emmc_gpt.c/.h         GPT/MBR 校验（含扩展卡额外分区放宽）与 eMMC 尺寸重建/过滤
    emmc_sha256.c/.h      SHA-256（备份/还原完整性）
    emmc_gpt_test.c       GPT host 测试（真实 GPT 头/尾 → 重建 → 回读）
    emmc_sha256_test.c    SHA-256 host 测试
```

**运行时/发布载荷：`apps/emmc-install/`**（`.gitignore /apps/`；由 apps 包发布；src/README/build.sh/run.sh/config.json/icon.jpg 与 tracked 源保持同步副本）
```
apps/emmc-install/
  z4os-emmc-install    交叉编译的 aarch64 工具（动态链接 SDL2/SDL2_ttf；build.sh 产物）
  README.md build.sh run.sh config.json icon.jpg src/   （与 tools/emmc-install/ 同步）
  validation/          历史验证截图/日志（不进 tracked 源）
```

**系统内入口 / 运行路径**
```
frontend 其他 → eMMC 工具
  → launch_script_as("/apps/emmc-install/run.sh", "kms", "emmc", "emmc")
  → /data/config/launch.json {"id":"emmc","system":"emmc","needs":"kms","rom":"/apps/emmc-install/run.sh"}
  → supervisor read_needs(): system=="emmc" && needs=="kms" → 允许 kms（sway 模式下特例；run_sway 已先 stop_sway）
  → SDL_VIDEODRIVER=kmsdrm z4os-run-game → launch.sh → /apps/emmc-install/run.sh
```
- 日志：运行中 **`/run/z4os/emmc-install.log` + `/run/z4os/emmc-install.console.log`**（冻结期间不写 /data）；退出/解冻后 run.sh 复制为 **`/data/logs/emmc-install.log` + `/data/logs/emmc-install.console.log`**，console 追加到 `/data/logs/game.log`。
- 死锁修复（2026-12-24 晚）：见上「运行期日志位置」；`run.sh` 在启动工具前 `exec >>/run/... 2>&1`，cleanup 先 unfreeze `/data` `/apps` + remount rw `/boot` 再 copy 日志，最后 start idle。
- 旧 ROM 卡 `APPS/Z4OS-EMMC-Install/`（若有）只是历史软入口兼容；不再需要、非主路径，可删。

**备份（放在 ROM 卡根目录，与工具安装位置无关、删工具也不影响备份）**
```
/media/roms/EMMC-BACKUP/
  emmc-system.img       eMMC 整盘镜像（大小 = eMMC 实际容量；本机 3.69 GiB）
  emmc-system.info      元数据（format=v2 / bytes / emmc_sectors / sha256 / created）
```

**构建 / host 测试**（规范源在 `tools/emmc-install/`）
```sh
# 交叉构建：默认输出 apps/emmc-install/z4os-emmc-install（OUT=... 可覆盖；BR=... 可指定 Buildroot output/host）
bash tools/emmc-install/build.sh

# Host GPT 测试（真实 TF GPT 头/尾 + 合成源镜像 → 重建 → 回读）
gcc -O2 -Wall -Wextra -Werror -Wmissing-prototypes -Wstrict-prototypes \
    tools/emmc-install/src/emmc_gpt.c tools/emmc-install/src/emmc_gpt_test.c -o /tmp/emmc_gpt_test
# src.img 需为 60,698,624 扇区（或扩展卡 8,000,000 等）；dst.img 可为 7,733,248 扇区（标准）或更大
/tmp/emmc_gpt_test src.img dst.img 60698624 7733248
```
（需要 Buildroot aarch64 工具链与 sysroot 的 SDL2/SDL2_ttf；`BR` 默认 `$HOME/z4os/src/buildroot/output/host`。）

## 已知限制 / 不做什么

- **① 写入系统**支持 TF 启动的标准 Z4OS（3776 MiB 布局；兼容 V67 紧凑 GPT 与 AIS 扩展卡——允许布局区外附加分区但克隆时过滤，eMMC 目标仍只有 4 系统分区）→ 容量 ≥ 3776 MiB 的任意 eMMC（更大 eMMC 的多余空间不分区/不格式化）；不保留 eMMC 原有系统/数据（需要保留请先 ② 备份）。
- **② 备份 / ③ 还原**为通用整盘镜像：支持任意原 EMMC 系统/分区布局；还原**要求 eMMC 容量与备份源完全一致**（不跨容量重排）；单备份槽；镜像为 `/dev/mmcblk0` 用户区整盘（**不含 `mmcblk0boot0/boot1` 硬件分区**）；备份大小 = eMMC 实际容量，需 ROM 卡有足够空间。
- **eMMC 只是某一时刻的 TF 快照，不做自动同步/双系统同步**；日常修改在 TF 卡上进行，改完需要时重跑本工具刷新兜底。
- 备份/还原需从 TF 启动 Z4OS（eMMC 离线）；不能从 eMMC 启动时备份/还原自身。
- 写入中不提供取消（设计如此）；只有信号/致命错误会中止。
- 运行期间前端不运行（系统 supervisor 的 kms 栈；sway 模式会先停 sway，再以独占 DRM 运行本工具），没有 OSD 音量条（音量键由系统 daemon 处理；后台脚本/冻结期间的写入会自然阻塞，解冻后恢复）。
- `--check` / `--preview` 为只读/纯渲染调试模式（不写设备）；`Z4OS_EMMC_SHOT` 仅测试用。


## KMS 旋转（XF55H；2026-12-24 晚追加）
- 背景：唯一真 KMS 路径是 eMMC 工具（supervisor `system=emmc && needs=kms`）；kmsdrm 没有 sway transform，XF55H（native 720×1280 竖屏、DT rotation=90）上界面会侧倒。SDL2 kmsdrm 无 rotation，RK3562 VOP2 不支持 ROTATE_90/270，ST7703 无 MV。
- 实现（`z4os_emmc_install.c`，仅 UI 路径）：读 `/run/z4os/platform.json` 的 `screen.rotation / native_w / native_h`。
  - `rotation=90/270`：窗口用 native 尺寸（XF 720×1280），UI 仍按 1024×768 布局绘到 **1024×768 render target texture**，`present` 时 `SDL_RenderCopyEx(..., angle=rotation)` 全屏输出到窗口（XF angle=90）；`rotation=0/180` 仍用 1024×768 窗口（0=原路径直绘，180=target 旋转）；platform.json 缺失/非法 → rotation=0 原路径。
  - 输入仍是 evdev 手柄（无坐标），不受旋转影响；`--check`/`--preview`/`--help` 不走旋转（preview 仍 1024×768 BMP，23 张不变）；`Z4OS_EMMC_SHOT` 仍保存未旋转的 1024×768 target（旋转路径也能读）。
  - 日志：`DISPLAY: KMS rotation=90 window=720x1280 target=1024x768`、`ROTATE: target 1024x768 -> window 720x1280 angle=90`。
- 二进制：`z4os-emmc-install` **最终 md5 `37b6d2fb411477378ccd0dc73f5ff63f` / 120,672B**（旧 `a0ec6cd9…`/116,136B；改动仅显示层，写入/回读/GPT/备份/还原逻辑未动）。首版旋转 `6b95c47f…` 因 `SDL_RenderCopyEx` dstrect 是**旋转前**矩形，90° 时裁切/放大；修正：rotation 90/270 时 dst 宽高对调并居中（XF: `x=-280,y=280,w=1280,h=720`，日志 `dst_pre=(-280,280,1280,720)`）后完整全屏。
- 验证：host gcc（`-Wno-unused-result`）`--preview` 23 BMP OK；假 platform rotation=90 → offscreen UI 日志/`Z4OS_EMMC_SHOT` OK；rotation=0 走旧窗口；**XF55H 真机（kmsdrm）截屏验证**：`DISPLAY: KMS rotation=90 window=720×1280 target=1024×768` / `ROTATE: ... ang=90 dst_pre=(-280,280,1280,720)`，旋正后标题/三选项/备份区/底部按键提示完整、无裁切（工作区 `xf-emmc-rot2-raw.png` / `xf-emmc-rot2-rot.png`）；4:3→16:9 轻微横向拉伸（全屏方案，可接受）。


## English UI (i18n) — 2026-12-24

- **Runtime catalog**：`emmc.en-US.txt`（tracked 源 `tools/emmc-install/emmc.en-US.txt` → 部署 `/apps/emmc-install/emmc.en-US.txt`，payload 已列）。**310 条**；UTF-8；格式 **`Key<TAB>Value`**（key = 精确中文源串；key 可能含 `=`（如 `备份文件大小 = ...`、`root=...`），不能按 `=` 切；不 trim key）。占位符 `%s/%d/%llu/%.2f/...` 顺序/类型与中文一致。
- **语言**：`Z4OS_EMMC_LANG` > `Z4OS_LANG` > `/data/config/settings.json` 的 `lang`；仅 `en-US`/`en_US`/`en` 为英文；工具启动时读一次（由 UI 启动，随 UI 的“下次启动生效”）。词典缺失/某 key 缺失→回退中文（不会空白/崩溃）。`Z4OS_EMMC_I18N` 可覆盖词典路径（host `--preview` 用）。
- **实现**：`T("中文源串")` 运行时查表（302 条 T 参数 + 8 个阶段名在 `draw_phase_chip` 里 `T(names[idx])`）；`usage()` 双语硬编码。`text_wrap` 英文模式按**单词边界**断行（中文仍原逐字断行，中文版式不变；仅预览日志路径更新为 `/run/z4os/emmc-install.log`）。所有破坏性警告/确认/错误提示均翻译（措辞按 1024×768 精简，但保留“不可恢复/不要断电/未写入”等安全语义）。
- **自检**：
  - `Z4OS_EMMC_I18N_DEBUG=1`：stderr 打印 `entries=310` 及未命中的 key；
  - `Z4OS_EMMC_CHECK_OVERFLOW=1`：`text_at` 对超出 56..968 安全区的单行文案打 `OVERFLOW` 日志（仅预览/自检用）；
  - `--preview <dir>`：host 或设备上以 dummy 视频驱动渲染 23 个 UI 状态（不读写 eMMC）；`Z4OS_LANG=en-US` 出英文图；`Z4OS_LANG=zh-CN` 出中文图。
- **验证（2026-12-24）**：catalog 310/310、占位符 0 错；host `--preview` 23 张 0 miss/0 overflow；中文预览除日志路径外逐像素不变；cross `build.sh` 0 warning（二进制 `62c69d31…`/124,856B）；AIS 真机字体 `--preview` 23 张 0 miss/0 overflow（未进入 KMS、未写 eMMC；未实机跑写入/备份/还原流程）。英文 UI 文案为简洁版，可在 `emmc.en-US.txt` 直接微调（改后重新部署/打包；保持 key 与占位符顺序）。
- **入口不变**：其他 → eMMC 工具（KMS-only，`run.sh` 未改）；源/中文回退都在。
