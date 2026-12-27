param(
    [string]$Port = "COM2",
    [int]$Baud = 115200,
    [ValidateSet("normal", "exception")]
    [string]$Mode = "normal"
)

$sp = New-Object System.IO.Ports.SerialPort($Port, $Baud, [System.IO.Ports.Parity]::None, 8, [System.IO.Ports.StopBits]::One)
$sp.Open()

$regs = [uint16[]](250, 1000, 1, 0)

function Get-Crc16([byte[]]$data) {
    $crc = 0xFFFF
    foreach ($b in $data) {
        $crc = $crc -bxor $b
        for ($i = 0; $i -lt 8; $i++) {
            if ($crc -band 1) { $crc = ($crc -shr 1) -bxor 0xA001 } else { $crc = $crc -shr 1 }
        }
    }
    return [uint16]$crc
}

function Send-Frame([byte[]]$pdu) {
    $crc = Get-Crc16 $pdu
    $frame = New-Object byte[] ($pdu.Length + 2)
    [Array]::Copy($pdu, 0, $frame, 0, $pdu.Length)
    $frame[$pdu.Length]     = [byte]($crc -band 0xFF)
    $frame[$pdu.Length + 1] = [byte]($crc -shr 8)
    $sp.Write($frame, 0, $frame.Length)
}

function Send-Exception([byte]$func, [byte]$code) {
    Send-Frame ([byte[]](0x01, (0x80 -bor $func), $code))
}

$buf = New-Object System.Collections.Generic.List[byte]
Write-Host ("Modbus RTU slave sim started: {0} @ {1}, mode={2} (Ctrl+C to stop)" -f $Port, $Baud, $Mode)
Write-Host ("Holding registers: {0}" -f ($regs -join ' / '))

try {
    while ($true) {
        $n = $sp.BytesToRead
        if ($n -gt 0) {
            $tmp = New-Object byte[] $n
            $read = $sp.Read($tmp, 0, $n)
            for ($i = 0; $i -lt $read; $i++) { $buf.Add($tmp[$i]) }
            while ($buf.Count -ge 8) {
                $req = $buf.GetRange(0, 8).ToArray()
                $crcCalc = [int](Get-Crc16 -data ($req[0..5]))
                $crcRecv = ([int]$req[6]) -bor ([int]$req[7] -shl 8)
                if ($crcCalc -ne $crcRecv) { $buf.RemoveAt(0); continue }
                $slave = $req[0]; $func = $req[1]
                $addr = ([int]$req[2] -shl 8) -bor [int]$req[3]
                $val  = ([int]$req[4] -shl 8) -bor [int]$req[5]
                if ($slave -ne 0x01) { $buf.RemoveAt(0); continue }
                $buf.RemoveRange(0, 8)

                if ($Mode -eq "exception") {
                    Send-Exception $func 0x02
                    Write-Host ("{0} func 0x{1:X2} -> exception 02" -f (Get-Date -Format 'HH:mm:ss'), $func)
                    continue
                }

                if ($func -eq 0x03) {
                    if ($addr -ne 0 -or $val -ne 4) {
                        Send-Exception $func 0x02
                        Write-Host ("{0} 0x03 addr={1} count={2} -> exception 02" -f (Get-Date -Format 'HH:mm:ss'), $addr, $val)
                        continue
                    }
                    $pdu = New-Object System.Collections.Generic.List[byte]
                    $pdu.Add(0x01); $pdu.Add(0x03); $pdu.Add(0x08)
                    for ($k = 0; $k -lt 4; $k++) {
                        $pdu.Add([byte](($regs[$k] -shr 8) -band 0xFF))
                        $pdu.Add([byte]($regs[$k] -band 0xFF))
                    }
                    Send-Frame ($pdu.ToArray())
                    Write-Host ("{0} 0x03 read 4 -> normal reply: {1}" -f (Get-Date -Format 'HH:mm:ss'), ($regs -join ' / '))
                } elseif ($func -eq 0x06) {
                    if ($addr -lt 0 -or $addr -gt 3) {
                        Send-Exception $func 0x02
                        Write-Host ("{0} 0x06 addr={1} out of range -> exception 02" -f (Get-Date -Format 'HH:mm:ss'), $addr)
                        continue
                    }
                    $regs[$addr] = [uint16]$val
                    $sp.Write($req, 0, $req.Length)
                    Write-Host ("{0} 0x06 write: reg[{1}] <- {2} -> echo (now: {3})" -f (Get-Date -Format 'HH:mm:ss'), $addr, $val, ($regs -join ' / '))
                } else {
                    Send-Exception $func 0x01
                    Write-Host ("{0} func 0x{1:X2} not supported -> exception 01" -f (Get-Date -Format 'HH:mm:ss'), $func)
                }
            }
        }
        Start-Sleep -Milliseconds 10
    }
} finally {
    $sp.Close()
    Write-Host "slave sim stopped"
}