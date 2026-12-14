<#
.SYNOPSIS
  STM32F103CBT6 USB (CH340K) 一键自动反复烧录脚本（零第三方依赖）
.DESCRIPTION
  1. 自动识别 CH340K 串口，发送 "BOOT" 触发固件软跳转至 STM32 出厂 ROM Bootloader (0x1FFFF000)
     （若当前固件不含 BOOT 触发，也可手动短接 J5 BOOT0-3.3V 后按复位键，本脚本同样支持）
  2. 通过 STM32 AN3155 UART ISP (115200 8E1) 擦除对应页、写入 .bin 并校验 ACK
  3. 发送 GO 0x08000000 指令自动启动新固件
.EXAMPLE
  .\usb_flash.ps1
  .\usb_flash.ps1 -BinPath .\build\hardware_selftest.bin -Port COM14
#>
param(
    [string]$BinPath = "$PSScriptRoot\build\hardware_selftest.bin",
    [string]$Port = "",
    [int]$Baud = 115200
)

$ErrorActionPreference = "Stop"

if (-not (Test-Path $BinPath)) {
    throw "找不到固件文件: $BinPath"
}

if (-not $Port) {
    $ch = Get-CimInstance Win32_PnPEntity | Where-Object { $_.Name -match 'CH340|USB-SERIAL|USB Serial' } | Select-Object -First 1
    if ($ch -and $ch.Name -match '(COM\d+)') {
        $Port = $Matches[1]
    } else {
        throw "未找到 CH340K 串口，请确认板子 USB 已插好或使用 -Port 指定。"
    }
}

$bin = [System.IO.File]::ReadAllBytes((Resolve-Path $BinPath))
$pages = [int][Math]::Ceiling($bin.Length / 1024.0)
Write-Host "[USB-ISP] Port=$Port, Bin=$($bin.Length) bytes ($pages pages)"

# 1. 发送 BOOT 软跳转命令 (115200 8N1)
$sp = New-Object System.IO.Ports.SerialPort $Port, 115200, 'None', 8, 'One'
$sp.ReadTimeout = 300
$sp.WriteTimeout = 500
$sp.Open()
try {
    $sp.DiscardInBuffer()
    $sp.Write("BOOT")
    Start-Sleep -Milliseconds 150
} finally {
    $sp.Close()
}

# 2. 以 8E1 打开进入 STM32 ROM UART ISP
$sp = New-Object System.IO.Ports.SerialPort $Port, $Baud, 'Even', 8, 'One'
$sp.ReadTimeout = 1500
$sp.WriteTimeout = 1500
$sp.Open()

function Read-Ack([string]$step) {
    $b = $sp.ReadByte()
    if ($b -ne 0x79) { throw "[$step] 期望 ACK(0x79)，实际收到 0x$($b.ToString('X2'))" }
}

function Send-Cmd([byte]$cmd, [string]$step) {
    $buf = [byte[]]@($cmd, ($cmd -bxor 0xFF))
    $sp.Write($buf, 0, 2)
    Read-Ack $step
}

function Send-Addr([uint32]$addr, [string]$step) {
    $b0 = [byte](($addr -shr 24) -band 0xFF)
    $b1 = [byte](($addr -shr 16) -band 0xFF)
    $b2 = [byte](($addr -shr 8)  -band 0xFF)
    $b3 = [byte]($addr -band 0xFF)
    $cs = [byte]($b0 -bxor $b1 -bxor $b2 -bxor $b3)
    $buf = [byte[]]@($b0, $b1, $b2, $b3, $cs)
    $sp.Write($buf, 0, 5)
    Read-Ack $step
}

try {
    # 同步 0x7F
    $synced = $false
    for ($try = 1; $try -le 5; $try++) {
        $sp.DiscardInBuffer()
        $sp.Write([byte[]]@(0x7F), 0, 1)
        try {
            $r = $sp.ReadByte()
            if ($r -eq 0x79 -or $r -eq 0x1F) { $synced = $true; break }
        } catch {}
        Start-Sleep -Milliseconds 100
    }
    if (-not $synced) { throw "ROM Bootloader 同步超时（请确认当前固件含 BOOT 指令，或手动短接 BOOT0-3.3V 后按复位键）" }
    Write-Host "[USB-ISP] Bootloader 同步成功"

    # 读取芯片 PID (0x02)
    Send-Cmd 0x02 "GetID"
    $n = $sp.ReadByte()
    $idBytes = New-Object byte[] ($n + 1)
    for ($i = 0; $i -le $n; $i++) { $idBytes[$i] = [byte]$sp.ReadByte() }
    Read-Ack "GetID-End"
    $pidHex = ($idBytes | ForEach-Object { $_.ToString('X2') }) -join ''
    Write-Host "[USB-ISP] Chip PID = 0x$pidHex"

    # 擦除所需页 (0x43)
    Send-Cmd 0x43 "Erase"
    $eraseBuf = New-Object byte[] ($pages + 2)
    $eraseBuf[0] = [byte]($pages - 1)
    [byte]$cs = $eraseBuf[0]
    for ($p = 0; $p -lt $pages; $p++) {
        $eraseBuf[$p + 1] = [byte]$p
        $cs = $cs -bxor $eraseBuf[$p + 1]
    }
    $eraseBuf[$pages + 1] = $cs
    $sp.Write($eraseBuf, 0, $eraseBuf.Length)
    Read-Ack "Erase-Pages"
    Write-Host "[USB-ISP] 已擦除 $pages 页 (0x08000000 .. +$($pages)KB)"

    # 按 256 字节分页写入 (0x31)
    $offset = 0
    while ($offset -lt $bin.Length) {
        $chunkLen = [Math]::Min(256, $bin.Length - $offset)
        # 4 字节对齐填充 0xFF
        $padLen = [int]([Math]::Ceiling($chunkLen / 4.0) * 4)
        Send-Cmd 0x31 "WriteCmd@$offset"
        Send-Addr ([uint32](0x08000000 + $offset)) "WriteAddr@$offset"
        $pkt = New-Object byte[] ($padLen + 2)
        $pkt[0] = [byte]($padLen - 1)
        [byte]$wcs = $pkt[0]
        for ($i = 0; $i -lt $padLen; $i++) {
            $val = if ($i -lt $chunkLen) { $bin[$offset + $i] } else { [byte]0xFF }
            $pkt[$i + 1] = $val
            $wcs = $wcs -bxor $val
        }
        $pkt[$padLen + 1] = $wcs
        $sp.Write($pkt, 0, $pkt.Length)
        Read-Ack "WriteData@$offset"
        $offset += $chunkLen
    }
    Write-Host "[USB-ISP] 写入完成 ($($bin.Length) bytes)"

    # GO 0x08000000 自动运行新固件
    Send-Cmd 0x21 "Go"
    Send-Addr 0x08000000 "GoAddr"
    Write-Host "[USB-ISP] 已跳转 0x08000000 启动新固件！"
} finally {
    $sp.Close()
}
