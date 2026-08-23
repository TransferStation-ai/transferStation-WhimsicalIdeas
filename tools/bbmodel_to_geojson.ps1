# tools/bbmodel_to_geojson.ps1
# Converts maid bbmodel -> GeckoLib bedrock geometry + baked texture, with self-checks.
$ErrorActionPreference = 'Stop'
Add-Type -AssemblyName System.Drawing

$projectRoot = Split-Path -Parent $PSScriptRoot
$assetsDir   = Join-Path $projectRoot 'src\main\resources\assets\transferstation_whimsicalideas'

$bbFile = Get-ChildItem -LiteralPath $projectRoot -Filter '*Zhong_Yan_Shield_Soldier.bbmodel' | Select-Object -First 1
if (-not $bbFile) { throw 'bbmodel not found in project root' }

$templateGeoPath = Join-Path $assetsDir 'geo\entity\zhongyan_shield_soldier.geo.json'
$soldierPng      = Join-Path $assetsDir 'textures\entity\zhongyan_shield_soldier.png'
$maidPng         = Join-Path $assetsDir 'textures\entity\maid.png'
$maid1Png        = Join-Path $assetsDir 'textures\entity\maid1.png'
$outGeoPath      = Join-Path $assetsDir 'geo\entity\zhongyan_shield_soldier_maid.geo.json'
$outPng          = Join-Path $assetsDir 'textures\entity\zhongyan_shield_soldier_maid.png'
$soldierAnim     = Join-Path $assetsDir 'animations\entity\zhongyan_shield_soldier.animation.json'
$outAnim         = Join-Path $assetsDir 'animations\entity\zhongyan_shield_soldier_maid.animation.json'

foreach ($f in @($templateGeoPath,$soldierPng,$maidPng,$maid1Png,$soldierAnim)) {
    if (-not (Test-Path -LiteralPath $f)) { throw "Missing input: $f" }
}

$bb       = Get-Content -LiteralPath $bbFile.FullName -Raw -Encoding UTF8 | ConvertFrom-Json
$template = Get-Content -LiteralPath $templateGeoPath    -Raw -Encoding UTF8 | ConvertFrom-Json

if ($bb.elements.Count -ne 299) { throw "Expected 299 elements, got $($bb.elements.Count)" }
if ($bb.textures.Count  -ne 3)  { throw "Expected 3 textures" }

# ---------- bone template ----------
$geom  = $template.'minecraft:geometry'[0]
$bones = $geom.bones

function Get-CubeCenter($el) {
    # NOTE: parenthesize every element - bare a/b,c/d inside @() misparses in PS 5.1
    $cx = (([double]$el.from[0] + [double]$el.to[0]) / 2.0)
    $cy = (([double]$el.from[1] + [double]$el.to[1]) / 2.0)
    $cz = (([double]$el.from[2] + [double]$el.to[2]) / 2.0)
    ,@($cx, $cy, $cz)
}
function Get-BoneCenter($b) {
    if (-not $b.cubes -or $b.cubes.Count -eq 0) { return $null }
    $sx=0.0; $sy=0.0; $sz=0.0
    foreach ($c in $b.cubes) {
        $o=$c.origin; $s=$c.size
        $sx += [double]$o[0] + [double]$s[0]/2.0
        $sy += [double]$o[1] + [double]$s[1]/2.0
        $sz += [double]$o[2] + [double]$s[2]/2.0
    }
    $n = $b.cubes.Count
    $ax = $sx/$n; $ay = $sy/$n; $az = $sz/$n
    ,@($ax, $ay, $az)
}

$boneByName  = @{}
$boneCenters = @{}
foreach ($b in $bones) {
    $boneByName[$b.name] = $b
    $ctr = Get-BoneCenter $b
    if ($ctr) { $boneCenters[$b.name] = $ctr }
}
function Find-NearestBone($center) {
    $best = $null; $bestD = [double]::MaxValue
    foreach ($kv in $boneCenters.GetEnumerator()) {
        $d = [math]::Pow($center[0]-$kv.Value[0],2) +
             [math]::Pow($center[1]-$kv.Value[1],2) +
             [math]::Pow($center[2]-$kv.Value[2],2)
        if ($d -lt $bestD) { $bestD = $d; $best = $kv.Key }
    }
    $best
}

# ---------- cube conversion ----------
function Convert-Cube($el) {
    $origin = @([double]$el.from[0], [double]$el.from[1], [double]$el.from[2])
    $sx = ([double]$el.to[0] - [double]$el.from[0])
    $sy = ([double]$el.to[1] - [double]$el.from[1])
    $sz = ([double]$el.to[2] - [double]$el.from[2])
    $size = @($sx, $sy, $sz)
    $out = [ordered]@{ origin = $origin; size = $size; uv = @(0,0) }
    $props = $el.PSObject.Properties.Name
    if (($props -contains 'rotation') -and $el.rotation) {
        # bbmodel free-format rotation negates X/Y vs bedrock geo.json (Z unchanged);
        # verified against template CeFaA*/maozi cubes sharing identical angle magnitudes.
        $out.pivot    = @([double]$el.origin[0], [double]$el.origin[1], [double]$el.origin[2])
        $rx = -[double]$el.rotation[0]
        $ry = -[double]$el.rotation[1]
        $rz = [double]$el.rotation[2]
        $out.rotation = @($rx, $ry, $rz)
    } elseif (($props -contains 'inflate') -and $el.inflate) {
        $out.inflate = [double]$el.inflate
    }
    if (($props -contains 'inflate') -and $el.inflate -and ($props -contains 'rotation') -and $el.rotation) {
        $out.inflate = [double]$el.inflate
    }
    if (($props -contains 'mirror') -and $el.mirror) { $out.mirror = $true }
    $faces = [ordered]@{}
    foreach ($fname in @('north','east','south','west','up','down')) {
        $f = $el.faces.$fname
        if (-not $f) { continue }
        $scale = 1.0
        if ([int]$f.texture -eq 2) { $scale = 4.0 }   # maid1.png is 256^2, uv space 256 -> project 1024
        $x1=[double]$f.uv[0]*$scale; $y1=[double]$f.uv[1]*$scale
        $x2=[double]$f.uv[2]*$scale; $y2=[double]$f.uv[3]*$scale
        $u=[math]::Min($x1,$x2); $w=[math]::Abs($x2-$x1)
        $v=[math]::Min($y1,$y2); $h=[math]::Abs($y2-$y1)
        if ($fname -eq 'down') { $v=[math]::Max($y1,$y2); $h=-$h }
        $faces[$fname] = @{ uv = @($u,$v); uv_size = @($w,$h); texture = [int]$f.texture }
    }
    $out.faces = $faces
    ,$out
}

# ---------- assign cubes to bones ----------
$newBones = New-Object System.Collections.Generic.List[object]
foreach ($b in $bones) {
    $nb = [ordered]@{ name = $b.name; pivot = @([double]$b.pivot[0],[double]$b.pivot[1],[double]$b.pivot[2]) }
    if ((($b.PSObject.Properties.Name) -contains 'rotation') -and $b.rotation) {
        $nb.rotation = @([double]$b.rotation[0],[double]$b.rotation[1],[double]$b.rotation[2])
    }
    if ($b.parent) { $nb.parent = $b.parent }
    $nb.cubes = New-Object System.Collections.Generic.List[object]
    $newBones.Add($nb)
}
$byNameOut = @{}
foreach ($nb in $newBones) { $byNameOut[$nb.name] = $nb }

$assigned = 0
$nearestLog  = New-Object System.Collections.Generic.List[string]
$rotatedLog  = New-Object System.Collections.Generic.List[string]
$skippedLog  = New-Object System.Collections.Generic.List[string]

foreach ($el in $bb.elements) {
    if ($el.type -and $el.type -ne 'cube') { $skippedLog.Add("type=$($el.type) name=$($el.name)"); continue }
    $ctr = Get-CubeCenter $el
    $target = $null
    if ($boneByName.ContainsKey($el.name)) {
        $target = $el.name
    } else {
        $target = Find-NearestBone $ctr
        if ($target) { $nearestLog.Add("'$($el.name)' -> $target") }
    }
    if (-not $target) { $skippedLog.Add("NO BONE: $($el.name)"); continue }
    $conv = Convert-Cube $el
    if ($conv.Contains('rotation')) { $rotatedLog.Add("$($el.name): rot=$($conv.rotation) pivot=$($conv.pivot)") }
    $byNameOut[$target].cubes.Add($conv)
    $assigned++
}

# ---------- write geo ----------
$desc = $geom.description
$desc.identifier      = 'zhongyan_shield_soldier_maid'
$desc.texture_width   = 1024
$desc.texture_height  = 1024
if ($desc.PSObject.Properties.Name -contains 'texture') {
    $desc.PSObject.Properties.Remove('texture')
}

$outGeo = [ordered]@{
    format_version       = $template.format_version
    'minecraft:geometry' = @(
        [ordered]@{ description = $desc; bones = $newBones }
    )
}
$json = ConvertTo-Json -InputObject $outGeo -Depth 24
[System.IO.File]::WriteAllText($outGeoPath, $json, (New-Object System.Text.UTF8Encoding($false)))

# ---------- bake texture (alpha-over: soldier <- maid <- maid1 x4) ----------
$canvas = New-Object System.Drawing.Bitmap(1024,1024)
$g = [System.Drawing.Graphics]::FromImage($canvas)
$g.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
$g.PixelOffsetMode   = [System.Drawing.Drawing2D.PixelOffsetMode]::Half
$base  = [System.Drawing.Bitmap]::FromFile($soldierPng)
$maid  = [System.Drawing.Bitmap]::FromFile($maidPng)
$maid1 = [System.Drawing.Bitmap]::FromFile($maid1Png)
$g.DrawImage($base,  0, 0, 1024, 1024)
$g.DrawImage($maid,  0, 0, 1024, 1024)
$g.DrawImage($maid1, 0, 0, 1024, 1024)
$g.Dispose(); $base.Dispose(); $maid.Dispose(); $maid1.Dispose()
$canvas.Save($outPng, [System.Drawing.Imaging.ImageFormat]::Png)
$canvas.Dispose()

# ---------- animation copy ----------
Copy-Item -LiteralPath $soldierAnim -Destination $outAnim -Force

# ---------- self-checks ----------
$errors = New-Object System.Collections.Generic.List[string]

if ($assigned -ne $bb.elements.Count) {
    $errors.Add("assigned=$assigned expected=$($bb.elements.Count)")
}

$totalOutCubes = 0
foreach ($nb in $newBones) { $totalOutCubes += $nb.cubes.Count }
if ($totalOutCubes -ne 299) { $errors.Add("output cube total=$totalOutCubes expected=299") }

foreach ($nb in $newBones) {
    foreach ($c in $nb.cubes) {
        foreach ($p in $c.faces.Values) {
            $u=$p.uv[0]; $v=$p.uv[1]; $w=$p.uv_size[0]; $h=$p.uv_size[1]
            $lo=$v; $hi=$v+$h
            if ($h -lt 0) { $lo=$v+$h; $hi=$v }
            if ($u -lt 0 -or ($u+$w) -gt 1024 -or $lo -lt 0 -or $hi -gt 1024) {
                $errors.Add("UV OOB bone=$($nb.name) uv=$u,$v size=$w,$h")
            }
        }
    }
}

$chk = [System.Drawing.Bitmap]::FromFile($outPng)
if ($chk.Width -ne 1024 -or $chk.Height -ne 1024) { $errors.Add("png dims $($chk.Width)x$($chk.Height)") }
$corners = @([System.Drawing.Color[]]@(
    $chk.GetPixel(0,0), $chk.GetPixel(1023,0), $chk.GetPixel(0,1023), $chk.GetPixel(1023,1023)))
$chk.Dispose()

Write-Host '===== Self-check report ====='
Write-Host "assigned cubes : $assigned / $($bb.elements.Count)"
Write-Host "rotated cubes  : $($rotatedLog.Count)"
$rotatedLog | ForEach-Object { Write-Host "  ROT $_" }
Write-Host 'nearest-bone auto assignments:'
$nearestLog | ForEach-Object { Write-Host "  $_" }
if ($skippedLog.Count -gt 0) {
    Write-Host 'SKIPPED:'
    $skippedLog | ForEach-Object { Write-Host "  $_" }
}
Write-Host 'corner pixels (A,R,G,B):'
$corners | ForEach-Object { Write-Host ("  A={0} R={1} G={2} B={3}" -f $_.A,$_.R,$_.G,$_.B) }

if ($errors.Count -gt 0) {
    Write-Host 'FAILURES:'
    $errors | ForEach-Object { Write-Host "  ERROR $_" }
    exit 1
}
Write-Host 'ALL CHECKS PASSED'
exit 0
