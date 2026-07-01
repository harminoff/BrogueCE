#!/usr/bin/env python3
"""Build a complete BrogueCE atlas without reusing BrogueCE tile art."""

from __future__ import annotations

import argparse
import json
import os
import re
from pathlib import Path
from typing import Any

from PIL import Image, ImageDraw, ImageFont


ATLAS_COLS = 16
ATLAS_ROWS = 26
ATLAS_TILE_WIDTH = 128
ATLAS_TILE_HEIGHT = 232
GRAPHICS_INDEX_OFFSET = 126
CACHE_SIZE_BYTES = ATLAS_ROWS * ATLAS_COLS * 2 * 64 * 3
RLTILES_ASCII_BG = (71, 108, 108)
TERRAIN_VARIANT_START = 24 * ATLAS_COLS
CHASM_SOURCE_TILE_NAME = "floor_of_a_room"

TERRAIN_VARIANTS = {
    "floor": [
        "floor_of_a_room",
        "corridor",
        "lit_corridor",
    ],
    "wall": [
        "dngn_rock_wall_08",
        "dngn_rock_wall_07",
        "dngn_stone_wall",
    ],
}

FONT_ONLY_GLYPHS = {"G_UP_ARROW", "G_DOWN_ARROW", "G_LEFT_TRIANGLE"}
FILL_GLYPHS = {
    "G_WALL",
    "G_OPEN_DOOR",
    "G_CLOSED_DOOR",
    "G_RUBBLE",
    "G_BOG",
    "G_CHAIN_TOP_LEFT",
    "G_CHAIN_BOTTOM_RIGHT",
    "G_CHAIN_TOP_RIGHT",
    "G_CHAIN_BOTTOM_LEFT",
    "G_CHAIN_TOP",
    "G_CHAIN_BOTTOM",
    "G_CHAIN_LEFT",
    "G_CHAIN_RIGHT",
    "G_UP_STAIRS",
    "G_VENT",
    "G_DOWN_STAIRS",
    "G_ALTAR",
    "G_LIQUID",
    "G_FLOOR",
    "G_CHASM",
    "G_TRAP",
    "G_FIRE",
    "G_FOLIAGE",
    "G_DOORWAY",
    "G_WALL_TOP",
    "G_FLOOR_ALT",
    "G_GRANITE",
    "G_CARPET",
    "G_CLOSED_IRON_DOOR",
    "G_OPEN_IRON_DOOR",
    "G_PORTCULLIS",
    "G_BARRICADE",
    "G_CLOSED_CAGE",
    "G_OPEN_CAGE",
    "G_CLOSED_COFFIN",
    "G_OPEN_COFFIN",
    "G_BRIDGE",
    "G_ASHES",
    "G_VINE",
    "G_NET",
    "G_PIPES",
}


def repo_root() -> Path:
    override = os.environ.get("CURSEDBROGUE_ROOT")
    if override:
        return Path(override).resolve()
    return Path(__file__).resolve().parents[1]


def read_json(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise SystemExit(f"{path} must contain a JSON object")
    return data


def parse_display_glyphs(header: Path) -> dict[str, int]:
    text = header.read_text(encoding="utf-8")
    match = re.search(r"enum\s+displayGlyph\s*\{(?P<body>.*?)\n\};", text, re.S)
    if not match:
        raise SystemExit(f"Could not find enum displayGlyph in {header}")

    glyphs: dict[str, int] = {}
    next_value = 0
    for raw_line in match.group("body").splitlines():
        line = raw_line.split("//", 1)[0].strip().rstrip(",")
        if not line:
            continue
        item = re.match(r"(?P<name>G_[A-Z0-9_]+)(?:\s*=\s*(?P<value>\d+))?$", line)
        if not item:
            continue
        if item.group("value") is not None:
            next_value = int(item.group("value"))
        glyphs[item.group("name")] = next_value
        next_value += 1
    return glyphs


def load_tile_mapping(mapping_path: Path) -> dict[str, str]:
    data = read_json(mapping_path)
    tiles = data.get("tiles")
    if not isinstance(tiles, dict):
        raise SystemExit(f"{mapping_path} must contain a top-level 'tiles' object")
    return {str(key): str(value) for key, value in tiles.items()}


def make_tintable(tile: Image.Image) -> Image.Image:
    tile = tile.convert("RGBA")
    pixels = []
    for red, green, blue, alpha in tile.getdata():
        if alpha == 0:
            pixels.append((0, 0, 0, 0))
            continue
        luminance = int(0.2126 * red + 0.7152 * green + 0.0722 * blue)
        pixels.append((255, 255, 255, alpha * luminance // 255))
    tile.putdata(pixels)
    return tile


def make_rltiles_ascii_tile(path: Path) -> Image.Image:
    tile = Image.open(path).convert("RGBA")
    pixels = []
    for red, green, blue, alpha in tile.getdata():
        if alpha == 0 or (red, green, blue) == RLTILES_ASCII_BG:
            pixels.append((0, 0, 0, 0))
        else:
            pixels.append((255, 255, 255, alpha))
    tile.putdata(pixels)
    return tile


def load_font(font_path: Path, size: int) -> ImageFont.FreeTypeFont:
    try:
        return ImageFont.truetype(str(font_path), size=size)
    except OSError as exc:
        raise SystemExit(f"Could not load font {font_path}: {exc}") from exc


def generated_text_tile(text: str, font_path: Path) -> Image.Image:
    tile = Image.new("RGBA", (ATLAS_TILE_WIDTH, ATLAS_TILE_HEIGHT), (0, 0, 0, 0))
    if not text:
        return tile

    max_width = ATLAS_TILE_WIDTH - 12
    target_x_top = ATLAS_TILE_HEIGHT - 46 - 100
    bottom_margin = 8
    size = 300
    font = load_font(font_path, size)
    draw = ImageDraw.Draw(tile)
    while size > 8:
        font = load_font(font_path, size)
        bbox = draw.textbbox((0, 0), text, font=font)
        reference_bbox = draw.textbbox((0, 0), "x", font=font)
        width = bbox[2] - bbox[0]
        y = target_x_top - reference_bbox[1]
        top = y + bbox[1]
        bottom = y + bbox[3]
        if width <= max_width and top >= 0 and bottom <= ATLAS_TILE_HEIGHT - bottom_margin:
            break
        size -= 4

    x = (ATLAS_TILE_WIDTH - width) // 2 - bbox[0]
    draw.text((x, y), text, fill=(255, 255, 255, 255), font=font)
    return tile


def paste_tile(atlas: Image.Image, source_tile: Image.Image, target_index: int, fill_cell: bool) -> None:
    target = Image.new("RGBA", (ATLAS_TILE_WIDTH, ATLAS_TILE_HEIGHT), (0, 0, 0, 0))
    if source_tile.size == (ATLAS_TILE_WIDTH, ATLAS_TILE_HEIGHT):
        source_tile = source_tile.copy()
    else:
        # RLTiles source art is square pixel art; keep it square in Brogue's
        # tall atlas cells so the renderer can draw it without distortion.
        source_tile = source_tile.resize((ATLAS_TILE_WIDTH, ATLAS_TILE_WIDTH), Image.Resampling.NEAREST)
    left = (ATLAS_TILE_WIDTH - source_tile.width) // 2
    top = (ATLAS_TILE_HEIGHT - source_tile.height) // 2
    target.alpha_composite(source_tile, (left, top))

    atlas_x = (target_index % ATLAS_COLS) * ATLAS_TILE_WIDTH
    atlas_y = (target_index // ATLAS_COLS) * ATLAS_TILE_HEIGHT
    atlas.paste((0, 0, 0, 0), (atlas_x, atlas_y, atlas_x + ATLAS_TILE_WIDTH, atlas_y + ATLAS_TILE_HEIGHT))
    atlas.alpha_composite(target, (atlas_x, atlas_y))


def remove_player_shadow(tile: Image.Image) -> Image.Image:
    tile = tile.convert("RGBA")
    pixels = tile.load()
    width, height = tile.size
    center = (width - 1) / 2
    shadow_top = round(height * 0.68)
    shadow_bottom = round(height * 0.94)

    for y in range(shadow_top, shadow_bottom):
        for x in range(width):
            red, green, blue, alpha = pixels[x, y]
            if alpha == 0:
                continue

            brightness = max(red, green, blue)
            saturation = max(red, green, blue) - min(red, green, blue)
            right_cast_shadow = x > center + width * 0.23
            if brightness <= 90 and saturation <= 12 and right_cast_shadow:
                pixels[x, y] = (red, green, blue, 0)

    return tile


def make_chasm_depth_tile(source_tile: Image.Image) -> Image.Image:
    source = source_tile.convert("RGBA")
    tile = Image.new("RGBA", (ATLAS_TILE_WIDTH, ATLAS_TILE_HEIGHT), (0, 0, 0, 255))
    pixels = tile.load()
    width, height = tile.size
    scaled_source = source.resize((width, height), Image.Resampling.BILINEAR)
    source_pixels = scaled_source.load()

    for y in range(height):
        for x in range(width):
            red, green, blue, alpha = source_pixels[x, y]
            if alpha == 0:
                red = green = blue = 36
            luminance = int(0.2126 * red + 0.7152 * green + 0.0722 * blue)
            noise = ((x * 37 + y * 53 + x * y * 11) & 31) - 15

            value = 9 + luminance * 0.18 + noise * 0.10
            value = max(8, min(54, round(value)))
            pixels[x, y] = (
                max(0, min(42, value - 8)),
                max(2, min(48, value - 5)),
                max(9, min(62, value + 8)),
                255,
            )

    return tile


def font_symbol_for_index(index: int, font_config: dict[str, Any]) -> str:
    special = font_config.get("special_symbols", {})
    key = f"0x{index:02x}"
    if key in special:
        return str(special[key])
    if 32 <= index <= 126 or 160 <= index <= 255:
        return chr(index)
    return ""


def build_font_tile(index: int, font_config: dict[str, Any], font_path: Path) -> tuple[Image.Image, dict[str, Any]]:
    rltiles_ascii = font_config.get("rltiles_ascii", {})
    start = int(rltiles_ascii.get("start", -1))
    end = int(rltiles_ascii.get("end", -1))
    template = str(rltiles_ascii.get("path_template", ""))
    if start <= index <= end and template:
        source_path = repo_root() / template.format(code=index)
        if source_path.exists():
            return make_rltiles_ascii_tile(source_path), {
                "source_type": "rltiles_asc32",
                "source": source_path.as_posix(),
            }

    text = font_symbol_for_index(index, font_config)
    if text:
        return generated_text_tile(text, font_path), {
            "source_type": "generated_text",
            "text": text,
            "font": font_path.as_posix(),
        }

    return Image.new("RGBA", (ATLAS_TILE_WIDTH, ATLAS_TILE_HEIGHT), (0, 0, 0, 0)), {
        "source_type": "generated_blank",
    }


def build_font_atlas(atlas: Image.Image, font_config: dict[str, Any], font_path: Path) -> list[dict[str, Any]]:
    entries = []
    for index in range(256):
        tile, source = build_font_tile(index, font_config, font_path)
        paste_tile(atlas, tile, index, fill_cell=False)
        entries.append({
            "atlas_index": index,
            "role": "font",
            **source,
        })
    return entries


def build_graphic_atlas(
    atlas: Image.Image,
    args: argparse.Namespace,
    glyphs: dict[str, int],
    mapping: dict[str, str],
    rltiles_meta: dict[str, Any],
) -> list[dict[str, Any]]:
    rltiles_names = list(rltiles_meta["tiles"])
    rltiles_lookup = {name: index for index, name in enumerate(rltiles_names)}
    rltiles_size = int(rltiles_meta["tileSize"])
    rltiles_width = int(rltiles_meta["width"])
    rltiles = Image.open(args.rltiles_png).convert("RGBA")

    expected = {
        name
        for name, value in glyphs.items()
        if value >= glyphs["G_POTION"] and name not in FONT_ONLY_GLYPHS
    }
    missing = sorted(expected.difference(mapping))
    extra = sorted(set(mapping).difference(expected))
    unknown_tiles = sorted({tile for tile in mapping.values() if tile not in rltiles_lookup})
    if missing or extra or unknown_tiles:
        if missing:
            print("Missing Brogue glyph mappings:")
            print("\n".join(f"  {name}" for name in missing))
        if extra:
            print("Unexpected Brogue glyph mappings:")
            print("\n".join(f"  {name}" for name in extra))
        if unknown_tiles:
            print("Unknown rltiles names:")
            print("\n".join(f"  {name}" for name in unknown_tiles))
        raise SystemExit(1)

    entries = []
    for glyph_name in sorted(expected, key=lambda name: glyphs[name]):
        glyph_value = glyphs[glyph_name]
        target_index = glyph_value + GRAPHICS_INDEX_OFFSET
        if target_index < 0 or target_index >= ATLAS_COLS * ATLAS_ROWS:
            raise SystemExit(f"{glyph_name} maps to atlas index {target_index}, outside atlas")

        rltiles_name = mapping[glyph_name]
        source_index = rltiles_lookup[rltiles_name]
        generated_source_type = None
        if glyph_name == "G_CHASM":
            source_index = rltiles_lookup[CHASM_SOURCE_TILE_NAME]
            rltiles_name = str(rltiles_names[source_index])
            generated_source_type = "generated_chasm_depth"
        source_x = (source_index % rltiles_width) * rltiles_size
        source_y = (source_index // rltiles_width) * rltiles_size
        source_tile = rltiles.crop((source_x, source_y, source_x + rltiles_size, source_y + rltiles_size))
        if args.tintable:
            source_tile = make_tintable(source_tile)
        if glyph_name == "G_CHASM":
            source_tile = make_chasm_depth_tile(source_tile)
        if glyph_name == "G_PLAYER":
            source_tile = remove_player_shadow(source_tile)
        paste_tile(atlas, source_tile, target_index, fill_cell=glyph_name in FILL_GLYPHS)
        entries.append({
            "atlas_index": target_index,
            "role": "game",
            "brogue_glyph": glyph_name,
            "brogue_glyph_value": glyph_value,
            "source_type": generated_source_type or "rltiles_2d",
            "source": args.rltiles_png.as_posix(),
            "rltiles_name": rltiles_name,
            "rltiles_index": source_index,
            "fill_cell": glyph_name in FILL_GLYPHS,
        })
    return entries


def build_terrain_variant_atlas(
    atlas: Image.Image,
    args: argparse.Namespace,
    rltiles_meta: dict[str, Any],
) -> list[dict[str, Any]]:
    rltiles_names = list(rltiles_meta["tiles"])
    rltiles_lookup = {name: index for index, name in enumerate(rltiles_names)}
    rltiles_size = int(rltiles_meta["tileSize"])
    rltiles_width = int(rltiles_meta["width"])
    rltiles = Image.open(args.rltiles_png).convert("RGBA")

    unknown_tiles = sorted(
        {
            tile
            for names in TERRAIN_VARIANTS.values()
            for tile in names
            if tile not in rltiles_lookup
        }
    )
    if unknown_tiles:
        print("Unknown rltiles terrain variant names:")
        print("\n".join(f"  {name}" for name in unknown_tiles))
        raise SystemExit(1)

    entries = []
    target_index = TERRAIN_VARIANT_START
    for group, names in TERRAIN_VARIANTS.items():
        for variant_index, rltiles_name in enumerate(names):
            source_index = rltiles_lookup[rltiles_name]
            source_x = (source_index % rltiles_width) * rltiles_size
            source_y = (source_index // rltiles_width) * rltiles_size
            source_tile = rltiles.crop((source_x, source_y, source_x + rltiles_size, source_y + rltiles_size))
            if args.tintable:
                source_tile = make_tintable(source_tile)
            paste_tile(atlas, source_tile, target_index, fill_cell=True)
            entries.append({
                "atlas_index": target_index,
                "role": "terrain_variant",
                "variant_group": group,
                "variant_index": variant_index,
                "source_type": "rltiles_2d",
                "source": args.rltiles_png.as_posix(),
                "rltiles_name": rltiles_name,
                "rltiles_index": source_index,
                "fill_cell": True,
            })
            target_index += 1
    return entries


def build_atlas(args: argparse.Namespace) -> None:
    root = repo_root()
    output_path = Path(args.output)
    rltiles_json_path = Path(args.rltiles_json)
    mapping_path = Path(args.mapping)
    font_map_path = Path(args.font_mapping)
    index_path = Path(args.index_output)

    rltiles_meta = read_json(rltiles_json_path)
    mapping = load_tile_mapping(mapping_path)
    font_config = read_json(font_map_path)
    glyphs = parse_display_glyphs(root / "src" / "brogue" / "Rogue.h")

    expected_size = (ATLAS_COLS * ATLAS_TILE_WIDTH, ATLAS_ROWS * ATLAS_TILE_HEIGHT)
    atlas = Image.new("RGBA", expected_size, (0, 0, 0, 0))
    entries = build_font_atlas(atlas, font_config, Path(args.font))
    entries.extend(build_graphic_atlas(atlas, args, glyphs, mapping, rltiles_meta))
    entries.extend(build_terrain_variant_atlas(atlas, args, rltiles_meta))

    indexed = {entry["atlas_index"] for entry in entries}
    missing_indices = [index for index in range(ATLAS_ROWS * ATLAS_COLS) if index not in indexed]
    entries.extend({
        "atlas_index": index,
        "role": "unused",
        "source_type": "generated_blank",
    } for index in missing_indices)

    output_path.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(output_path)

    cache_path = output_path.with_name("tiles.bin")
    if args.cache == "remove":
        if cache_path.exists():
            cache_path.unlink()
    elif args.cache == "zero":
        cache_path.write_bytes(bytes(CACHE_SIZE_BYTES))

    index_path.write_text(json.dumps({
        "atlas": {
            "width": expected_size[0],
            "height": expected_size[1],
            "tile_width": ATLAS_TILE_WIDTH,
            "tile_height": ATLAS_TILE_HEIGHT,
            "columns": ATLAS_COLS,
            "rows": ATLAS_ROWS,
        },
        "policy": {
            "brogue_original_cells_allowed": False,
            "game_tiles": "full_color_rltiles",
            "font_tiles": "monogram_generated",
            "terrain_variants": TERRAIN_VARIANTS,
            "terrain_variant_start": TERRAIN_VARIANT_START,
            "cache": args.cache,
        },
        "entries": sorted(entries, key=lambda entry: entry["atlas_index"]),
    }, indent=2) + "\n", encoding="utf-8")

    print(f"Wrote {output_path} ({atlas.width}x{atlas.height})")
    print(f"Wrote {index_path} ({len(entries)} atlas entries)")


def parse_args() -> argparse.Namespace:
    root = repo_root()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--output", default=root / "bin" / "assets" / "tiles.png", type=Path)
    parser.add_argument("--rltiles-png", default=root / "third_party" / "rltiles" / "rltiles-2d.png", type=Path)
    parser.add_argument("--rltiles-json", default=root / "third_party" / "rltiles" / "rltiles-2d.json", type=Path)
    parser.add_argument("--mapping", default=root / "tools" / "rltiles_brogue_map.json", type=Path)
    parser.add_argument("--font-mapping", default=root / "tools" / "rltiles_font_map.json", type=Path)
    parser.add_argument("--font", default=root / "third_party" / "monogram" / "monogram-extended.ttf", type=Path)
    parser.add_argument("--index-output", default=root / "tools" / "rltiles_atlas_index.json", type=Path)
    parser.add_argument("--tintable", action="store_true", help="convert game tiles to white tintable silhouettes")
    parser.add_argument("--cache", choices=("zero", "remove", "keep"), default="zero", help="how to handle BrogueCE's tile optimization cache")
    return parser.parse_args()


if __name__ == "__main__":
    build_atlas(parse_args())
