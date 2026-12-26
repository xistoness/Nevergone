# Puts several screenshots on one sheet, to be looked at together.
# powershell -File Scripts/night/sheet.ps1 <pattern> <out.png> [columns] [width of each]
param([string]$Pattern, [string]$Out, [int]$Cols = 2, [int]$W = 800)
Add-Type -AssemblyName System.Drawing
$files = Get-ChildItem $Pattern | Sort-Object Name
$h = [int]($W * 9 / 16); $rows = [math]::Ceiling($files.Count / $Cols)
$sheet = New-Object Drawing.Bitmap ($W * $Cols), ($h * $rows)
$g = [Drawing.Graphics]::FromImage($sheet); $g.InterpolationMode = 'HighQualityBicubic'
$font = New-Object Drawing.Font 'Arial', 13; $i = 0
foreach ($f in $files) {
  $img = [Drawing.Image]::FromFile($f.FullName); $x = ($i % $Cols) * $W; $y = [math]::Floor($i / $Cols) * $h
  $g.DrawImage($img, [int]$x, [int]$y, $W, $h); $g.DrawString($f.BaseName, $font, [Drawing.Brushes]::Yellow, [float]($x + 6), [float]($y + 4)); $img.Dispose(); $i++
}
$g.Dispose(); $sheet.Save($Out); $sheet.Dispose()
