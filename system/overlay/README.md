# overlay

直接进镜像的 `/etc`、`/usr` 文件（systemd 单元、udev 规则、默认配置）。

> **当前实际位置**：`system/board/z4os/overlay/`
> 构建脚本（`build/61-rootfs-inject.sh`）通过 `$BOARD/overlay` 引用它。
> P2 计划把它物理迁到这里并调整脚本路径，目前以 board 下为准。
