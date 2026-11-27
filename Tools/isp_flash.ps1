# STM32 UART ISP (AN3155) flasher - no external tool required
# Usage: powershell -ExecutionPolicy Bypass -File isp_flash.ps1 -Port COM12 -Bin ..\Objects\project.bin
param(
    [string]$Port = 'COM12',
    [string]$Bin  = 'D:\C\STM32\PROJECT\template\Objects\project.bin',
    [switch]$NoVerify,
    [switch]$NoRun,
    [int]$SyncWait = 120
)

$ErrorActionPreference = 'Stop'

$baseAddr = 0x08000000
$chunk    = 256

if (-not (Test-Path -LiteralPath $Bin)) { throw "bin not found: $Bin" }
$data = [System.IO.File]::ReadAllBytes($Bin)
Write-Host ("[info] firmware: {0} bytes ({1:N1} KB)" -f $data.Length, ($data.Length / 1KB))

$sp = New-Object System.IO.Ports.SerialPort
$sp.PortName     = $Port
$sp.BaudRate     = 115200
$sp.Parity       = [System.IO.Ports.Parity]::Even
$sp.DataBits     = 8
$sp.StopBits     = [System.IO.Ports.StopBits]::One
$sp.ReadTimeout  = 3000
$sp.WriteTimeout = 3000

function Rx([int]$ms) {
    $sp.ReadTimeout = $ms
    try { return $sp.ReadByte() } catch { return -1 }
}

function Tx([byte[]]$b) { $sp.Write($b, 0, $b.Length) }

function ExpectAck([string]$what, [int]$ms = 3000) {
    $b = Rx $ms
    if ($b -ne 0x79) {
        throw ("{0}: expected ACK 0x79, got 0x{1:X2}" -f $what, ($b -band 0xFF))
    }
}

function SendCmd([byte]$cmd, [string]$name) {
    Tx ([byte[]]@($cmd, ($cmd -bxor 0xFF)))
    ExpectAck $name
}

function Write-Chunk([uint32]$addr, [byte[]]$payload) {
    $a = [byte[]]@(
        [byte](($addr -shr 24) -band 0xFF),
        [byte](($addr -shr 16) -band 0xFF),
        [byte](($addr -shr 8)  -band 0xFF),
        [byte]($addr -band 0xFF)
    )
    $cs = [byte]($a[0] -bxor $a[1] -bxor $a[2] -bxor $a[3])

    Tx ([byte[]]@(0x31, 0xCE))
    ExpectAck "WRITE cmd"

    Tx ([byte[]]@($a[0], $a[1], $a[2], $a[3], $cs))
    ExpectAck "WRITE addr"

    $n = $payload.Length
    $nminus1 = [byte]($n - 1)
    $frame = New-Object 'System.Collections.Generic.List[byte]'
    $frame.Add($nminus1)
    foreach ($p in $payload) { $frame.Add($p) }
    $sum = $nminus1
    foreach ($p in $payload) { $sum = [byte]($sum -bxor $p) }
    $frame.Add($sum)

    Tx $frame.ToArray()
    ExpectAck "WRITE data @0x{0:X8}" 5000
}

function Read-Chunk([uint32]$addr, [int]$len) {
    $a = [byte[]]@(
        [byte](($addr -shr 24) -band 0xFF),
        [byte](($addr -shr 16) -band 0xFF),
        [byte](($addr -shr 8)  -band 0xFF),
        [byte]($addr -band 0xFF)
    )
    $cs = [byte]($a[0] -bxor $a[1] -bxor $a[2] -bxor $a[3])

    Tx ([byte[]]@(0x11, 0xEE))
    ExpectAck "READ cmd"
    Tx ([byte[]]@($a[0], $a[1], $a[2], $a[3], $cs))
    ExpectAck "READ addr"

    $nminus1 = [byte]($len - 1)
    Tx ([byte[]]@($nminus1, ([byte]($nminus1 -bxor 0xFF))))
    ExpectAck "READ len"

    $buf = New-Object byte[] $len
    $got = 0
    $deadline = (Get-Date).AddSeconds(5)
    while ($got -lt $len -and (Get-Date) -lt $deadline) {
        $sp.ReadTimeout = 1000
        try { $got += $sp.Read($buf, $got, $len - $got) } catch { }
    }
    if ($got -ne $len) { throw "READ short: $got/$len" }
    return $buf
}

function Open-Port {
    if ($sp.IsOpen) { return $true }
    # port may re-enumerate with a different name after USB replug
    $target = $Port
    try {
        $dev = Get-PnpDevice -Class Ports -PresentOnly -ErrorAction SilentlyContinue |
               Where-Object { $_.InstanceId -match 'VID_1A86' } | Select-Object -First 1
        if ($dev) {
            $m = [regex]::Match($dev.FriendlyName, 'COM\d+')
            if ($m.Success) { $target = $m.Value }
        }
    } catch { }
    if ($target -ne $sp.PortName) { $sp.PortName = $target }
    try {
        $sp.Open()
        Write-Host "[info] $($sp.PortName) opened (115200 8E1)"
        return $true
    } catch {
        return $false
    }
}

function Wait-Bootloader([int]$seconds) {
    $deadline = (Get-Date).AddSeconds($seconds)
    $tries = 0
    while ((Get-Date) -lt $deadline) {
        if (-not (Open-Port)) { Start-Sleep -Milliseconds 400; continue }
        $tries++
        try {
            $sp.DiscardInBuffer()
            Tx ([byte[]]@(0x7F))
        } catch {
            try { $sp.Close() } catch { }
            Start-Sleep -Milliseconds 400
            continue
        }
        $b = Rx 400
        if ($b -eq 0x79) {
            Write-Host ("      ACK 0x79 after {0} tries - bootloader alive" -f $tries)
            return $true
        }
        if ($tries % 20 -eq 0) {
            Write-Host ("      still waiting... ({0} tries, {1}s left)" -f $tries, [int]($deadline - (Get-Date)).TotalSeconds)
        }
        Start-Sleep -Milliseconds 200
    }
    return $false
}

try {
    # --- 1. sync ---
    Write-Host ("[1/6] waiting for bootloader (up to {0}s) ..." -f $SyncWait)
    Write-Host "      >>> hold BOOT0, then replug USB <<<"
    if (-not (Wait-Bootloader $SyncWait)) {
        throw "bootloader not responding (no 0x79)"
    }

    # --- 2. get (version + command list) ---
    Write-Host "[2/6] GET ..."
    $cmds = @()
    try {
        SendCmd 0x00 "GET"
        $n = Rx 2000
        if ($n -lt 0) { throw "no length" }
        $ver = Rx 2000
        $cmds = @()
        for ($i = 0; $i -le $n; $i++) { $cmds += (Rx 2000) }
        ExpectAck "GET end"
        Write-Host ("      bootloader v{0}.{1}" -f (($ver -shr 4) -band 0xF), ($ver -band 0xF))
        Write-Host ("      commands: " + (($cmds | ForEach-Object { '0x{0:X2}' -f $_ }) -join ' '))
    } catch {
        Write-Host ("      GET failed ({0}) - continuing anyway" -f $_.Exception.Message)
    }

    # --- 3. erase ---
    Write-Host "[3/6] mass erase ..."
    SendCmd 0x43 "ERASE"
    Tx ([byte[]]@(0xFF, 0x00))
    ExpectAck "ERASE mass" 40000
    Write-Host "      erase done"

    # --- 4. program ---
    Write-Host "[4/6] programming ..."
    $total = $data.Length
    $off = 0
    $chunks = 0
    while ($off -lt $total) {
        $len = [Math]::Min($chunk, $total - $off)
        $payload = New-Object byte[] $len
        [Array]::Copy($data, $off, $payload, 0, $len)
        Write-Chunk ([uint32]($baseAddr + $off)) $payload
        $off += $len
        $chunks++
        if ($chunks % 32 -eq 0 -or $off -ge $total) {
            Write-Host ("      {0,6} / {1} bytes  ({2:N1}%)" -f $off, $total, (100.0 * $off / $total))
        }
    }
    Write-Host "      programming done"

    # --- 5. verify ---
    if (-not $NoVerify -and ($cmds -contains 0x11)) {
        Write-Host "[5/6] verifying ..."
        $off = 0
        $bad = 0
        while ($off -lt $total) {
            $len = [Math]::Min($chunk, $total - $off)
            $rd = Read-Chunk ([uint32]($baseAddr + $off)) $len
            for ($i = 0; $i -lt $len; $i++) {
                if ($rd[$i] -ne $data[$off + $i]) { $bad++ }
            }
            $off += $len
            if ($off % 8192 -eq 0 -or $off -ge $total) {
                Write-Host ("      {0,6} / {1} bytes  (mismatch: {2})" -f $off, $total, $bad)
            }
        }
        if ($bad -ne 0) { throw "verify FAILED: $bad mismatched bytes" }
        Write-Host "      verify OK - flash content matches"
    } else {
        Write-Host "[5/6] verify skipped"
    }

    # --- 6. run ---
    if (-not $NoRun) {
        Write-Host "[6/6] GO 0x08000000 ..."
        $a = [byte[]]@(0x08, 0x00, 0x00, 0x00)
        SendCmd 0x21 "GO"
        Tx ([byte[]]@($a[0], $a[1], $a[2], $a[3], ([byte]($a[0] -bxor $a[1] -bxor $a[2] -bxor $a[3]))))
        ExpectAck "GO addr"
        Write-Host "      user program started"
    }

    Write-Host ""
    Write-Host "*** FLASH SUCCESS ***"
}
catch {
    Write-Host ""
    Write-Host ("*** FLASH FAILED: {0}" -f $_.Exception.Message)
    exit 1
}
finally {
    if ($sp.IsOpen) { $sp.Close() }
}
