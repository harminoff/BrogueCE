from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]


def read(path):
    return (ROOT / path).read_text(encoding="utf-8")


def require(condition, message):
    if not condition:
        raise AssertionError(message)


def main():
    io = read("src/brogue/IO.c")
    tiles = read("src/platform/tiles.c")

    require("preserveBlankMapOverlayContext" not in io,
            "blank dialog cells must not preserve map context or popup backgrounds disappear")
    require("case G_FLOOR_ALT_TILE_INDEX:" not in tiles[tiles.index("static boolean tileIndexFillsCell"):tiles.index("static boolean tileIndexIsSurfaceDecal")],
            "blood-style floor-alt surfaces should not be treated as full-cell terrain")
    require("tileIndexIsSurfaceDecal" in tiles and "renderGpuSurfaceDecal" in tiles,
            "blood-style floor-alt surfaces should render as decals over the floor")
    require("DeathStain" in tiles and "deathStains[DEATH_STAIN_MAX]" in tiles,
            "death effects should leave a short-lived themed remains layer")
    require("spawnDeathStain" in tiles and "spawnDeathStain(mapX, mapY, depth" in tiles,
            "death particle spawns should also create remains")
    require("renderGpuDeathStains(target, outputWidth, outputHeight, nowMs);" in tiles,
            "death remains should render in the clipped map effects pass")

    stain_call = tiles.index("renderGpuDeathStains(target, outputWidth, outputHeight, nowMs);")
    clip_end = tiles.index("GPU_UnsetClip(target);", stain_call)
    require(stain_call < clip_end, "death remains should stay inside the dungeon map clip")

    print("SDL_gpu death remains and surface decal path present")


if __name__ == "__main__":
    main()
