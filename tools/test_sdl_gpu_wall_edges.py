from pathlib import Path
import re


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    visible_bleed_match = re.search(r"#define WALL_EDGE_VISIBLE_BLEED_PERCENT\s+(\d+)", text)
    visible_bleed = int(visible_bleed_match.group(1)) if visible_bleed_match else 999
    center_alpha_match = re.search(r"#define WALL_EDGE_CENTER_ALPHA\s+(\d+)", text)
    center_alpha = int(center_alpha_match.group(1)) if center_alpha_match else 0

    checks = {
        "GPU wall fog mask function": "renderGpuWallFogMask" in text,
        "GPU wall light mask function": "renderGpuWallInteriorLightMask" in text,
        "GPU wall fog mask checks walls": "screenTileIsWall(tile, x, y)" in text,
        "GPU wall fog mask uses wall center alpha": "WALL_EDGE_CENTER_ALPHA" in text,
        "GPU wall light mask uses wall center value": "WALL_EDGE_CENTER_LIGHT_VALUE" in text,
        "GPU wall center is nearly opaque": center_alpha >= 252,
        "GPU wall fog mask leaves edge strips": "revealLeft" in text and "revealRight" in text
            and "revealUp" in text and "revealDown" in text,
        "GPU wall fog mask draws direct rectangle": "GPU_RectangleFilled2(target, maskRect" in text,
        "wall visible edge is thin": visible_bleed <= 10,
    }

    gpu_fog = text.index("static void renderGpuFogLightOverlay")
    wall_check = text.find("screenTileIsWall(tile, x, y)", gpu_fog)
    mask_call = text.find("renderGpuWallFogMask(target, tileRect, x, y", gpu_fog)
    floor_reveal = text.find("screenTileCanRevealFog(tile, x, y)", gpu_fog)
    checks["GPU wall mask runs before floor reveal pass"] = (
        wall_check >= 0 and mask_call >= 0 and floor_reveal >= 0 and wall_check < mask_call < floor_reveal
    )

    update = text.index("static void updateScreenWithSdlGpu")
    blur_call = text.find("GPU_Image *blurredLightImage = renderGpuBlurredLightMap", update)
    wall_light_mask = text.find("renderGpuWallInteriorLightMask(blurredLightImage->target", update)
    composite_call = text.find("renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight, blurredLightImage, blurredGlowImage)", update)
    checks["GPU wall light mask runs after blur before composite"] = (
        blur_call >= 0
        and wall_light_mask >= 0
        and composite_call >= 0
        and blur_call < wall_light_mask < composite_call
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu thin wall edge mask present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
