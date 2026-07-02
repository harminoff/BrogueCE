from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    checks = {
        "GPU occlusion render targets exist": "sceneImage" in text and "lightImage" in text,
        "GPU occlusion targets use GPU_CreateImage": "GPU_CreateImage" in text,
        "GPU occlusion targets use GPU_LoadTarget": "GPU_LoadTarget" in text,
        "GPU occlusion shader compiles": "GPU_CompileShader" in text and "GPU_LinkShaders" in text,
        "GPU occlusion shader samples light texture": "GPU_SetShaderImage(lightSourceImage" in text,
        "GPU occlusion shader keeps dark areas readable": "vec3 fog = vec3(0.040, 0.045, 0.062);" in text,
        "GPU occlusion shader activates": "GPU_ActivateShaderProgram(occlusionShaderProgram" in text,
        "GPU light texture is rendered separately": "renderGpuOcclusionLightMap(lightImage->target" in text,
        "GPU scene texture is composited": "renderGpuSceneWithOcclusionShader(target" in text,
        "GPU occlusion light map has readable base floor": "#define OCCLUSION_DUNGEON_BASE_LIGHT  38" in text
            and "#define OCCLUSION_EDGE_LIGHT_MIN      48" in text
            and "renderGpuLightRect(target, gpuRectFromSdlRect(mapRect), OCCLUSION_DUNGEON_BASE_LIGHT);" in text,
        "GPU occlusion maps are not clipped away from UI": (
            "GPU_SetClipRect(lightImage->target" not in text
            and "GPU_SetClipRect(glowImage->target" not in text
        ),
    }

    update = text.index("static void updateScreenWithSdlGpu")
    scene_target = text.find("GPU_Target *sceneTarget", update)
    light_call = text.find("renderGpuOcclusionLightMap(lightImage->target", update)
    composite_call = text.find("renderGpuSceneWithOcclusionShader(target", update)
    flip_call = text.find("GPU_Flip(target);", update)
    checks["GPU occlusion order is scene then light then composite then flip"] = (
        scene_target >= 0
        and light_call >= 0
        and composite_call >= 0
        and flip_call >= 0
        and scene_target < light_call < composite_call < flip_call
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu occlusion shader pipeline present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
