from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU fluid shimmer function": "renderGpuFluidShimmer" in text,
        "GPU emissive glow function": "renderGpuEmissiveGlowMap" in text,
        "GPU water uses motion constants": "WATER_MOTION_WASH_ALPHA" in text and "WATER_MOTION_RIPPLE_ALPHA" in text,
        "GPU light uses halo specs": "lightHaloSpecForTile" in text and "LIGHT_HALO_MAX_RADIUS" in text,
        "GPU effects use direct rectangles": "GPU_RectangleFilled2(target" in text,
        "GPU glow uses circles": "GPU_CircleFilled(target" in text,
        "GPU fluid runs in update": "renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);" in text,
        "GPU glow runs in update": "renderGpuEmissiveGlowMap(glowImage->target, outputWidth, outputHeight, nowMs);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    fluid_call = text.find("renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);", update)
    fog_call = text.find("renderGpuFogLightOverlay(target, outputWidth, outputHeight);", update)
    glow_call = text.find("renderGpuEmissiveGlowMap(glowImage->target, outputWidth, outputHeight, nowMs);", update)
    composite_call = text.find("renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight", update)
    flip_call = text.find("GPU_Flip(target);", update)
    checks["GPU fluid runs before fog"] = fluid_call >= 0 and fog_call >= 0 and fluid_call < fog_call
    checks["GPU glow runs before composite"] = glow_call >= 0 and composite_call >= 0 and flip_call >= 0 and glow_call < composite_call < flip_call

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu visual effects wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
