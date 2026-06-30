param(
    [switch]$SmokeTest
)

$ErrorActionPreference = "Stop"

$repoRoot = Resolve-Path (Join-Path $PSScriptRoot "..")
$msysRoot = "C:\msys64"
$msysEnv = Join-Path $msysRoot "usr\bin\env.exe"
$cmake = Join-Path $msysRoot "mingw64\bin\cmake.exe"
$ninja = Join-Path $msysRoot "mingw64\bin\ninja.exe"
$gcc = Join-Path $msysRoot "mingw64\bin\gcc.exe"
$tmpDir = Join-Path $repoRoot ".tmp-build"

if (!(Test-Path $msysEnv)) {
    throw "MSYS2 was not found at $msysRoot"
}
if (!(Test-Path $cmake)) {
    throw "MinGW64 CMake was not found at $cmake. Install mingw-w64-x86_64-cmake."
}
if (!(Test-Path $ninja)) {
    throw "MinGW64 Ninja was not found at $ninja. Install mingw-w64-x86_64-ninja."
}
if (!(Test-Path $gcc)) {
    throw "MinGW64 GCC was not found at $gcc"
}

New-Item -ItemType Directory -Force -Path $tmpDir | Out-Null

$repoMsys = "/$($repoRoot.Drive.Name.ToLower())/$($repoRoot.Path.Substring(3).Replace('\', '/'))"
$tmpMsys = $tmpDir.Replace("\", "/")
$smokeFlag = if ($SmokeTest) { "1" } else { "0" }

$buildCommand = @"
set -e
export PATH=/mingw64/bin:/usr/bin:`$PATH
cd $repoMsys
cmake -S third_party/sdl-gpu -B third_party/sdl-gpu/build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_POLICY_VERSION_MINIMUM=3.5 -DBUILD_DEMOS=OFF -DBUILD_TESTS=OFF -DBUILD_TOOLS=OFF -DBUILD_SHARED=OFF -DBUILD_STATIC=ON -DINSTALL_LIBRARY=OFF
cmake --build third_party/sdl-gpu/build --target SDL_gpu --config Release
if [ "$smokeFlag" = "1" ]; then
  gcc tools/sdl_gpu_smoke.c -o .tmp-build/sdl_gpu_smoke.exe -Ithird_party/sdl-gpu/build/SDL_gpu-MINGW/include -Ithird_party/sdl-gpu/include -IC:/msys64/mingw64/include/SDL2 -Dmain=SDL_main -Lthird_party/sdl-gpu/build/SDL_gpu-MINGW/lib -LC:/msys64/mingw64/lib -lSDL2_gpu_s -lmingw32 -lSDL2main -lSDL2 -lopengl32
  .tmp-build/sdl_gpu_smoke.exe
fi
"@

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
