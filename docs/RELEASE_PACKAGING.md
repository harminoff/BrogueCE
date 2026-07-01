# Release Packaging

This document is for maintainers who want to create a downloadable Windows bundle.

End users should read `docs/USER_GUIDE.md` or the `USER_GUIDE.md` copied into the release zip.

## Requirements On The Packaging Machine

- Windows.
- MSYS2 installed at `C:\msys64`.
- MinGW64 GCC, SDL2, and SDL2_image installed in MSYS2.
- MinGW64 CMake, Ninja, and pkgconf installed in MSYS2 for the vendored SDL_gpu renderer work.
- Python with Pillow and PyInstaller available on `PATH`.

The release zip produced by this script includes the runtime DLLs needed by the game. Players do not need the above tools.

To rebuild the vendored SDL_gpu library and run its shader smoke test:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build-sdl-gpu.ps1 -SmokeTest
```

Normal Windows game builds can use:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\build-windows.ps1
```

That script now builds SDL_gpu first and then compiles the game with the SDL_gpu renderer enabled.

## Build The Release Zip

From the repo root:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\package-windows.ps1
```

The script writes:

```text
dist\CursedBrogue\
dist\CursedBrogue-windows.zip
```

## What Gets Packaged

- `bin\CursedBrogue.exe`
- `bin\assets\tiles.png`
- `bin\keymap.txt`
- SDL2 and MinGW runtime DLLs discovered from the executable dependency graph
- `TileManager.exe`
- `tile_picker\`
- atlas builder scripts and mapping JSON files
- bundled RLTiles and Monogram assets needed for atlas regeneration
- `USER_GUIDE.md`
- `CURSEDBROGUE_INFO.md`
- launcher scripts:
  - `Play CursedBrogue.bat`
  - `Open Tile Manager.bat`

The script intentionally does not package local save files, recordings, or high-score files from `bin\`.

## Useful Options

Skip rebuilding the game executable:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\package-windows.ps1 -SkipBuild
```

Skip rebuilding `TileManager.exe`:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\package-windows.ps1 -SkipTileManager
```

Change the package folder/zip name:

```powershell
powershell -ExecutionPolicy Bypass -File .\tools\package-windows.ps1 -PackageName MyBrogueBuild
```
