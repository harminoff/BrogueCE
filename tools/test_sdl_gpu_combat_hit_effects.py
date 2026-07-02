from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    rogue_h = read("src/brogue/Rogue.h")
    combat = read("src/brogue/Combat.c")
    platform_h = read("src/platform/platform.h")
    platformdependent = read("src/platform/platformdependent.c")
    sdl = read("src/platform/sdl2-platform.c")
    tiles_h = read("src/platform/tiles.h")
    tiles = read("src/platform/tiles.c")

    require("void displayCombatHitVisualEffect" in rogue_h,
            "combat hit visual hook should be declared for game code")
    require("combatHitVisualEffect" in platform_h,
            "platform console should expose a combat hit visual callback")
    require("displayCombatHitVisualEffect" in platformdependent,
            "platform wrapper should forward combat hit visual events")
    require("spawnTileCombatHitEffect" in tiles_h and "spawnTileCombatHitEffect" in sdl,
            "SDL tile platform should receive combat hit visual events")
    require("displayCombatHitVisualEffect(defender->loc.x, defender->loc.y" in combat,
            "non-lethal visible hits should emit combat hit visuals")
    require("canSeeMonster(defender)" in combat[combat.index("if (flashColor && damage > 0)"):],
            "combat hit visuals should only spawn for visible defenders")
    require("HitParticle" in tiles and "hitParticles[HIT_PARTICLE_MAX]" in tiles,
            "hit sparks should use a dedicated short-lived particle pool")
    require("HitPopup" in tiles and "hitPopups[HIT_POPUP_MAX]" in tiles,
            "damage pops should use a dedicated short-lived popup pool")
    require("renderGpuCombatHitParticles(target, outputWidth, outputHeight, nowMs);" in tiles,
            "combat hit particles should render in the clipped map effects pass")
    require("renderGpuHitPopups(target, outputWidth, outputHeight, nowMs);" in tiles,
            "damage popups should render in the clipped map effects pass")

    print("SDL_gpu combat hit effects path present")


if __name__ == "__main__":
    main()
