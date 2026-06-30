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
    def test_generated_chasm_tile_is_muted_cool_texture(self) -> None:
        source = Image.new("RGBA", (32, 32), (90, 140, 70, 255))
        tile = build_rltiles_atlas.make_chasm_depth_tile(source)
        colors = tile.convert("RGBA").getcolors(maxcolors=1000000)

        opaque_colors = [(count, color) for count, color in colors if color[3] > 0]
        non_black_colors = [
            (count, color)
            for count, color in opaque_colors
            if color[:3] != (0, 0, 0)
        ]

        self.assertGreater(len(non_black_colors), 4)
        self.assertGreater(sum(count for count, _ in non_black_colors), 32 * 32 // 2)
        self.assertTrue(all(color[1] <= color[2] for _, color in non_black_colors))
        self.assertTrue(all(max(color[:3]) <= 42 for _, color in non_black_colors))


if __name__ == "__main__":
    unittest.main()
