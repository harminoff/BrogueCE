from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU fluid shimmer function": "renderGpuFluidShimmer" in text,
        "GPU light halo function": "renderGpuLightHalos" in text,
        "GPU water uses motion constants": "WATER_MOTION_WASH_ALPHA" in text and "WATER_MOTION_RIPPLE_ALPHA" in text,
        "GPU light uses halo specs": "lightHaloSpecForTile" in text and "LIGHT_HALO_MAX_RADIUS" in text,
        "GPU effects use direct rectangles": "GPU_RectangleFilled2(target" in text,
        "GPU fluid runs in update": "renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);" in text,
        "GPU halos run in update": "renderGpuLightHalos(target, outputWidth, outputHeight, nowMs);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    fluid_call = text.find("renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);", update)
    fog_call = text.find("renderGpuFogLightOverlay(target, outputWidth, outputHeight);", update)
    halo_call = text.find("renderGpuLightHalos(target, outputWidth, outputHeight, nowMs);", update)
    flip_call = text.find("GPU_Flip(target);", update)
    checks["GPU fluid runs before fog"] = fluid_call >= 0 and fog_call >= 0 and fluid_call < fog_call
    checks["GPU halos run after fog before flip"] = fog_call >= 0 and halo_call >= 0 and flip_call >= 0 and fog_call < halo_call < flip_call

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu visual effects wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
