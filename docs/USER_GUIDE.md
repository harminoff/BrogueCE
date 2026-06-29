# CursedBrogue User Guide

This guide is for the packaged Windows build of CursedBrogue. The release zip includes the game, the graphical assets, the runtime DLLs, and the tile manager. You should not need MSYS2, Python, Make, or any other developer tooling just to play or test tilemaps.

## Quick Start

1. Download `CursedBrogue-windows.zip`.
2. Extract it to a normal writable folder, for example `C:\Games\CursedBrogue`.
3. Double-click `Play CursedBrogue.bat`.
4. If Windows SmartScreen appears, choose **More info** and **Run anyway** if you trust the build source.

The launcher starts the graphical version of the game. The game executable is in `bin\CursedBrogue.exe`.

## Open The Tile Manager

Double-click `Open Tile Manager.bat`.

This starts a small local server and opens:

```text
http://127.0.0.1:8787/tile_picker/index.html
```

The tile manager is local only. It serves files from the extracted CursedBrogue folder and writes changes back into that folder.

## Replacing Tiles

The tile manager has two main sides:

- The left side lists Brogue glyphs such as `G_PLAYER`, `G_WALL`, `G_CHASM`, and `G_POTION`.
- The right side lists the currently loaded source tileset.

To replace a tile:

1. Select a Brogue glyph on the left.
2. Search or scroll for a source tile on the right.
3. Click the source tile to assign it.
4. Use **Apply RLTiles** or **Apply Custom** to rebuild `bin\assets\tiles.png`.
5. Use **Run Game** to launch the game with the updated atlas.

## Loading Other Tilemaps

Use **Load Tilemap** to replace the current source tileset shown in the picker.

Use **Append Tilemap** to add another source sheet to the existing source catalog. This is useful when you want terrain from one sheet, creatures from another, and items from a third.

The tile manager can hide blank tiles when the **No blanks** option is enabled.

If a sheet does not have a metadata JSON file, the manager will auto-name tiles by index, such as `tile_0000`, `tile_0001`, and so on.

## Saving Tilemap Work

Use **Save** in the tile manager to store the current picker configuration under `tile_picker\profiles`.

Use **Load** to restore one of those saved configurations later. This is the fastest way to jump between different tilemap experiments.

Use **Export Mapping JSON** or **Export Tilemap Profile** if you want to share a mapping file without applying it to the game immediately.

## What The Buttons Do

- **Apply RLTiles** writes `tools\rltiles_brogue_map.json` and rebuilds the game atlas from the bundled RLTiles sheet.
- **Apply Custom** writes `tile_picker\data\applied_custom_tilemap_profile.json` and rebuilds the game atlas from your loaded custom tilemap.
- **Build Game** is for source checkouts with MSYS2/MinGW installed. Packaged players usually do not need it.
- **Run Game** starts `bin\CursedBrogue.exe` if present, otherwise `bin\brogue.exe`.
- **Apply + Run** rebuilds the atlas and then launches the game.

## Resetting To The Release Assets

If an experiment goes sideways, extract a fresh copy of the release zip or copy `bin\assets\tiles.png` from a fresh release folder over your current one.

Saved tile-manager profiles live in `tile_picker\profiles`. You can keep or delete those independently from the game atlas.

## Troubleshooting

### The Game Does Not Start

Run `bin\CursedBrogue.exe --graphics` from a terminal so Windows can show any missing DLL or runtime error. The packaged release should include the needed SDL2 DLLs.

### The Tile Manager Does Not Open

Open a terminal in the extracted folder and run:

```powershell
.\TileManager.exe --root . --port 8787 --open
```

Then visit `http://127.0.0.1:8787/tile_picker/index.html`.

### Port 8787 Is Already In Use

Run the tile manager on another port:

```powershell
.\TileManager.exe --root . --port 8790 --open
```

### Windows Blocks The Executable

Right-click the zip before extracting, choose **Properties**, then check **Unblock** if Windows shows that option. After extracting, run the launcher again.

