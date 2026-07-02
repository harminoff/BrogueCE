from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TIME_C = ROOT / "src" / "brogue" / "Time.c"
GLOBALS_C = ROOT / "src" / "brogue" / "Globals.c"
MOVEMENT_C = ROOT / "src" / "brogue" / "Movement.c"
ROGUE_H = ROOT / "src" / "brogue" / "Rogue.h"
IO_C = ROOT / "src" / "brogue" / "IO.c"
TILES_C = ROOT / "src" / "platform" / "tiles.c"
TILES_H = ROOT / "src" / "platform" / "tiles.h"


def main() -> int:
    time_text = TIME_C.read_text(encoding="utf-8")
    globals_text = GLOBALS_C.read_text(encoding="utf-8")
    movement_text = MOVEMENT_C.read_text(encoding="utf-8")
    rogue_text = ROGUE_H.read_text(encoding="utf-8")
    io_text = IO_C.read_text(encoding="utf-8")
    tiles_text = TILES_C.read_text(encoding="utf-8")
    tiles_h_text = TILES_H.read_text(encoding="utf-8")
    get_cell_start = io_text.find("void getCellAppearance")
    get_cell_end = io_text.find("void applyColorMultiplier", get_cell_start)
    get_cell_body = io_text[get_cell_start:get_cell_end] if get_cell_start >= 0 and get_cell_end > get_cell_start else ""
    fog_status_start = io_text.find("static short fogStatusForCell")
    fog_status_end = io_text.find("static enum monsterTypes randomAnimateMonster", fog_status_start)
    fog_status_body = io_text[fog_status_start:fog_status_end] if fog_status_start >= 0 and fog_status_end > fog_status_start else ""

    checks = {
        "foliage keeps normal Brogue vision obstruction": "/*FOLIAGE*/" in globals_text
            and "T_OBSTRUCTS_VISION | T_IS_FLAMMABLE" in globals_text,
        "flashlight reveal pass exists in vision update": "updateFlashlightFieldOfView();" in time_text,
        "flashlight reveal uses a modest independent range": "#define FLASHLIGHT_REVEAL_RANGE" in time_text,
        "flashlight reveal blocks on hard terrain not foliage vision": "FLASHLIGHT_REVEAL_BLOCKER" in time_text
            and "T_OBSTRUCTS_PASSABILITY | T_AUTO_DESCENT | T_LAVA_INSTA_DEATH" in time_text,
        "flashlight reveal fov ignores T_OBSTRUCTS_VISION": "getFOVMask(grid, player.loc.x, player.loc.y, FLASHLIGHT_REVEAL_RANGE * FP_FACTOR, FLASHLIGHT_REVEAL_BLOCKER, 0, false);" in time_text,
        "flashlight reveal marks cells visible and discovered": "pmap[i][j].flags |= IN_FIELD_OF_VIEW | VISIBLE;" in time_text
            and "discoverCell(i, j);" in time_text,
        "flashlight reveal tracks player movement direction": "setPlayerFlashlightDirection(short direction)" in time_text
            and "setPlayerFlashlightDirection(initialDirection);" in movement_text
            and "void setPlayerFlashlightDirection(short direction);" in rogue_text,
        "flashlight direction is forwarded to tile renderer": "setTileFlashlightDirection(direction);" in time_text
            and "void setTileFlashlightDirection(short direction);" in tiles_h_text
            and "void setTileFlashlightDirection(short direction)" in tiles_text,
        "flashlight direction supports diagonal vectors in GPU renderer": "nbDirs[direction][0]" in tiles_text
            and "nbDirs[direction][1]" in tiles_text
            and "direction < DIRECTION_COUNT" in tiles_text,
        "flashlight reveal uses a cone not an omnidirectional radius": "flashlightRevealConeContainsCell" in time_text
            and "projection <= 0.0" in time_text
            and "FLASHLIGHT_REVEAL_WIDTH_PERCENT" in time_text,
        "undiscovered terrain is rendered for flashlight visuals": "flashlight rendering still needs the real terrain" in get_cell_body
            and "maxLayer = NUMBER_TERRAIN_LAYERS;" in get_cell_body
            and "maxLayer = 0; // Terrain shouldn't influence" not in get_cell_body,
        "GamePort parity keeps undiscovered cells black": "#if GAMEPORT_LIGHTING_PARITY" in fog_status_body
            and "return FOG_STATUS_UNDISCOVERED;" in fog_status_body
            and "return FOG_STATUS_REMEMBERED;" in fog_status_body,
    }

    flashlight_start = time_text.find("static void updateFlashlightFieldOfView")
    if flashlight_start >= 0:
        flashlight_end = time_text.find("void updateVision", flashlight_start)
        flashlight_body = time_text[flashlight_start:flashlight_end]
        checks["flashlight reveal does not use normal vision blockers"] = "T_OBSTRUCTS_VISION" not in flashlight_body
        checks["flashlight reveal still skips hard blockers themselves"] = "cellHasTerrainFlag((pos){ i, j }, FLASHLIGHT_REVEAL_BLOCKER)" in flashlight_body
    else:
        checks["flashlight reveal does not use normal vision blockers"] = False
        checks["flashlight reveal still skips hard blockers themselves"] = False

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("Brogue flashlight foliage reveal pass present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
