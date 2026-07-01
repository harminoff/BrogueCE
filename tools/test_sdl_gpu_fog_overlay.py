from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU fog overlay function": "renderGpuFogLightOverlay" in text,
        "GPU occlusion light map function": "renderGpuOcclusionLightMap" in text,
        "GPU fog uses shape blending": "GPU_SetShapeBlendMode(GPU_BLEND_NORMAL)" in text,
        "GPU fog uses offscreen light target": "GPU_CreateImage((Uint16)outputWidth" in text,
        "GPU fog darkens hidden dungeon map": "FOG_ALPHA_HIDDEN" in text and "GPU_RectangleFilled2(target, tileRect" in text,
        "GPU fog skips non-dungeon startup cells": "!screenTileHasDungeonVisualContent(tile)" in text,
        "GPU fog uses wall-edge bleed": "wallEdgeBleedPercentForReveal(tile->fogStatus)" in text,
        "GPU fog uses chasm light bleed": "renderGpuChasmFogLightBleed" in text,
        "GPU light map runs before present": "renderGpuOcclusionLightMap(lightImage->target, outputWidth, outputHeight);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    fog_call = text.find("renderGpuOcclusionLightMap(lightImage->target, outputWidth, outputHeight);", update)
    flip_call = text.find("GPU_Flip(target);", update)
    checks["GPU light map runs before flip"] = fog_call >= 0 and flip_call >= 0 and fog_call < flip_call

    fallback_fog = text.index("static void renderGpuFogLightOverlay")
    light_map = text.index("static void renderGpuOcclusionLightMap")
    fallback_body = text[fallback_fog:light_map]
    light_body = text[light_map:text.index("static void renderGpuSceneWithOcclusionShader")]
    checks["GPU fallback fog uses dark chasm bleed"] = "renderGpuChasmFogLightBleed(target, chasmRect" in fallback_body
    checks["GPU light map uses brightness chasm bleed"] = "renderGpuChasmOcclusionLightBleed(target, chasmRect" in light_body

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu fog overlay wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
