#!/usr/bin/env python3
"""Build a BrogueCE atlas from a tile picker custom tilemap profile."""

from __future__ import annotations

import argparse
import base64
import io
import json
import re
from pathlib import Path
from typing import Any

from PIL import Image

import build_rltiles_atlas as rlbuild


DEFAULT_TERRAIN_VARIANT_COUNT = 3
TERRAIN_VARIANT_START = rlbuild.TERRAIN_VARIANT_START


def read_json(path: Path) -> dict[str, Any]:
    with path.open("r", encoding="utf-8") as handle:
        data = json.load(handle)
    if not isinstance(data, dict):
        raise SystemExit(f"{path} must contain a JSON object")
    return data


def decode_data_url(data_url: str) -> bytes:
    match = re.fullmatch(r"data:image/(?:png|x-png);base64,(?P<data>[A-Za-z0-9+/=\s]+)", data_url)
    if not match:
        raise SystemExit("Custom tilemap profile source.dataUrl must be an embedded PNG data URL")
    try:
        return base64.b64decode(re.sub(r"\s+", "", match.group("data")), validate=True)
    except ValueError as exc:
        raise SystemExit(f"Could not decode embedded PNG data URL: {exc}") from exc


def load_source_image(source: dict[str, Any], profile_path: Path) -> Image.Image:
    source_type = str(source.get("type") or ("embedded_png" if source.get("dataUrl") else "png_path" if source.get("path") else ""))
    if source_type == "embedded_png":
        return Image.open(io.BytesIO(decode_data_url(str(source.get("dataUrl", ""))))).convert("RGBA")
    if source_type == "png_path":
        raw_path = source.get("path")
        if not raw_path:
            raise SystemExit("png_path profiles must include source.path")
        image_path = Path(str(raw_path))
        if not image_path.is_absolute():
            image_path = profile_path.parent / image_path
        return Image.open(image_path).convert("RGBA")
    raise SystemExit(f"Unsupported custom tilemap source type: {source_type}")


def source_dimensions(source: dict[str, Any], image: Image.Image) -> tuple[int, int, int]:
    tile_width = int(source.get("tileWidth", 0))
    tile_height = int(source.get("tileHeight", 0))
    if tile_width <= 0 or tile_height <= 0:
        raise SystemExit("Custom tilemap profile source must include positive tileWidth and tileHeight")

    columns = int(source.get("columns") or image.width // tile_width)
    if columns <= 0:
        raise SystemExit("Custom tilemap profile source.columns must be positive")
    return tile_width, tile_height, columns


def load_source_collection(source: dict[str, Any], profile_path: Path) -> dict[str, dict[str, Any]]:
    source_type = str(source.get("type", ""))
    raw_sources = source.get("sources") if source_type == "embedded_png_collection" else [source]
    if not isinstance(raw_sources, list) or not raw_sources:
        raise SystemExit("Custom tilemap profile source collection must contain at least one source")

    sources: dict[str, dict[str, Any]] = {}
    for index, raw_source in enumerate(raw_sources):
        if not isinstance(raw_source, dict):
            raise SystemExit("Custom tilemap profile source entries must be objects")
        source_id = str(raw_source.get("id") or f"source_{index}")
        if source_id in sources:
            raise SystemExit(f"Duplicate custom tilemap source id: {source_id}")
        image = load_source_image(raw_source, profile_path)
        tile_width, tile_height, columns = source_dimensions(raw_source, image)
        sources[source_id] = {
            "id": source_id,
            "source": raw_source,
            "image": image,
            "tile_width": tile_width,
            "tile_height": tile_height,
            "columns": columns,
        }
    return sources


def default_source_id(sources: dict[str, dict[str, Any]]) -> str:
    return next(iter(sources))


def crop_tile_from_bundle(bundle: dict[str, Any], assignment: Any) -> tuple[Image.Image, int, str, str]:
    image: Image.Image = bundle["image"]
    tile_width = int(bundle["tile_width"])
    tile_height = int(bundle["tile_height"])
    columns = int(bundle["columns"])
    source_id = str(bundle["id"])

    if isinstance(assignment, str):
        source_index = int(assignment)
        source_name = f"tile_{source_index:04d}"
    elif isinstance(assignment, dict):
        if "index" in assignment:
            source_index = int(assignment["index"])
        elif "x" in assignment and "y" in assignment:
            tile_x = int(assignment["x"])
            tile_y = int(assignment["y"])
            source_index = tile_y * columns + tile_x
        else:
            raise SystemExit("Tile assignments must include index or x/y")
        source_name = str(assignment.get("name") or f"tile_{source_index:04d}")
    else:
        raise SystemExit("Tile assignments must be objects or numeric strings")

    if source_index < 0:
        raise SystemExit(f"Tile index must be non-negative: {source_index}")
    source_x = (source_index % columns) * tile_width
    source_y = (source_index // columns) * tile_height
    if source_x + tile_width > image.width or source_y + tile_height > image.height:
        raise SystemExit(f"Tile index {source_index} is outside source {source_id}")
    return image.crop((source_x, source_y, source_x + tile_width, source_y + tile_height)), source_index, source_name, source_id


def crop_source_tile(sources: dict[str, dict[str, Any]], assignment: Any) -> tuple[Image.Image, int, str, str]:
    source_id = default_source_id(sources)
    if isinstance(assignment, dict) and assignment.get("sourceId"):
        source_id = str(assignment["sourceId"])
    if source_id not in sources:
        raise SystemExit(f"Tile assignment references unknown sourceId: {source_id}")
    return crop_tile_from_bundle(sources[source_id], assignment)


def graphical_glyphs(glyphs: dict[str, int]) -> set[str]:
    return {
        name
        for name, value in glyphs.items()
        if value >= glyphs["G_POTION"] and name not in rlbuild.FONT_ONLY_GLYPHS
    }


def build_custom_graphic_atlas(
    atlas: Image.Image,
    sources: dict[str, dict[str, Any]],
    glyphs: dict[str, int],
    assignments: dict[str, Any],
) -> list[dict[str, Any]]:
    expected = graphical_glyphs(glyphs)
    extra = sorted(set(assignments).difference(expected))
    if extra:
        print("Unexpected Brogue glyph mappings:")
        print("\n".join(f"  {name}" for name in extra))
        raise SystemExit(1)

    entries = []
    for glyph_name in sorted(set(assignments).intersection(expected), key=lambda name: glyphs[name]):
        glyph_value = glyphs[glyph_name]
        target_index = glyph_value + rlbuild.GRAPHICS_INDEX_OFFSET
        source_tile, source_index, source_name, source_id = crop_source_tile(sources, assignments[glyph_name])
        if glyph_name == "G_PLAYER":
            source_tile = rlbuild.remove_player_shadow(source_tile)
        rlbuild.paste_tile(atlas, source_tile, target_index, fill_cell=glyph_name in rlbuild.FILL_GLYPHS)
        entries.append({
            "atlas_index": target_index,
            "role": "game",
            "brogue_glyph": glyph_name,
            "brogue_glyph_value": glyph_value,
            "source_type": "custom_tilemap",
            "source_id": source_id,
            "source_file_name": sources[source_id]["source"].get("fileName", ""),
            "source_tile_name": source_name,
            "source_tile_index": source_index,
            "fill_cell": glyph_name in rlbuild.FILL_GLYPHS,
        })
    return entries


def terrain_assignment(assignments: dict[str, Any], terrain_variants: dict[str, Any], group: str) -> Any:
    variants = terrain_variants.get(group)
    if isinstance(variants, list) and variants:
        return variants[0]
    fallback_glyph = "G_FLOOR" if group == "floor" else "G_WALL"
    if fallback_glyph not in assignments:
        return None
    return assignments[fallback_glyph]


def build_custom_terrain_variants(
    atlas: Image.Image,
    sources: dict[str, dict[str, Any]],
    assignments: dict[str, Any],
    terrain_variants: dict[str, Any],
) -> list[dict[str, Any]]:
    entries = []
    target_index = TERRAIN_VARIANT_START
    for group in ("floor", "wall"):
        assignment = terrain_assignment(assignments, terrain_variants, group)
        for variant_index in range(DEFAULT_TERRAIN_VARIANT_COUNT):
            if assignment is None:
                target_index += 1
                continue
            if isinstance(terrain_variants.get(group), list) and variant_index < len(terrain_variants[group]):
                assignment = terrain_variants[group][variant_index]
            source_tile, source_index, source_name, source_id = crop_source_tile(sources, assignment)
            rlbuild.paste_tile(atlas, source_tile, target_index, fill_cell=True)
            entries.append({
                "atlas_index": target_index,
                "role": "terrain_variant",
                "variant_group": group,
                "variant_index": variant_index,
                "source_type": "custom_tilemap",
                "source_id": source_id,
                "source_file_name": sources[source_id]["source"].get("fileName", ""),
                "source_tile_name": source_name,
                "source_tile_index": source_index,
                "fill_cell": True,
            })
            target_index += 1
    return entries


def build_custom_atlas(
    profile_path: Path,
    output_path: Path,
    index_output_path: Path,
    font_mapping_path: Path | None = None,
    font_path: Path | None = None,
    cache: str = "zero",
) -> None:
    root = rlbuild.repo_root()
    profile = read_json(profile_path)
    source = profile.get("source")
    assignments = profile.get("tiles")
    if not isinstance(source, dict):
        raise SystemExit("Custom tilemap profile must contain a source object")
    if not isinstance(assignments, dict):
        raise SystemExit("Custom tilemap profile must contain a tiles object")

    sources = load_source_collection(source, profile_path)
    glyphs = rlbuild.parse_display_glyphs(root / "src" / "brogue" / "Rogue.h")
    font_config = read_json(font_mapping_path or root / "tools" / "rltiles_font_map.json")
    font = font_path or root / "third_party" / "monogram" / "monogram-extended.ttf"

    expected_size = (
        rlbuild.ATLAS_COLS * rlbuild.ATLAS_TILE_WIDTH,
        rlbuild.ATLAS_ROWS * rlbuild.ATLAS_TILE_HEIGHT,
    )
    atlas = Image.new("RGBA", expected_size, (0, 0, 0, 0))
    entries = rlbuild.build_font_atlas(atlas, font_config, font)
    entries.extend(build_custom_graphic_atlas(atlas, sources, glyphs, assignments))
    entries.extend(build_custom_terrain_variants(atlas, sources, assignments, profile.get("terrainVariants", {})))

    indexed = {entry["atlas_index"] for entry in entries}
    missing_indices = [index for index in range(rlbuild.ATLAS_ROWS * rlbuild.ATLAS_COLS) if index not in indexed]
    entries.extend({
        "atlas_index": index,
        "role": "unused",
        "source_type": "generated_blank",
    } for index in missing_indices)

    output_path.parent.mkdir(parents=True, exist_ok=True)
    atlas.save(output_path)

    cache_path = output_path.with_name("tiles.bin")
    if cache == "remove":
        if cache_path.exists():
            cache_path.unlink()
    elif cache == "zero":
        cache_path.write_bytes(bytes(rlbuild.CACHE_SIZE_BYTES))
    elif cache != "keep":
        raise SystemExit(f"Unknown cache mode: {cache}")

    index_output_path.parent.mkdir(parents=True, exist_ok=True)
    index_output_path.write_text(json.dumps({
        "atlas": {
            "width": expected_size[0],
            "height": expected_size[1],
            "tile_width": rlbuild.ATLAS_TILE_WIDTH,
            "tile_height": rlbuild.ATLAS_TILE_HEIGHT,
            "columns": rlbuild.ATLAS_COLS,
            "rows": rlbuild.ATLAS_ROWS,
        },
        "policy": {
            "source": "custom_tilemap_profile",
            "profile": profile_path.as_posix(),
            "terrain_variant_start": TERRAIN_VARIANT_START,
            "cache": cache,
        },
        "entries": sorted(entries, key=lambda entry: entry["atlas_index"]),
    }, indent=2) + "\n", encoding="utf-8")

    print(f"Wrote {output_path} ({atlas.width}x{atlas.height})")
    print(f"Wrote {index_output_path} ({len(entries)} atlas entries)")


def parse_args() -> argparse.Namespace:
    root = rlbuild.repo_root()
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--profile", required=True, type=Path)
    parser.add_argument("--output", default=root / "bin" / "assets" / "tiles.png", type=Path)
    parser.add_argument("--index-output", default=root / "tools" / "custom_tilemap_atlas_index.json", type=Path)
    parser.add_argument("--font-mapping", default=root / "tools" / "rltiles_font_map.json", type=Path)
    parser.add_argument("--font", default=root / "third_party" / "monogram" / "monogram-extended.ttf", type=Path)
    parser.add_argument("--cache", choices=("zero", "remove", "keep"), default="zero")
    return parser.parse_args()


def main() -> None:
    args = parse_args()
    build_custom_atlas(
        profile_path=args.profile,
        output_path=args.output,
        index_output_path=args.index_output,
        font_mapping_path=args.font_mapping,
        font_path=args.font,
        cache=args.cache,
    )


if __name__ == "__main__":
    main()
