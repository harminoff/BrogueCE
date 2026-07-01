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
        "GPU flashlight is bright enough": "FLASHLIGHT_MAX_VALUE         255" in text
            and "FLASHLIGHT_MIN_VALUE         104" in text
            and "FLASHLIGHT_DISTANCE_FADE_PERCENT 36" in text
            and "FLASHLIGHT_EDGE_FADE_PERCENT     22" in text,
        "GPU flashlight direction state exists": "gpuFlashlightDx" in text
            and "gpuFlashlightDy" in text
            and "lastGpuPlayerX" in text
            and "lastGpuPlayerY" in text,
        "GPU flashlight updates from player movement": "updateGpuPlayerLightDirection" in text
            and "clampDirection" in text,
        "GPU flashlight cone renderer exists": "renderGpuPlayerFlashlightCone" in text,
        "GPU flashlight cone uses projection math": "projection" in text
            and "perpendicular" in text
            and "FLASHLIGHT_WIDTH_PERCENT" in text,
        "GPU flashlight cone is corridor reachable": "computeGpuFlashlightReachableCells" in text
            and "reachableCells" in text
            and "gpuFlashlightConeContainsCell" in text,
        "GPU flashlight has wall and chasm blockers": "gpuFlashlightCellBlocksLight" in text
            and "screenTileIsWall(tile, x, y)" in text
            and "screenTileIsChasm(tile, x, y)" in text,
        "GPU flashlight traces line of sight": "gpuFlashlightHasLineOfSight" in text
            and "steps = max(abs(targetX - playerX), abs(targetY - playerY))" in text,
        "GPU flashlight cone writes light texture": "renderGpuLightRect(target, rect, gpuFlashlightValueForCell" in text,
        "GPU flashlight has separate receiver predicate": "screenTileCanReceiveFlashlight" in text,
        "GPU flashlight glow renderer exists": "renderGpuPlayerFlashlightGlow" in text
            and "GPU_CircleFilled(target" in text,
        "GPU flashlight glow is constrained": "FLASHLIGHT_GLOW_MIN_ALPHA" in text
            and "FLASHLIGHT_GLOW_MAX_ALPHA" in text
            and "FLASHLIGHT_GLOW_RADIUS_FAR_PERCENT" in text
            and "FLASHLIGHT_GLOW_RADIUS_NEAR_PERCENT" in text,
        "GPU flashlight has brighter soft glow constants": "FLASHLIGHT_GLOW_MIN_ALPHA    14" in text
            and "FLASHLIGHT_GLOW_MAX_ALPHA    92" in text
            and "FLASHLIGHT_GLOW_RADIUS_FAR_PERCENT   58" in text
            and "FLASHLIGHT_GLOW_RADIUS_NEAR_PERCENT  96" in text,
        "GPU flashlight glow has slow pulse constants": "FLASHLIGHT_GLOW_PULSE_SPEED  0.0016" in text
            and "FLASHLIGHT_GLOW_PULSE_DEPTH  0.08" in text,
        "GPU flashlight glow uses explicit falloff": "gpuFlashlightGlowAlpha(value, projection)" in text
            and "gpuFlashlightGlowRadius(rect, projection, pulse)" in text,
        "GPU flashlight glow pulse is slower than torch flicker": "gpuFlashlightGlowPulse(nowMs)" in text
            and "sin(nowMs * FLASHLIGHT_GLOW_PULSE_SPEED" in text
            and "sin(nowMs * 0.012" in text,
        "GPU flashlight pulse affects visible glow size": "gpuFlashlightGlowRadius(rect, projection, pulse)" in text
            and "1.0 + (pulse - 1.0) * FLASHLIGHT_GLOW_RADIUS_PULSE_SCALE" in text,
        "GPU flashlight pulse affects visible glow color": "gpuFlashlightGlowColor(198, pulse)" in text
            and "FLASHLIGHT_GLOW_COLOR_PULSE_SCALE" in text,
        "GPU flashlight can light undiscovered terrain": "tile->fogStatus == FOG_STATUS_UNDISCOVERED" not in text[
            text.index("static void renderGpuPlayerFlashlightCone"):
            text.index("static void renderGpuOcclusionLightMap")
        ],
        "ambient visible light is low enough for flashlight contrast": "AMBIENT_VISIBLE_LIGHT_MAX        58" in text
            and "AMBIENT_VISIBLE_LIGHT_MIN        14" in text
            and "return (Uint8)max(AMBIENT_VISIBLE_LIGHT_MIN, AMBIENT_VISIBLE_LIGHT_MAX - falloff);" in text,
        "remembered light is dimmer than visible ambient": "return 26;" in text
            and "return 22;" in text,
        "undiscovered cells retain terrain render context": "terrainGlyphForCell" in io_text
            and "terrainGlyphForCell should keep terrain context" in io_text
            and "return ' ';" not in io_text[
                io_text.index("static enum displayGlyph terrainGlyphForCell"):
                io_text.index("static short fogStatusForCell")
            ],
    }

    light_map = text.index("static void renderGpuOcclusionLightMap")
    direction_call = text.find("updateGpuPlayerLightDirection(hasPlayer, playerX, playerY);", light_map)
    normal_light = text.find("renderGpuLightRect(target, gpuScreenCellRect(x, y, outputWidth, outputHeight), value);", light_map)
    flashlight_call = text.find("renderGpuPlayerFlashlightCone(target, outputWidth, outputHeight, hasPlayer, playerX, playerY);", light_map)
    checks["GPU flashlight runs after normal light map cells"] = (
        direction_call >= 0
        and normal_light >= 0
        and flashlight_call >= 0
        and direction_call < normal_light < flashlight_call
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
