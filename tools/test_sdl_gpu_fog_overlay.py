from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU fog overlay function": "renderGpuFogLightOverlay" in text,
        "GPU fog uses shape blending": "GPU_SetShapeBlendMode(GPU_BLEND_NORMAL)" in text,
        "GPU fog avoids offscreen render target": "GPU_CreateImage((Uint16)outputWidth" not in text,
        "GPU fog darkens hidden dungeon map": "FOG_ALPHA_HIDDEN" in text and "GPU_RectangleFilled2(target, tileRect" in text,
        "GPU fog skips non-dungeon startup cells": "!screenTileHasDungeonVisualContent(tile)" in text,
        "GPU fog uses wall-edge bleed": "wallEdgeBleedPercentForReveal(tile->fogStatus)" in text,
        "GPU fog uses chasm light bleed": "renderGpuChasmFogLightBleed" in text,
        "GPU fog runs before present": "renderGpuFogLightOverlay(target, outputWidth, outputHeight);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    fog_call = text.find("renderGpuFogLightOverlay(target, outputWidth, outputHeight);", update)
    flip_call = text.find("GPU_Flip(target);", update)
    checks["GPU fog runs before flip"] = fog_call >= 0 and flip_call >= 0 and fog_call < flip_call

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu fog overlay wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
