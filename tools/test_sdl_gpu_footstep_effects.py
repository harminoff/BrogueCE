from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    rogue_h = read("src/brogue/Rogue.h")
    movement = read("src/brogue/Movement.c")
    platform_h = read("src/platform/platform.h")
    platformdependent = read("src/platform/platformdependent.c")
    sdl = read("src/platform/sdl2-platform.c")
    tiles_h = read("src/platform/tiles.h")
    tiles = read("src/platform/tiles.c")

    require("void displayFootstepVisualEffect" in rogue_h,
            "footstep visual hook should be declared for gameplay code")
    require("footstepVisualEffect" in platform_h,
            "platform console should expose a footstep visual callback")
    require("displayFootstepVisualEffect" in platformdependent,
            "platform wrapper should forward footstep visual events")
    require("spawnTileFootstepEffect" in tiles_h and "spawnTileFootstepEffect" in sdl,
            "SDL tile platform should receive footstep visual events")

    move_body = movement[movement.index("// Okay, we're finally moving!"):movement.index("checkForMissingKeys", movement.index("// Okay, we're finally moving!"))]
    require("displayFootstepVisualEffect(player.loc.x, player.loc.y" in move_body,
            "completed player movement should emit footstep visuals")
    require("!player.status[STATUS_LEVITATING]" in move_body,
            "levitating player movement should not emit footstep visuals")

    require("FootstepParticle" in tiles and "footstepParticles[FOOTSTEP_PARTICLE_MAX]" in tiles,
            "footstep effects should use a dedicated particle pool")
    require("FOOTSTEP_STYLE_WATER" in tiles and "FOOTSTEP_STYLE_DUST" in tiles and "FOOTSTEP_STYLE_GRASS" in tiles,
            "renderer should classify water ripples, dust, and grass movement")
    require("footstepStyleForLoc" in tiles,
            "renderer should classify footstep terrain from map state")
    require("renderGpuFootstepEffects(target, outputWidth, outputHeight, nowMs);" in tiles,
            "footstep effects should render in the clipped map effects pass")
    require("renderGpuDungeonForegroundPass(target, outputWidth, outputHeight);" in tiles,
            "foreground dungeon sprites should be redrawn after floor effects")

    update_body = tiles[tiles.index("static void updateScreenWithSdlGpu"):tiles.index("GPU_Flip(target);", tiles.index("static void updateScreenWithSdlGpu"))]
    footstep_call = update_body.index("renderGpuFootstepEffects(target, outputWidth, outputHeight, nowMs);")
    foreground_call = update_body.index("renderGpuDungeonForegroundPass(target, outputWidth, outputHeight);")
    combat_call = update_body.index("renderGpuCombatHitParticles(target, outputWidth, outputHeight, nowMs);")
    require(footstep_call < foreground_call < combat_call,
            "footstep effects should draw behind player/creature/item sprites but below combat overlays")

    footstep_alpha = tiles[tiles.index("static double footstepAlpha"):tiles.index("static void renderGpuFootstepEffects")]
    require("fadeIn" not in footstep_alpha,
            "footstep particles should be visible on the first rendered frame")

    footstep_renderer = tiles[tiles.index("static void renderGpuFootstepEffects"):tiles.index("static void renderGpuHitPopupText")]
    require("nowMs < particle->birthMs" in footstep_renderer,
            "future footstep particles should not underflow and expire before they render")

    footstep_spawn = tiles[tiles.index("void spawnTileFootstepEffect"):tiles.index("static AmbientParticleSpec ambientSpecForDepth")]
    require(".birthMs = nowMs," in footstep_spawn,
            "footstep particles should spawn immediately instead of waiting for a later tick")
    require("nowMs + (Uint32)(spawned *" not in footstep_spawn,
            "footstep particles should not use staggered future birth times")

    print("SDL_gpu footstep effects path present")


if __name__ == "__main__":
    main()
