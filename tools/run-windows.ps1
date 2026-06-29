param(
    [Parameter(ValueFromRemainingArguments = $true)]
    [string[]]$GameArgs
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$mingwBin = "C:\msys64\mingw64\bin"
$binDir = Join-Path $repoRoot "bin"
$exe = Join-Path $binDir "brogue.exe"

if (!$GameArgs -or $GameArgs.Count -eq 0) {
    $GameArgs = @("--graphics")
}

if (!(Test-Path $exe)) {
    throw "bin\brogue.exe does not exist. Run tools\build-windows.ps1 first."
}
if (!(Test-Path $mingwBin)) {
    throw "MinGW64 runtime DLLs were not found at $mingwBin"
}

$env:Path = "$mingwBin;$env:Path"
Push-Location $binDir
try {
    & $exe @GameArgs
} finally {
    Pop-Location
}
