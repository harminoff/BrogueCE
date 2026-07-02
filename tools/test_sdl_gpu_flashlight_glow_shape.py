from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    glow_start = text.find("static void renderGpuPlayerFlashlightGlow")
    glow_end = text.find("static SDL_Rect gamePortExpandedEraseRect", glow_start)
    glow_body = text[glow_start:glow_end] if glow_start >= 0 and glow_end >= 0 else ""

    checks = {
        "flashlight glow renderer exists": glow_start >= 0,
        "flashlight glow does not stamp every cone cell": "GPU_CircleFilled" not in glow_body,
        "flashlight glow is a single forward cone": "renderGpuFlashlightConeGlow" in text
            and "GPU_PolygonFilled" in text
            and "FLASHLIGHT_GLOW_SAMPLE_STEP" not in text,
        "flashlight glow keeps a small player halo": "renderGpuFlashlightPlayerHalo" in text
            and "FLASHLIGHT_PLAYER_HALO_ALPHA" in text,
        "flashlight glow is low alpha": "#define FLASHLIGHT_GLOW_MAX_ALPHA    18" in text
            and "#define FLASHLIGHT_GLOW_MIN_ALPHA     3" in text,
        "flashlight glow pulse is subtle": "#define FLASHLIGHT_GLOW_PULSE_SPEED  0.00075" in text
            and "#define FLASHLIGHT_GLOW_PULSE_DEPTH  0.025" in text,
        "GamePort soft halos replace flashlight glow in parity": "renderGpuGamePortSoftHalos(glowImage->target" in text
            and "#if GAMEPORT_LIGHTING_PARITY" in text[
                text.index("renderGpuEmissiveGlowMap(glowImage->target"):
                text.index("GPU_Image *blurredLightImage")
            ],
    }

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu flashlight glow shape is bounded")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
