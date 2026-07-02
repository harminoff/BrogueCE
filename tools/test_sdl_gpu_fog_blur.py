from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    blur_match = re.search(r"#define FOG_BLUR_CELL_RADIUS_PERCENT\s+(\d+)", text)
    blur_percent = int(blur_match.group(1)) if blur_match else 999
    checks = {
        "GPU blur render targets exist": "lightBlurImageA" in text and "lightBlurImageB" in text,
        "GPU blur shader program exists": "lightBlurShaderProgram" in text,
        "GPU blur shader uses texel offset uniform": "texelOffset" in text and "lightBlurTexelOffsetLocation" in text,
        "GPU blur shader compiles": "ensureGpuLightBlurShader" in text and "GPU_LinkShaders" in text,
        "GPU blur pass function exists": "renderGpuLightBlurPass" in text,
        "GPU blurred light map function exists": "renderGpuBlurredLightMap" in text,
        "GPU light textures use linear filtering": "GPU_SetImageFilter(lightImage, GPU_FILTER_LINEAR)" in text
            and "GPU_SetImageFilter(lightBlurImageA, GPU_FILTER_LINEAR)" in text
            and "GPU_SetImageFilter(lightBlurImageB, GPU_FILTER_LINEAR)" in text,
        "GPU composite accepts selected light and glow textures": (
            "renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight, blurredLightImage, blurredGlowImage)"
            in text
        ),
        "GPU blur radius is cell relative": "FOG_BLUR_CELL_RADIUS_PERCENT" in text and "gpuFogBlurRadiusPixels" in text,
        "GPU blur radius is tight enough for wall occlusion": blur_percent <= 28,
        "GPU blur masks UI margins after blur": "maskGpuBlurredUiMargins" in text,
    }

    blur_function = text.find("static GPU_Image *renderGpuBlurredLightMap")
    checks["GPU blur function runs horizontal and vertical passes"] = (
        blur_function >= 0
        and "float blurRadiusX = gpuFogBlurRadiusPixels(outputWidth, COLS)" in text[blur_function:]
        and "float blurRadiusY = gpuFogBlurRadiusPixels(outputHeight, ROWS)" in text[blur_function:]
        and "renderGpuLightBlurPass(lightImage, lightBlurImageA->target, blurRadiusX / outputWidth, 0.0f" in text[blur_function:]
        and "renderGpuLightBlurPass(lightBlurImageA, lightBlurImageB->target, 0.0f, blurRadiusY / outputHeight" in text[blur_function:]
    )
    checks["GPU light blur restores UI to full light"] = (
        blur_function >= 0
        and "maskGpuBlurredUiMargins(lightBlurImageB->target, outputWidth, outputHeight, 255, 255, 255, 255)" in text[blur_function:]
    )

    glow_blur_function = text.find("static GPU_Image *renderGpuBlurredGlowMap")
    checks["GPU glow blur restores UI to transparent glow"] = (
        glow_blur_function >= 0
        and "maskGpuBlurredUiMargins(glowBlurImageB->target, outputWidth, outputHeight, 0, 0, 0, 0)" in text[glow_blur_function:]
    )

    update = text.index("static void updateScreenWithSdlGpu")
    light_call = text.find("renderGpuOcclusionLightMap(lightImage->target", update)
    blur_call = text.find("GPU_Image *blurredLightImage = renderGpuBlurredLightMap", update)
    composite_call = text.find("renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight, blurredLightImage, blurredGlowImage)", update)
    checks["GPU fog order is light then blur then composite"] = (
        light_call >= 0
        and blur_call >= 0
        and composite_call >= 0
        and light_call < blur_call < composite_call
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu fog blur pipeline present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
