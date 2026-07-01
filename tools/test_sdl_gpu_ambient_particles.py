from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def main() -> int:
    text = TILES_C.read_text(encoding="utf-8")
    particles_start = text.find("static void renderGpuAmbientParticles")
    particles_end = text.find("static void renderGpuSceneWithOcclusionShader", particles_start)
    particles_body = text[particles_start:particles_end] if particles_start >= 0 and particles_end > particles_start else ""
    checks = {
        "GPU ambient particle shader state exists": "ambientParticleShaderProgram" in text
            and "ambientParticleShaderBlock" in text
            and "ambientParticleProgressLocation" in text,
        "GPU ambient particle shader samples tile texture": "ensureGpuAmbientParticleShader" in text
            and "uniform sampler2D tex;" in text
            and "particleProgress" in text,
        "GPU ambient particle shader renders glyphs": "renderGpuAmbientParticles" in text
            and "GPU_ActivateShaderProgram(ambientParticleShaderProgram" in text
            and "GPU_SetUniformf(ambientParticleProgressLocation" in text
            and "renderGpuTileIndex(target, GpuTextures[0], particle->glyph" in text,
        "GPU ambient particles avoid large filled-disc halos": "GPU_CircleFilled" not in particles_body,
        "GPU ambient particles use compact glyph scale": "AMBIENT_GPU_PARTICLE_SIZE_SCALE" in text
            and "min(cellWidth, cellHeight) * AMBIENT_GPU_PARTICLE_SIZE_SCALE" in particles_body,
        "GPU ambient particles preserve spawn lifecycle": "updateAmbientParticles(nowMs);" in text
            and "ambientParticleAlpha(particle, nowMs)" in text
            and "ambientTileCanHostParticle(&screenTiles[cellY][cellX]" in text,
        "GPU ambient particles reset texture color": "GPU_SetRGBA(GpuTextures[0], 255, 255, 255, 255)" in text,
    }

    update = text.index("static void updateScreenWithSdlGpu")
    update_body = text[update:text.index("#endif", update)]
    composite_call = update_body.find("renderGpuSceneWithOcclusionShader(target, outputWidth, outputHeight")
    fallback_fog_call = update_body.find("renderGpuFogLightOverlay(target, outputWidth, outputHeight);")
    particle_call = update_body.find("renderGpuAmbientParticles(target, outputWidth, outputHeight, nowMs);")
    flip_call = update_body.find("GPU_Flip(target);")
    old_sdl_particle_call = update_body.find("renderAmbientParticles(renderer, outputWidth, outputHeight, nowMs);")
    checks["GPU ambient particles run on final target before flip"] = (
        particle_call >= 0
        and flip_call >= 0
        and old_sdl_particle_call < 0
        and (
            (composite_call >= 0 and composite_call < particle_call < flip_call)
            or (fallback_fog_call >= 0 and fallback_fog_call < particle_call < flip_call)
        )
    )

    failed = [name for name, ok in checks.items() if not ok]
    if failed:
        for name in failed:
            print(f"missing: {name}")
        return 1

    print("SDL_gpu ambient shader particles present")
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
