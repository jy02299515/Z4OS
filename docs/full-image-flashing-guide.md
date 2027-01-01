Z4OS v0.4.5 完整镜像（4 分区：boot / system / apps / data）刷写说明
================================================================
（2027-01-01 更新：DTB 选型步骤；发布状态）

一、文件与校验
  z4os-20261231-v105-v0.4.5-full.img.zst      728,987,413 字节
    SHA-256 2b826d6db9a01850ab0d37104d4a6b50192b586c5bd2d5c106f301ec360b7734
  解压后 z4os-20261231-v105-v0.4.5-full.img   3,959,422,976 字节
    SHA-256 3687fdda80bae654905b51a1f7827cefb8be9d16a4d7edc44f2004676f493624
  校验：Windows PowerShell  Get-FileHash <文件> -Algorithm SHA256；Linux  sha256sum <文件>

二、写卡
  - 用 Rufus / balenaEtcher / Win32DiskImager 把解压后的 .img 写入 TF 卡（镜像 3,776MiB，建议 ≥8GB 卡）。
  - 新版 Rufus 也可直接选 .zst 自动解压（不识别时先解压）；Rufus 弹出模式提示时选 DD（原始镜像）模式。
  - 整卡刷写会清空卡上原有全部数据，请先备份。

三、选机型 DTB（刷完、开机前必做；Pocket AIS 可直接开机）
  - 镜像默认 DTB 是 Pocket AIS（z4os-pocket-ais）。在 NGP45H 或 XF55H 上不改 DTB 直接开机会黑屏/起不来。
  - 电脑（插卡后，推荐）：打开 BOOT 分区根目录 → 双击 dtbselect.exe；或运行
      powershell -ExecutionPolicy Bypass -File .\dtbselect.ps1
    按菜单输入编号：
      1) Z4OS / NGP45H (1024x768)            → z4os-ngp45h
      2) Z4OS / Pocket AIS (RK3562)          → z4os-pocket-ais
      3) Z4OS / Xifan XF55H (720x1280, 60Hz) → z4os-xf55h
    选择器只改 extlinux/extlinux.conf 的 DEFAULT 行，改完重启生效。
  - 掌机上（SSH/串口）：/boot/dtbselect（或 z4os-dtbselect）交互选择；也可直接
      z4os-dtbselect --set z4os-ngp45h
  - XF55H 是工程机：整卡镜像尚未做发布级验证，不建议按本指南刷 XF55H（自行测试风险自担）。

四、首次启动与网络
  - /apps 已预装全部应用，无需再解压 apps；/data 首次启动自动初始化。
  - WiFi（任选其一）：掌机前端「设置 → 网络」里连接；或插卡后在 BOOT 分区新建 wpa.conf（纯文本、两行）：
      SSID=你的WiFi名
      PSK=你的密码
    保存后开机自动连接。镜像默认不含 WiFi 凭据（只有 wpa.conf.example）。
  - SSH：root 密码 z4os，端口 22。
  - 进系统后确认 About 显示 Z4OS 0.4.5、Home 正常。

五、内容与限制
  - 系统仍 v105（boot/system/data 与官方 v105 一致；仍是 4 分区，GPT/PARTUUID 未动）；只把 apps 分区预装为 apps v0.4.5（前端/模拟器/核心/配置；Dolphin seed 配置：4:3 + VISkip + retrogame_joypad + Sideways）。
  - Dolphin 的 /data 配置与 SIDevice0 在首次启动 Wii/NGC 游戏时自动 seed 生成（Wii=0、NGC=6）。
  - 不含 ROM / BIOS / 商业封面；NGC、Wii 游戏需自备。
  - 测试请反馈：机型、刷写工具、首次启动是否到 Home、About 是否显示 0.4.5、Wii/NGC 手柄与 4:3/VISkip 等。

六、发布信息
  - 本完整镜像已随 v0.4.5 Release 发布（附加资产；原 6 个分包资产保留）：
      https://github.com/jy02299515/Z4OS/releases/tag/v0.4.5
  - 从下一版起 Release 主推完整 4 分区镜像（系统 + apps 预装），分包不再必需。
  - Release 上的本说明资产名为 full-v0.4.5-flashing-guide.txt（ASCII 名）。