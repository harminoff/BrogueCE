from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    caustics_start = text.find("static void renderGpuWaterCaustics")
    caustics_end = text.find("static void renderGpuFluidShimmer")
    caustics_body = text[caustics_start:caustics_end] if caustics_start >= 0 and caustics_end > caustics_start else ""
    water_start = text.find("static boolean screenTileIsWaterSurface")
    water_end = text.find("static LightHaloSpec lightHaloSpecForIndex")
    water_body = text[water_start:water_end] if water_start >= 0 and water_end > water_start else ""
    shimmer_start = text.find("static void renderGpuFluidShimmer")
    shimmer_end = text.find("static void renderGpuChasmDepthOcclusion")
    shimmer_body = text[shimmer_start:shimmer_end] if shimmer_start >= 0 and shimmer_end > shimmer_start else ""
    checks = {
        "GPU water caustic constants exist": "WATER_CAUSTIC_ALPHA_BASE" in text
            and "WATER_CAUSTIC_BAND_COUNT" in text
            and "WATER_FOAM_ALPHA_BASE" in text,
        "GPU water shader state exists": "waterEffectShaderProgram" in text
            and "waterEffectShaderBlock" in text
            and "waterEffectTimeLocation" in text
            and "waterEffectEdgeMaskLocation" in text,
        "GPU water shader source exists": "ensureGpuWaterEffectShader" in text
            and "uniform float waterTime;" in text
            and "uniform vec4 waterEdgeMask;" in text
            and "causticLine" in text,
        "GPU water caustic renderer exists": "renderGpuWaterCaustics" in text,
        "GPU water caustics are water-only": "screenTileIsWaterSurface(tile, x, y)" in caustics_body,
        "GPU water classification requires cool water colors": "screenTileLooksCoolWater" in text
            and "screenTileLooksCoolWater(tile)" in water_body,
        "GPU fluid shimmer skips non-fluid-colored liquid glyphs": "if (!warmFluid && !bogFluid && !waterFluid)" in shimmer_body,
        "GPU water caustics use shader uniforms": "GPU_ActivateShaderProgram(waterEffectShaderProgram" in caustics_body
            and "GPU_SetUniformf(waterEffectTimeLocation" in caustics_body
            and "GPU_SetUniformfv(waterEffectEdgeMaskLocation" in caustics_body,
        "GPU water caustics draw shader quads": "renderGpuEffectRect(target, waterEffectImage" in caustics_body,
        "GPU water caustics no longer draw primitive bands": "GPU_RectangleFilled2" not in caustics_body,
        "GPU water caustics run before fluid shimmer": "renderGpuWaterCaustics(target, outputWidth, outputHeight, nowMs);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    caustic_call = text.find("renderGpuWaterCaustics(target, outputWidth, outputHeight, nowMs);", update)
    shimmer_call = text.find("renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);", update)
    fog_call = text.find("renderGpuOcclusionLightMap(lightImage->target", update)
    checks["GPU water caustics run after tiles before fog"] = (
        caustic_call >= 0
        and shimmer_call >= 0
        and fog_call >= 0
        and caustic_call < shimmer_call < fog_call
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu water caustic effects wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
