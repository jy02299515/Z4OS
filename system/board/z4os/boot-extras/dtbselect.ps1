# Z4OS 机型（DTB）选择器 —— Windows 端
# 用法：把 TF 卡插到电脑，在本文件所在目录右键“使用 PowerShell 运行”：
#   powershell -ExecutionPolicy Bypass -File .\dtbselect.ps1
# 或：右键 → 使用 PowerShell 运行
# 效果：改写 extlinux\extlinux.conf 的 DEFAULT 行（重启生效）
$ErrorActionPreference = 'Stop'

$here = Split-Path -Parent $MyInvocation.MyCommand.Path
$conf = Join-Path $here 'extlinux\extlinux.conf'
if (-not (Test-Path $conf)) {
    Write-Host "找不到 $conf"
    Read-Host '按回车退出'; exit 1
}

$utf8 = New-Object System.Text.UTF8Encoding($false)
$text = [IO.File]::ReadAllText($conf, [Text.Encoding]::UTF8)
$lines = $text -split "`n"
$items = New-Object System.Collections.ArrayList
$cur = ''
foreach ($ln in $lines) {
    $t = $ln.Trim()
    if ($t -match '^DEFAULT\s+(\S+)') { $cur = $matches[1]; continue }
    if ($t -match '^LABEL\s+(\S+)') {
        $it = [pscustomobject]@{ Label = $matches[1]; Menu = $matches[1] }
        [void]$items.Add($it); continue
    }
    if ($t -match '^MENU\s+LABEL\s+(.+)$' -and $items.Count -gt 0) {
        if ($items[$items.Count - 1].Menu -eq $items[$items.Count - 1].Label) {
            $items[$items.Count - 1].Menu = $matches[1].Trim()
        }
    }
}

if ($items.Count -eq 0) { Write-Host 'extlinux.conf 里没找到 LABEL'; Read-Host '按回车退出'; exit 1 }

while ($true) {
    Clear-Host
    Write-Host ''
    Write-Host '  Z4OS 启动机型选择（DTB）'
    Write-Host ''
    for ($i = 0; $i -lt $items.Count; $i++) {
        $mark = ''
        if ($items[$i].Label -eq $cur) { $mark = '   ← 当前' }
        Write-Host ("  {0,2}) {1}  [{2}]{3}" -f ($i + 1), $items[$i].Menu, $items[$i].Label, $mark)
    }
    Write-Host '   0) 退出'
    Write-Host ''
    $ans = Read-Host '请输入编号'
    if ($ans -eq '0') { break }
    if ($ans -notmatch '^\d+$') { continue }
    $k = [int]$ans
    if ($k -lt 1 -or $k -gt $items.Count) { continue }
    $pick = $items[$k - 1].Label
    if ($pick -eq $cur) { Write-Host "已经是 $pick"; Start-Sleep -Seconds 1; continue }

    $new = [regex]::Replace($text, '(?m)^([ \t]*)DEFAULT[ \t]+[^\r\n]*', ("`$1DEFAULT " + $pick))
    if ($new -eq $text) { $new = $text + "DEFAULT $pick`n" }
    [IO.File]::WriteAllText($conf, $new, $utf8)
    Write-Host ''
    Write-Host "已设置 DEFAULT = $pick"
    Write-Host '把卡插回掌机开机即可。'
    Read-Host '按回车退出'
    break
}