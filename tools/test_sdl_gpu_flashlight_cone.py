from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"
IO_C = ROOT / "src" / "brogue" / "IO.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    io_text = IO_C.read_text(encoding="utf-8")
    checks = {
        "GPU flashlight constants exist": "FLASHLIGHT_RANGE_CELLS" in text
            and "FLASHLIGHT_WIDTH_PERCENT" in text
            and "FLASHLIGHT_MIN_VALUE" in text,
        "GPU flashlight reaches farther without overexposing": "FLASHLIGHT_RANGE_CELLS        16" in text
            and "FLASHLIGHT_MAX_VALUE         218" in text
            and "FLASHLIGHT_MIN_VALUE          82" in text
            and "FLASHLIGHT_DISTANCE_FADE_PERCENT 42" in text
            and "FLASHLIGHT_EDGE_FADE_PERCENT     45" in text,
        "GPU flashlight direction state exists": "gpuFlashlightDx" in text
            and "gpuFlashlightDy" in text
            and "setTileFlashlightDirection(short direction)" in text,
        "GPU flashlight uses explicit Brogue directions": "gpuFlashlightDx = nbDirs[direction][0];" in text
            and "gpuFlashlightDy = nbDirs[direction][1];" in text
            and "direction < DIRECTION_COUNT" in text,
        "GPU flashlight does not infer direction from screen-cell movement": "updateGpuPlayerLightDirection" not in text
            and "clampDirection" not in text
            and "lastGpuPlayerX" not in text
            and "lastGpuPlayerY" not in text,
        "GPU flashlight cone renderer exists": "renderGpuPlayerFlashlightCone" in text,
        "GPU flashlight cone uses projection math": "projection" in text
            and "perpendicular" in text
            and "FLASHLIGHT_WIDTH_PERCENT" in text,
        "GPU flashlight cone is corridor reachable": "computeGpuFlashlightReachableCells" in text
            and "reachableCells" in text
            and "gpuFlashlightConeContainsCell" in text,
        "GPU flashlight reachability supports diagonal directions": "static const int dirs[8][2]" in text
            and "{ 1, -1 }" in text
            and "{ -1, 1 }" in text,
        "GPU flashlight has wall and chasm blockers": "gpuFlashlightCellBlocksLight" in text
            and "screenTileIsWall(tile, x, y)" in text
            and "screenTileIsChasm(tile, x, y)" in text,
        "GPU flashlight blocks closed doors and hard terrain": "screenTileTerrainBlocksFlashlight(tile)" in text
            and "case DOOR:" in text
            and "case LOCKED_DOOR:" in text
            and "T_OBSTRUCTS_PASSABILITY" in text,
        "GPU flashlight traces line of sight": "gpuFlashlightHasLineOfSight" in text
            and "steps = max(abs(targetX - playerX), abs(targetY - playerY))" in text,
        "GPU flashlight line of sight uses dense ray samples": "steps = max(abs(targetX - playerX), abs(targetY - playerY)) * 3;" in text
            and "lastX" in text
            and "lastY" in text,
        "GPU flashlight cone writes light texture": "renderGpuLightRect(target, rect, gpuFlashlightValueForCell" in text,
        "GPU flashlight has shaped source light": "FLASHLIGHT_SOURCE_HALO_VALUE" in text
            and "FLASHLIGHT_SOURCE_LOBE_VALUE" in text
            and "renderGpuFlashlightSourceLight" in text,
        "GPU flashlight source is not a full cell block": "renderGpuLightRect(target, gpuScreenCellRect(playerX, playerY, outputWidth, outputHeight), FLASHLIGHT_SOURCE_VALUE);" not in text,
        "GPU flashlight has separate receiver predicate": "screenTileCanReceiveFlashlight" in text,
        "GPU flashlight glow renderer exists": "renderGpuPlayerFlashlightGlow" in text
            and "renderGpuFlashlightConeGlow" in text
            and "renderGpuFlashlightPlayerHalo" in text,
        "GPU flashlight glow is constrained": "FLASHLIGHT_GLOW_MIN_ALPHA" in text
            and "FLASHLIGHT_GLOW_MAX_ALPHA" in text
            and "FLASHLIGHT_PLAYER_HALO_ALPHA" in text,
        "GPU flashlight has restrained soft glow constants": "FLASHLIGHT_GLOW_MIN_ALPHA     3" in text
            and "FLASHLIGHT_GLOW_MAX_ALPHA    18" in text
            and "FLASHLIGHT_PLAYER_HALO_ALPHA 14" in text,
        "GPU flashlight glow has slow subtle pulse constants": "FLASHLIGHT_GLOW_PULSE_SPEED  0.00075" in text
            and "FLASHLIGHT_GLOW_PULSE_DEPTH  0.025" in text,
        "GPU flashlight glow uses one cone and one halo": "renderGpuFlashlightConeGlow" in text
            and "renderGpuFlashlightPlayerHalo" in text
            and "FLASHLIGHT_GLOW_SAMPLE_STEP" not in text,
        "GPU flashlight glow starts at player center": "float nearX = centerX;" in text
            and "float nearY = centerY;" in text
            and "centerX + dirX * cellSize * 0.40f" not in text,
        "GPU flashlight glow has narrow player-local start": "float nearHalfWidth = cellSize * 0.08f;" in text,
        "GPU flashlight glow pulse is slower than torch flicker": "gpuFlashlightGlowPulse(nowMs)" in text
            and "sin(nowMs * FLASHLIGHT_GLOW_PULSE_SPEED" in text
            and "sin(nowMs * 0.012" in text,
        "GPU flashlight pulse is only applied once": "FLASHLIGHT_GLOW_MAX_ALPHA, alpha" in text
            and ") * pulse)" in text
            and "FLASHLIGHT_GLOW_RADIUS_PULSE_SCALE" not in text
            and "FLASHLIGHT_GLOW_COLOR_PULSE_SCALE" not in text,
        "legacy GPU flashlight can light undiscovered terrain": "tile->fogStatus == FOG_STATUS_UNDISCOVERED" not in text[
            text.index("static void renderGpuPlayerFlashlightCone"):
            text.index("static void renderGpuPlayerFlashlightGlow")
        ],
        "GamePort parity disables legacy flashlight in default lightmap": "#if GAMEPORT_LIGHTING_PARITY" in text[
            text.index("static void renderGpuOcclusionLightMap"):
            text.index("static void renderGpuLightBlurPass")
        ]
            and "renderGpuGamePortLightMap(target, outputWidth, outputHeight);" in text
            and "renderGpuPlayerFlashlightCone(target, outputWidth, outputHeight, hasPlayer, playerX, playerY);" in text,
        "GamePort lightmap supplies readable floor light": "GAMEPORT_VISUAL_RADIUS_CELLS" in text
            and "GAMEPORT_HERO_LIGHT_RADIUS" in text
            and "gamePortFogEraseValue" in text,
        "remembered light is dimmer than visible ambient but still readable": "return 76;" in text
            and "return 66;" in text,
        "GamePort parity hides undiscovered terrain context": "terrainGlyphForCell" in io_text
            and "#if GAMEPORT_LIGHTING_PARITY" in io_text[
                io_text.index("static enum displayGlyph terrainGlyphForCell"):
                io_text.index("static short fogStatusForCell")
            ]
            and "return ' ';" in io_text[
                io_text.index("static enum displayGlyph terrainGlyphForCell"):
                io_text.index("static short fogStatusForCell")
            ],
    }

    light_map = text.index("static void renderGpuOcclusionLightMap")
    normal_light = text.find("renderGpuLightRect(target, gpuScreenCellRect(x, y, outputWidth, outputHeight), value);", light_map)
    flashlight_call = text.find("renderGpuPlayerFlashlightCone(target, outputWidth, outputHeight, hasPlayer, playerX, playerY);", light_map)
    checks["GPU flashlight runs after normal light map cells"] = (
        normal_light >= 0
        and flashlight_call >= 0
        and normal_light < flashlight_call
    )

    cone = text.index("static void renderGpuPlayerFlashlightCone")
    cone_body = text[cone:text.index("static void renderGpuOcclusionLightMap")]
    glow = text.index("static void renderGpuPlayerFlashlightGlow")
    glow_body = text[glow:text.index("static void renderGpuOcclusionLightMap")]
    checks["GPU flashlight skips unreachable cone cells"] = (
        "if (!gpuFlashlightCellIsReachable(reachableCells, dx, dy))" in cone_body
        and "continue;" in cone_body
    )
    checks["GPU flashlight glow signature receives frame time"] = (
        "int playerY,\n    Uint32 nowMs)" in glow_body
        and "Uint32 nowMs)" not in cone_body[:cone_body.index("static void renderGpuPlayerFlashlightGlow")]
    )

    update = text.index("static void updateScreenWithSdlGpu")
    light_call = text.find("renderGpuOcclusionLightMap(lightImage->target", update)
    glow_call = text.find("renderGpuPlayerFlashlightGlow(glowImage->target", update)
    blur_call = text.find("renderGpuBlurredLightMap", update)
    checks["GPU flashlight is blurred with the light map"] = (
        light_call >= 0
        and blur_call >= 0
        and light_call < blur_call
    )
    checks["GPU flashlight glow runs before blur"] = (
        glow_call >= 0
        and blur_call >= 0
        and glow_call < blur_call
    )
    checks["GPU flashlight glow receives frame time"] = (
        "renderGpuPlayerFlashlightGlow(glowImage->target, outputWidth, outputHeight, glowHasPlayer, glowPlayerX, glowPlayerY, nowMs);" in text
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu flashlight cone light-map wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
