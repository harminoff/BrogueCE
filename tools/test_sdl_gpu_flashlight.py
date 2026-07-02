from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    tiles = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GamePort parity light constants exist": "#define GAMEPORT_VISUAL_RADIUS_CELLS   2" in tiles
            and "#define GAMEPORT_HERO_LIGHT_RADIUS     4.0" in tiles
            and "#define GAMEPORT_TORCH_LIGHT_RADIUS    8.0" in tiles,
        "GamePort parity uses fog erase values": "gamePortFogEraseValue" in tiles
            and "renderGpuGamePortLightMap" in tiles
            and "GAMEPORT_MAP_DARK_VALUE" in tiles,
        "GamePort parity is default over legacy flashlight": "#if GAMEPORT_LIGHTING_PARITY" in tiles[
            tiles.index("static void renderGpuOcclusionLightMap"):
            tiles.index("static void renderGpuLightBlurPass")
        ],
        "flashlight reaches farther": "#define FLASHLIGHT_RANGE_CELLS        16" in tiles,
        "flashlight cone is focused": "#define FLASHLIGHT_WIDTH_PERCENT      36" in tiles,
        "flashlight avoids white clipping": "#define FLASHLIGHT_MAX_VALUE         218" in tiles
            and "#define FLASHLIGHT_MIN_VALUE          82" in tiles,
        "flashlight falls off like a spotlight": "#define FLASHLIGHT_INNER_CORE_PERCENT    24" in tiles
            and "#define FLASHLIGHT_DISTANCE_FADE_PERCENT 42" in tiles
            and "#define FLASHLIGHT_EDGE_FADE_PERCENT     45" in tiles
            and "FLASHLIGHT_SOFT_EDGE_PERCENT" in tiles
            and "innerCore" in tiles
            and "softEdge" in tiles,
        "flashlight glow is restrained": "#define FLASHLIGHT_GLOW_MAX_ALPHA    18" in tiles
            and "#define FLASHLIGHT_GLOW_MIN_ALPHA     3" in tiles
            and "#define FLASHLIGHT_PLAYER_HALO_ALPHA 14" in tiles,
    }

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu flashlight spotlight tuning present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
