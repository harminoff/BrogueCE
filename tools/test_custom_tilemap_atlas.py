#!/usr/bin/env python3
"""Tests for building a Brogue atlas from an embedded custom tilemap profile."""

from __future__ import annotations

import base64
import io
import json
import tempfile
import unittest
from pathlib import Path

from PIL import Image

import build_custom_tilemap_atlas


ATLAS_TILE_WIDTH = 128
ATLAS_TILE_HEIGHT = 232
ATLAS_COLS = 16


def data_url_for_png(image: Image.Image) -> str:
    buffer = io.BytesIO()
    image.save(buffer, format="PNG")
    encoded = base64.b64encode(buffer.getvalue()).decode("ascii")
    return f"data:image/png;base64,{encoded}"


def atlas_cell(atlas: Image.Image, atlas_index: int) -> Image.Image:
    x = (atlas_index % ATLAS_COLS) * ATLAS_TILE_WIDTH
    y = (atlas_index // ATLAS_COLS) * ATLAS_TILE_HEIGHT
    return atlas.crop((x, y, x + ATLAS_TILE_WIDTH, y + ATLAS_TILE_HEIGHT))


class CustomTilemapAtlasTests(unittest.TestCase):
    def test_builds_brogue_atlas_from_embedded_tilemap_profile(self) -> None:
        tilemap = Image.new("RGBA", (128, 32), (0, 0, 0, 0))
        tilemap.paste((255, 0, 0, 255), (0, 0, 32, 32))
        tilemap.paste((0, 255, 0, 255), (32, 0, 64, 32))
        tilemap.paste((0, 0, 255, 255), (64, 0, 96, 32))
        tilemap.paste((255, 255, 0, 255), (96, 0, 128, 32))

        profile = {
            "_meta": {"source": "test"},
            "source": {
                "type": "embedded_png",
                "tileWidth": 32,
                "tileHeight": 32,
                "columns": 4,
                "dataUrl": data_url_for_png(tilemap),
            },
            "tiles": {
                "G_POTION": {"index": 0, "name": "red_test"},
                "G_GRASS": {"index": 1, "name": "green_test"},
                "G_FLOOR": {"index": 2, "name": "blue_floor"},
                "G_WALL": {"index": 3, "name": "yellow_wall"},
            },
        }

        with tempfile.TemporaryDirectory() as temp:
            temp_path = Path(temp)
            profile_path = temp_path / "profile.json"
            output_path = temp_path / "tiles.png"
            index_path = temp_path / "index.json"
            profile_path.write_text(json.dumps(profile), encoding="utf-8")

            build_custom_tilemap_atlas.build_custom_atlas(
                profile_path=profile_path,
                output_path=output_path,
                index_output_path=index_path,
                cache="remove",
            )

            atlas = Image.open(output_path).convert("RGBA")
            potion = atlas_cell(atlas, 256)
            grass = atlas_cell(atlas, 257)
            floor_variant = atlas_cell(atlas, 384)
            wall_variant = atlas_cell(atlas, 387)

            self.assertEqual(potion.getpixel((64, 116)), (255, 0, 0, 255))
            self.assertEqual(grass.getpixel((64, 116)), (0, 255, 0, 255))
            self.assertEqual(floor_variant.getpixel((64, 116)), (0, 0, 255, 255))
            self.assertEqual(wall_variant.getpixel((64, 116)), (255, 255, 0, 255))

            index = json.loads(index_path.read_text(encoding="utf-8"))
            assigned = {
                entry["brogue_glyph"]: entry
                for entry in index["entries"]
                if entry.get("source_type") == "custom_tilemap" and entry.get("role") == "game"
            }
            self.assertEqual(assigned["G_POTION"]["source_tile_index"], 0)
            self.assertEqual(assigned["G_GRASS"]["source_tile_index"], 1)

    def test_builds_brogue_atlas_from_embedded_tilemap_collection(self) -> None:
        actors = Image.new("RGBA", (64, 32), (0, 0, 0, 0))
        actors.paste((200, 20, 20, 255), (0, 0, 32, 32))
        actors.paste((20, 200, 20, 255), (32, 0, 64, 32))

        items = Image.new("RGBA", (64, 32), (0, 0, 0, 0))
        items.paste((20, 20, 200, 255), (0, 0, 32, 32))
        items.paste((240, 220, 40, 255), (32, 0, 64, 32))

        profile = {
            "_meta": {"source": "test"},
            "source": {
                "type": "embedded_png_collection",
                "sources": [
                    {
                        "id": "actors",
                        "fileName": "actors.png",
                        "tileWidth": 32,
                        "tileHeight": 32,
                        "columns": 2,
                        "dataUrl": data_url_for_png(actors),
                    },
                    {
                        "id": "items",
                        "fileName": "items.png",
                        "tileWidth": 32,
                        "tileHeight": 32,
                        "columns": 2,
                        "dataUrl": data_url_for_png(items),
                    },
                ],
            },
            "tiles": {
                "G_POTION": {"sourceId": "items", "index": 1, "name": "gold_item"},
                "G_GRASS": {"sourceId": "actors", "index": 1, "name": "green_actor"},
                "G_FLOOR": {"sourceId": "items", "index": 0, "name": "blue_floor"},
                "G_WALL": {"sourceId": "actors", "index": 0, "name": "red_wall"},
            },
        }

        with tempfile.TemporaryDirectory() as temp:
            temp_path = Path(temp)
            profile_path = temp_path / "profile.json"
            output_path = temp_path / "tiles.png"
            index_path = temp_path / "index.json"
            profile_path.write_text(json.dumps(profile), encoding="utf-8")

            build_custom_tilemap_atlas.build_custom_atlas(
                profile_path=profile_path,
                output_path=output_path,
                index_output_path=index_path,
                cache="remove",
            )

            atlas = Image.open(output_path).convert("RGBA")
            potion = atlas_cell(atlas, 256)
            grass = atlas_cell(atlas, 257)
            floor_variant = atlas_cell(atlas, 384)
            wall_variant = atlas_cell(atlas, 387)

            self.assertEqual(potion.getpixel((64, 116)), (240, 220, 40, 255))
            self.assertEqual(grass.getpixel((64, 116)), (20, 200, 20, 255))
            self.assertEqual(floor_variant.getpixel((64, 116)), (20, 20, 200, 255))
            self.assertEqual(wall_variant.getpixel((64, 116)), (200, 20, 20, 255))

            index = json.loads(index_path.read_text(encoding="utf-8"))
            assigned = {
                entry["brogue_glyph"]: entry
                for entry in index["entries"]
                if entry.get("source_type") == "custom_tilemap" and entry.get("role") == "game"
            }
            self.assertEqual(assigned["G_POTION"]["source_id"], "items")
            self.assertEqual(assigned["G_GRASS"]["source_id"], "actors")


if __name__ == "__main__":
    unittest.main()
