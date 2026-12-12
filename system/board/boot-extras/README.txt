Z4OS 启动卡说明
================

1) 连 Wi-Fi
   在本目录新建 wpa.conf（纯文本，两行）：
      SSID=你的WiFi名
      PSK=密码
   保存后开机，系统会自动读取 /boot/wpa.conf 连接。

2) SSH 登录
   连上 Wi-Fi 后，在掌机屏幕上能看到 IP（或路由器后台查）。
   电脑上：ssh root@<IP>
   密码：z4os

3) 蓝牙键盘
   登录后执行：
      bluetoothctl
      power on
      agent on
      scan on          # 看到键盘后记下 MAC
      pair <MAC>
      trust <MAC>
      connect <MAC>
   键盘会作为本地输入设备出现（/dev/input/event*）。

4) 排障
   系统把启动报告写到本目录的 z4os-boot.log（每次启动覆盖）。
   起不来时把卡插电脑读这个文件即可。
