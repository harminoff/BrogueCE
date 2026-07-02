from pathlib import Path
import unittest


ROOT = Path(__file__).resolve().parent
INDEX_HTML = ROOT / "index.html"


class PickerUiStaticTests(unittest.TestCase):
    def test_append_from_preloaded_rltiles_promotes_existing_catalog(self) -> None:
        html = INDEX_HTML.read_text(encoding="utf-8")
        append_handler = html[html.index('appendTilemapButton.addEventListener("click"'):html.index('sourceModeSelect.addEventListener("change"')]
        custom_payload = html[html.index("function customSourcePayload"):html.index("function pickerConfigPayload")]

        self.assertIn("promoteRltilesCatalogToCustomSource", html)
        self.assertIn("promoteRltilesCatalogToCustomSource();", append_handler)
        self.assertIn("source.type", custom_payload)
        self.assertIn("source.path", custom_payload)
        self.assertIn("sourceId: \"rltiles\"", html)

    def test_source_tabs_and_pagination_are_wired_to_tile_grid(self) -> None:
        html = INDEX_HTML.read_text(encoding="utf-8")
        render_grid = html[html.index("function renderRlGrid"):html.index("function renderDetail")]

        self.assertIn('id="sourceTabs"', html)
        self.assertIn('id="prevTilePage"', html)
        self.assertIn('id="nextTilePage"', html)
        self.assertIn('id="tilePageLabel"', html)
        self.assertIn("const TILE_PAGE_SIZE", html)
        self.assertIn("let activeSourceTab", html)
        self.assertIn("function renderSourceTabs", html)
        self.assertIn("renderSourceTabs(catalog);", render_grid)
        self.assertIn("filterTilesBySourceTab", render_grid)
        self.assertIn("tilePage * TILE_PAGE_SIZE", render_grid)
        self.assertIn("pageTiles = filteredTiles.slice", render_grid)
        self.assertNotIn("filteredTiles.slice(0, 500)", render_grid)


if __name__ == "__main__":
    unittest.main()
