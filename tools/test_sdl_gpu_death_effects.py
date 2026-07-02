from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    combat = read("src/brogue/Combat.c")
    platform = read("src/platform/platform.h")
    platformdependent = read("src/platform/platformdependent.c")
    sdl = read("src/platform/sdl2-platform.c")
    tiles = read("src/platform/tiles.c")

    require("deathVisualForCreature" in combat, "combat should pick themed death effect colors")
    require("displayDeathVisualEffect(decedent->loc.x, decedent->loc.y, rogue.depthLevel" in combat,
            "killCreature should emit a visual-only death effect at the creature map position")
    require("void (*deathVisualEffect)" in platform,
            "platform console should expose an optional death visual callback")
    require("currentConsole.deathVisualEffect" in platformdependent,
            "platform wrapper should call the optional death visual callback")
    require("spawnTileDeathEffect(mapX, mapY, depth" in sdl,
            "SDL platform should forward death visuals to the tile renderer")
    require("DeathParticle deathParticles[DEATH_PARTICLE_MAX]" in tiles,
            "tile renderer should own transient death particles")
    require("gpuMapPointToScreen" in tiles and "gpuMapZoomContext.mapLeft" in tiles,
            "death particles should render from dungeon map coordinates through the zoom context")
    require("renderGpuDeathParticles(target, outputWidth, outputHeight, nowMs);" in tiles,
            "death particles should render inside the map effects pass")

    render_call = tiles.index("renderGpuDeathParticles(target, outputWidth, outputHeight, nowMs);")
    clip_end = tiles.index("GPU_UnsetClip(target);", render_call)
    require(render_call < clip_end, "death particles should stay inside the dungeon map clip")

    print("SDL_gpu death effect path present")


if __name__ == "__main__":
    main()
