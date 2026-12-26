# Modbus RTU 从站模拟器（COM2）
# 用法（PowerShell）:
#   powershell -ExecutionPolicy Bypass -File D:\find_work\demo\scada-repro\tools\modbus_rtu_slave_sim.ps1
#   powershell -ExecutionPolicy Bypass -File ... -Mode exception     # 回异常应答 01 83 02 C0 F1
#   Ctrl+C 停止（停掉后就等于“从站离线”，可用来测主站的超时重发）
param(
    [string]$Port = "COM2",
    [int]$Baud = 115200,
    [ValidateSet("normal", "exception")]
    [string]$Mode = "normal"
)

$sp = New-Object System.IO.Ports.SerialPort($Port, $Baud, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
$sp.Open()

# 主站读 4 个保持寄存器的请求帧
$req = [byte[]](0x01, 0x03, 0x00, 0x00, 0x00, 0x04, 0x44, 0x09)
# 正常应答：温度 250、压力 1000、状态 1、报警码 0
$respNormal = [byte[]](0x01, 0x03, 0x08, 0x00, 0xFA, 0x03, 0xE8, 0x00, 0x01, 0x00, 0x00, 0xFE, 0x3C)
# 异常应答：0x83 功能码 + 异常码 02 非法数据地址
$respException = [byte[]](0x01, 0x83, 0x02, 0xC0, 0xF1)

$buf = New-Object System.Collections.Generic.List[byte]
Write-Host "Modbus RTU 从站模拟器已启动：$Port @ $Baud, 模式=$Mode（Ctrl+C 停止）"

try {
    while ($true) {
        $n = $sp.BytesToRead
        if ($n -gt 0) {
            $tmp = New-Object byte[] $n
            $read = $sp.Read($tmp, 0, $n)
            for ($i = 0; $i -lt $read; $i++) { $buf.Add($tmp[$i]) }
            while ($buf.Count -ge 8) {
                $match = $true
                for ($i = 0; $i -lt 8; $i++) {
                    if ($buf[$i] -ne $req[$i]) { $match = $false; break }
                }
                if ($match) {
                    if ($Mode -eq "exception") {
                        $sp.Write($respException, 0, $respException.Length)
                        Write-Host ("{0} 收到请求 -> 异常应答" -f (Get-Date -Format 'HH:mm:ss'))
                    } else {
                        $sp.Write($respNormal, 0, $respNormal.Length)
                        Write-Host ("{0} 收到请求 -> 正常应答" -f (Get-Date -Format 'HH:mm:ss'))
                    }
                    $buf.RemoveRange(0, 8)
                } else {
                    $buf.RemoveAt(0)
                }
            }
        }
        Start-Sleep -Milliseconds 10
    }
} finally {
    $sp.Close()
    Write-Host "从站模拟器已停止"
}