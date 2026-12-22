# 仓库瘦身与制品分离计划（2026-12-23）

> 状态：**已启动，尚未重写历史**。主分支 `apps/` 暂时保留，以免在替代
> 制品流水线完成前破坏现有构建/发布；但不再向其追加新的编译器产物。

## 目标布局

- **Z4OS 源码仓库**： `frontend/`、`system/`、`docker/`、`tools/`、`legal/`、
  `docs/`，以及构建脚本、补丁、第三方版本/校验清单。自研 C 代码占绝对主体。
- **设备制品**（不入 Git `main` 历史）：
  - `z4os-apps-<version>.tar.zst`：完整 `/apps` 载荷（第三方模拟器/核心、资源）；
  - `z4os-<date>-vNN.img.zst`：系统镜像（压缩后发布；单文件须 <2 GiB）；
  - 每个制品附 SHA-256 与 manifest（版本、构建提交、构建环境、测试记录）。
- GitHub Releases 或外部对象存储负责大文件；不使用 Git LFS 和第二个大 Git
  仓库来掩盖体积增长。可选的小型 `Z4OS-releases` 仓只放发布脚本和清单。

## 执行顺序

1. **已完成（低风险）**：`.gitattributes` 排除 `apps/` 和 vendored 头的语言
   统计、生成表标记 `linguist-generated`；忽略 `__pycache__` 并清理可再生缓存；
   Docker host 开发容器；README/贡献指南。
2. **当前阶段**：用 `tools/release/pack-apps.sh` 生成设备载荷制品并验证；
   自研 `z4os-ui`/`z4run` 等从源码构建，第三方组件作为带校验的固定输入，
   不要求短期内从上游重建所有模拟器。停止扩展 `.gitignore` 的二进制白名单。
3. **切换发布流水线**：未来 Release 不再用 `git archive` 从 fat tree 同时
   生成 tar.gz+zip。源码归档用 GitHub 自动生成；设备载荷/镜像作为独立附件
   上传并核验 SHA-256。此前需更新 README/legal/SOURCE-OFFER 的交付物说明。
4. **一次性历史清理（需专门维护窗口+用户确认执行方式）**：先做 git bundle
   备份、保存标签/Release 资产清单，再二选一：
   - 在原仓库以 `git filter-repo` 清理 `apps/` 并重写（会改变提交哈希/标签）；
   - 将旧仓归档为只读完整发行历史，新干净源码仓作为 canonical。
   不能只 `git rm apps` 就宣称 clone 变小；历史对象仍在。

## 首轮验证（2026-12-23）

- **镜像**：`z4os-20261223-v72.img` 的逻辑大小 3,959,422,976B（3.76GiB），但含大量空白/零块，不能当作实际发布传输体积。`tools/release/pack-image.sh` 用 zstd level 12 压成 `z4os-20261223-v72.img.zst`：**297,496,397B（283.7MiB，7.5%）**，解压回读 SHA-256 与原镜像 `97036d63…132f` 一致，单文件 <2GiB，满足 GitHub Release 限制。
- **设备载荷**：用 `tools/release/pack-apps.sh` 对 `apps/` 的 4,010 个索引内文件打包，得到 `z4os-apps-20261223-b62f494.tar.zst`：**430,623,111B（约410.7MiB）**，SHA-256 `17b19765…43167`；归档只含 tracked 路径（工作树当前字节），不含 `__pycache__`，保留 1,396 个无源码运行时 `.pyc`，避免误带本地未跟踪字体/调试文件。
- 两份制品均生成 `.sha256` 和 `.manifest.txt`，**仅为本地候选制品，尚未上传到任何公开 Release**。

## 验收指标

- 新源码 `main` 的对象库从约 450 MB 降到几十 MB；正常 clone 不再下载模拟器二进制。
- GitHub Languages 主语言为 C（vendored/generated 排除后）。
- 新克隆只装 Docker 即可跑 `./docker/dev/run.sh`（host 构建+单测）。
- 每个 Release 的二进制附件有独立 SHA-256、manifest，且单个 <2 GiB。
- v0.3.4 的既有 tag/资产在正式迁移前保持不变；迁移后旧来源可追溯。
