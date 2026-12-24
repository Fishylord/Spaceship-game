# Puts pictures side by side, two in a row, with their names: tools\ship\sheet.ps1 -Out sheet.png -Pictures "a.png|b.png"
# Or cuts a piece out of one and enlarges it: tools\ship\sheet.ps1 -Out piece.png -Pictures a.png -Crop 400,200,480,270   (x, y, width, height)
param([Parameter(Mandatory)][string]$Out, [Parameter(Mandatory)][string]$Pictures, [string]$Crop)
$ErrorActionPreference = 'Stop'
[int[]]$cut = if ($Crop) { $Crop -split '[, ]+' } else { @() }
Add-Type -AssemblyName System.Drawing
$files = $Pictures.Split('|')
$w = 960; $h = 540
if ($cut) { $columns = 1; $w = 1280; $h = [int](1280 * $cut[3] / $cut[2]) } else { $columns = [math]::Min(2, $files.Count) }
$sheet = New-Object Drawing.Bitmap ($columns * $w), ([math]::Ceiling($files.Count / $columns) * $h)
$g = [Drawing.Graphics]::FromImage($sheet); $g.InterpolationMode = 'HighQualityBicubic'
$font = New-Object Drawing.Font 'Arial', 14
for ($i = 0; $i -lt $files.Count; $i++) {
    $picture = [Drawing.Image]::FromFile((Resolve-Path $files[$i]))
    $place = New-Object Drawing.Rectangle (($i % $columns) * $w), ([math]::Floor($i / $columns) * $h), $w, $h
    if ($cut) { $g.DrawImage($picture, $place, $cut[0], $cut[1], $cut[2], $cut[3], 'Pixel') }
    else { $g.DrawImage($picture, $place); $g.DrawString([IO.Path]::GetFileNameWithoutExtension($files[$i]), $font, [Drawing.Brushes]::Yellow, $place.X + 6, $place.Y + 6) }
    $picture.Dispose()
}
$sheet.Save((Join-Path (Get-Location) $Out)); $g.Dispose(); $sheet.Dispose()
