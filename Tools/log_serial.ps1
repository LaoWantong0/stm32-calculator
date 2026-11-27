# Serial logger for the STM32 calculator (CH340 / USART1).
# Opens the COM port and records every received line with a timestamp.
# Usage:
#   powershell -ExecutionPolicy Bypass -File tools\log_serial.ps1
#   powershell -ExecutionPolicy Bypass -File tools\log_serial.ps1 -Port COM13 -Seconds 120
# (Kept pure ASCII so Windows PowerShell 5.1 parses it without encoding issues.)

param(
    [string]$Port    = "COM13",
    [int]   $Seconds = 90,
    [string]$Out     = ""
)

if ($Out -eq "") { $Out = Join-Path $PSScriptRoot "serial_log.txt" }

$sp = New-Object System.IO.Ports.SerialPort $Port,115200,([System.IO.Ports.Parity]::None),8,([System.IO.Ports.StopBits]::One)
$sp.ReadTimeout = 500

try {
    $sp.Open()
} catch {
    Write-Host ("[ERROR] Could not open {0}: {1}" -f $Port, $_.Exception.Message)
    exit 2
}

Write-Host ("Opened {0} @115200. Logging for $Seconds s -> $Out" -f $Port)
Write-Host "Press the keys now (short press each key; long-press C to cycle Fn layers)..."
Write-Host "Press Ctrl+C to stop early."

$sw = New-Object System.IO.StreamWriter($Out, $false)
$sw.AutoFlush = $true

$deadline = (Get-Date).AddSeconds($Seconds)
$buf = ""
try {
    while ((Get-Date) -lt $deadline) {
        $chunk = $sp.ReadExisting()
        if ($chunk -and $chunk.Length -gt 0) {
            $buf += $chunk
            while ($buf.IndexOf("`n") -ge 0) {
                $i    = $buf.IndexOf("`n")
                $line = $buf.Substring(0, $i).TrimEnd("`r")
                $buf  = $buf.Substring($i + 1)
                $ts   = (Get-Date).ToString("HH:mm:ss.fff")
                $sw.WriteLine("$ts  $line")
            }
        }
        Start-Sleep -Milliseconds 50
    }
    if ($buf.Length -gt 0) {
        $ts = (Get-Date).ToString("HH:mm:ss.fff")
        $sw.WriteLine("$ts  $buf")
    }
}
finally {
    $sw.Close()
    $sp.Close()
}

Write-Host "Done. Log saved to $Out"
