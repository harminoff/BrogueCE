from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"
TILES_H = ROOT / "src" / "platform" / "tiles.h"
SDL_PLATFORM_C = ROOT / "src" / "platform" / "sdl2-platform.c"
IO_C = ROOT / "src" / "brogue" / "IO.c"


def main() -> int:
    tiles = TILES_C.read_text(encoding="utf-8")
    header = TILES_H.read_text(encoding="utf-8")
    platform = SDL_PLATFORM_C.read_text(encoding="utf-8")
    io = IO_C.read_text(encoding="utf-8")

    update_start = tiles.index("static void updateScreenWithSdlGpu")
    update_body = tiles[update_start:]
    skip_start = tiles.index("static boolean screenCellShouldSkipDungeonGlyphOverlay")
    skip_body = tiles[skip_start:tiles.index("static boolean screenCellShouldUseDungeonScaledRect", skip_start)]
    skipped_base_start = tiles.index("static short dungeonBaseCharIndexForSkippedOverlay")
    skipped_base_body = tiles[skipped_base_start:tiles.index("#ifndef BROGUE_SDL_GPU", skipped_base_start)]
    overlay_start = tiles.index("static boolean screenCellShouldDrawInUiOverlayPass")
    overlay_body = tiles[overlay_start:tiles.index("static GPU_Rect gpuMapClipRect", overlay_start)]
    pageup = platform[platform.index("if (key == SDLK_PAGEUP)"):platform.index("} else if (key == SDLK_F11")]
    textinput = platform[platform.index("if (!textInput)"):platform.index("returnEvent->eventType = KEYSTROKE;", platform.index("if (!textInput)"))]
    mouse = platform[platform.index("} else if (event.type == SDL_MOUSEBUTTONDOWN"):platform.index("} else if (event.type == SDL_MOUSEMOTION)")]
    motion = platform[platform.index("} else if (event.type == SDL_MOUSEMOTION)"):]

    checks = {
        "map zoom state exists": "gpuDungeonZoomPercent" in tiles,
        "zoom controls are exposed": "increaseTileZoom(void)" in header and "decreaseTileZoom(void)" in header,
        "pixel-to-cell mapping is exposed": "windowpos screenPixelToWindowPos" in header,
        "map viewport context exists": "GpuMapZoomContext" in tiles and "configureGpuMapZoomContext" in tiles,
        "map zoom only activates with a player": "boolean playerFound = findGpuPlayerScreenCell" in tiles
            and ".active = playerFound" in tiles,
        "decorative player glyphs do not activate map zoom": "ScreenTile *playerTile = &screenTiles[playerY][playerX]" in tiles
            and "screenTileHasDungeonContext(playerTile)" in tiles[tiles.index("static void configureGpuMapZoomContext"):],
        "transient missing player keeps previous dungeon zoom": "hasLastGpuPlayerScreenCell" in tiles
            and "lastGpuPlayerScreenX" in tiles
            and "lastGpuPlayerScreenY" in tiles
            and "screenHasAnyDungeonContext()" in tiles[tiles.index("static void configureGpuMapZoomContext"):]
            and "playerFound = true;" in tiles[tiles.index("static void configureGpuMapZoomContext"):],
        "combat overlay does not require old player tile context": "ScreenTile *lastPlayerTile" not in tiles[tiles.index("static void configureGpuMapZoomContext"):tiles.index("static boolean screenCellCanUseDungeonZoom")]
            and "screenTileHasDungeonContext(lastPlayerTile)" not in tiles[tiles.index("static void configureGpuMapZoomContext"):tiles.index("static boolean screenCellCanUseDungeonZoom")],
        "player zoom anchor is explicit map context not combat glyph": "extern creature player;" in tiles
            and "tile->mapX == player.loc.x" in tiles[tiles.index("static boolean findGpuPlayerScreenCell"):]
            and "tile->mapY == player.loc.y" in tiles[tiles.index("static boolean findGpuPlayerScreenCell"):]
            and "tile->charIndex == G_PLAYER_TILE_INDEX" not in tiles[tiles.index("static boolean findGpuPlayerScreenCell"):tiles.index("static void renderGpuLightRect")],
        "map zoom excludes menu and overlay cells": "screenCellCanUseDungeonZoom" in tiles
            and "screenTileHasDungeonContext(tile)" in tiles[tiles.index("static boolean screenCellCanUseDungeonZoom"):]
            and "!screenTileDrawsUiOverlay(tile)" in tiles[tiles.index("static boolean screenCellCanUseDungeonZoom"):],
        "UI overlay pass excludes zoomed dungeon cells": "screenCellShouldDrawInUiOverlayPass" in tiles
            and "!screenCellCanUseDungeonZoom(x, y)" in tiles[tiles.index("static boolean screenCellShouldDrawInUiOverlayPass"):],
        "dungeon glyph overlays draw terrain instead of black holes": "screenCellShouldSkipDungeonGlyphOverlay" in tiles
            and "tile->cursorOverlay" in skip_body
            and "tile->uiOverlay && tile->charIndex <= ' '" in skip_body
            and "if (tile->charIndex < 256)" in skip_body
            and "return false;" in skip_body
            and "screenCellShouldSkipDungeonGlyphOverlay(x, y)" in tiles[tiles.index("static void renderGpuScreenCellStep"):]
            and "dungeonBaseCharIndexForSkippedOverlay" in tiles[tiles.index("static void renderGpuScreenCellStep"):]
            and "terrainIndex = foggedVisualCharIndex(tile)" not in skipped_base_body
            and "terrainIndex = G_FLOOR_TILE_INDEX" in skipped_base_body
            and "hideDungeonGlyphOverlay ? 0 : spriteUnderlayCharIndex(tile, x, y)" in tiles[tiles.index("static void renderGpuScreenCellStep"):]
            and "if (hideDungeonGlyphOverlay) {\n            return;\n        }" in tiles[tiles.index("static void renderGpuScreenCellStep"):]
            and "setGpuFullColorTileModMinimum(GpuTextures[step], 100, 100, 100, 42)" in tiles[tiles.index("static void renderGpuScreenCellStep"):]
            and "if (screenCellShouldSkipDungeonGlyphOverlay(x, y)) {\n        return;\n    }" not in tiles[tiles.index("static void renderGpuScreenCellStep"):],
        "combat flash glyph overlays are skipped instead of duplicated": "screenCellShouldSkipDungeonGlyphOverlay" in tiles
            and "tile->uiOverlay" in skip_body
            and "if (tile->charIndex < 256)" in skip_body
            and "!screenCellCanUseDungeonZoom(x, y)" in overlay_body,
        "combat flash preserves underlying dungeon context": "preserveDisplayContextAsOverlay" in io
            and "displayCellContext baseContext" in io[io.index("void flashForeground"):]
            and "preserveDisplayContextAsOverlay(loc, baseContext);" in io[io.index("void flashForeground"):],
        "detached interaction glyph overlays are skipped instead of duplicated": "screenCellShouldSkipDungeonGlyphOverlay" in tiles
            and "!screenTileHasDungeonContext(tile)" in skip_body
            and "if (tile->charIndex < 256)" in skip_body
            and "screenCellIsDungeonMap(x, y)" in skip_body,
        "unzoomed UI rect helper exists": "gpuUnzoomedScreenCellRect" in tiles,
        "map rect helper exists": "gpuZoomedMapCellRect" in tiles,
        "zoomed map cells are pixel snapped": "gpuPixelSnappedRect" in tiles
            and "return gpuPixelSnappedRect(rect);" in tiles[tiles.index("static GPU_Rect gpuZoomedMapCellRect"):],
        "full-cell dungeon terrain overlaps seams": "gpuDungeonTerrainSeamlessDest" in tiles
            and "tileIndexFillsCell(charIndex)" in tiles[tiles.index("static GPU_Rect gpuDungeonTerrainSeamlessDest"):],
        "screen rect helper routes map through zoom": (
            "screenCellCanUseDungeonZoom(x, y)" in tiles
            and "gpuZoomedMapCellRect" in tiles[tiles.index("static GPU_Rect gpuScreenCellRect"):]
        ),
        "GPU textures use zoomed cell size": "createGpuTextures(outputWidth, outputHeight, gpuMapZoomContext.maxCellWidth" in update_body,
        "map drawing is clipped": "GPU_SetClipRect(target, gpuMapClipRect(outputWidth, outputHeight));" in update_body,
        "map drawing unclipped for UI": "GPU_UnsetClip(target);" in update_body,
        "main tile draw applies seamless dungeon terrain dest": "renderGpuScreenCellStep" in tiles
            and "gpuDungeonTerrainSeamlessDest(dest, x, y, charIndex)" in tiles[tiles.index("static void renderGpuScreenCellStep"):],
        "UI overlay pass redraws after effects": "renderGpuUiOverlayPass(target, outputWidth, outputHeight);" in update_body
            and update_body.find("renderGpuAmbientParticles(target, outputWidth, outputHeight, nowMs);")
                < update_body.find("renderGpuUiOverlayPass(target, outputWidth, outputHeight);")
                < update_body.find("GPU_Flip(target);"),
        "page zoom keys do not resize the window": (
            "increaseTileZoom();" in pageup
            and "decreaseTileZoom();" in pageup
            and "resizeWindow(" not in pageup
        ),
        "text zoom keys do not resize the window": (
            "increaseTileZoom();" in textinput
            and "decreaseTileZoom();" in textinput
            and "resizeWindow(" not in textinput
        ),
        "mouse clicks use zoom-aware mapping": (
            "screenPixelToWindowPos(event.button.x, event.button.y)" in mouse
            and "event.button.x * COLS / windowWidth" not in mouse
        ),
        "mouse motion uses zoom-aware mapping": (
            "screenPixelToWindowPos(event.motion.x, event.motion.y)" in motion
            and "event.motion.x * COLS / windowWidth" not in motion
        ),
    }

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu map-only zoom pipeline present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
