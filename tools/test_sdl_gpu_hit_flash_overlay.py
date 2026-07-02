from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def function_body(source, signature, next_signature):
    start = source.index(signature)
    while "{" not in source[start:source.index("\n", start) + 1]:
        start = source.index(signature, start + len(signature))
    end = source.index(next_signature, start)
    return source[start:end]


def main():
    io = read("src/brogue/IO.c")
    tiles = read("src/platform/tiles.c")

    require("preserveDisplayContextAsOverlay(loc, baseContext);" in io[io.index("void flashForeground"):],
            "monster hit flashes should preserve the underlying map context")
    require("screenTileDrawsDungeonEffectOverlay" in tiles,
            "temporary dungeon glyph overlays need their own renderer classification")

    ui_body = function_body(
        tiles,
        "static boolean screenTileDrawsUiOverlay",
        "static boolean screenTileHasDungeonVisualContent",
    )
    zoom_body = function_body(
        tiles,
        "static boolean screenCellCanUseDungeonZoom",
        "static boolean screenCellShouldSkipDungeonGlyphOverlay",
    )
    skip_body = function_body(
        tiles,
        "static boolean screenCellShouldSkipDungeonGlyphOverlay",
        "static boolean screenCellShouldUseDungeonScaledRect",
    )
    underlay_body = function_body(
        tiles,
        "static short spriteUnderlayCharIndex",
        "static short dungeonBaseCharIndexForSkippedOverlay",
    )

    require("!screenTileDrawsDungeonEffectOverlay(tile)" in ui_body,
            "dungeon effect overlays should not be drawn in the unzoomed UI pass")
    require("screenTileDrawsDungeonEffectOverlay(tile)" in zoom_body,
            "dungeon effect overlays should use zoomed map-cell rendering")
    require("screenTileDrawsDungeonEffectOverlay(tile)" in skip_body
            and "return false;" in skip_body[skip_body.index("screenTileDrawsDungeonEffectOverlay(tile)"):],
            "dungeon effect overlays should render their glyph instead of replacing it with terrain")
    require("tile->uiOverlay && !screenTileDrawsDungeonEffectOverlay(tile)" in underlay_body,
            "hit-flash monster sprites should keep their terrain underlay")

    print("SDL_gpu hit flash dungeon overlay path present")


if __name__ == "__main__":
    main()
