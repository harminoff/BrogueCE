from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    grass_start = text.find("static void renderGpuVegetationSway")
    grass_end = text.find("static void renderGpuWaterCaustics")
    grass_body = text[grass_start:grass_end] if grass_start >= 0 and grass_end > grass_start else ""
    checks = {
        "GPU vegetation constants exist": "VEGETATION_SWAY_ALPHA_BASE" in text
            and "VEGETATION_GLINT_ALPHA_BASE" in text
            and "VEGETATION_BAND_COUNT" in text,
        "GPU vegetation shader state exists": "vegetationEffectShaderProgram" in text
            and "vegetationEffectShaderBlock" in text
            and "vegetationEffectTimeLocation" in text
            and "vegetationEffectCellLocation" in text,
        "GPU vegetation shader source exists": "ensureGpuVegetationEffectShader" in text
            and "uniform float vegetationTime;" in text
            and "leafGlint" in text
            and "windBand" in text,
        "GPU vegetation tile constants exist": "G_GRASS_TILE_INDEX" in text
            and "G_FOLIAGE_TILE_INDEX" in text
            and "G_VINE_TILE_INDEX" in text
            and "G_LICHEN_TILE_INDEX" in text,
        "GPU vegetation classifier exists": "screenTileIsVegetationSurface" in text,
        "GPU vegetation renderer exists": "renderGpuVegetationSway" in text,
        "GPU vegetation renderer is vegetation-only": "screenTileIsVegetationSurface(tile, x, y)" in grass_body,
        "GPU vegetation uses shader uniforms": "GPU_ActivateShaderProgram(vegetationEffectShaderProgram" in grass_body
            and "GPU_SetUniformf(vegetationEffectTimeLocation" in grass_body
            and "GPU_SetUniformfv(vegetationEffectCellLocation" in grass_body,
        "GPU vegetation draws shader quads": "renderGpuEffectRect(target, vegetationEffectImage" in grass_body,
        "GPU vegetation no longer draws primitive bands": "GPU_RectangleFilled2" not in grass_body,
        "GPU vegetation runs before water": "renderGpuVegetationSway(target, outputWidth, outputHeight, nowMs);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    vegetation_call = text.find("renderGpuVegetationSway(target, outputWidth, outputHeight, nowMs);", update)
    water_call = text.find("renderGpuWaterCaustics(target, outputWidth, outputHeight, nowMs);", update)
    fog_call = text.find("renderGpuOcclusionLightMap(lightImage->target", update)
    checks["GPU vegetation runs after tiles before water and fog"] = (
        vegetation_call >= 0
        and water_call >= 0
        and fog_call >= 0
        and vegetation_call < water_call < fog_call
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu vegetation sway effects wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
