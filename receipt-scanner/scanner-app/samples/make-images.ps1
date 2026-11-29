# Renders each receipt_*.txt fixture in this folder to a PNG so the Tesseract
# path can be tested with real images. Usage:  powershell -File make-images.ps1
Add-Type -AssemblyName System.Drawing
$dir = Split-Path -Parent $MyInvocation.MyCommand.Path
Get-ChildItem -Path $dir -Filter 'receipt_*.txt' | ForEach-Object {
    $lines = Get-Content -LiteralPath $_.FullName -Encoding UTF8
    $font = New-Object System.Drawing.Font('Consolas', 22)
    $lineHeight = 34
    $width = 900
    $height = 60 + $lines.Count * $lineHeight
    $bmp = New-Object System.Drawing.Bitmap($width, $height)
    $g = [System.Drawing.Graphics]::FromImage($bmp)
    $g.TextRenderingHint = [System.Drawing.Text.TextRenderingHint]::AntiAliasGridFit
    $g.Clear([System.Drawing.Color]::White)
    $y = 30
    foreach ($line in $lines) {
        $g.DrawString($line, $font, [System.Drawing.Brushes]::Black, 30, $y)
        $y += $lineHeight
    }
    $out = Join-Path $dir ($_.BaseName + '.png')
    $bmp.Save($out, [System.Drawing.Imaging.ImageFormat]::Png)
    $g.Dispose(); $bmp.Dispose(); $font.Dispose()
    Write-Output "Wrote $out"
}
