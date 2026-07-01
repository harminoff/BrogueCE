from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU chasm floor falloff function": "renderGpuChasmFloorFalloffBand" in text,
        "GPU chasm depth occlusion function": "renderGpuChasmDepthOcclusion" in text,
        "SDL chasm depth occlusion function": "renderChasmDepthOcclusion" in text,
        "chasm occlusion uses neighbor count": "chasmInteriorNeighborCount" in text,
        "GPU chasm edge shadows function": "renderGpuChasmEdgeShadows" in text,
        "GPU chasm shadows leave chasm tile art unobscured": "renderGpuChasmRimBand" not in text,
        "SDL chasm shadows leave chasm tile art unobscured": "renderChasmRimBand" not in text,
        "chasm rim constant removed": "CHASM_EDGE_RIM_PERCENT" not in text,
        "GPU chasm shadows use falloff constant": "CHASM_FLOOR_FALLOFF_PERCENT" in text,
        "GPU chasm shadows use direct rectangles": "GPU_RectangleFilled2(target, shadow" in text,
        "GPU chasm shadows check casters": "screenTileCastsChasmShadow" in text,
        "GPU chasm shadows check receivers": "screenTileCanReceiveChasmShadow" in text,
        "GPU chasm shadows run in update": "renderGpuChasmEdgeShadows(target, outputWidth, outputHeight);" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    fluid_call = text.find("renderGpuFluidShimmer(target, outputWidth, outputHeight, nowMs);", update)
    occlusion_call = text.find("renderGpuChasmDepthOcclusion(target, outputWidth, outputHeight);", update)
    chasm_call = text.find("renderGpuChasmEdgeShadows(target, outputWidth, outputHeight);", update)
    fog_call = text.find("renderGpuFogLightOverlay(target, outputWidth, outputHeight);", update)
    checks["GPU chasm depth runs after fluid before edge shadows and fog"] = (
        fluid_call >= 0
        and occlusion_call >= 0
        and chasm_call >= 0
        and fog_call >= 0
        and fluid_call < occlusion_call < chasm_call < fog_call
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu chasm edge shadow wiring present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
