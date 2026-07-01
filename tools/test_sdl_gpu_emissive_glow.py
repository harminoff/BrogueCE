from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU colored glow targets exist": "glowImage" in text and "glowBlurImageA" in text and "glowBlurImageB" in text,
        "GPU occlusion shader samples glow texture": "uniform sampler2D glow_tex" in text
            and "GPU_SetShaderImage(glowSourceImage, occlusionGlowTexLocation" in text,
        "GPU glow targets use linear filtering": "GPU_SetImageFilter(glowImage, GPU_FILTER_LINEAR)" in text
            and "GPU_SetImageFilter(glowBlurImageA, GPU_FILTER_LINEAR)" in text
            and "GPU_SetImageFilter(glowBlurImageB, GPU_FILTER_LINEAR)" in text,
        "GPU glow map is rendered separately": "renderGpuEmissiveGlowMap(glowImage->target" in text,
        "GPU glow map uses soft circles": "GPU_CircleFilled(target" in text,
        "GPU blurred glow map function exists": "renderGpuBlurredGlowMap" in text,
        "GPU composite accepts light and glow textures": (
            "renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight, blurredLightImage, blurredGlowImage)"
            in text
        ),
    }

    update = text.index("static void updateScreenWithSdlGpu")
    light_call = text.find("renderGpuOcclusionLightMap(lightImage->target", update)
    glow_call = text.find("renderGpuEmissiveGlowMap(glowImage->target", update)
    light_blur_call = text.find("GPU_Image *blurredLightImage = renderGpuBlurredLightMap", update)
    glow_blur_call = text.find("GPU_Image *blurredGlowImage = renderGpuBlurredGlowMap", update)
    composite_call = text.find("renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight, blurredLightImage, blurredGlowImage)", update)
    flip_call = text.find("GPU_Flip(target);", update)
    old_halo_call = text.find("renderGpuLightHalos(target, outputWidth, outputHeight, nowMs);", update)
    checks["GPU glow order is light and glow then blur then composite"] = (
        light_call >= 0
        and glow_call >= 0
        and light_blur_call >= 0
        and glow_blur_call >= 0
        and composite_call >= 0
        and flip_call >= 0
        and light_call < light_blur_call < composite_call < flip_call
        and glow_call < glow_blur_call < composite_call < flip_call
    )
    checks["GPU no longer stamps rectangle halos after composite"] = old_halo_call < 0

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu emissive glow pipeline present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
