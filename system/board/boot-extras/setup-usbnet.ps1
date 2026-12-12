<#
.SYNOPSIS
    给 Z4OS 的 USB 反向网卡（RNDIS）配置 PC 侧静态 IP。

.DESCRIPTION
    掌机 OTG 口在 Z4OS 里是 RNDIS 设备，设备端地址 192.168.42.1。
    本脚本在 PC 上找到那块 RNDIS/USB 网卡并设成 192.168.42.2/24。
    需要管理员权限。

.EXAMPLE
    .\setup-usbnet.ps1
    .\setup-usbnet.ps1 -DeviceIp 192.168.42.1 -PcIp 192.168.42.2
#>
[CmdletBinding()]
param(
    [string]$PcIp = '192.168.42.2',
    [int]$Prefix = 24
)

# ── 找 RNDIS 网卡 ──────────────────────────────────────────
$candidates = Get-NetAdapter | Where-Object {
    $_.InterfaceDescription -match 'RNDIS|Remote NDIS|USB Ethernet|CDC' -or
    $_.Name -match 'RNDIS|USB'
}

if (-not $candidates) {
    Write-Host "没有找到 RNDIS/USB 网卡。" -ForegroundColor Yellow
    Write-Host "请先：1) 掌机开机并插上 USB 线；2) 等 Windows 装好驱动（设备管理器里应出现网络适配器）。"
    Write-Host "然后重跑本脚本。"
    exit 1
}

foreach ($a in $candidates) {
    Write-Host ""
    Write-Host ("适配器: {0}  ({1})  状态: {2}" -f $a.Name, $a.InterfaceDescription, $a.Status)
    if ($a.Status -ne 'Up') { Write-Host "  （状态不是 Up，可能没插好）" -ForegroundColor Yellow }

    # 清掉自动获取，设静态
    Remove-NetIPAddress -InterfaceIndex $a.ifIndex -Confirm:$false -ErrorAction SilentlyContinue
    Remove-NetRoute      -InterfaceIndex $a.ifIndex -Confirm:$false -ErrorAction SilentlyContinue
    New-NetIPAddress -InterfaceIndex $a.ifIndex -IPAddress $PcIp -PrefixLength $Prefix -ErrorAction Stop | Out-Null

    Write-Host ("  已设置 {0}/{1}" -f $PcIp, $Prefix) -ForegroundColor Green
    Get-NetIPAddress -InterfaceIndex $a.ifIndex -AddressFamily IPv4 |
        Select-Object IPAddress, PrefixLength, InterfaceAlias | Format-Table -AutoSize
}

Write-Host ""
Write-Host "现在可以连接掌机：" -ForegroundColor Green
Write-Host "    ssh root@192.168.42.1     （密码 z4os）"
Write-Host ""
Write-Host "提示：掌机的 RNDIS 地址固定是 192.168.42.1，PC 只需 192.168.42.2。"
