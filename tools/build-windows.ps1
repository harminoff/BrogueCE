param(
    [switch]$Run
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$msysRoot = "C:\msys64"
$msysEnv = Join-Path $msysRoot "usr\bin\env.exe"
$mingwBin = Join-Path $msysRoot "mingw64\bin"
$gcc = Join-Path $mingwBin "gcc.exe"
$tmpDir = Join-Path $repoRoot ".tmp-build"

if (!(Test-Path $msysEnv)) {
    throw "MSYS2 was not found at $msysRoot"
}
if (!(Test-Path $gcc)) {
    throw "MinGW64 GCC was not found at $gcc"
}

New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null

$repoMsys = "/$($repoRoot.Drive.Name.ToLower())/$($repoRoot.Path.Substring(3).Replace('\', '/'))"
$tmpMsys = $tmpDir.Replace("\", "/")

& (Join-Path $PSScriptRoot "build-sdl-gpu.ps1")

$buildCommand = "export PATH=/mingw64/bin:/usr/bin:`$PATH; cd $repoMsys; export TMPDIR=`$PWD/.tmp-build TEMP=`$PWD/.tmp-build TMP=`$PWD/.tmp-build; make SYSTEM=WINDOWS CC=gcc CFLAGS=-pipe SDL_CONFIG=/mingw64/bin/sdl2-config SDL_GPU=YES bin/brogue.exe"

& $msysEnv `
    "MSYSTEM=MINGW64" `
    "CHERE_INVOKING=1" `
    "HOME=$tmpMsys" `
    "TMPDIR=$tmpMsys" `
    "TEMP=$tmpMsys" `
    "TMP=$tmpMsys" `
    "/usr/bin/bash" `
    "-lc" `
    $buildCommand

if ($LASTEXITCODE -ne 0) {
    exit $LASTEXITCODE
}

if ($Run) {
    & (Join-Path $PSScriptRoot "run-windows.ps1")
}
