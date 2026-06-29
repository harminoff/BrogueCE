param(
    [switch]$SkipBuild,
    [switch]$SkipTileManager,
    [string]$PackageName = "CursedBrogue"
)

$ErrorActionPreference = "Stop"

$RepoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$DistRoot = Join-Path $RepoRoot "dist"
$StageRoot = Join-Path $DistRoot $PackageName
$StageBin = Join-Path $StageRoot "bin"
$MingwBin = "C:\msys64\mingw64\bin"
$Objdump = Join-Path $MingwBin "objdump.exe"

function Assert-InRepo {
    param([string]$Path)
    $resolved = [System.IO.Path]::GetFullPath($Path)
    $repo = [System.IO.Path]::GetFullPath($RepoRoot)
    if (-not $resolved.StartsWith($repo, [System.StringComparison]::OrdinalIgnoreCase)) {
        throw "Refusing to modify path outside repo: $resolved"
    }
}

function Copy-IfExists {
    param(
        [string]$Source,
        [string]$Destination
    )
    if (Test-Path $Source) {
        $parent = Split-Path -Parent $Destination
        if ($parent) {
            New-Item -ItemType Directory -Force -Path $parent | Out-Null
        }
        Copy-Item -LiteralPath $Source -Destination $Destination -Recurse -Force
    }
}

function Get-ImportedDllNames {
    param([string]$Path)
    if (-not (Test-Path $Objdump)) {
        throw "objdump.exe was not found at $Objdump. Install MSYS2 MinGW64 before packaging."
    }
    & $Objdump -p $Path 2>$null | ForEach-Object {
        if ($_ -match "DLL Name:\s*(.+)$") {
            $matches[1].Trim()
        }
    }
}

function Copy-MingwDllClosure {
    param(
        [string]$EntryExe,
        [string]$DestinationDir
    )
    if (-not (Test-Path $MingwBin)) {
        throw "MinGW64 runtime folder was not found at $MingwBin."
    }

    $seen = @{}
    $queue = [System.Collections.Generic.Queue[string]]::new()
    $queue.Enqueue((Resolve-Path $EntryExe).Path)

    foreach ($name in @("SDL2.dll", "SDL2_image.dll")) {
        $path = Join-Path $MingwBin $name
        if (Test-Path $path) {
            Copy-Item -LiteralPath $path -Destination (Join-Path $DestinationDir $name) -Force
            $queue.Enqueue((Resolve-Path $path).Path)
            $seen[$name.ToLowerInvariant()] = $true
        }
    }

    while ($queue.Count -gt 0) {
        $current = $queue.Dequeue()
        foreach ($dll in Get-ImportedDllNames $current) {
            $key = $dll.ToLowerInvariant()
            if ($seen.ContainsKey($key)) {
                continue
            }
            $source = Join-Path $MingwBin $dll
            if (-not (Test-Path $source)) {
                continue
            }
            $seen[$key] = $true
            $target = Join-Path $DestinationDir $dll
            Copy-Item -LiteralPath $source -Destination $target -Force
            $queue.Enqueue((Resolve-Path $source).Path)
        }
    }
}

Set-Location $RepoRoot

if (-not $SkipBuild) {
    & (Join-Path $RepoRoot "tools\build-windows.ps1")
}

if (-not $SkipTileManager) {
    $pyinstaller = Get-Command pyinstaller -ErrorAction SilentlyContinue
    if (-not $pyinstaller) {
        throw "PyInstaller was not found. Install it with 'python -m pip install pyinstaller' or rerun with -SkipTileManager."
    }
    & pyinstaller --clean --noconfirm --onefile --name TileManager --paths tools --collect-submodules PIL tile_picker\serve_picker.py
}

Assert-InRepo $StageRoot
if (Test-Path $StageRoot) {
    Remove-Item -LiteralPath $StageRoot -Recurse -Force
}
New-Item -ItemType Directory -Force -Path $StageBin | Out-Null

$BuiltExe = Join-Path $RepoRoot "bin\brogue.exe"
if (-not (Test-Path $BuiltExe)) {
    throw "bin\brogue.exe was not found. Build the game before packaging."
}
Copy-Item -LiteralPath $BuiltExe -Destination (Join-Path $StageBin "CursedBrogue.exe") -Force
Copy-IfExists (Join-Path $RepoRoot "bin\assets") (Join-Path $StageBin "assets")
Copy-IfExists (Join-Path $RepoRoot "bin\keymap.txt") (Join-Path $StageBin "keymap.txt")
Copy-MingwDllClosure $BuiltExe $StageBin

Copy-IfExists (Join-Path $RepoRoot "tile_picker") (Join-Path $StageRoot "tile_picker")
if (Test-Path (Join-Path $StageRoot "tile_picker\__pycache__")) {
    Remove-Item -LiteralPath (Join-Path $StageRoot "tile_picker\__pycache__") -Recurse -Force
}
Copy-IfExists (Join-Path $RepoRoot "tools\build_rltiles_atlas.py") (Join-Path $StageRoot "tools\build_rltiles_atlas.py")
Copy-IfExists (Join-Path $RepoRoot "tools\build_custom_tilemap_atlas.py") (Join-Path $StageRoot "tools\build_custom_tilemap_atlas.py")
Copy-IfExists (Join-Path $RepoRoot "tools\rltiles_brogue_map.json") (Join-Path $StageRoot "tools\rltiles_brogue_map.json")
Copy-IfExists (Join-Path $RepoRoot "tools\rltiles_font_map.json") (Join-Path $StageRoot "tools\rltiles_font_map.json")
Copy-IfExists (Join-Path $RepoRoot "tools\rltiles_atlas_index.json") (Join-Path $StageRoot "tools\rltiles_atlas_index.json")
Copy-IfExists (Join-Path $RepoRoot "tools\custom_tilemap_atlas_index.json") (Join-Path $StageRoot "tools\custom_tilemap_atlas_index.json")
Copy-IfExists (Join-Path $RepoRoot "src\brogue\Rogue.h") (Join-Path $StageRoot "src\brogue\Rogue.h")
Copy-IfExists (Join-Path $RepoRoot "third_party\rltiles\rltiles-2d.png") (Join-Path $StageRoot "third_party\rltiles\rltiles-2d.png")
Copy-IfExists (Join-Path $RepoRoot "third_party\rltiles\rltiles-2d.json") (Join-Path $StageRoot "third_party\rltiles\rltiles-2d.json")
Copy-IfExists (Join-Path $RepoRoot "third_party\monogram\monogram-extended.ttf") (Join-Path $StageRoot "third_party\monogram\monogram-extended.ttf")
Copy-IfExists (Join-Path $RepoRoot "docs\USER_GUIDE.md") (Join-Path $StageRoot "USER_GUIDE.md")
Copy-IfExists (Join-Path $RepoRoot "docs\CURSEDBROGUE_INFO.md") (Join-Path $StageRoot "CURSEDBROGUE_INFO.md")

$TileManagerExe = Join-Path $RepoRoot "dist\TileManager.exe"
if (Test-Path $TileManagerExe) {
    Copy-Item -LiteralPath $TileManagerExe -Destination (Join-Path $StageRoot "TileManager.exe") -Force
}

@"
@echo off
cd /d "%~dp0\bin"
start "" "CursedBrogue.exe" --graphics
"@ | Set-Content -Path (Join-Path $StageRoot "Play CursedBrogue.bat") -Encoding ASCII

@"
@echo off
cd /d "%~dp0"
if exist "TileManager.exe" (
  start "" "TileManager.exe" --root "%~dp0" --port 8787 --open
) else (
  start "" "http://127.0.0.1:8787/tile_picker/index.html"
  python tile_picker\serve_picker.py --root "%~dp0" --port 8787
)
"@ | Set-Content -Path (Join-Path $StageRoot "Open Tile Manager.bat") -Encoding ASCII

$ZipPath = Join-Path $DistRoot "$PackageName-windows.zip"
Assert-InRepo $ZipPath
if (Test-Path $ZipPath) {
    Remove-Item -LiteralPath $ZipPath -Force
}
Compress-Archive -Path (Join-Path $StageRoot "*") -DestinationPath $ZipPath -Force

Write-Host "Packaged $PackageName at $StageRoot"
Write-Host "Wrote $ZipPath"
