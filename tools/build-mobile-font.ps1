param(
    [string]$SourceAtlas = (Join-Path $PSScriptRoot "..\..\..\BrogueRLTiles\bin\assets\tiles.png"),
    [string]$OutputAtlas = (Join-Path $PSScriptRoot "..\bin\assets\oryx-gui-font.bmp"),
    [switch]$ClassicFont
)

$ErrorActionPreference = "Stop"
Add-Type -AssemblyName System.Drawing

if (-not (Test-Path -LiteralPath $SourceAtlas -PathType Leaf)) {
    throw "Oryx tile atlas not found: $SourceAtlas"
}

# Brogue's atlas stores the 256-character font sheet in a 16x16 grid of
# 128x232 cells. The Oryx crop preserves four pixels across each Monogram
# stroke. Brogue's native face uses the full cell width and has descenders near
# the bottom of the cell, so its dedicated crop must not reuse Oryx's bounds.
$source = [System.Drawing.Bitmap]::FromFile($SourceAtlas)
$output = New-Object System.Drawing.Bitmap 384, 576, ([System.Drawing.Imaging.PixelFormat]::Format24bppRgb)
$graphics = [System.Drawing.Graphics]::FromImage($output)

try {
    $graphics.Clear([System.Drawing.Color]::Black)
    $graphics.CompositingMode = [System.Drawing.Drawing2D.CompositingMode]::SourceCopy
    $graphics.InterpolationMode = [System.Drawing.Drawing2D.InterpolationMode]::NearestNeighbor
    $graphics.PixelOffsetMode = [System.Drawing.Drawing2D.PixelOffsetMode]::Half

    for ($code = 0; $code -lt 256; $code++) {
        $sourceCellX = ($code % 16) * 128
        $sourceCellY = [math]::Floor($code / 16) * 232
        $destination = New-Object System.Drawing.Rectangle (($code % 16) * 24), ([math]::Floor($code / 16) * 36), 24, 36
        if ($ClassicFont) {
            $fontCrop = New-Object System.Drawing.Rectangle $sourceCellX, ($sourceCellY + 29), 128, 203
        } else {
            # The Oryx lowercase descenders extend through source row 217.
            # The previous y=29 crop stopped at row 199 and clipped g/p/q/y.
            # Keep the original 114x171 aspect ratio, but align the window to
            # rows 47..217 so the full printable glyph remains in the atlas.
            $fontCrop = New-Object System.Drawing.Rectangle $sourceCellX, ($sourceCellY + 47), 114, 171
        }
        $graphics.DrawImage($source, $destination, $fontCrop, [System.Drawing.GraphicsUnit]::Pixel)
    }

    $outputPath = [System.IO.Path]::GetFullPath($OutputAtlas)
    $output.Save($outputPath, [System.Drawing.Imaging.ImageFormat]::Bmp)
    Write-Output "Wrote $outputPath ($($output.Width)x$($output.Height))"
} finally {
    $graphics.Dispose()
    $output.Dispose()
    $source.Dispose()
}
