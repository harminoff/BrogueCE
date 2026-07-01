from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
IO_C = ROOT / "src" / "brogue" / "IO.c"
TILES_C = ROOT / "src" / "platform" / "tiles.c"


def body_after(name):
    text = IO_C.read_text()
    marker = f"static {name}"
    if marker in text:
        start = text.index(marker)
    else:
        start = text.index(name)
    brace = text.index("{", start)
    depth = 0
    for index in range(brace, len(text)):
        if text[index] == "{":
            depth += 1
        elif text[index] == "}":
            depth -= 1
            if depth == 0:
                return text[brace + 1:index]
    raise AssertionError(f"Could not find body for {name}")


def test_bottom_bar_has_modern_hud_palette():
    text = IO_C.read_text()
    required_helpers = [
        "bottomBarBackColor",
        "bottomBarActionColor",
        "bottomBarToolColor",
        "drawBottomBarSeparator",
        "drawBottomBarButtonShelf",
    ]

    missing = [helper for helper in required_helpers if f"static color {helper}" not in text and f"static void {helper}" not in text]
    assert not missing, f"Missing bottom bar helpers: {', '.join(missing)}"

    assert "return sidebarBackColor(false, false);" in body_after("color bottomBarBackColor")
    assert "return bottomBarBackColor();" in body_after("color bottomBarActionColor")
    assert "return bottomBarBackColor();" in body_after("color bottomBarToolColor")


def test_bottom_bar_separators_and_shelves_are_not_bright_chrome():
    separator_body = body_after("void drawBottomBarSeparator")
    shelf_body = body_after("void drawBottomBarButtonShelf")

    assert "separatorColor = hudInnerEdgeColor();" in separator_body
    assert "applyColorAugment(&separatorColor, &white" not in separator_body
    assert "shelfColor = bottomBarBackColor();" in shelf_body
    assert "(void) toolButton;" in shelf_body
    assert "applyColorAverage(&shelfColor" not in shelf_body
    assert "applyColorAugment(&shelfColor, &white" not in shelf_body


def test_bottom_bar_buttons_disable_legacy_gradient():
    body = body_after("void initializeMenuButtons")

    assert "buttons[i].flags &= ~(B_GRADIENT | B_KEYPRESS_HIGHLIGHT);" in body
    assert "drawBottomBarSeparator(max(mapToWindowX(0), buttons[3].x - 1), &barBackColor);" in body


def test_bottom_bar_button_text_is_lifted_inside_command_row():
    text = TILES_C.read_text()

    assert "static void adjustGpuBottomBarButtonDest" in text
    assert "if (charIndex >= 256 || y != ROWS - 1 || x < STAT_BAR_WIDTH + 1)" in text
    assert "dest->y -= max(1.0f, round(dest->h * BOTTOM_BAR_BUTTON_TEXT_LIFT_PERCENT / 100.0f));" in text
    assert "adjustGpuBottomBarButtonDest(&dest, x, y, charIndex);" in text


def test_location_strip_above_bottom_bar_uses_same_background_tone():
    body = body_after("void flavorMessage")

    assert "color backColor = bottomBarBackColor();" in body
    assert "labelBackColor" not in body
    assert "labelWidth" not in body
    assert '" LOOK "' not in body
    assert "textX = startX + 1;" in body
    assert "applyColorAverage(&backColor" not in body


if __name__ == "__main__":
    test_bottom_bar_has_modern_hud_palette()
    test_bottom_bar_separators_and_shelves_are_not_bright_chrome()
    test_bottom_bar_buttons_disable_legacy_gradient()
    test_bottom_bar_button_text_is_lifted_inside_command_row()
    test_location_strip_above_bottom_bar_uses_same_background_tone()
    print("hud bottom bar checks passed")
