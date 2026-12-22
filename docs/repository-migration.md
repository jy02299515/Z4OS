# 仓库瘦身与制品分离（2026-12-23）

> 当前状态：**`main` 已切换为纯源码跟踪；历史对象清理尚未执行。**
> 已发布的 `v0.3.4` 标签/Release 资产保持未动；历史 tag `v0.3.0`–`v0.3.4` 仍含当时的完整 `apps/` 快照。

## 当前边界

- **`main` 跟踪**：`frontend/`、`system/`、`docker/`、`tools/`、`legal/`、`docs/`、构建脚本、补丁、第三方版本/校验清单。`apps/` 已从索引移除并加入 `.gitignore`；新的编译产物不再进入 main。
- **本地工作目录**：维护者的共享工作树仍保留 `apps/` 作为被忽略的构建/打包目录；不要 `git clean -fdX`，也不要提交它。新克隆不包含该目录；开发前端只需 Docker，不依赖它。
- **发行制品**（绝不提交进 Git 历史）：
  - `z4os-apps-<date>-<commit>.tar.zst`：按 `tools/release/apps-payload.txt` 白名单打包的设备 `/apps` 载荷；清单含版本、字节数、SHA-256、构建提交与工具版本。
  - `z4os-<date>-vNN.img.zst`：系统紧凑镜像，必须经 zstd 完整性与解压回读 SHA-256 校验。
- **发布方式**：打 tag 后的 Release workflow 只生成/更新 GitHub Release 与自动源码归档（源码由 GitHub 提供 tar.gz/zip），不再上传自制重复源码包。设备载荷和可刷镜像在各平台构建/验证完成后，用 `gh release upload` 作为独立附件上传并核对校验值。
- GitHub Releases 或外部对象存储承载大文件；不使用 Git LFS 或第二个大 Git 仓库来掩盖体积增长。可选的小型 `Z4OS-releases` 仓只放发布脚本和清单。

## 已完成

1. `.gitattributes`：`apps/**`、`frontend/vendor/**` 为 `linguist-vendored`，`frontend/src/*_table.c` 为 `linguist-generated`；`.gitignore` 忽略 `__pycache__/`、`*.py[cod]`。仅移除 412 个有源码可再生的缓存，保留 1,396 个运行时所需的字节码。GitHub Languages 统计由平台异步刷新。
2. `docker/dev/run.sh`：Ubuntu 24.04 固定 digest 的 host 开发容器；已实测容器内编译 0 warnings、普通与 ASan/UBSan 单测全过。不能替代系统交叉构建/刷机环境。
3. `tools/release/pack-apps.sh`：按白名单取工作树当前字节打包 `apps`，不误带 ignored/untracked 文件；`apps-payload.txt` 冻结 4,010 个成员路径。`pack-image.sh`：zstd 压缩镜像并做 SHA-256 回读验证。
4. `main` 停止跟踪 `apps/`（工作树文件保留本地、历史标签保留旧树）；Release workflow 改为只管理源码/说明。

## 首轮实测基线

- **v72 镜像**：原始逻辑 3,959,422,976B（含大量空白/零块，不能作为传输大小）；zstd level 12 → **297,496,397B（283.7MiB，7.5%）**，SHA-256 `665f2c56…edc3a`，解压回读 SHA-256 与原 raw `97036d63…132f` 相等，<2GiB。
- **apps 载荷**：4,010 个索引内/白名单路径 → **430,623,111B（约410.7MiB）**，SHA-256 `17b19765…43167`；不含 `__pycache__`，保留运行时字节码，不包含被本机忽略的未跟踪字体或调试文件。该归档仅本地候选，尚未上传 Release。

## 历史清理仍待执行

- `git-filter-repo` 隔离演练（原对象库约 464MiB）：去掉 `apps/` 后对象库 **9.45MiB**、纯源码检出 27MiB、HEAD 568 个文件/16.64MB；Docker host 构建/两套单测与 preflight 6/6 全过。
- **2026-12-23 全新 GitHub 浅克隆实测**（`git clone --depth 1`，main `54fbda9`）：工作树+`.git` 共27MiB、对象包9.17MiB、569个跟踪文件、`apps`条目0、旧tag对象0；在新鲜克隆中直接运行 `./docker/dev/run.sh` 得0 warnings/两套单测通过，preflight 6/6。正常全量 clone 仍含旧历史对象，因此迁移完成前文档推荐浅克隆。
- 真正切换历史需一次维护窗口：先做全量 `git bundle`、refs/Release 资产清单备份并协调贡献者；旧提交哈希与 annotated tag 对象会改变，或改为“旧仓归档 + 新干净 canonical 仓”。不执行历史重写时，正常 clone 仍会下载旧对象；`git rm` 不会立即缩小 clone。**在正式历史迁移前，v0.3.4 的已发布 tag/资产不动。**

## 验收指标

- 新源码 `main` 的普通 clone 不再下载模拟器二进制；对象库从约 450MiB 降到几十 MiB 以下。
- GitHub Languages 显示项目自有源码（C）为主，而非 vendored Python/Ren'Py。
- 新克隆只装 Docker 即可跑 `./docker/dev/run.sh`。
- 每个 Release 的二进制附件有独立 SHA-256、manifest，且单个 <2 GiB。
- 旧版本来源可追溯，许可/源码提供承诺持续有效。
