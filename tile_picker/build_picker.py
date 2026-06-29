#!/usr/bin/env python3
"""Generate the static BrogueCE/RLTiles replacement picker."""

from __future__ import annotations

import json
import re
import shutil
import subprocess
from pathlib import Path
from typing import Any


ATLAS_COLS = 16
BROGUE_TILE_WIDTH = 128
BROGUE_TILE_HEIGHT = 232
GRAPHICS_INDEX_OFFSET = 126
FONT_ONLY_GLYPHS = {"G_UP_ARROW", "G_DOWN_ARROW", "G_LEFT_TRIANGLE"}


def repo_root() -> Path:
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


def pristine_brogue_atlas(root: Path) -> bytes:
    result = subprocess.run(
        ["git", "show", "HEAD:bin/assets/tiles.png"],
        cwd=root,
        check=True,
        stdout=subprocess.PIPE,
    )
    return result.stdout


def write_json(path: Path, data: Any) -> None:
    path.write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


def main() -> None:
    root = repo_root()
    out_dir = root / "tile_picker"
    assets_dir = out_dir / "assets"
    data_dir = out_dir / "data"
    assets_dir.mkdir(parents=True, exist_ok=True)
    data_dir.mkdir(parents=True, exist_ok=True)

    rltiles_json = read_json(root / "third_party" / "rltiles" / "rltiles-2d.json")
    rltiles_names = list(rltiles_json["tiles"])
    rltiles_lookup = {name: index for index, name in enumerate(rltiles_names)}
    current_mapping = read_json(root / "tools" / "rltiles_brogue_map.json")
    current_tiles = current_mapping.get("tiles", {})
    if not isinstance(current_tiles, dict):
        raise SystemExit("tools/rltiles_brogue_map.json must contain a top-level 'tiles' object")

    glyphs = parse_display_glyphs(root / "src" / "brogue" / "Rogue.h")
    brogue_tiles = []
    for glyph_name, glyph_value in sorted(glyphs.items(), key=lambda item: item[1]):
        if glyph_value < glyphs["G_POTION"] or glyph_name in FONT_ONLY_GLYPHS:
            continue
        atlas_index = glyph_value + GRAPHICS_INDEX_OFFSET
        current_name = str(current_tiles.get(glyph_name, ""))
        brogue_tiles.append({
            "glyphName": glyph_name,
            "glyphValue": glyph_value,
            "atlasIndex": atlas_index,
            "atlasColumn": atlas_index % ATLAS_COLS,
            "atlasRow": atlas_index // ATLAS_COLS,
            "currentRltilesName": current_name,
            "currentRltilesIndex": rltiles_lookup.get(current_name),
        })

    rltiles_catalog = [
        {
            "index": index,
            "name": name,
            "column": index % int(rltiles_json["width"]),
            "row": index // int(rltiles_json["width"]),
        }
        for index, name in enumerate(rltiles_names)
    ]

    brogue_atlas_path = assets_dir / "brogue_original_tiles.png"
    brogue_atlas_path.write_bytes(pristine_brogue_atlas(root))
    shutil.copyfile(root / "third_party" / "rltiles" / "rltiles-2d.png", assets_dir / "rltiles-2d.png")

    brogue_data = {
        "atlas": {
            "path": "../assets/brogue_original_tiles.png",
            "columns": ATLAS_COLS,
            "tileWidth": BROGUE_TILE_WIDTH,
            "tileHeight": BROGUE_TILE_HEIGHT,
        },
        "tiles": brogue_tiles,
    }
    rltiles_data = {
        "atlas": {
            "path": "../assets/rltiles-2d.png",
            "columns": int(rltiles_json["width"]),
            "tileSize": int(rltiles_json["tileSize"]),
        },
        "tiles": rltiles_catalog,
    }
    picker_data = {
        "version": 1,
        "generatedFrom": {
            "brogueAtlas": "git show HEAD:bin/assets/tiles.png",
            "rltilesManifest": "third_party/rltiles/rltiles-2d.json",
            "currentMapping": "tools/rltiles_brogue_map.json",
        },
        "brogue": brogue_data,
        "rltiles": rltiles_data,
        "currentMapping": current_mapping,
    }

    write_json(data_dir / "brogue_tiles.json", brogue_data)
    write_json(data_dir / "rltiles_catalog.json", rltiles_data)
    write_json(data_dir / "current_mapping.json", current_mapping)
    write_json(data_dir / "picker_data.json", picker_data)
    (data_dir / "picker_data.js").write_text(
        "window.BROGUE_PICKER_DATA = "
        + json.dumps(picker_data, separators=(",", ":"))
        + ";\n",
        encoding="utf-8",
    )

    print(f"Wrote {out_dir / 'index.html'}")
    print(f"Wrote {len(brogue_tiles)} Brogue graphical glyphs")
    print(f"Wrote {len(rltiles_catalog)} rltiles catalog entries")


if __name__ == "__main__":
    main()
