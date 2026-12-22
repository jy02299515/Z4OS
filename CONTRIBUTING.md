# 参与贡献

## 获取源码

历史瘦身完成前，建议浅克隆（不再下载旧版本里的大二进制）：

```sh
git clone --depth 1 https://github.com/jy02299515/Z4OS.git
cd Z4OS
./docker/dev/run.sh
```

2026-12-23 实测全新浅克隆约 27 MiB、对象包 9.17 MiB、569 个跟踪文件，Docker 构建与单测通过。需要查看历史时再使用完整 clone；`apps/` 是本地/发行制品目录，不在源码树中。

## 仓库结构

```
frontend/   前端源码（UI、z4run、素材）
system/     系统侧（构建、内核、板级、镜像）
docker/     主机开发容器（构建前端 + 单测，无需真机）
apps/       本地/发行制品构建出的设备载荷（自 2026-12-23 不从 main 跟踪；不要提交）
docs/       共用文档（架构 / 接口 / ROM 卡）
```

## 提交前必须跑

### 前端（不需要真机或 buildroot sysroot）

只要有 Docker Engine，在仓库根目录运行：

```sh
./docker/dev/run.sh
```

它构建 `z4os-ui`、`z4os-volkeyd`、`z4watch` 与独立目标 `z4os-osd`，并跑普通单测与 ASan/UBSan 单测；详见 `docker/dev/README.md`。要求 `-Wall -Wextra` **零警告**，普通/消毒器单测全过。需要上机时再由设备侧跑 smoke/gate。

### 系统 / 脚本

```sh
# 1) 脚本语法
for f in $(find system -name '*.sh'); do bash -n "$f" || exit 1; done

# 2) 敏感信息（CI 也用这个，--strict 会失败即退出）
system/scripts/check-private.sh --strict

# 3) 若改了板级/镜像相关，跑自检（需要已构建的 rootfs 产物）
system/build.sh check
```

## 不要提交

- 任何专有二进制：`*.so`（libmali）、ATF/OP-TEE、DDR init
- 源码树（`system/sources/`）、镜像（`*.img`）、blobs（`system/blobs/`）
- 私钥、Wi-Fi 凭据、设备序列号/MAC
- ROM/BIOS 文件
- 可再生的 Python 缓存（`__pycache__/`、`*.pyc`）；PortMaster 运行时有意保留的无源码 `.pyc` 除外
- 不要提交 `apps/` 或新增其他编译产物/大二进制到 Git；设备载荷作为带校验的 Release 附件交付

`.gitignore` 已覆盖上述内容；`check-private.sh` 会兜底检查。

## 改动约定

| 类型 | 放哪 |
|---|---|
| 内核修复 | `system/patches/kernel/NNNN-描述.patch`（GPL-2.0） |
| 板级 DTS/脚本 | `system/board/` |
| 进镜像的配置/单元 | `system/board/z4os/overlay/` |
| buildroot 包 | `system/buildroot-external/package/` |
| 构建流水线 | `system/build/*.sh`（编号顺序执行） |
| 文档 | `system/docs/` 或根 `docs/` |

提交信息建议：`system: 一句话说明`（前缀标明子系统）。

## 许可证

贡献到 `system/` 的代码默认按 **GPL-3.0** 授权（与仓库一致）；
`patches/kernel/`、`patches/uboot/` 派生自 GPL-2.0 代码，保持 GPL-2.0。
