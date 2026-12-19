# Z4OS 写入 eMMC（ROM 卡 APPS 小工具）

把**当前 TF 系统卡上的 Z4OS 完整克隆到内置 eMMC**，并做整盘回读校验与 eMMC 尺寸的 GPT 重建。
工具放在 ROM 卡 `APPS/Z4OS-EMMC-Install/`，**不需要时直接删掉整个文件夹即可**（不改系统、不装服务、不写 rootfs）。

> **定位：eMMC = TF 系统的兜底快照。** 以后日常修改/启动仍在 **TF 系统卡** 上进行（插着 TF 时会优先从 TF 启动）；eMMC 只用于**兜底/验收**（当前 eMMC 是 2026-12-19 23:24 验收成功的 TF 快照）。**TF 上的后续修改不会自动同步到 eMMC**——需要刷新兜底时，插着 TF 启动并再运行本工具即可。

> 参考实现：`rf45-emmc-full-install-20261117`（RF45/EmuELEC 同类工具）——
> 这里按 Z4OS 的 4 分区布局（boot / system / apps / data）与无 Python 的 Buildroot 环境重写为纯 C + SDL2 KMSDRM UI。

---

## 用法

1. **保持 TF 系统卡插入**（当前 Z4OS 就在它上面运行），插好 **ROM 卡**，接上**外接电源**。
2. 进入前端 **APPS** → 选择 **「写入 eMMC」**。
3. 预检页会显示源/目标/容量/警告与安全预检结果（外接电源未接时 A 不可用，接上后自动变绿）。
4. 按 **A** 进入再次确认 → **按住 A 1.5 秒**才开始写入（提前松开或按 B 取消）。
5. 写入 + 整盘回读校验 + GPT 适配校验全部完成后，出现「写入完成」。
6. 写入校验成功后：eMMC 即成为 TF 系统的**兜底快照**。**日常继续用 TF 卡启动与修改**（插着 TF 自动优先 TF）；需要验收/兜底时才按 **A 关机 → 拔 TF 系统卡 → 开机从 eMMC 启动**（BOOT / Z4OS-APPS / Z4OS-DATA 那张；ROM 卡可保留）。
7. TF 上的后续修改**不会自动同步**到 eMMC；要刷新兜底时，插着 TF 启动再运行本工具（会重新全量写入+校验）。若失败：按 B 回前端（TF 卡未被修改）。**不要从 eMMC 启动**，保持 TF 卡插入，可重新运行本工具。

> 写入/校验期间**不能取消**（只有断电/致命 I/O/信号才会中止）；页面会提示不要断电、不要拔卡。
> 页面进度来自**实际写入/回读字节数**，`fsync` 等落盘等待超过 3 秒会显示"设备仍在处理 I/O…已 N 秒未更新进度"，不伪造进度、不跳 100%。

---

## 它会写什么 / 覆盖什么

- **源**：当前启动的 TF 系统卡 `/dev/mmcblk1`（完整 4 分区，包括 `apps` 已装模拟器与 `data` 设置/存档）。
- **目标**：内置 eMMC `/dev/mmcblk0`，**容量 ≥ 7,733,248 扇区（3776 MiB）即可**——不要求恰好 4G；更大的 eMMC（8G/16G/32G/64G…）同样支持。
- **克隆容量**：3,959,422,976 字节（7,733,248 扇区 = Z4OS 标准布局范围，含引导区、主 GPT、4 个分区与 data）。更大 eMMC 只写这个标准分区范围，**多余空间不动、不分区**；GPT 的备份表/尺寸按实际 eMMC 容量重建到实际盘尾。
- **eMMC 内现有系统与全部数据（无论原来是什么系统）会被完整覆盖、无法恢复**（页面有明确警告 + 按 A 1.5 秒确认）。
- **TF 系统卡不会被修改**（只读它做源；写入期间会短暂冻结 `/data`、`/apps` 并把 `/boot` 挂成只读，结束后恢复）。
- ROM 卡工具目录的 `emmc-install.log` 是**完整安装日志**（推荐从这里取）；`run.sh` 在返回前端时会尝试复制到 `/data/logs/emmc-install.log`，但按 A 关机时 / 克隆后的 eMMC `/data` 可能没有本次日志（克隆发生在日志生成之前）——以 ROM 卡日志为准。

### 目标分区布局（eMMC，GPT）

| 分区 | 起始 LBA | 大小 | 文件系统 | 用途 |
|---|---|---|---|---|
| p1 boot | 24576 | 128 MiB | FAT32 | `Image` / dtbs / extlinux |
| p2 system | 286720 | 1152 MiB | squashfs | 只读根 |
| p3 apps | 2646016 | 1792 MiB | ext4 | 模拟器 / 前端 |
| p4 data | 6316032 | 691 MiB | ext4 | 用户数据（存档/配置） |

TF 的 4 个分区正好排到 eMMC 的 `last_usable = 7,733,214`；所以数据布局不变，只需把 GPT 的备份表/尺寸字段改成 eMMC 尺寸。

---

## 保护措施（重点）

### A. 写入前：宁可拒绝，不半成功

- **当前系统身份**：`/` 必须是 `/dev/mmcblk1p2`，`/boot`=`mmcblk1p1`、`/apps`=`mmcblk1p3`、`/data`=`mmcblk1p4`；已从 eMMC 启动时拒绝（提示"不能再写 eMMC，请从 TF 启动"）；不是标准 TF Z4OS 布局时拒绝。
- **目标身份**：必须是 `/dev/mmcblk0`，存在 eMMC 的 `mmcblk0boot0/boot1`；**容量 ≥ 7,733,248 扇区（3776 MiB）**（小于最小值拒绝；更大的 eMMC 支持：只克隆标准 3776 MiB 布局范围，GPT 按实际容量重建到实际盘尾，剩余空间不分区）；非只读；不与源同盘。源 TF 也只需 ≥ 该布局范围（不要求源比目标大）。
- **目标空闲**：不被挂载（`/proc/mounts`）、不作 swap（`/proc/swaps`）、无内核 holder（`/sys/block/mmcblk0/holders`）、无其它进程打开（扫描 `/proc/*/fd`）。写入时再以 `open(O_RDWR|O_EXCL)` 独占打开（内核级拒绝挂载/占用）。
- **源 GPT 严格校验**：保护性 MBR（0xEE+55AA）、主 GPT 头 CRC、备份 GPT 头 CRC、备份 entries 与主表**逐字节相同**、磁盘 GUID 一致、first/last usable 与 TF 实际尺寸匹配、备份 GPT 确实在 TF 盘尾；分区必须**恰好**是 `boot/system/apps/data` 四个且起止/大小符合 Z4OS 标准（多/少/改名/改大小都拒绝）；全部分区落在 eMMC 可用区内。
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
   - 主 GPT：保留 entries（分区 GUID/类型/属性/名字全部原样）与磁盘 GUID，只改 `backup_lba=target-1`、`last_usable=target-34` 并重算头 CRC。
   - 在 eMMC 末尾写入备份 entries（target-33 起）与备份 GPT 头（target-1），条目与主表完全一致。
4. **回读校验目标 GPT/MBR**：生成的 MBR 与预期逐字节一致、主/备 GPT 头 CRC 正确、entries 与源逐字节一致且 CRC 正确、磁盘 GUID/分区 GUID 未变、4 分区起止正确、`last_usable=target-34`、备份 entries 与主表一致。全部通过才显示"写入完成"。
5. **成功页**：明确下一步（A 关机 → 拔 TF 系统卡 → 开机从 eMMC 启动），并提醒 eMMC 原有系统与数据已被覆盖、TF 卡可留作救援盘。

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

## 验证记录（见 `validation/`）

- **GPT 模块 host 测试**（真实 TF GPT 头/尾 + 合成源镜像 → 重建 → 回读）：`GPT_TEST_PASS`；`sgdisk -v` 输出 **No problems found**；4 分区与源一致；篡改主 GPT 后的负例被拒绝（`NEG_CRC_OK`）。
- **保护原语真机实测**（不动数据）：eMMC `O_RDWR|O_EXCL` 打开成功、`BLKGETSIZE64`=3,959,422,976、`BLKROGET`=0、`BLKFLSBUF`=0；`FIFREEZE/FITHAW` 对 `/data`、`/apps` 成功；`/boot remount ro/rw` 成功。
- **真机 `--check`**：`root=mmcblk1p2/boot=p1/apps=p3/data=p4`、源 GPT 与备份一致（entries=128/crc=f8bd816e）、目标 7,733,248 扇区（当前机 eMMC）、未挂载/未占用、电源 READY → `RESULT=READY`。
- **通用性（更大 eMMC）**：host 测试用 **59.5 GiB 目标（124,735,488 扇区，比源 TF 还大）**重建成功 → 回读校验 PASS、`sgdisk -v` 无问题、4 分区不变、剩余 55.8 GiB 空闲；过小目标（7,000,000 扇区）被正确拒绝；UI 增加 `01b-preflight-ok-large-emmc` 预览。
- **真实 KMS 窗口冒烟**：`Z4OS_EMMC_SHOT` 在 kmsdrm 下渲染预检页并保存 BMP（`validation/kms-preflight-live.*`）。
- **界面全状态预览**：`--preview` 生成 10 张 BMP（preflight ok / no-power / arming / writing / writing-stall / flushing-stall / verifying / failure / fatal / success），见 `validation/*.png`。
- ✅ **真实写入 + 拔 TF 冷启动验收成功（2026-12-19 23:16–23:24）**：
  - 安装日志：`validation/acceptance-emmc-install.log`（完整）、`acceptance-summary.txt`
  - 时间：`INSTALL_CHILD` 23:16:59 开始 → `COPY_DONE` 23:22:31（331,980 ms，3,959,422,976 字节）→ `VERIFY_DONE` 23:24:12（72,827 ms，整盘回读一致）→ `INSTALL_SUCCESS` → 23:24:16 关机
  - 冷启动：`/boot/z4os-boot.log` 显示 `boot=/dev/mmcblk0p1 → 挂载 /dev/mmcblk0p2 → switch_root -> /dev/mmcblk0p2`；/ = `mmcblk0p2`、/boot=p1、/apps=p3、/data=p4；TF 系统卡已拔，ROM 卡在 `mmcblk2p1`；前端 active
  - eMMC GPT：4 分区起止/大小与源一致，磁盘 GUID `6363bc3d-…` 保留；`--check` 从 eMMC 启动时正确拒绝（`当前系统是从内置 eMMC 启动的…`，`check_rc=1`）
  - 完整安装日志在 ROM 卡 `APPS/Z4OS-EMMC-Install/emmc-install.log`（推荐取这里）；本次验收后已把真实日志复制到 eMMC `/data/logs/emmc-install.log`（一般 A 关机流程不会自动带进 eMMC `/data`，见下）
- **日志位置说明**：ROM 卡工具目录 `emmc-install.log` 是完整日志；`run.sh` 返回前端时会尝试复制到 `/data/logs/emmc-install.log`，但按 A 关机时 / 克隆后的 eMMC `/data` 可能没有本次日志（克隆发生在日志生成之前）——以 ROM 卡日志为准。

---

## 文件

```
APPS/Z4OS-EMMC-Install/
  config.json          APPS 配置（label=写入 eMMC, needs=kms）
  icon.jpg             图标
  run.sh               APPS 启动脚本（KMS 环境 + 兜底解冻 + 日志副本）
  z4os-emmc-install    交叉编译的静态工具（动态链接 SDL2/SDL2_ttf）
  emmc-install.log     运行日志（自动生成，位于 ROM 卡）
```

源码在仓库 `apps/emmc-install/src/`：`z4os_emmc_install.c`（UI/保护/复制/校验）、`emmc_gpt.c/h`（GPT/MBR）、`emmc_gpt_test.c`（host 测试）。

构建：`bash apps/emmc-install/build.sh`（需要 Buildroot aarch64 工具链与 sysroot 的 SDL2/SDL2_ttf）。
Host GPT 测试：
```sh
gcc -O2 -Wall -Wextra -Werror -Wmissing-prototypes -Wstrict-prototypes \
    apps/emmc-install/src/emmc_gpt.c apps/emmc-install/src/emmc_gpt_test.c -o /tmp/emmc_gpt_test
# src.img 需为 60,698,624 扇区（真实 TF GPT 头/尾 + 稀疏填充）；dst.img 可为 7,733,248 扇区（标准）或更大（如 124,735,488 = 59.5GiB）
/tmp/emmc_gpt_test src.img dst.img 60698624 7733248
/tmp/emmc_gpt_test src.img dst_big.img 60698624 124735488
```

## 已知限制 / 不做什么

- 支持 **TF 启动的标准 Z4OS（3776 MiB 布局）→ 容量 ≥ 3776 MiB 的任意 eMMC**（更大 eMMC 的多余空间不分区/不格式化）；不写镜像文件、不调整分区大小、不保留 eMMC 原有系统/数据。
- **eMMC 只是某一时刻的 TF 快照，不做自动同步/双系统同步**；日常修改在 TF 卡上进行，改完需要时重跑本工具刷新兜底。
- 不备份 eMMC 原内容（TF 卡本身就是完整源/救援盘）。
- 写入中不提供取消（设计如此）；只有信号/致命错误会中止。
- 运行期间前端不运行（APPS 的 kms 栈），没有 OSD 音量条（音量键由系统 daemon 处理；后台脚本/冻结期间的写入会自然阻塞，解冻后恢复）。
- `--check` / `--preview` 为只读/纯渲染调试模式（不写设备）；`Z4OS_EMMC_SHOT` 仅测试用。
