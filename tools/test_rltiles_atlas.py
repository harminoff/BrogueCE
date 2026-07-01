#!/usr/bin/env python3
"""Tests for generated pieces of the RLTiles-based Brogue atlas."""

from __future__ import annotations

import unittest
from pathlib import Path
import sys

sys.path.insert(0, str(Path(__file__).resolve().parent))
import build_rltiles_atlas
from PIL import Image


class RLTilesAtlasTests(unittest.TestCase):
    def test_generated_chasm_tile_uses_dark_floor_without_cell_banding(self) -> None:
        source = Image.new("RGBA", (32, 32), (72, 72, 72, 255))
        source_pixels = source.load()
        for y in range(32):
            for x in range(32):
                shade = 68 + ((x * 5 + y * 3) % 24)
                source_pixels[x, y] = (shade, min(118, shade + 22), min(126, shade + 26), 255)

        tile = build_rltiles_atlas.make_chasm_depth_tile(source)
        self.assertEqual(tile.size, (build_rltiles_atlas.ATLAS_TILE_WIDTH, build_rltiles_atlas.ATLAS_TILE_HEIGHT))

        pixels = tile.convert("RGBA")
        colors = pixels.getcolors(maxcolors=1000000)
        opaque_colors = [(count, color) for count, color in colors if color[3] > 0]
        non_black_colors = [
            (count, color)
            for count, color in opaque_colors
            if max(color[:3]) > 8
        ]
        non_black_count = sum(
            count
            for count, _ in non_black_colors
        )

        width, height = tile.size
        column_means = []
        for x in range(width):
            column_total = 0
            for y in range(height):
                column_total += max(pixels.getpixel((x, y))[:3])
            column_means.append(column_total / height)
        row_means = []
        for y in range(height):
            row_total = 0
            for x in range(width):
                row_total += max(pixels.getpixel((x, y))[:3])
            row_means.append(row_total / width)

        self.assertGreater(len(non_black_colors), 4)
        self.assertGreater(non_black_count, build_rltiles_atlas.ATLAS_TILE_WIDTH * build_rltiles_atlas.ATLAS_TILE_HEIGHT * 9 // 10)
        self.assertLess(max(column_means) - min(column_means), 10)
        self.assertLess(max(row_means) - min(row_means), 10)
        self.assertTrue(all(color[1] <= color[2] + 6 for _, color in opaque_colors))
        self.assertTrue(all(max(color[:3]) <= 62 for _, color in opaque_colors))

    def test_chasm_source_uses_floor_texture(self) -> None:
        self.assertEqual(build_rltiles_atlas.CHASM_SOURCE_TILE_NAME, "floor_of_a_room")


if __name__ == "__main__":
    unittest.main()
