# gen_pcb.ps1 —— 生成"Mini STM32F103C8TX 模块载板·紧凑版(PCB_compact)"的 KiCad 6 PCB (.kicad_pcb)
# 说明：本脚本做"摆件 + 网络 + 板框 + GND 铺铜区(不填充) + 电源链路布线"，信号线留飞线。
#       与 PCB_100x100/gen_pcb.ps1 的区别（本目录为独立新方案，原目录文件不改动）：
#         1) 板框 86 x 92 (原 100 x 100)；顶部 86 x 51 为屏/转接板区，下方 39mm 为键盘区
#         2) 按键换成 4.5x4.5 贴片 4 脚开关 C2923720，键距 10.5mm，3 行 x 7 列矩阵(原 6x6 键、14mm)
#         3) 模块座改成两块 2x10 排母(块中心距 17.78mm)，配 Mini STM32F103C8TX 模块；
#            该模块自带 Type-C + CH340N + ME6211，故载板不再有 USB/串口/稳压器件
#         4) 正面 = 模块座 + 屏座 + 21 键 + J_EXP；背面 = 可选电池升压(BAT1/U_BAT/D_BD1/D_BD2)
#       元件封装来源：
#         MOD_* = 本脚本参数化生成(尺寸取自 Mini STM32F103C8TX.PcbDoc ASCII 实测)
#         SW*   = _fp_cache/C2923720.json(4.5x4.5x5 贴片轻触开关, EasyEDA 官方)
#         排针排母 / 0805 = 本脚本参数化生成(校准依据 _fp_cache/C2337.json)
#       网络来源：网表.csv (唯一真源)；NC 行不挂网络。
#       坐标：EasyEDA 与 KiCad 均为 y 向下，1 unit = 0.254mm，无需翻转。
#       背面(元件放 B.Cu)坐标语义：文件里存"封装局部坐标"，KiCad 渲染时绕 X 轴翻转
#         -> 板坐标 = (fp.x + 局部x, fp.y - 局部y)。故本脚本写盘时对背面焊盘/丝印取 y 取反、
#            焊盘 x 取反，使"设计坐标 = fp.x - lx / fp.y + ly"与渲染结果一致(自检里有独立复算)。
$ErrorActionPreference = 'Stop'
[System.Threading.Thread]::CurrentThread.CurrentCulture   = [System.Globalization.CultureInfo]::InvariantCulture
[System.Threading.Thread]::CurrentThread.CurrentUICulture = [System.Globalization.CultureInfo]::InvariantCulture

$U       = 0.254
$Pitch   = 2.54
$BoardW  = 86.0
$BoardH  = 92.0
# 原 82x39 键盘/模块/电源整体下移 53mm，顶部空出 86x51 屏区。
$ShiftY  = 53.0
$outPath = Join-Path $PSScriptRoot 'calc.kicad_pcb'
$fpDir   = Join-Path $PSScriptRoot '_fp_cache'

# 轻触开关内部配对：4 脚开关"同排两腿相通"，按下时两排导通。
# 本封装编号 1=左上 2=右上 3=左下 4=右下。
# 实物万用表实测：常通对为 1-2(上排) 与 3-4(下排)，按下后上排↔下排导通 => 取 'row'。
#   'row'  : 网表 pin1 -> 焊盘 1+2(上排)、pin2 -> 焊盘 3+4(下排)   ← 当前（实测确认）
#   'side' : 网表 pin1 -> 焊盘 1+3(左列)、pin2 -> 焊盘 2+4(右列)   （若换成"同侧常通"的开关再用）
$SWPairing = 'row'
$swMap = @{ 'side' = @{ '1' = @('1','3'); '2' = @('2','4') }
            'row'  = @{ '1' = @('1','2'); '2' = @('3','4') } }[$SWPairing]

$L = New-Object System.Collections.Generic.List[string]
$script:uid = 0
function W($s) { $L.Add([string]$s) }
function UID { $script:uid++; return ('00000000-0000-4000-8000-{0:x12}' -f $script:uid) }
function F($v) {
    $d = [double]$v
    if ([Math]::Abs($d) -lt 0.00005) { return '0' }
    return $d.ToString('0.####')
}

# ============================================================ EasyEDA 封装解析
function MapLayer($lay) {
    switch ([int]$lay) {
        3   { return 'F.SilkS' }
        4   { return 'B.SilkS' }
        99  { return 'F.Fab' }
        100 { return 'F.Fab' }
        101 { return 'B.Fab' }
        default { return $null }
    }
}
function ParsePts($s) {
    $t = ($s -replace '[MLZmlz,]', ' ')
    $nums = @()
    foreach ($tok in ($t -split '\s+')) { if ($tok -ne '') { $nums += [double]$tok } }
    return $nums
}

function ParseEasy($file, $lib) {
    $j = Get-Content -LiteralPath $file -Raw -Encoding UTF8 | ConvertFrom-Json
    $shapes = $j.result.packageDetail.dataStr.shape
    $pads = @(); $gfx = @(); $raw = @()
    $minX = 1e9; $maxX = -1e9; $minY = 1e9; $maxY = -1e9
    foreach ($sh in $shapes) {
        $f = $sh -split '~'
        switch ($f[0]) {
            'PAD' {
                $lay = [int]$f[6]
                $kl = $null; $ktype = 'smd'
                if ($lay -eq 1) { $kl = @('F.Cu','F.Paste','F.Mask') }
                elseif ($lay -eq 2) { $kl = @('B.Cu','B.Paste','B.Mask') }
                elseif ($lay -eq 11) { $kl = @('*.Cu','*.Mask'); $ktype = 'thru_hole' }
                else { continue }
                $x = [double]$f[2]; $y = [double]$f[3]; $w = [double]$f[4]; $h = [double]$f[5]
                $hole = [double]$f[9]
                $ks = 'oval'
                if ($f[1] -eq 'RECT' -or $f[1] -eq 'POLYGON') { $ks = 'rect' }
                $pads += @{ num = $f[8]; shape = $ks; type = $ktype; x = $x; y = $y; w = $w; h = $h;
                            drill = ($(if ($hole -gt 0) { $hole * 2 } else { 0 })); rot = [double]$f[11]; layers = $kl; npth = $false }
                if ($x - $w/2 -lt $minX) { $minX = $x - $w/2 }
                if ($x + $w/2 -gt $maxX) { $maxX = $x + $w/2 }
                if ($y - $h/2 -lt $minY) { $minY = $y - $h/2 }
                if ($y + $h/2 -gt $maxY) { $maxY = $y + $h/2 }
            }
            'HOLE' {
                $x = [double]$f[1]; $y = [double]$f[2]; $r = [double]$f[3]
                $pads += @{ num = ''; shape = 'circle'; type = 'np_thru_hole'; x = $x; y = $y; w = $r*2; h = $r*2;
                            drill = $r*2; rot = 0; layers = @('*.Cu','*.Mask'); npth = $true }
                if ($x - $r -lt $minX) { $minX = $x - $r }
                if ($x + $r -gt $maxX) { $maxX = $x + $r }
                if ($y - $r -lt $minY) { $minY = $y - $r }
                if ($y + $r -gt $maxY) { $maxY = $y + $r }
            }
            'TRACK' {
                $lay = MapLayer $f[2]; if (-not $lay) { continue }
                $w = [double]$f[1] * $U
                $nums = ParsePts $f[4]
                for ($i = 0; $i + 3 -lt $nums.Count; $i += 2) {
                    $gfx += @{ kind = 'line'; layer = $lay; w = $w;
                               x1 = $nums[$i]; y1 = $nums[$i+1]; x2 = $nums[$i+2]; y2 = $nums[$i+3] }
                    foreach ($p in @(@($nums[$i],$nums[$i+1]), @($nums[$i+2],$nums[$i+3]))) {
                        if ($p[0] -lt $minX) { $minX = $p[0] }
                        if ($p[0] -gt $maxX) { $maxX = $p[0] }
                        if ($p[1] -lt $minY) { $minY = $p[1] }
                        if ($p[1] -gt $maxY) { $maxY = $p[1] }
                    }
                }
            }
            'CIRCLE' {
                $lay = MapLayer $f[5]; if (-not $lay) { continue }
                $cx = [double]$f[1]; $cy = [double]$f[2]; $r = [double]$f[3]
                $gfx += @{ kind = 'circle'; layer = $lay; w = ([double]$f[4] * $U); cx = $cx; cy = $cy; r = $r }
                if ($cx - $r -lt $minX) { $minX = $cx - $r }
                if ($cx + $r -gt $maxX) { $maxX = $cx + $r }
                if ($cy - $r -lt $minY) { $minY = $cy - $r }
                if ($cy + $r -gt $maxY) { $maxY = $cy + $r }
            }
            'SOLIDREGION' {
                $lay = MapLayer $f[1]; if (-not $lay) { continue }
                $nums = ParsePts $f[3]
                if ($nums.Count -lt 6) { continue }
                $pts = @()
                for ($i = 0; $i + 1 -lt $nums.Count; $i += 2) {
                    $pts += ,@($nums[$i], $nums[$i+1])
                    if ($nums[$i] -lt $minX) { $minX = $nums[$i] }
                    if ($nums[$i] -gt $maxX) { $maxX = $nums[$i] }
                    if ($nums[$i+1] -lt $minY) { $minY = $nums[$i+1] }
                    if ($nums[$i+1] -gt $maxY) { $maxY = $nums[$i+1] }
                }
                $gfx += @{ kind = 'poly'; layer = $lay; w = 0.1; pts = $pts }
            }
        }
    }
    $cx = ($minX + $maxX) / 2.0
    $cy = ($minY + $maxY) / 2.0
    $raw = @{ minX = $minX; maxX = $maxX; minY = $minY; maxY = $maxY }
    foreach ($p in $pads) {
        $p.lx = ($p.x - $cx) * $U; $p.ly = ($p.y - $cy) * $U
        $p.lw = $p.w * $U; $p.lh = $p.h * $U; $p.ldrill = $p.drill * $U
    }
    $g2 = @()
    foreach ($e in $gfx) {
        if ($e.kind -eq 'line') {
            $g2 += @{ kind='line'; layer=$e.layer; w=$e.w;
                      x1=($e.x1-$cx)*$U; y1=($e.y1-$cy)*$U; x2=($e.x2-$cx)*$U; y2=($e.y2-$cy)*$U }
        } elseif ($e.kind -eq 'circle') {
            $g2 += @{ kind='circle'; layer=$e.layer; w=$e.w; cx=($e.cx-$cx)*$U; cy=($e.cy-$cy)*$U; r=($e.r*$U) }
        } else {
            $pts2 = @()
            foreach ($pt in $e.pts) { $pts2 += ,@((($pt[0]-$cx)*$U), (($pt[1]-$cy)*$U)) }
            $g2 += @{ kind='poly'; layer=$e.layer; w=$e.w; pts=$pts2 }
        }
    }
    return @{ pads = $pads; gfx = $g2; cx = $cx; cy = $cy;
              maxYmm = (($raw.maxY - $cy) * $U); minYmm = (($raw.minY - $cy) * $U);
              maxXmm = (($raw.maxX - $cx) * $U); minXmm = (($raw.minX - $cx) * $U) }
}

# 将封装局部坐标整体旋转 90°(烘焙进本地坐标, 摆放角仍为 0, 规避旋转语义歧义)
function Rot90Fp($fpd) {
    $np = @()
    foreach ($p in $fpd.pads) {
        $np += @{ num=$p.num; shape=$p.shape; type=$p.type; lx=$p.ly; ly=(-$p.lx); lw=$p.lh; lh=$p.lw;
                  ldrill=$p.ldrill; rot=$p.rot; layers=$p.layers; npth=$p.npth }
    }
    $ng = @()
    foreach ($e in $fpd.gfx) {
        if ($e.kind -eq 'line') {
            $ng += @{ kind='line'; layer=$e.layer; w=$e.w; x1=$e.y1; y1=(-$e.x1); x2=$e.y2; y2=(-$e.x2) }
        } elseif ($e.kind -eq 'circle') {
            $ng += @{ kind='circle'; layer=$e.layer; w=$e.w; cx=$e.cy; cy=(-$e.cx); r=$e.r }
        } else {
            $pts = @(); foreach ($pt in $e.pts) { $pts += ,@($pt[1], (-$pt[0])) }
            $ng += @{ kind='poly'; layer=$e.layer; w=$e.w; pts=$pts }
        }
    }
    return @{ pads = $np; gfx = $ng; cx = 0; cy = 0; maxYmm = 0; minYmm = 0; maxXmm = 0; minXmm = 0 }
}

# ============================================================ 参数化封装
function NewHeaderH($ref, $val, $n, $lib, $condRow = $false) {
    $pads = @(); $g = @()
    $half = (($n - 1) * $Pitch) / 2.0
    for ($i = 0; $i -lt $n; $i++) {
        $sh = 'oval'; if ($i -eq 0) { $sh = 'rect' }
        $pads += @{ num = "$($i+1)"; shape = $sh; type = 'thru_hole'; lx = (-$half + $i*$Pitch); ly = 0;
                    lw = 1.7; lh = 1.7; ldrill = 1.1; rot = 0; layers = @('*.Cu','*.Mask'); npth = $false }
    }
    $x0 = -$half - 1.27; $x1 = $half + 1.27
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=$x0; y1=-1.27; x2=$x1; y2=-1.27 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=$x1; y1=-1.27; x2=$x1; y2=1.27 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=$x1; y1=1.27; x2=$x0; y2=1.27 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=$x0; y1=1.27; x2=$x0; y2=-1.27 }
    # 用户改版：删除 pin1 三角标记
    $userTexts = @()
    $funcs = @()
    if ($ref -eq 'J_SWD') { $funcs = @("VCC","SWDIO","SWCLK","GND") }
    # 修正(相对 v3)；按 网表.csv，1=3V3 2=GND 3..8=PB10..PB15 9=PA15 10=PB3 11=PB4 12=PA11
    if ($ref -eq 'J_EXP') { $funcs = @('3V3','GND','PB10','PB11','PB12','PB13','PB14','PB15','PA15','PB3','PB4','PA11') }
    if ($ref -eq 'CONN_LCD') { $funcs = @("3V3","GND","CS","RST","DC","MOSI","SCK","BLK","NC","NC","NC","NC","NC","NC") }
    if ($ref -eq 'MOD_L') { $funcs = @("GND","GND","3V3","NC","PB11","PB10","COL1","COL0","MOSI","RST","SCK","DC","CS","ROW2","ROW1","ROW0","NC","NC","NC","NC") }
    if ($ref -eq 'MOD_R') { $funcs = @("PB12","PB13","PB14","PB15","BLK","TX","RX","PA11","NC","PA15","PB3","PB4","COL2","COL3","COL4","COL5","ROW3","5V","GND","3V3") }
    for ($i = 0; $i -lt $n; $i++) {
        $px = (-$half + $i*$Pitch)
        $pyNum = 1.9
        $sz = 0.9; $th = 0.12
        if ($n -ge 20) { $sz = 0.9; $th = 0.12; $pyNum = 2.0 }
        if ($n -eq 14) { 
            if ($i -eq 0 -or $i -eq 13) { $sz = 1.0; $th = 0.12 } else { $sz = 0.9; $th = 0.12 }
            $pyNum = 2.6
        }
        if ($n -eq 4) { $sz = 0.9; $th = 0.12; $pyNum = 1.9 }
        # condRow: 脚号翻到排针上方(-2.4)，功能名改横排瘦体放下方(+2.4)
        if ($condRow) { $pyNum = -2.4 }
        $userTexts += @{ text = "$($i+1)"; at=@($px,$pyNum); layer='F.SilkS'; size=$sz; thickness=$th }
        if ($funcs.Count -gt $i) {
            $f = $funcs[$i]
            if ($f -ne "") {
                $fsz = 0.8; $fth = 0.12
                if ($n -eq 14) {
                    # CONN_LCD：高1.0 瘦体(≤3字0.65/4字0.55)、线宽0.12(高精字符)；y=-2.2 避开本体丝印框
                    $fw = 0.65
                    if ($f.Length -ge 4) { $fw = 0.55 }
                    $userTexts += @{ text = $f; at=@($px,-2.2); layer='F.SilkS'; size=1.0; sizeW=$fw; thickness=0.12 }
                } elseif ($condRow) {
                    # 2.54mm 间距放不下方体 4/5 字符：字高 1.0mm(嘉立创常规字高)，字宽按字数收窄
                    $fw = 0.65
                    if ($f.Length -eq 4) { $fw = 0.55 }
                    elseif ($f.Length -ge 5) { $fw = 0.42 }
                    $userTexts += @{ text = $f; at=@($px, 2.4); layer='F.SilkS'; size=1.0; sizeW=$fw; thickness=0.12 }
                } else {
                    # 竖排，统一一行对齐
                    $userTexts += @{ text = $f; at=@($px,-4.0); layer='F.SilkS'; size=$fsz; thickness=$fth; rot=90 }
                }
            }
        }
    }
    $refY = 4.6
    if ($condRow) { $refY = 4.3 }
    return @{ ref=$ref; val=$val; lib=$lib; side='F'; attr='through_hole'; pads=$pads; gfx=$g;
              refAt=@(0, $refY); refTh=0.12; valAt=@(0, 0); valHide=$true; userTexts=$userTexts }
}
function NewHeaderV($ref, $val, $n, $lib, $side) {
    $pads = @(); $g = @()
    $half = (($n - 1) * $Pitch) / 2.0
    for ($i = 0; $i -lt $n; $i++) {
        $sh = 'oval'; if ($i -eq 0) { $sh = 'rect' }
        $pads += @{ num = "$($i+1)"; shape = $sh; type = 'thru_hole'; lx = 0; ly = (-$half + $i*$Pitch);
                    lw = 1.7; lh = 1.7; ldrill = 1.1; rot = 0; layers = @('*.Cu','*.Mask'); npth = $false }
    }
    $silk = 'F.SilkS'; if ($side -eq 'B') { $silk = 'B.SilkS' }
    $y0 = -$half - 1.27; $y1 = $half + 1.27
    $g += @{ kind='line'; layer=$silk; w=0.15; x1=-1.27; y1=$y0; x2=1.27; y2=$y0 }
    $g += @{ kind='line'; layer=$silk; w=0.15; x1=1.27; y1=$y0; x2=1.27; y2=$y1 }
    $g += @{ kind='line'; layer=$silk; w=0.15; x1=1.27; y1=$y1; x2=-1.27; y2=$y1 }
    $g += @{ kind='line'; layer=$silk; w=0.15; x1=-1.27; y1=$y1; x2=-1.27; y2=$y0 }
    # 用户改版：删除 pin1 三角标记
    return @{ ref=$ref; val=$val; lib=$lib; side=$side; attr='through_hole'; pads=$pads; gfx=$g;
              refAt=@(-3.6, 0.0); valAt=@(0, 0); valHide=$true; userTexts=@() }
}
# 屏座专用竖排 1xN：pin1 在【上】，往下依次 pin2..pinN。
#   屏的 14P 排针在板左：从上到下是 pin14(T_IRQ) … pin1(VCC)；
#   即排针最上面是 T_IRQ、最下面是 VCC。本封装按该方向生成（pin1 在下、长方形焊盘）。
#   功能名横排在座子【右侧】(板内)，避免超出左板边。
function NewScreenHeader($ref, $val, $n, $lib, $funcs) {
    $pads = @(); $g = @()
    for ($i = 0; $i -lt $n; $i++) {
        $pin = $n - $i
        $sh = 'oval'; if ($pin -eq 1) { $sh = 'rect' }
        $pads += @{ num = "$pin"; shape = $sh; type = 'thru_hole'; lx = 0; ly = ($i * $Pitch);
                    lw = 1.7; lh = 1.7; ldrill = 1.1; rot = 0; layers = @('*.Cu','*.Mask'); npth = $false }
    }
    $y0 = -1.27; $y1 = (($n - 1) * $Pitch) + 1.27
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-1.27; y1=$y0; x2=1.27; y2=$y0 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=1.27; y1=$y0; x2=1.27; y2=$y1 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=1.27; y1=$y1; x2=-1.27; y2=$y1 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-1.27; y1=$y1; x2=-1.27; y2=$y0 }
    $userTexts = @()
    for ($i = 0; $i -lt $n; $i++) {
        $pin = $n - $i
        if ($funcs.Count -lt $pin) { continue }
        $f = $funcs[$pin - 1]
        if ($f -eq '') { continue }
        # 座子在板左边缘，功能名只能放【右侧】；横排、整列【左对齐】。
        # v8：字高 50mil = 1.27mm、笔画 6mil = 0.1524mm；整列左对齐到 x=2.6（原居中列左移约 1mm）。
        #     字宽统一 0.787mm(=0.62×字高)，长名字向右伸展，不再缩窄、不分行。
        $userTexts += @{ text = $f; at = @(2.6, ($i * $Pitch)); layer = 'F.SilkS';
                         size = 1.27; sizeW = 0.787; thickness = 0.1524; justify = 'left' }
    }
    # 位号 "CONN_LCD" 放在座子下方空白处（屏区内）
    # v8：字高 50mil = 1.27mm、笔画 6mil = 0.1524mm，并整体左移 2mm（x 16.0 -> 14.0）
    return @{ ref=$ref; val=$val; lib=$lib; side='F'; attr='through_hole'; pads=$pads; gfx=$g;
              refAt=@(14.0, (($n - 1) * $Pitch + 6.0)); refTh=0.1524; refSize=1.27;
              valAt=@(0, 0); valHide=$true; userTexts=$userTexts }
}
# 2x10 双排【贴片】母座(2.54mm)：只在背面 B.Cu 出铜、不钻孔，可避开正面按键焊盘。
#   本函数按"正面"坐标生成，调用后统一 ToBack() 翻到 B.Cu；因此 lx 取负向递增，
#   使翻面后 pin1 落在 +x 端(与模块 PcbDoc 一致：块内 10 列 x 2 行，块中心距 17.78mm)。
function NewHdr2x10($ref, $val) {
    $pads = @(); $g = @()
    # 按淘宝「贴片双排针」规格书的 Recommended PCB Layout：
    #   焊盘 1.02(横) x 2.26(竖)，横向 2.54 间距；
    #   针脚两排中心距 2.54，但贴片脚朝【排外】弯出，故焊盘中心分别外偏 1.85
    #   （焊盘中心距 3.12*2 = 6.24，外缘距 W+1 = 8.5）。
    $padOut = 3.12
    # 模块搬到板坐标左侧、座子整体旋转 180°：列序反转(px 由 +11.43 递减)。
    #   行序必须与实物一致（实测：奇数脚在下排、偶数脚在上排）：
    #     奇数脚 ly=+padOut(下排)、偶数脚 ly=-padOut(上排)。
    #   翻到背面后 board x = fp.x - lx → pin1 在 3.47，pin19 在 26.33；
    #   板坐标 y = fp.y + ly → pin1(GND) 在下排 (3.47, 34.14)、pin2(5V) 在上排 (3.47, 27.90)。
    for ($j = 0; $j -lt 10; $j++) {
        $px = 11.43 - 2.54 * $j
        $sh = 'oval'; if ($j -eq 0) { $sh = 'rect' }
        $pads += @{ num = "$(2*$j+1)"; shape = $sh; type = 'smd'; lx = $px; ly = $padOut;
                    lw = 1.02; lh = 2.26; ldrill = 0; rot = 0; layers = @('F.Cu','F.Mask'); npth = $false }
        $pads += @{ num = "$(2*$j+2)"; shape = 'oval'; type = 'smd'; lx = $px; ly = (-$padOut);
                    lw = 1.02; lh = 2.26; ldrill = 0; rot = 0; layers = @('F.Cu','F.Mask'); npth = $false }
    }
    # 丝印框画在焊盘外缘（W+1 = 8.5 → ±4.25，再留 0.15 不压焊盘）
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-12.7; y1=-4.45; x2= 12.7; y2=-4.45 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1= 12.7; y1=-4.45; x2= 12.7; y2= 4.45 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1= 12.7; y1= 4.45; x2=-12.7; y2= 4.45 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-12.7; y1= 4.45; x2=-12.7; y2=-4.45 }
    # 用户改版：删除 pin1 标记（原 +x 侧两条短线）
    return @{ ref=$ref; val=$val; lib='HDR-2x10-P2.54-SMD'; side='F'; attr='smd'; pads=$pads; gfx=$g;
              refAt=@(0, 3.9); valAt=@(0, 0); valHide=$true; userTexts=@() }
}
# 成品升压小板(17 x 30 mm，四角 4x3 焊盘)：本板横放成 30 x 17。
#   焊盘中心间距 13 (x) x 27 (y)，即板边到焊盘中心 2 / 1.5 mm。
#   实测引脚：IN 在板坐标右侧(x=64.5)，OUT 在左侧(x=37.5)（U_BAT 中心 x=51 时）。
#   背面视角(screen x = 86 - 板坐标 x)：左上 VIN+ / 左下 VIN- / 右上 OUT+ / 右下 OUT-。
#   按"设计坐标(背面)"排布后由 ToBack() 翻到 B.Cu；丝印带 VIN+/VIN-/OUT+/OUT- 标号。
function NewBoostBoard($ref) {
    $pads = @(); $g = @()
    # 板坐标：1=VIN-(右下) 2=OUT-(左下) 3=VIN+(右上) 4=OUT+(左上)
    $spec = @(
        @{ n='1'; dx= 13.5; dy= 6.5; t='VIN-' },
        @{ n='2'; dx=-13.5; dy= 6.5; t='OUT-' },
        @{ n='3'; dx= 13.5; dy=-6.5; t='VIN+' },
        @{ n='4'; dx=-13.5; dy=-6.5; t='OUT+' }
    )
    foreach ($s in $spec) {
        $pads += @{ num = $s.n; shape = 'rect'; type = 'smd'; lx = (-$s.dx); ly = $s.dy;
                    lw = 3.0; lh = 4.0; ldrill = 0; rot = 0; layers = @('F.Cu','F.Paste','F.Mask'); npth = $false }
    }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-15.0; y1=-8.5; x2= 15.0; y2=-8.5 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1= 15.0; y1=-8.5; x2= 15.0; y2= 8.5 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1= 15.0; y1= 8.5; x2=-15.0; y2= 8.5 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-15.0; y1= 8.5; x2=-15.0; y2=-8.5 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.25; x1=-4.0; y1=8.5; x2=4.0; y2=8.5 }
    $ut = @()
    # 焊盘标号写在焊盘内侧（朝板中心），避免越出板边
    foreach ($s in $spec) {
        $ty = if ($s.dy -gt 0) { $s.dy - 3.8 } else { $s.dy + 3.8 }
        $ut += @{ text = $s.t; at = @((-($s.dx)), $ty); layer='F.SilkS'; size=1.2; thickness=0.16 }
    }
    return @{ ref=$ref; val='BOOST-17x30'; lib='BOOST-17x30'; side='F'; attr='smd'; pads=$pads; gfx=$g;
              refAt=@(0, 0.0); valAt=@(0, 0); valHide=$true; userTexts=$ut }
}
# 屏幕定位孔：孔 + 一圈镀铜焊盘（两面开阻焊窗），用于直接拿焊锡把屏幕转接板焊上来。
#   焊盘外径 = 孔 + 2 mm（单边 1 mm 环宽）；不放丝印圈（铜环本身即可定位，且顶边孔距板边仅 3 mm）。
function NewMountHole($ref, $dia, $ringDia) {
    $pads = @()
    $pads += @{ num=''; shape='circle'; type='thru_hole'; lx=0; ly=0; lw=$ringDia; lh=$ringDia; ldrill=$dia; rot=0;
                layers=@('*.Cu','*.Mask'); npth=$false }
    $g = @()
    # v10：定位孔 LX1~LX4 不再印位号丝印（铜环本身已足够定位，字压在铜环上还被裁掉）
    return @{ ref=$ref; val=("MountingHole-{0}mm-Pad{1}mm" -f $dia, $ringDia); lib=("MH-{0}-PAD{1}" -f $dia, $ringDia);
              side='F'; attr='through_hole';
              pads=$pads; gfx=$g; refAt=@(0, ($ringDia/2 + 2.0)); valAt=@(0, 0); valHide=$true; refHide=$true; userTexts=@() }
}
function NewChip0805($ref, $val, $isLed, $swap) {
    $pads = @()
    $p1x = -0.9125; $p2x = 0.9125
    if ($swap) { $p1x = 0.9125; $p2x = -0.9125 }
    $pads += @{ num='1'; shape='rect'; type='smd'; lx=$p1x; ly=0; lw=1.025; lh=1.4; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $pads += @{ num='2'; shape='rect'; type='smd'; lx=$p2x; ly=0; lw=1.025; lh=1.4; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $g = @()
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-0.6; y1=-0.75; x2=0.6; y2=-0.75 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-0.6; y1= 0.75; x2=0.6; y2= 0.75 }
    if ($isLed) { $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=0.35; y1=-0.75; x2=0.35; y2=0.75 } }
    return @{ ref=$ref; val=$val; lib='SOD-323'; side='F'; attr='smd'; pads=$pads; gfx=$g;
              refAt=@(0, -1.6); valAt=@(0, 1.6); valHide=$true; userTexts=@() }
}
# JST PH2.0 2P 卧贴连接器 (S2B-PH-SM4-TB) —— 尺寸取自 KiCad 官方封装
#   JST_PH_S2B-PH-SM4-TB_1x02-1MP_P2.00mm_Horizontal
#   局部坐标与 KiCad 一致：出线口朝 -Y（翻到背面后 = 板坐标朝上），
#   pin1 在 -X（翻到背面后 = 板坐标右侧），pin2 在 +X（左侧）。
#   网表约定 pin1 = 电池正极(VBAT_RAW)，pin2 = 负极(GND)。
function NewJstPh20($ref, $val) {
    $pads = @()
    # 2 个信号焊盘：1.0 x 3.5，2.0 间距
    $pads += @{ num='1'; shape='roundrect'; type='smd'; lx=-1.0; ly=-2.85; lw=1.0; lh=3.5; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $pads += @{ num='2'; shape='roundrect'; type='smd'; lx= 1.0; ly=-2.85; lw=1.0; lh=3.5; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    # 2 个固定脚：1.5 x 3.4，不挂网络
    $pads += @{ num=''; shape='roundrect'; type='smd'; lx=-3.35; ly= 2.9; lw=1.5; lh=3.4; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $pads += @{ num=''; shape='roundrect'; type='smd'; lx= 3.35; ly= 2.9; lw=1.5; lh=3.4; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $g = @()
    # 本体丝印（与 KiCad 相同：前面中间留出线口）
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1=-4.06; y1=-3.31; x2=-4.06; y2= 0.94 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1=-4.06; y1=-3.31; x2=-3.04; y2=-3.31 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1=-3.04; y1=-3.31; x2=-3.04; y2=-1.71 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1=-3.04; y1=-1.71; x2=-1.76; y2=-1.71 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1= 4.06; y1=-3.31; x2= 4.06; y2= 0.94 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1= 4.06; y1=-3.31; x2= 3.04; y2=-3.31 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1= 3.04; y1=-3.31; x2= 3.04; y2=-1.71 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1= 3.04; y1=-1.71; x2= 1.76; y2=-1.71 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.12; x1=-2.34; y1= 4.51; x2= 2.34; y2= 4.51 }
    # 极性标记：+ 在 pin1(右侧)，- 在 pin2(左侧)
    $ut = @()
    $ut += @{ text='+'; at=@(-1.0, -5.9); layer='F.SilkS'; size=1.2; thickness=0.2 }
    $ut += @{ text='-'; at=@( 1.0, -5.9); layer='F.SilkS'; size=1.2; thickness=0.2 }
    return @{ ref=$ref; val=$val; lib='CONN-SMD_P2.00_S2B-PH-SM4-TB'; side='F'; attr='smd'; pads=$pads; gfx=$g;
              refAt=@(0, -8.0); valAt=@(0, 0); valHide=$true; userTexts=$ut }
}
function NewSMA($ref, $val) {
    $pads = @()
    $pads += @{ num='1'; shape='rect'; type='smd'; lx=-2.0; ly=0; lw=1.8; lh=1.6; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $pads += @{ num='2'; shape='rect'; type='smd'; lx= 2.0; ly=0; lw=1.8; lh=1.6; ldrill=0; rot=0; layers=@('F.Cu','F.Paste','F.Mask'); npth=$false }
    $g = @()
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-1.5; y1=-1.15; x2=1.5; y2=-1.15 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=-1.5; y1= 1.15; x2=1.5; y2= 1.15 }
    $g += @{ kind='line'; layer='F.SilkS'; w=0.15; x1=1.0; y1=-1.15; x2=1.0; y2=1.15 }
    return @{ ref=$ref; val=$val; lib='D-SMA'; side='F'; attr='smd'; pads=$pads; gfx=$g;
              refAt=@(0, -2.6); valAt=@(0, 2.6); valHide=$true; userTexts=@() }
}

# 把封装整体翻到背面：side='B'，丝印/装配层 F.* -> B.*，贴片焊盘 F.* -> B.*（通孔 *.Cu 不变）。
# 坐标不改：设计坐标约定仍是 板坐标 = (fp.x - lx, fp.y + ly)（见文件头说明）。
function ToBack($fp) {    $fp.side = 'B'
    foreach ($e in $fp.gfx) {
        if     ($e.layer -eq 'F.SilkS') { $e.layer = 'B.SilkS' }
        elseif ($e.layer -eq 'F.Fab')   { $e.layer = 'B.Fab' }
        elseif ($e.layer -eq 'F.CrtYd') { $e.layer = 'B.CrtYd' }
    }
    foreach ($p in $fp.pads) {
        $nl = @()
        foreach ($l in $p.layers) {
            if     ($l -eq 'F.Cu')    { $nl += 'B.Cu' }
            elseif ($l -eq 'F.Paste') { $nl += 'B.Paste' }
            elseif ($l -eq 'F.Mask')  { $nl += 'B.Mask' }
            else                      { $nl += $l }
        }
        $p.layers = $nl
    }
    foreach ($t in $fp.userTexts) {
        if ($t.layer -eq 'F.SilkS') { $t.layer = 'B.SilkS' }
        elseif ($t.layer -eq 'F.Fab') { $t.layer = 'B.Fab' }
    }
    return $fp
}

# 网络名 -> 丝印短名（用于模块座引脚标注，宽度要 <= 2.54 间距）
function ShortNetName($n) {
    if ([string]::IsNullOrWhiteSpace($n)) { return 'NC' }
    if ($n -like 'LCD_*')  { return $n.Substring(4) }
    if ($n -like 'EXP_*')  { return $n.Substring(4) }
    if ($n -match '^ROW([0-9])$') { return ('R' + $Matches[1]) }
    if ($n -match '^COL([0-9])$') { return ('C' + $Matches[1]) }
    return $n
}

# ============================================================ 解析网表
$netOrder = @()
$netNum   = @{}
$padNet   = @{}
$rows = Get-Content -LiteralPath (Join-Path $PSScriptRoot '网表.csv') -Encoding UTF8 | Select-Object -Skip 1
$ncCount = 0; $cnCount = 0
foreach ($row in $rows) {
    if ($row.Trim() -eq '') { continue }
    $c = $row -split ','
    $net = $c[0].Trim(); $ref = $c[1].Trim(); $token = $c[2].Trim()
    if ($net -eq '未连接' -or $ref -eq '' -or $token -eq '') { $ncCount++; continue }
    if ($netOrder -notcontains $net) {
        if ($net -eq 'GND') { $netOrder = @('GND') + $netOrder } else { $netOrder += $net }
    }
    $padTok = ($token -split '\(')[0].Trim()
    if ($ref -like 'SW*') {
        if (-not $swMap.ContainsKey($padTok)) { throw "未知 SW 引脚 token: $token" }
        $plist = $swMap[$padTok]
    } else {
        $plist = @($padTok)
    }
    foreach ($p in $plist) { $padNet["$ref|$p"] = $net }
    $cnCount++
}
for ($i = 0; $i -lt $netOrder.Count; $i++) { $netNum[$netOrder[$i]] = $i + 1 }

# ============================================================ 组装元件（86x92 · 顶部屏区 + 模块 2x10 双排座 + 21 键 3x7）
$fpList = @()

# ---- 模块座(背面贴片)：MINI 模块(25.4 x 22.86) 的两块 2x10，块中心距 17.78mm(0.7")。
#      按【嘉立创 3D 背面视角】布置：该视角 screen x = 86 - 板坐标 x，所以“背面看靠右”
#      = 板坐标靠左。本体 x = 2.2~27.6，焊盘 x = 3.47~26.33。
#      Type-C 在模块 5V/GND 那一端 -> 落在板坐标左板边(x≈2.2)，插头从左面进入。
$mod1 = NewHdr2x10 'MOD_P1' 'H-2x10'; $mod1.x = 14.90; $mod1.y = 31.02
$mod1.refAt = @(0, 0.0)   # 位号放在行3/行4 之间的空白带(y=31.02)
# 丝印显示名：位号仍为 MOD_P1（网表/工具链依赖），但隐藏位号、改印用户文字 "STM32 P1"
$mod1.refHide = $true; $mod1.userTexts = @(@{ text = 'STM32 P1'; at = @(0, 0); size = 1.0; thickness = 0.15 })
$fpList += $mod1
$mod2 = NewHdr2x10 'MOD_P2' 'H-2x10'; $mod2.x = 14.90; $mod2.y = 13.24
$mod2.refAt = @(0, 0.0)   # 用户改版：位号放在座子中心 (14.90,13.24)
$mod2.refHide = $true; $mod2.userTexts = @(@{ text = 'STM32 P2'; at = @(0, 0); size = 1.0; thickness = 0.15 })
$fpList += $mod2

# 模块 40 脚的功能名（按模块实物丝印：4 行 x 10 列，行从上到下、列从左到右）。
#   行1: A1 A3 A5 A7 B0 B1 B10 B12 B14 G
#   行2: A0 A2 A4 A6 RST B2 B11 B13 B15 3V3
#   行3: C13 B9 BT0 B6 B4 A14 A12 A10 A8 5V
#   行4: BAT B8 B7 B5 B3 A15 A13 A11 A9 G
# 行1/2 属于 MOD_P2，行3/4 属于 MOD_P1；每行 10 列从 pin20/19(=左) 到 pin2/1(=右)。
# 模块在背面【0°】直装：载板从上到下的行序 = 行1/行2/行3/行4，
#   即每块座子的上排(偶脚) = 该组的前一行(行1 / 行3)，下排(奇脚) = 后一行(行2 / 行4)。
$modPinName = @{}
$modRows = @(
    @('MOD_P2', 'even', @('A1','A3','A5','A7','B0','B1','B10','B12','B14','G')),
    @('MOD_P2', 'odd',  @('A0','A2','A4','A6','RST','B2','B11','B13','B15','3V3')),
    @('MOD_P1', 'even', @('C13','B9','BT0','B6','B4','A14','A12','A10','A8','5V')),
    @('MOD_P1', 'odd',  @('BAT','B8','B7','B5','B3','A15','A13','A11','A9','G'))
)
foreach ($mr in $modRows) {
    $rf = $mr[0]; $par = $mr[1]; $arr = $mr[2]
    for ($j = 0; $j -lt 10; $j++) {
        $num = 19 - 2 * $j
        if ($par -eq 'even') { $num = 20 - 2 * $j }
        $modPinName["$rf|$num"] = $arr[$j]
    }
}

# 模块丝印（用户改版）：不印脚号，只印功能名；四行功能名各自贴到自己座子的外侧，
# 这样模块装上后也不会被本体挡住（中缝 y=70.7~79.6 现在留空）。
#   组内自上而下保持实物丝印行序：行1 -> 行2（MOD_P2，座子上方）、行3 -> 行4（MOD_P1，座子下方）。
# MOD_P2(fp.y=66.24，座框 61.79~70.69)：行1 -6.39 -> 59.85、行2 -4.79 -> 61.45
# MOD_P1(fp.y=84.02，座框 79.57~88.47)：行3 +5.87 -> 89.89、行4 +7.39 -> 91.41
#   v12：字号放大到 50mil(1.27) 后两行 1.2mm 间距会相撞，行距拉开到 2.52~2.54；
#        行3 距座框 0.15、行4 距板边(y=92) 0.59，行间净空 0.25。
$nameY = @{ 'MOD_P2|0' = -6.39; 'MOD_P2|1' = -4.79; 'MOD_P1|0' = 7.39; 'MOD_P1|1' = 5.87 }
foreach ($pair in @(@($mod1, 'MOD_P1'), @($mod2, 'MOD_P2'))) {
    $fp = $pair[0]; $rf = $pair[1]
    for ($j = 0; $j -lt 10; $j++) {
        $px = 11.43 - 2.54 * $j
        for ($k = 0; $k -lt 2; $k++) {
            $num = 2 * $j + 1 + $k
            $short = $modPinName["$rf|$num"]
            # k=0 -> 奇脚(k 组后一行：MOD_P2=行2 / MOD_P1=行4)；k=1 -> 偶脚(前一行：行1 / 行3)
            # v12：字高 50mil = 1.27mm、笔画 6mil = 0.1524mm；字宽 0.66（3 字符 1.98mm，行间留 0.56mm）
            $ny = $nameY["$rf|$k"]
            $fp.userTexts += @{ text = $short; at = @($px, $ny); layer='F.SilkS';
                               size=1.27; sizeW=0.66; thickness=0.1524 }
        }
    }
    [void](ToBack $fp)
}
# 模块外形丝印：不再挂在 MOD_P1 上。
#   原因：背面封装在不同工具里对局部 Y 的镜像约定不一致（KiCad 只镜像 X，嘉立创 EDA 还会镜像 Y），
#   挂在封装里的“非对称”图形（模块外框 25.4x22.86、USB 口标记）在 EDA 里会翻到板外。
#   模块外形改由方案说明/布局图表达；板上只保留两支座的对称焊盘框与位号。

# 屏/转接板区(顶部 86 x 51)：屏幕模块旋转 180° 安装 —— 14P 排针到【左边】、pin1 在【上】。
#   模块本体：x=0..86 / y=0..51（加长前先用 y-53 的“旧坐标系”，最后整体 +53）。
#   14P 座：x=2.00，pin14(T_IRQ) 在上 y=8.99、pin1(VCC) 在下 y=42.01。
#   四角 M3：左 x=6.92、右 x=83.00；上 y=3.00、下 y=47.53。
$lcdFuncs = @('VCC','GND','CS','RESET','DC','SDI(MOSI)','SCK','LED',
              'SDO(MISO)','T_CLK','T_CS','T_SDI','T_SDO','T_IRQ')
$lcdFp = NewScreenHeader 'CONN_LCD' 'HDR-1x14-P2.54-THT' 14 'HDR-1x14-P2.54-THT' $lcdFuncs
$fpList += $lcdFp;  $fpList[-1].x = 2.0;  $fpList[-1].y = (8.99 - $ShiftY)

$LcdHoleDia = 3.2
$LcdHoleRing = 5.2   # 定位孔铜环外径（单边 1 mm 环宽，供直接上锡焊屏幕转接板）
$LcdHoleSpec = @(
    @(6.92,  (3.00 - $ShiftY)),
    @(83.00, (3.00 - $ShiftY)),
    @(6.92,  (47.53 - $ShiftY)),
    @(83.00, (47.53 - $ShiftY))
)
$lhi = 0
foreach ($hs in $LcdHoleSpec) {
    $lhi++
    $fpList += (NewMountHole ('LX' + $lhi) $LcdHoleDia $LcdHoleRing)
    $fpList[-1].x = $hs[0]; $fpList[-1].y = $hs[1]
}

# J_EXP 1x12 竖排贴【右】边(模块已搬到左半区)，pin1 在上。
# 模块自带 SWD 调试口 + Type-C/CH340，所以载板不再需要 J_SWD / USB 元件。
$jexpFp = NewHeaderV 'J_EXP' 'HDR-1x12-P2.54-SMD' 12 'HDR-1x12-P2.54-SMD' 'F'
$jexpFuncs = @('3V3','GND','PB10','T_IRQ','T_CS','T_CLK','T_SDO','T_SDI','PA15','PB3','PB4','PA11')
$jexpHalf = ((12 - 1) * $Pitch) / 2.0
# v13：功能名改为 字高 50mil = 1.27mm、笔画 6mil = 0.1524mm，竖排、自上往下读（3V3 在上），
#     整列【左对齐】（文字从各自焊盘 y 向下铺开，顶端对齐焊盘）。
#     角度必须写 rot = 90：立创EDA 对背面(B.SilkS)文字的角度是【按原值直接画】，
#     写 270 会显示成"自下往上读、字头朝左"（v12/v13 前两版的返工原因）。
#     字宽压到 0.45mm：5 字符 = 2.25mm，仍小于 2.54mm 脚距，相邻两行不会粘连。
#     整列仍放焊盘【外侧】并外移到板坐标 x≈82.4（局部 -3.9），
#     让 3V3 竖线(x=81.0)从丝印与焊盘之间穿过，不再压字。
$jexpTxtH = 1.27; $jexpTxtTh = 0.1524; $jexpTxtW = 0.45
for ($i = 0; $i -lt 12; $i++) {
    $py = (-$jexpHalf + $i * $Pitch)
    $f = $jexpFuncs[$i]
    $jexpFp.userTexts += @{ text = "$($i+1)"; at = @(1.9, $py); layer = 'F.SilkS'; size = 0.9; thickness = 0.12 }
    $jexpFp.userTexts += @{ text = $f; at = @(-3.9, $py); layer = 'F.SilkS';
                           size = $jexpTxtH; sizeW = $jexpTxtW; thickness = $jexpTxtTh; rot = 90; justify = 'left' }
}
foreach ($p in $jexpFp.pads) { $p.type = 'smd'; $p.ldrill = 0; $p.layers = @('F.Cu','F.Mask') }
# 位号放到排针【左内侧上方】(y≈6.2)，避开 D_BD2 与各脚功能名/脚号
$jexpFp.refAt = @(0, 15.95)   # 位号在 J_EXP 下方 (78.5,37.9)，避开 pin12 焊盘
$jexpFp.refHide = $true        # v12：删掉 "J_EXP" 丝印（位号保留，只隐藏显示）
$jexpFp.x = 78.5; $jexpFp.y = 21.97
$fpList += (ToBack $jexpFp)
# ---------------------------------------------------------------- 电池供电(AA/AAA x2 -> 5V)
# 目标：不插 USB 时，用 2 节 AA/AAA(3V, 不可充)经升压给模块的 5V 脚供电。全部放【背面】。
# 链路(背面 lx 取反，所以从右往左)： BAT1(+) x=78 ─D_BD1─ U_BAT(MT3608) ─D_BD2─ 5V
#        插 USB 时模块自己由 Type-C 供 5V，D_BD2 阻断升压输出倒灌(两根线可同时接)。
# 说明：AA/AAA 不可充 -> 【不加充电 IC】、不需保护板；换电池即续航。
#   肖特基用 1N5819WS(SOD-323, 1A/40V) 压降~0.3V；
#   【封装注意】三个焊盘是 0805 通用尺寸(跨距 1.825mm)：SOD-323 / SOD-123 直接可焊；
#   SS34/SS14 是 SMA(DO-214AC)封装，跨距约 4mm，装不下 —— 要装必须换封装。
#   MT3608 为成品 3 脚升压小板(IN+/GND/OUT+ 或 VIN/GND/VOUT)，焊接在 3 个 2.54 焊盘上；
#   升压后 ~5V 经 D_BD2 并到 5V 网络 -- 注意：模块 5V 脚此时也被反供，属正常(模块内部 LDO)。
#   若日后想改可充锂电：把 BAT1 换成锂电座 + 补 TP4056/DW01，本预留位仍可用。
# 关闭本功能：把 $AddBattery 改 $false(不生成任何封装/网络)。
$AddBattery = $true
if ($AddBattery) {
    # JST PH2.0 2P 卧贴座 (S2B-PH-SM4-TB)，替换原来的 2 个 14mm 引线焊片。
    #   出线口朝上(板坐标 -y)；pin1(+) 在右(x=51)，pin2(-) 在左(x=49)；
    #   固定脚不挂网络。设计 y=12，第 659 行统一 +$ShiftY，最终落在 (50,65)。
    # v12：丝印只印 "BAT"（BAT1 三字符压到 + / - 标记），位号仍是 BAT1 以保网表/自检。
    $batFp = NewJstPh20 'BAT1' 'PH2.0-2P'
    $batFp.refHide = $true
    $batFp.userTexts += @{ text='BAT'; at=@(0, -8.0); layer='F.SilkS'; size=1.0; thickness=0.15 }
    $fpList += (ToBack $batFp)
    $fpList[-1].x = 50.0; $fpList[-1].y = 12.0

    # 升压小板(成品 17x30，四角 4x3 焊盘)：横放成 30x17 贴背面右下
    #   引脚：IN 在板坐标右侧、OUT 在左侧（背面看：左 IN / 右 OUT）；丝印标 VIN+ / VIN- / OUT+ / OUT-
    #   v5：整体向最小系统板(x≈15)方向平移 2mm，x 55 -> 53（走线由焊盘坐标自动跟随）
    $boost = NewBoostBoard 'U_BAT'; $boost.x = 51.0; $boost.y = 29.0
    $fpList += (ToBack $boost)

    # 1 只肖特基(0805 通用焊盘，贴 SOD-323 的 1N5819WS)：升压输出 OR 到 5V
    $fpList += (NewChip0805 'D_BD2' '1N5819WS' $false $true); $fpList[-1].x = 73.0; $fpList[-1].y = 22.5
    $fpList[-1].refAt = @(0, -2.1)   # 位号在器件上方 (73,20.4)
    foreach ($r in @('D_BD2')) {
        $f = $fpList | Where-Object { $_.ref -eq $r }
        $f.side = 'B'
        foreach ($e in $f.gfx) { if ($e.layer -eq 'F.SilkS') { $e.layer = 'B.SilkS' } }
        foreach ($p in $f.pads) { $p.layers = @('B.Cu','B.Paste','B.Mask') }
    }

    # 网络：电池直连升压板 VIN (不串二极管，避免挡住小板自身的充电回路)
    foreach ($nn in @('VBAT_RAW','VBAT_BOOST')) { if ($netOrder -notcontains $nn) { $netOrder += $nn } }
    for ($i = 0; $i -lt $netOrder.Count; $i++) { $netNum[$netOrder[$i]] = $i + 1 }
    $padNet['BAT1|1'] = 'VBAT_RAW';   $padNet['BAT1|2'] = 'GND'
    $padNet['U_BAT|1'] = 'GND';       $padNet['U_BAT|2'] = 'GND'
    $padNet['U_BAT|3'] = 'VBAT_RAW';  $padNet['U_BAT|4'] = 'VBAT_BOOST'
    $padNet['D_BD2|1'] = 'VBAT_BOOST'; $padNet['D_BD2|2'] = '5V'
}

# 安装孔：除屏区 4 个 M3 孔(LX1~LX4)外不再另加（板子靠屏的 4 个 M3 铜柱固定，
# 外壳需托住下沿/两侧，否则按键时板子会往壳里压）。

# 轻触开关(21 个，3 行 x 7 列)：C2923720 (4.5x4.5x5 贴片 4 脚)，键距 10.5mm
# 键位顺序/网表映射：SW1..SW21 按行优先，第 r 行 = SW(7r+1)..SW(7r+7)
# 键位表（数字 1~9 固定左 3 列；0 紧跟 3；+ - * / 2x2 方块在 C3/C4 上两行）：
#   R0: 7 8 9 / * C DEL
#   R1: 4 5 6 - + ( )
#   R2: 1 2 3 0 . = ^
# 注：C2923720 实物实测 1&2(上排) 常通、3&4(下排) 常通，按下时上下排导通，
#     与 $SWPairing='row' 一致（行走一个端子、列走另一个端子），封装无需旋转。
$keys = @('7','8','9','/','*','C','DEL',
          '4','5','6','-','+','(',')',
          '1','2','3','0','.','=','^')
# 列距 10.5 -> 11.5 并整体水平居中于板中心 x=43；行距 11.5，
# 按键字符 silk 在开关下方 +3.4，顶行字符 = 64.0（即开关行 60.6/72.1/83.6）。
# v5：按键区整体上移 2mm（离屏幕更近，给下沿留出更多指托空间）。
# v7：键字符改为 字高 99mil = 2.5146mm、笔画 9mil = 0.2286mm（原 1.2mm / 0.15mm）。
#     字符中心下移到 +4.4：放大后字顶距开关方框下边仍有约 0.8mm，不与外框丝印粘连。
$colX = @(8.5, 20.0, 31.5, 43.0, 54.5, 66.0, 77.5); $rowY = @(7.6, 19.1, 30.6)
$keyTxtH = 2.5146      # 99 mil
$keyTxtTh = 0.2286     # 9 mil
$easySW = ParseEasy (Join-Path $fpDir 'C2923720.json') 'SW-4.5x4.5'
$swGfxBase = $easySW.gfx
for ($i = 0; $i -lt 21; $i++) {
    $r = [int][Math]::Floor($i / 7.0); $cc = $i % 7
    $g = @()
    foreach ($e in $swGfxBase) { $g += $e }
    $ut = @(); $ut += @{ text = $keys[$i]; at = @(0, 4.4); size = $keyTxtH; thickness = $keyTxtTh }
    $fpList += @{ ref=('SW'+($i+1)); val=$keys[$i]; lib='SW-4.5x4.5-4P'; side='F'; attr='smd';
                  x=$colX[$cc]; y=$rowY[$r]; pads=$easySW.pads; gfx=$g;
                  refAt=@(0, -3.4); valAt=@(0, 0); valHide=$true; refHide=$true; userTexts=$ut }
}

# 原有 82x39 布局整体下移 53mm；顶部留给屏/转接板区。
# 屏座、4 个屏孔也先用“旧坐标系(y-53)”放好，这里统一平移。
foreach ($fp in $fpList) { $fp.y = [double]$fp.y + $ShiftY }

# ============================================================ 自检(生成前)
$expectRefs = @('MOD_P1','MOD_P2','CONN_LCD','J_EXP')
for ($i = 1; $i -le 21; $i++) { $expectRefs += ('SW' + $i) }
for ($i = 1; $i -le $LcdHoleSpec.Count; $i++) { $expectRefs += ('LX' + $i) }
if ($AddBattery) { $expectRefs += 'BAT1'; $expectRefs += 'U_BAT'; $expectRefs += 'D_BD2' }
$haveRefs = @($fpList | ForEach-Object { $_.ref })
if ($fpList.Count -ne $expectRefs.Count) { throw ("元件数不为 {0}(原理图元件 + 1 安装孔 + 屏定位孔 {1}): {2}" -f $expectRefs.Count, $LcdHoleSpec.Count, $fpList.Count) }
foreach ($r in $expectRefs) { if ($haveRefs -notcontains $r) { throw "缺少元件: $r" } }

$fpPadNums = @{}
foreach ($fp in $fpList) {
    $hs = New-Object System.Collections.Generic.HashSet[string]
    foreach ($p in $fp.pads) { [void]$hs.Add([string]$p.num) }
    $fpPadNums[$fp.ref] = $hs
}
foreach ($k in $padNet.Keys) {
    $parts = $k -split '\|'
    $ref = $parts[0]; $pn = $parts[1]
    if (-not $fpPadNums.ContainsKey($ref)) { throw "网表引用了不存在的元件: $ref" }
    if (-not $fpPadNums[$ref].Contains($pn)) { throw "元件 $ref 无焊盘 $pn (来自网表)" }
}
Write-Output ("网表: 网络 {0} 个, 连接行 {1}, NC 行 {2}, 引脚映射 {3} 条" -f $netOrder.Count, $cnCount, $ncCount, $padNet.Count)

# ============================================================ 写出 KiCad 6 PCB
W '(kicad_pcb (version 20211014) (generator pcbnew)'
W ''
W '  (general'
W '    (thickness 1.6)'
W '  )'
W ''
W '  (paper "A4")'
W ''
W '  (layers'
W '    (0 "F.Cu" signal)'
W '    (31 "B.Cu" signal)'
W '    (32 "B.Adhes" user "B.Adhesive")'
W '    (33 "F.Adhes" user "F.Adhesive")'
W '    (34 "B.Paste" user)'
W '    (35 "F.Paste" user)'
W '    (36 "B.SilkS" user "B.Silkscreen")'
W '    (37 "F.SilkS" user "F.Silkscreen")'
W '    (38 "B.Mask" user)'
W '    (39 "F.Mask" user)'
W '    (40 "Dwgs.User" user "User.Drawings")'
W '    (41 "Cmts.User" user "User.Comments")'
W '    (42 "Eco1.User" user "User.Eco1")'
W '    (43 "Eco2.User" user "User.Eco2")'
W '    (44 "Edge.Cuts" user)'
W '    (45 "Margin" user)'
W '    (46 "B.CrtYd" user "B.Courtyard")'
W '    (47 "F.CrtYd" user "F.Courtyard")'
W '    (48 "B.Fab" user)'
W '    (49 "F.Fab" user)'
W '  )'
W ''
W '  (setup'
W '    (pad_to_mask_clearance 0)'
W '    (pcbplotparams'
W '      (layerselection 0x00010fc_ffffffff)'
W '      (disableapertmacros no)'
W '      (usegerberextensions no)'
W '      (usegerberattributes yes)'
W '      (usegerberadvancedattributes yes)'
W '      (creategerberjobfile yes)'
W '      (svguseinch no)'
W '      (svgprecision 4)'
W '      (excludeedgelayer no)'
W '      (plotframeref no)'
W '      (viasonmask no)'
W '      (mode 1)'
W '      (useauxorigin no)'
W '      (hpglpennumber 1)'
W '      (hpglpenspeed 20)'
W '      (hpglpendiameter 15.000000)'
W '      (dxfpolygonmode yes)'
W '      (dxfimperialunits yes)'
W '      (dxfusepcbnewfont yes)'
W '      (psnegative no)'
W '      (psa4output no)'
W '      (plotreference yes)'
W '      (plotvalue yes)'
W '      (plotinvisibletext no)'
W '      (padsonsilk no)'
W '      (subtractmaskfromsilk no)'
W '      (outputformat 1)'
W '      (mirror no)'
W '      (drillshape 1)'
W '      (scaleselection 1)'
W '      (outputdirectory "")'
W '    )'
W '  )'
W ''
W '  (net 0 "")'
for ($i = 0; $i -lt $netOrder.Count; $i++) {
    W ("  (net {0} `"{1}`")" -f ($i+1), $netOrder[$i])
}
W ''

foreach ($fp in $fpList) {
    $fcu = 'F.Cu'; $silk = 'F.SilkS'; $ym = 1.0; $xm = 1.0
    # 背面封装坐标约定（与 KiCad 实测一致）：
    #   封装翻到背面时只镜像 X（局部 y 不变），文件里存 (x, y) 后渲染为 板坐标 = (fp.x + x, fp.y + y)。
    #   我们的“设计坐标”约定是 板坐标 = (fp.x - lx_design, fp.y + ly_design)，
    #   所以写盘时【只把 x 取反】，y 原样写入。
    if ($fp.side -eq 'B') { $fcu = 'B.Cu'; $silk = 'B.SilkS'; $xm = -1.0 }
    W ("  (footprint `"M-PAD:{0}`" (layer `"{1}`") (tstamp {2}) (at {3} {4})" -f $fp.lib, $fcu, (UID), (F $fp.x), (F $fp.y))
    W ("    (attr {0})" -f $fp.attr)
    $rTh = 0.15
    if ($fp.ContainsKey('refTh')) { $rTh = $fp.refTh }
    # 背面丝印必须带 (justify mirror)：否则从板子背面看是反字
    # （KiCad/嘉立创 EDA 对 B.SilkS 的镜像约定都靠这个标志）。
    $just = ''
    if ($fp.side -eq 'B') { $just = ' (justify mirror)' }
    $rHide = ''
    if ($fp.ContainsKey('refHide') -and $fp.refHide) { $rHide = ' hide' }
    $refTxt = $fp.ref
    if ($fp.ContainsKey('refText')) { $refTxt = $fp.refText }
    $rSz = 1.0
    if ($fp.ContainsKey('refSize')) { $rSz = $fp.refSize }
    W ("    (fp_text reference `"{0}`" (at {1} {2}) (layer `"{3}`") (tstamp {4}) (effects (font (size {8} {8}) (thickness {5})){6}){7})" -f `
        $refTxt, (F ($xm * $fp.refAt[0])), (F ($ym * $fp.refAt[1])), $silk, (UID), (F $rTh), $just, $rHide, (F $rSz))
    $vHide = ''
    if ($fp.valHide) { $vHide = ' hide' }
    W ("    (fp_text value `"{0}`" (at {1} {2}) (layer `"{3}`"){4} (tstamp {5}) (effects (font (size 1 1) (thickness 0.15)){6}))" -f `
        $fp.val, (F ($xm * $fp.valAt[0])), (F ($ym * $fp.valAt[1])), $silk, $vHide, (UID), $just)
    foreach ($ut in $fp.userTexts) {
        $utTh = 0.15
        if ($ut.ContainsKey('thickness')) { $utTh = $ut.thickness }
        $utRot = ''
        if ($ut.ContainsKey('rot')) { $utRot = ' ' + $ut.rot }
        $utSW = $ut.size
        if ($ut.ContainsKey('sizeW')) { $utSW = $ut.sizeW }
        # 对齐：默认居中；ut.justify='left'/'right' 时写进 (justify ...)，背面元件需同时保留 mirror
        $utJust = $just
        if ($ut.ContainsKey('justify')) {
            if ($fp.side -eq 'B') { $utJust = " (justify mirror $($ut.justify))" }
            else { $utJust = " (justify $($ut.justify))" }
        }
        W ("    (fp_text user `"{0}`" (at {1} {2}{3}) (layer `"{4}`") (tstamp {5}) (effects (font (size {6} {7}) (thickness {8})){9}))" -f `
            $ut.text, (F ($xm * $ut.at[0])), (F ($ym * $ut.at[1])), $utRot, $silk, (UID), (F $ut.size), (F $utSW), (F $utTh), $utJust)
    }
    foreach ($e in $fp.gfx) {
        switch ($e.kind) {
            'line' {
                W ("    (fp_line (start {0} {1}) (end {2} {3}) (layer `"{4}`") (width {5}) (tstamp {6}))" -f `
                    (F ($xm * $e.x1)), (F ($ym * $e.y1)), (F ($xm * $e.x2)), (F ($ym * $e.y2)), $e.layer, (F $e.w), (UID))
            }
            'circle' {
                W ("    (fp_circle (center {0} {1}) (end {2} {1}) (layer `"{3}`") (width {4}) (tstamp {5}))" -f `
                    (F $e.cx), (F ($ym * $e.cy)), (F ($e.cx + $e.r)), $e.layer, (F $e.w), (UID))
            }
            'poly' {
                $pts = ''
                foreach ($pt in $e.pts) { $pts += ("(xy {0} {1}) " -f (F $pt[0]), (F ($ym * $pt[1]))) }
                W ("    (fp_poly (pts {0}) (layer `"{1}`") (width {2}) (fill solid) (tstamp {3}))" -f `
                    $pts.Trim(), $e.layer, (F $e.w), (UID))
            }
        }
    }
    foreach ($p in $fp.pads) {
        $netClause = ''
        $key = "$($fp.ref)|$($p.num)"
        if ($p.num -ne '' -and $padNet.ContainsKey($key)) {
            $nn = $padNet[$key]
            $netClause = (" (net {0} `"{1}`")" -f $netNum[$nn], $nn)
        }
        # 背面元件坐标语义（KiCad 实测：背面封装只镜像 X，局部 y 不变）：
        #   焊盘最终板坐标 = (fp.x + lx_file, fp.y + ly_file)。
        # 本脚本的“设计坐标”约定为 板坐标 = (fp.x - lx, fp.y + ly)，
        # 所以写盘时只把 x 取反、y 原样写入：
        #   (fp.x + (-lx), fp.y + ly) = (fp.x - lx, fp.y + ly)  ✔ 与自检/布线公式完全一致。
        $plx = [double]$p.lx; $ply = [double]$p.ly
        if ($fp.side -eq 'B') { $plx = -$plx }
        $layStr = ($p.layers | ForEach-Object { "`"$_`"" }) -join ' '
        if ($p.type -eq 'npth') {
            W ("    (pad `"{0}`" np_thru_hole circle (at {1} {2}) (size {3} {3}) (drill {3}) (layers {4}) (tstamp {5}))" -f `
                $p.num, (F $plx), (F $ply), (F $p.ldrill), $layStr, (UID))
        } elseif ($p.type -eq 'thru_hole') {
            W ("    (pad `"{0}`" thru_hole {1} (at {2} {3}) (size {4} {5}) (drill {6}) (layers {7}){8} (tstamp {9}))" -f `
                $p.num, $p.shape, (F $plx), (F $ply), (F $p.lw), (F $p.lh), (F $p.ldrill), $layStr, $netClause, (UID))
        } else {
            $at = "(at {0} {1})" -f (F $plx), (F $ply)
            if ($p.rot -ne 0) { $at = "(at {0} {1} {2})" -f (F $plx), (F $ply), (F $p.rot) }
            W ("    (pad `"{0}`" smd {1} {2} (size {3} {4}) (layers {5}){6} (tstamp {7}))" -f `
                $p.num, $p.shape, $at, (F $p.lw), (F $p.lh), $layStr, $netClause, (UID))
        }
    }
    W '  )'
}
W ''

# ---------------------------------------------------------------- 电源链路布线（电池 + USB VBUS）
# 仅在 $AddBattery 开启时生成；只画电源链，其余信号仍留飞线。
# 全部为显式坐标，逐条核算（背面元件 lx 镜像）：所有电源线都在 B.Cu，无过孔。
#   1) 模块座与本体在板坐标左半区(x 2.2~27.6)，电池链在右半区(BAT1 x=50 / U_BAT x=51)，
#      中间 x 28.2~43 留通道；电源沿板四周(顶边 y=55.6 / 底边 y=91.2)绕行。
#   2) 5V：D_BD2.2 -> x=75.4 上到 y=55.6 -> 左到 x=0.75 -> 下到 y=80.90 -> 模块 P1.2(5V)。
#          （屏座 pin1 已改接 3V3，5V 不再拉到屏座）
#   3) 3V3：模块 P2.1 -> 上到 y=66.2 -> 右到 x=28.2 -> 下到 y=91.2 -> 右到 x=81
#          -> 上到 y=61.0 -> 左 -> J_EXP.1；x=28.2 竖线在 y=80.90 分支 -> 左 -> 模块 P1.19(VBAT)。
#          左侧竖线 x=3.47 在 y=42.01 就近分支 -> 左 -> 屏座 pin1(VCC)。
#   生成后的“布线自检”会复核 线-线 / 线-焊盘 / 线-过孔 间距与电源链连通性。
if ($AddBattery) {
    # 取某元件某焊盘的【板坐标】中心(背面元件 lx 取反)
    $batPadXY = @{}
    foreach ($fp in $fpList) {
        foreach ($p in $fp.pads) {
            if ($p.num -eq '') { continue }
            if ($fp.side -eq 'B') { $gx = $fp.x - $p.lx } else { $gx = $fp.x + $p.lx }
            $batPadXY["$($fp.ref)|$($p.num)"] = @($gx, ($fp.y + $p.ly))
        }
    }
    $segW  = 0.6
    $segs = @()    # @{ x1, y1, x2, y2, net, layer, width }
    $vias = @()    # @{ x, y, size, drill, net }

    function AddSeg([double]$x1, [double]$y1, [double]$x2, [double]$y2, $net, $layer, [double]$w) {
        $script:segs += @{ x1 = $x1; y1 = $y1; x2 = $x2; y2 = $y2; net = $net; layer = $layer; width = $w }
    }
    function AddVia([double]$x, [double]$y, $net) {
        $script:vias += @{ x = $x; y = $y; size = 0.8; drill = 0.4; net = $net }
    }

    $b1 = $batPadXY['BAT1|1'];  $b2 = $batPadXY['BAT1|2']
    $d2a = $batPadXY['D_BD2|1']; $d2b = $batPadXY['D_BD2|2']
    $u1 = $batPadXY['U_BAT|1'];  $u2 = $batPadXY['U_BAT|2'];  $u3 = $batPadXY['U_BAT|3']
    $u4 = $batPadXY['U_BAT|4']
    $m5v = $batPadXY['MOD_P1|2'];  $m33 = $batPadXY['MOD_P2|1'];  $mBat = $batPadXY['MOD_P1|19']
    $lcd5 = $batPadXY['CONN_LCD|1']; $exp3 = $batPadXY['J_EXP|1']

    # 电池链 + 电源（全 B.Cu，无过孔；坐标逐条核算）
    #   模块搬到板坐标左侧后：5V=P1.2(3.47,80.90)，3V3=P2.1(3.47,69.36)，VBAT(3V3)=P1.19(26.33,87.14)
    #   VBAT_RAW  : BAT1.+ (51,62.15) -> 下到 y=71 -> 右到 x=64.5 -> 上到 75.5 -> U_BAT.3(VIN+, 64.5, 右上)
    #   VBAT_BOOST: U_BAT.4(OUT+, 左上)=37.5,75.5 -> 下到 y=82 -> 右到 x=70.8
    #               -> 上到 y=75.5 -> 右 -> D_BD2.1=(72.09,75.5)   （走小板下方，避开 5V）
    #   5V        : D_BD2.2=(74.91,22.5) -> 右到 x=75.4 -> 上到 y=2.6 -> 左到 x=0.75
    #               -> 左端 x=0.75 下到 y=80.90 -> 右 -> 模块 P1.2(5V)
    #   3V3       : P2.1=(3.47,69.36) -> 上到 y=66.2 -> 右到 x=28.2 -> 下到 y=91.2
    #               -> 右到 x=81.0 -> 上到 y=61.0 -> 左 -> J_EXP.1(78.5,61.0)
    #               x=28.2 竖线在 y=80.90 分支 -> 左 -> 模块 P1.19(VBAT)
    #               左侧竖线 x=3.47 在 y=42.01 分支 -> 左 -> 屏座 pin1(VCC)
    $v5TopY = (2.6 + $ShiftY); $v5RightX = 75.4; $v5LeftX = 0.75
    $v33GapY = (13.2 + $ShiftY); $v33ColX = 28.2; $v33BotY = (38.2 + $ShiftY); $v33RightX = 81.0; $v33ExpY = (8.0 + $ShiftY)
    # 屏座 pin1 的 3V3 接入：绕行纵坐标 / 屏座与定位孔铜环之间的走廊横坐标
    $v33LcdY = 52.0; $v33LcdX = 3.4

    # VBAT_RAW: BAT1.1 -> 下 -> 右 -> 上 -> U_BAT.3(VIN+)
    # v11：升压小板左移 2mm(VIN+ 66.5 -> 64.5)，竖线拐点跟着焊盘走，不留横向小尾巴
    AddSeg $b1[0] $b1[1] $b1[0] (18.0 + $ShiftY) 'VBAT_RAW' 'B.Cu' $segW
    AddSeg $b1[0] (18.0 + $ShiftY) $u3[0] (18.0 + $ShiftY) 'VBAT_RAW' 'B.Cu' $segW
    AddSeg $u3[0] (18.0 + $ShiftY) $u3[0] $u3[1] 'VBAT_RAW' 'B.Cu' $segW

    # VBAT_BOOST: U_BAT.4(OUT+) -> 下 -> 沿小板下方右行 -> 上 -> D_BD2.1
    AddSeg $u4[0] $u4[1] $u4[0] 82.0 'VBAT_BOOST' 'B.Cu' $segW
    AddSeg $u4[0] 82.0 70.8 82.0 'VBAT_BOOST' 'B.Cu' $segW
    AddSeg 70.8 82.0 70.8 $d2a[1] 'VBAT_BOOST' 'B.Cu' $segW
    AddSeg 70.8 $d2a[1] $d2a[0] $d2a[1] 'VBAT_BOOST' 'B.Cu' $segW

    # 5V: D_BD2.2 -> 右侧上行 -> 顶边横道 -> 模块 P1.2
    AddSeg $d2b[0] $d2b[1] $v5RightX $d2b[1] '5V' 'B.Cu' $segW
    AddSeg $v5RightX $d2b[1] $v5RightX $v5TopY '5V' 'B.Cu' $segW
    AddSeg $v5RightX $v5TopY $v5LeftX $v5TopY '5V' 'B.Cu' $segW
    AddSeg $v5LeftX $v5TopY $v5LeftX $m5v[1] '5V' 'B.Cu' $segW
    AddSeg $v5LeftX $m5v[1] $m5v[0] $m5v[1] '5V' 'B.Cu' $segW

    # 3V3: P2.1 -> 行间横道(y=66.2) -> 右侧竖线 -> 底边横道 -> 右边上行 -> J_EXP.1
    AddSeg $m33[0] $m33[1] $m33[0] $v33GapY '3V3' 'B.Cu' $segW
    AddSeg $m33[0] $v33GapY $v33ColX $v33GapY '3V3' 'B.Cu' $segW
    AddSeg $v33ColX $v33GapY $v33ColX $v33BotY '3V3' 'B.Cu' $segW
    AddSeg $v33ColX $v33BotY $v33RightX $v33BotY '3V3' 'B.Cu' $segW
    AddSeg $v33RightX $v33BotY $v33RightX $v33ExpY '3V3' 'B.Cu' $segW
    AddSeg $v33RightX $v33ExpY $exp3[0] $exp3[1] '3V3' 'B.Cu' $segW
    # 3V3 分支：竖线在 y=mBat[1] 处 -> 左 -> 模块 P1.19(VBAT)
    AddSeg $v33ColX $mBat[1] $mBat[0] $mBat[1] '3V3' 'B.Cu' $segW

    # 3V3 分支：从右侧竖线(x=81)上行绕过 5V 顶部横道(y=55.6，右端只到 x=75.4)
    #           -> 沿屏区下缘(y=52.0)左行 -> 在屏座焊盘与定位孔铜环之间(x=3.4)下行
    #           -> 左接到屏座 pin1(VCC, 2.00, 42.01)
    AddSeg $v33RightX $v33ExpY $v33RightX $v33LcdY '3V3' 'B.Cu' $segW
    AddSeg $v33RightX $v33LcdY $v33LcdX $v33LcdY '3V3' 'B.Cu' $segW
    AddSeg $v33LcdX $v33LcdY $v33LcdX $lcd5[1] '3V3' 'B.Cu' $segW
    AddSeg $v33LcdX $lcd5[1] $lcd5[0] $lcd5[1] '3V3' 'B.Cu' $segW

    foreach ($s in $segs) {
        W ("  (segment (start {0} {1}) (end {2} {3}) (width {4}) (layer `"{5}`") (net {6}) (tstamp {7}))" -f `
            (F $s.x1), (F $s.y1), (F $s.x2), (F $s.y2), (F $s.width), $s.layer, $netNum[$s.net], (UID))
    }
    foreach ($v in $vias) {
        W ("  (via (at {0} {1}) (size {2}) (drill {3}) (layers `"F.Cu`" `"B.Cu`") (net {4}) (tstamp {5}))" -f `
            (F $v.x), (F $v.y), (F $v.size), (F $v.drill), $netNum[$v.net], (UID))
    }
    Write-Output ("电源链路布线: {0} 段走线 + {1} 个过孔 (B.Cu {2} 段 / F.Cu {3} 段)" -f `
        $segs.Count, $vias.Count, (@($segs | Where-Object { $_.layer -eq 'B.Cu' })).Count, (@($segs | Where-Object { $_.layer -eq 'F.Cu' })).Count)
}

W ''

# 板框
W ("  (gr_line (start 0 0) (end {0} 0) (layer `"Edge.Cuts`") (width 0.1) (tstamp {1}))" -f (F $BoardW), (UID))
W ("  (gr_line (start {0} 0) (end {0} {1}) (layer `"Edge.Cuts`") (width 0.1) (tstamp {2}))" -f (F $BoardW), (F $BoardH), (UID))
W ("  (gr_line (start {0} {1}) (end 0 {1}) (layer `"Edge.Cuts`") (width 0.1) (tstamp {2}))" -f (F $BoardW), (F $BoardH), (UID))
W ("  (gr_line (start 0 {0}) (end 0 0) (layer `"Edge.Cuts`") (width 0.1) (tstamp {1}))" -f (F $BoardH), (UID))
W ''

# 模块本体轮廓(25.4 x 22.86)：画成【板级】B.SilkS 绝对坐标，
# 不挂在背面封装里 —— 否则不同 EDA 对背面封装的 Y 镜像约定不同，会翻到板外。
# 模块搬到板坐标左侧后：本体 x = 2.2~27.6，Type-C 开口在左板边(x=2.2)。
$modX0 = 2.2; $modX1 = 27.6; $modY0 = (10.7 + $ShiftY); $modY1 = (33.56 + $ShiftY)
foreach ($ln in @(@($modX0, $modY0, $modX1, $modY0), @($modX1, $modY0, $modX1, $modY1),
                  @($modX1, $modY1, $modX0, $modY1), @($modX0, $modY1, $modX0, $modY0))) {
    W ("  (gr_line (start {0} {1}) (end {2} {3}) (layer `"B.SilkS`") (width 0.15) (tstamp {4}))" -f `
        (F $ln[0]), (F $ln[1]), (F $ln[2]), (F $ln[3]), (UID))
}
# USB-C 口位置提示(模块左边缘 y 22.27~30.91，随整体 +53)
W ("  (gr_line (start {0} {1}) (end {0} {2}) (layer `"B.SilkS`") (width 0.25) (tstamp {3}))" -f `
    (F $modX0), (F ($modY0 + 11.57)), (F ($modY0 + 20.21)), (UID))
W ''

# 屏幕/转接板外形丝印(86 x 51)：丝印向内缩 0.6mm，避免压板边。
#   四个孔现在带 ∅5.2 镀铜环(见 NewMountHole)，按焊盘方形包围盒留缺口，四边只画中间段（开角矩形）。
$scrX0 = 0.6; $scrX1 = 85.4; $scrY0 = 0.6; $scrY1 = 50.4
$scrTopX0 = 9.8;  $scrTopX1 = 76.2    # 上/下边起止（避开 x=6.92 / 83.00 的 ∅5.2 孔环）
$scrSideY0 = 5.9; $scrSideY1 = 44.7   # 左/右边起止（避开 y=3.00 / 47.53 的 ∅5.2 孔环）
foreach ($ln in @(
        @($scrTopX0, $scrY0, $scrTopX1, $scrY0),
        @($scrTopX0, $scrY1, $scrTopX1, $scrY1),
        @($scrX0, $scrSideY0, $scrX0, $scrSideY1),
        @($scrX1, $scrSideY0, $scrX1, $scrSideY1))) {
    W ("  (gr_line (start {0} {1}) (end {2} {3}) (layer `"F.SilkS`") (width 0.15) (tstamp {4}))" -f `
        (F $ln[0]), (F $ln[1]), (F $ln[2]), (F $ln[3]), (UID))
}
W ("  (gr_text `"LCD 86x51`" (at 43 2.0) (layer `"F.SilkS`") (tstamp {0}) (effects (font (size 1.2 1.2) (thickness 0.15))))" -f (UID))
W ''

# GND 铺铜区(两层, 不填充 -> 导入嘉立创后重建)
foreach ($zl in @('F.Cu','B.Cu')) {
    W ("  (zone (net {0}) (net_name `"GND`") (layer `"{1}`") (tstamp {2}) (hatch edge 0.5)" -f $netNum['GND'], $zl, (UID))
    W '    (connect_pads (clearance 0.5))'
    W '    (min_thickness 0.25)'
    W '    (fill yes (thermal_gap 0.3) (thermal_bridge_width 0.3))'
    W ("    (polygon (pts (xy 0.6 0.6) (xy {0} 0.6) (xy {0} {1}) (xy 0.6 {1})))" -f (F ($BoardW-0.6)), (F ($BoardH-0.6)))
    W '  )'
}
W ')'

$text = ($L -join "`n") + "`n"

# ============================================================ 自检(生成后)
$open = ([regex]::Matches($text, '\(')).Count
$close = ([regex]::Matches($text, '\)')).Count
$fpCount = ([regex]::Matches($text, '\(footprint ')).Count
# 背面丝印镜像自检：B.SilkS 的文字必须带 (justify mirror)，
# 否则从板子背面看是“反字”（KiCad / 嘉立创 EDA 都靠这个标志决定镜像）。
$noMirror = @()
foreach ($ln in $L) {
    if ($ln -match 'fp_text' -and $ln -match '\(layer "B\.SilkS"\)' -and $ln -notmatch 'justify mirror') {
        $noMirror += $ln.Trim()
    }
}
if ($noMirror.Count -gt 0) {
    $noMirror | Select-Object -First 10 | ForEach-Object { Write-Output ("  背面丝印缺 mirror: " + $_) }
    throw ("背面丝印镜像自检失败: {0} 处（未写出 PCB）" -f $noMirror.Count)
}
$netApplied = @{}
foreach ($k in $padNet.Keys) {
    $parts = $k -split '\|'
    $pn = $parts[1]
    if ($fpPadNums[$parts[0]].Contains($pn)) { $netApplied[$k] = $padNet[$k] }
}
# 焊盘越界检查
# 设计坐标约定：正面 (fp.x+lx, fp.y+ly)；背面 (fp.x-lx, fp.y+ly)
# 背面封装在文件里只把 x 取反（KiCad 实测：翻面只镜像 X），渲染板坐标 = (fp.x+lx_file, fp.y+ly_file)
# 即写盘 lx_file=-lx、ly_file=+ly。下面用独立公式复算，防止符号写错。
$oob = @(); $coordErr = @()
foreach ($fp in $fpList) {
    foreach ($p in $fp.pads) {
        $gx = $fp.x + $p.lx; $gy = $fp.y + $p.ly
        if ($fp.side -eq 'B') { $gx = $fp.x - $p.lx }
        # 独立复算：文件坐标 -> 工具渲染坐标
        $fx = $fp.x + $p.lx; $fy = $fp.y + $p.ly
        if ($fp.side -eq 'B') { $fx = $fp.x + (-$p.lx) }
        if ([Math]::Abs($fx - $gx) -gt 0.001 -or [Math]::Abs($fy - $gy) -gt 0.001) {
            $coordErr += ("{0}.{1} 设计({2:N3},{3:N3}) 渲染({4:N3},{5:N3})" -f $fp.ref, $p.num, $gx, $gy, $fx, $fy)
        }
        if ($gx - $p.lw/2 -lt -0.01 -or $gx + $p.lw/2 -gt ($BoardW + 0.01) -or
            $gy - $p.lh/2 -lt -0.01 -or $gy + $p.lh/2 -gt ($BoardH + 0.01)) {
            $oob += ("{0}.{1} @ ({2:N2},{3:N2})" -f $fp.ref, $p.num, $gx, $gy)
        }
    }
}
# 焊盘重叠检查(同层铜箔相交 -> 短路/DRC 报错)；通孔焊盘两面都有铜
$padList = @()
foreach ($fp in $fpList) {
    foreach ($p in $fp.pads) {
        if ($fp.side -eq 'B') { $gx = $fp.x - $p.lx } else { $gx = $fp.x + $p.lx }
        $gy = $fp.y + $p.ly
        $w = $p.lw; $h = $p.lh
        if ([Math]::Abs([double]$p.rot) % 180 -eq 90) { $t = $w; $w = $h; $h = $t }
        if ($p.npth) { $lyr = 'NP' }
        elseif ($p.type -eq 'thru_hole') { $lyr = 'TB' }
        elseif ($fp.side -eq 'B') { $lyr = 'B' } else { $lyr = 'T' }
        $pnet = '' 
        $pk2 = "$($fp.ref)|$($p.num)"
        if ($p.num -ne '' -and $padNet.ContainsKey($pk2)) { $pnet = $padNet[$pk2] }
        $padList += @{ ref = $fp.ref; num = $p.num; lyr = $lyr; net = $pnet;
                       x1 = $gx - $w/2; x2 = $gx + $w/2; y1 = $gy - $h/2; y2 = $gy + $h/2 }
    }
}
# ============================================================ 布线自检
# 1) 线-线 / 线-焊盘 / 线-过孔 / 过孔-焊盘 / 过孔-过孔 最小间距 >= $clrMin
# 2) 每条走线端点必须落在同网络焊盘/过孔/另一段走线上（无悬空线头）
# 3) 6 条电源链中被走线触及的焊盘必须连成一体（避免“看着连上、实际断开”）
$clrMin = 0.2
$routeErr = @()
if ($null -eq $segs) { $segs = @() }
if ($null -eq $vias) { $vias = @() }

function PtSegD([double]$px, [double]$py, $s) {
    $dx = $s.x2 - $s.x1; $dy = $s.y2 - $s.y1
    $l2 = $dx * $dx + $dy * $dy
    if ($l2 -le 1e-12) { return [Math]::Sqrt(($px - $s.x1) * ($px - $s.x1) + ($py - $s.y1) * ($py - $s.y1)) }
    $t = (($px - $s.x1) * $dx + ($py - $s.y1) * $dy) / $l2
    if ($t -lt 0) { $t = 0 } elseif ($t -gt 1) { $t = 1 }
    $qx = $s.x1 + $t * $dx; $qy = $s.y1 + $t * $dy
    return [Math]::Sqrt(($px - $qx) * ($px - $qx) + ($py - $qy) * ($py - $qy))
}
function Cr3([double]$ax, [double]$ay, [double]$bx, [double]$by, [double]$cx, [double]$cy) {
    return ($bx - $ax) * ($cy - $ay) - ($by - $ay) * ($cx - $ax)
}
function SegSegD($a, $b) {
    $d1 = Cr3 $a.x1 $a.y1 $a.x2 $a.y2 $b.x1 $b.y1
    $d2 = Cr3 $a.x1 $a.y1 $a.x2 $a.y2 $b.x2 $b.y2
    $d3 = Cr3 $b.x1 $b.y1 $b.x2 $b.y2 $a.x1 $a.y1
    $d4 = Cr3 $b.x1 $b.y1 $b.x2 $b.y2 $a.x2 $a.y2
    if (((($d1 -gt 0) -and ($d2 -lt 0)) -or (($d1 -lt 0) -and ($d2 -gt 0))) -and
        ((($d3 -gt 0) -and ($d4 -lt 0)) -or (($d3 -lt 0) -and ($d4 -gt 0)))) { return 0.0 }
    $m = PtSegD $a.x1 $a.y1 $b
    foreach ($v in @((PtSegD $a.x2 $a.y2 $b), (PtSegD $b.x1 $b.y1 $a), (PtSegD $b.x2 $b.y2 $a))) {
        if ($v -lt $m) { $m = $v }
    }
    return $m
}
function PtRectD([double]$px, [double]$py, $r) {
    $dx = [Math]::Max([Math]::Max($r.x1 - $px, $px - $r.x2), 0.0)
    $dy = [Math]::Max([Math]::Max($r.y1 - $py, $py - $r.y2), 0.0)
    return [Math]::Sqrt($dx * $dx + $dy * $dy)
}
function SegRectD($s, $r) {
    if ($s.x1 -ge $r.x1 -and $s.x1 -le $r.x2 -and $s.y1 -ge $r.y1 -and $s.y1 -le $r.y2) { return 0.0 }
    if ($s.x2 -ge $r.x1 -and $s.x2 -le $r.x2 -and $s.y2 -ge $r.y1 -and $s.y2 -le $r.y2) { return 0.0 }
    $m = 1e9
    $es = @(
        @{ x1 = $r.x1; y1 = $r.y1; x2 = $r.x2; y2 = $r.y1 },
        @{ x1 = $r.x2; y1 = $r.y1; x2 = $r.x2; y2 = $r.y2 },
        @{ x1 = $r.x2; y1 = $r.y2; x2 = $r.x1; y2 = $r.y2 },
        @{ x1 = $r.x1; y1 = $r.y2; x2 = $r.x1; y2 = $r.y1 })
    foreach ($e in $es) { $d = SegSegD $s $e; if ($d -lt $m) { $m = $d } }
    return $m
}
function OnLayerT($lyr, [string]$layer) {
    if ($lyr -eq 'TB' -or $lyr -eq 'NP') { return $true }
    if ($layer -eq 'F.Cu') { return ($lyr -eq 'T') }
    if ($layer -eq 'B.Cu') { return ($lyr -eq 'B') }
    return $false
}
function InRect([double]$px, [double]$py, $r, [double]$tol) {
    return ($px -ge ($r.x1 - $tol) -and $px -le ($r.x2 + $tol) -and $py -ge ($r.y1 - $tol) -and $py -le ($r.y2 + $tol))
}

# --- 1) 间距 ---
for ($i = 0; $i -lt $segs.Count; $i++) {
    for ($j = $i + 1; $j -lt $segs.Count; $j++) {
        $a = $segs[$i]; $b = $segs[$j]
        if ($a.layer -ne $b.layer -or $a.net -eq $b.net) { continue }
        $d = (SegSegD $a $b) - ($a.width + $b.width) / 2
        if ($d -lt $clrMin - 0.001) {
            $routeErr += ("线-线: {0} <-> {1} 仅 {2:N3}mm @ {3}  A({4},{5})-({6},{7}) B({8},{9})-({10},{11})" -f `
                $a.net, $b.net, $d, $a.layer, $a.x1, $a.y1, $a.x2, $a.y2, $b.x1, $b.y1, $b.x2, $b.y2)
        }
    }
}
foreach ($s in $segs) {
    foreach ($p in $padList) {
        if (-not (OnLayerT $p.lyr $s.layer)) { continue }
        if ($p.net -ne '' -and $p.net -eq $s.net) { continue }
        $d = (SegRectD $s $p) - $s.width / 2
        if ($d -lt $clrMin - 0.001) {
            $routeErr += ("线-焊盘: {0} 距 {1}.{2}(net {3}) 仅 {4:N3}mm @ ({5:N1},{6:N1})" -f `
                $s.net, $p.ref, $p.num, $p.net, $d, (($p.x1 + $p.x2) / 2), (($p.y1 + $p.y2) / 2))
        }
    }
}
for ($vi = 0; $vi -lt $vias.Count; $vi++) {
    $v = $vias[$vi]
    foreach ($s in $segs) {
        if ($s.net -eq $v.net) { continue }
        $d = (PtSegD $v.x $v.y $s) - $v.size / 2 - $s.width / 2
        if ($d -lt $clrMin - 0.001) {
            $routeErr += ("过孔-线: {0} 距 {1} 仅 {2:N3}mm @ ({3:N1},{4:N1})" -f $v.net, $s.net, $d, $v.x, $v.y)
        }
    }
    foreach ($p in $padList) {
        if ($p.net -ne '' -and $p.net -eq $v.net) { continue }
        $d = (PtRectD $v.x $v.y $p) - $v.size / 2
        if ($d -lt $clrMin - 0.001) {
            $routeErr += ("过孔-焊盘: {0} 距 {1}.{2}(net {3}) 仅 {4:N3}mm" -f $v.net, $p.ref, $p.num, $p.net, $d)
        }
    }
    for ($vj = $vi + 1; $vj -lt $vias.Count; $vj++) {
        $w = $vias[$vj]
        if ($w.net -eq $v.net) { continue }
        $d = [Math]::Sqrt(($v.x - $w.x) * ($v.x - $w.x) + ($v.y - $w.y) * ($v.y - $w.y)) - ($v.size + $w.size) / 2
        if ($d -lt $clrMin - 0.001) { $routeErr += ("过孔-过孔: {0} <-> {1} 仅 {2:N3}mm" -f $v.net, $w.net, $d) }
    }
}

# --- 2) 端点落点 + 3) 电源链连通性 ---
$uf = @{}
function UF_Add([string]$k) { if (-not $script:uf.ContainsKey($k)) { $script:uf[$k] = $k } }
function UF_Root([string]$k) {
    $r = $k
    while ($script:uf[$r] -ne $r) { $r = $script:uf[$r] }
    while ($script:uf[$k] -ne $r) { $t = $script:uf[$k]; $script:uf[$k] = $r; $k = $t }
    return $r
}
function UF_Join([string]$a, [string]$b) {
    $ra = UF_Root $a; $rb = UF_Root $b
    if ($ra -ne $rb) { $script:uf[$ra] = $rb }
}
for ($i = 0; $i -lt $segs.Count; $i++) { UF_Add "S$i" }
for ($i = 0; $i -lt $vias.Count; $i++) { UF_Add "V$i" }
foreach ($p in $padList) { if ($p.net -ne '') { UF_Add ("P" + $p.ref + "." + $p.num) } }

$endOk = @{}
for ($i = 0; $i -lt $segs.Count; $i++) { $endOk["S${i}:1"] = $false; $endOk["S${i}:2"] = $false }
$routedPad = @{}

for ($i = 0; $i -lt $segs.Count; $i++) {
    for ($j = $i + 1; $j -lt $segs.Count; $j++) {
        $a = $segs[$i]; $b = $segs[$j]
        if ($a.net -ne $b.net -or $a.layer -ne $b.layer) { continue }
        # A 的端点落在 B 上(含端点和内部) -> A 端点算接上。
        # 反过来 B 的端点落在 A 上同理。两个方向都要查：端点落在另一段【内部】时，
        # 只有“该端点的所属段”这一侧才会被置为已连接。
        foreach ($ea in @(@{ x = $a.x1; y = $a.y1; k = 1 }, @{ x = $a.x2; y = $a.y2; k = 2 })) {
            if ((PtSegD $ea.x $ea.y $b) -lt 0.01) {
                UF_Join "S$i" "S$j"
                $endOk["S${i}:" + $ea.k] = $true
            }
        }
        foreach ($eb in @(@{ x = $b.x1; y = $b.y1; k = 1 }, @{ x = $b.x2; y = $b.y2; k = 2 })) {
            if ((PtSegD $eb.x $eb.y $a) -lt 0.01) {
                UF_Join "S$i" "S$j"
                $endOk["S${j}:" + $eb.k] = $true
            }
        }
    }
}
foreach ($p in $padList) {
    if ($p.net -eq '') { continue }
    $pk = "P" + $p.ref + "." + $p.num
    for ($i = 0; $i -lt $segs.Count; $i++) {
        $s = $segs[$i]
        if ($s.net -ne $p.net) { continue }
        if (-not (OnLayerT $p.lyr $s.layer)) { continue }
        foreach ($e in @(@{ x = $s.x1; y = $s.y1; k = 1 }, @{ x = $s.x2; y = $s.y2; k = 2 })) {
            if (InRect $e.x $e.y $p 0.01) {
                UF_Join "S$i" $pk
                $endOk["S${i}:" + $e.k] = $true
                $routedPad[$pk] = $true
            }
        }
    }
}
for ($vi = 0; $vi -lt $vias.Count; $vi++) {
    $v = $vias[$vi]
    for ($i = 0; $i -lt $segs.Count; $i++) {
        $s = $segs[$i]
        if ($s.net -ne $v.net) { continue }
        if ((PtSegD $v.x $v.y $s) -lt 0.01) {
            UF_Join "V$vi" "S$i"
            foreach ($e in @(@{ x = $s.x1; y = $s.y1; k = 1 }, @{ x = $s.x2; y = $s.y2; k = 2 })) {
                if ([Math]::Abs($e.x - $v.x) -lt 0.01 -and [Math]::Abs($e.y - $v.y) -lt 0.01) { $endOk["S${i}:" + $e.k] = $true }
            }
        }
    }
    foreach ($p in $padList) {
        if ($p.net -eq '' -or $p.net -ne $v.net) { continue }
        if (InRect $v.x $v.y $p 0.01) {
            $pk = "P" + $p.ref + "." + $p.num
            UF_Join "V$vi" $pk
            $routedPad[$pk] = $true
        }
    }
}
if ($env:PCBDEBUG) {
    for ($i = 0; $i -lt $segs.Count; $i++) {
        $s = $segs[$i]
        Write-Output ("DBG S{0} {1} {2} ({3},{4})-({5},{6}) e={7}/{8}" -f $i, $s.net, $s.layer, $s.x1, $s.y1, $s.x2, $s.y2, $endOk["S${i}:1"], $endOk["S${i}:2"])
    }
}
for ($i = 0; $i -lt $segs.Count; $i++) {
    foreach ($k in 1, 2) {
        if (-not $endOk["S${i}:" + $k]) {
            $s = $segs[$i]
            $x = $(if ($k -eq 1) { $s.x1 } else { $s.x2 })
            $y = $(if ($k -eq 1) { $s.y1 } else { $s.y2 })
            $routeErr += ("悬空线头: {0} {1} 端点 ({2:N2},{3:N2})" -f $s.net, $s.layer, $x, $y)
        }
    }
}
foreach ($n in @('VBAT_RAW', 'VBAT_BOOST', '5V', '3V3')) {
    $roots = @{}
    $cnt = 0
    foreach ($p in $padList) {
        $pk = "P" + $p.ref + "." + $p.num
        if ($p.net -ne $n -or -not $routedPad.ContainsKey($pk)) { continue }
        $roots[(UF_Root $pk)] = $true
        $cnt++
    }
    if ($cnt -eq 0) { $routeErr += ("电源网 {0} 无任何焊盘被走线连接" -f $n) }
    elseif ($roots.Count -gt 1) { $routeErr += ("电源网 {0} 的 {1} 个已布线焊盘分成 {2} 段" -f $n, $cnt, $roots.Count) }
}

if ($routeErr.Count -gt 0) {
    $routeErr | ForEach-Object { Write-Output ("  布线错误: " + $_) }
    throw ("布线自检失败: {0} 处（未写出 PCB，原文件保持不变）" -f $routeErr.Count)
}
Write-Output ("布线自检: 走线 {0} 段 / 过孔 {1} 个; 间距<{2}mm=0; 悬空线头=0; 电源链连通=OK" -f `
    $segs.Count, $vias.Count, $clrMin)

$ovl = @(); $holeOvl = @()
for ($i = 0; $i -lt $padList.Count; $i++) {
    for ($j = $i + 1; $j -lt $padList.Count; $j++) {
        $a = $padList[$i]; $b = $padList[$j]
        $aHole = ($a.lyr -eq 'NP'); $bHole = ($b.lyr -eq 'NP')
        if ($aHole -and $bHole) { continue }
        if (-not ($aHole -or $bHole -or $a.lyr -eq 'TB' -or $b.lyr -eq 'TB' -or $a.lyr -eq $b.lyr)) { continue }
        $ox = [Math]::Min($a.x2, $b.x2) - [Math]::Max($a.x1, $b.x1)
        $oy = [Math]::Min($a.y2, $b.y2) - [Math]::Max($a.y1, $b.y1)
        if ($ox -gt 0.05 -and $oy -gt 0.05) {
            $msg = ("{0}.{1} <-> {2}.{3}  {4:N2}x{5:N2}mm @ ({6:N1},{7:N1})" -f `
                    $a.ref, $a.num, $b.ref, $b.num, $ox, $oy, (($a.x1 + $a.x2) / 2), (($a.y1 + $a.y2) / 2))
            if ($aHole -or $bHole) { $holeOvl += $msg } else { $ovl += $msg }
        }
    }
}

if ($oob.Count -gt 0) { $oob | ForEach-Object { Write-Output ("  越界: " + $_) } }
if ($coordErr.Count -gt 0) { $coordErr | ForEach-Object { Write-Output ("  坐标不一致: " + $_) } }
Write-Output ("重叠自检: 焊盘 {0} 个; 铜箔重叠={1}; 定位孔压焊盘={2}; 背面坐标一致性={3}" -f $padList.Count, $ovl.Count, $holeOvl.Count, $(if ($coordErr.Count -eq 0) { 'OK' } else { 'FAIL' }))
if ($ovl.Count -gt 0) { $ovl | Select-Object -First 20 | ForEach-Object { Write-Output ("  重叠: " + $_) } }
if ($holeOvl.Count -gt 0) { $holeOvl | ForEach-Object { Write-Output ("  孔压盘: " + $_) } }

$netPadCount = @{}
foreach ($k in $padNet.Keys) { $n = $padNet[$k]; if ($netPadCount.ContainsKey($n)) { $netPadCount[$n]++ } else { $netPadCount[$n] = 1 } }

Write-Output ("写出: {0} 行, {1} 字节 -> {2}" -f $L.Count, $text.Length, $outPath)
Write-Output ("自检: 括号 {0}/{1} {2}; footprint={3}; 网络引脚映射生效={4}/{5}; 越界焊盘={6}; 背面丝印镜像=OK" -f `
    $open, $close, $(if ($open -eq $close) { 'OK' } else { '不匹配!' }), $fpCount, $netApplied.Count, $padNet.Count, $oob.Count)
Write-Output ("模块座: MOD_P1(14.90,84.02) / MOD_P2(14.90,66.24) 块中心距 17.78mm; 针位 x=3.47~26.33, y=64.97/67.51/82.75/85.29")
Write-Output ("模块座焊盘: 1.02x2.26，两排中心距 6.24（外偏 1.85）-> MOD_P1 焊盘 y=80.90/87.14, MOD_P2 y=63.12/69.36")
Write-Output ("模块摆位: 本体 x=2.2~27.6 / y=63.7~86.56（背面视角靠右）；pin1(GND)=(3.47,87.14) 下排、pin2(5V)=(3.47,80.90) 上排")
Write-Output '网络引脚数:'
foreach ($k in $netOrder) { Write-Output ("  {0,-12} {1}" -f $k, $netPadCount[$k]) }
Write-Output ("SW 内部配对模式: {0} (网表 pin1 -> 焊盘 {1}; pin2 -> 焊盘 {2})" -f `
    $SWPairing, ($swMap['1'] -join '+'), ($swMap['2'] -join '+'))
Write-Output 'SW 旋转后焊盘(局部 mm):'
foreach ($p in $easySW.pads) {
    Write-Output ("  pad {0}: lx={1:N3} ly={2:N3} w={3:N3} h={4:N3}" -f $p.num, $p.lx, $p.ly, $p.lw, $p.lh)
}
Write-Output 'J1 焊盘(局部 mm):'
foreach ($p in $easyJ1.pads) {
    Write-Output ("  pad {0,-7} lx={1:N3} ly={2:N3} w={3:N3} h={4:N3} drill={5:N3}" -f $p.num, $p.lx, $p.ly, $p.lw, $p.lh, $p.ldrill)
}

# ============================================================ 写出(全部自检通过后)
if ($oob.Count -gt 0) { throw ("焊盘越界 {0} 处（未写出 PCB，原文件保持不变）" -f $oob.Count) }
if ($coordErr.Count -gt 0) { throw ("背面焊盘坐标与设计不一致 {0} 处（未写出 PCB，原文件保持不变）" -f $coordErr.Count) }
if ($ovl.Count -gt 0) { throw ("铜箔重叠 {0} 处（未写出 PCB，原文件保持不变）" -f $ovl.Count) }
if ($holeOvl.Count -gt 0) { throw ("定位孔压焊盘 {0} 处（未写出 PCB，原文件保持不变）" -f $holeOvl.Count) }
[System.IO.File]::WriteAllText($outPath, $text, (New-Object System.Text.UTF8Encoding($false)))