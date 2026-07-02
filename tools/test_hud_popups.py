from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
IO_C = ROOT / "src" / "brogue" / "IO.c"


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


def test_text_box_uses_shared_popup_palette():
    text = IO_C.read_text()
    required_helpers = [
        "popupPanelBackColor",
        "popupPanelBorderColor",
        "modalBorderColor",
        "drawTextBoxPanel",
        "textBoxButtonColor",
    ]

    missing = [helper for helper in required_helpers if f"static color {helper}" not in text and f"static void {helper}" not in text]
    assert not missing, f"Missing popup helpers: {', '.join(missing)}"

    popup_body = body_after("color popupPanelBackColor")
    border_body = body_after("color popupPanelBorderColor")
    modal_body = body_after("color modalBorderColor")

    assert "applyColorAverage(&backColor, &black, 20);" in popup_body
    assert "return hudInnerEdgeColor();" in border_body
    assert "return popupPanelBorderColor();" in modal_body


def test_print_text_box_normalizes_legacy_interface_color_to_popup_palette():
    body = body_after("short printTextBox")

    assert "panelBackColor = popupPanelBackColor();" in body
    assert "TEXT_BOX_FILL_AUGMENT" not in body
    assert "applyColorAugment(&panelBackColor, &white" not in body


def test_item_and_monster_details_use_popup_palette_directly():
    monster_body = body_after("void printMonsterDetails")
    carried_body = body_after("unsigned long printCarriedItemDetails")
    floor_body = body_after("void printFloorItemDetails")

    assert "color popupBackColor = popupPanelBackColor();" in monster_body
    assert "color popupBackColor = popupPanelBackColor();" in carried_body
    assert "color popupBackColor = popupPanelBackColor();" in floor_body
    assert "&interfaceBoxColor" not in monster_body
    assert "&interfaceBoxColor" not in carried_body
    assert "&interfaceBoxColor" not in floor_body


def test_text_box_buttons_are_subtle_not_bright_chrome():
    body = body_after("color textBoxButtonColor")

    assert "applyColorAverage(&buttonColor, &itemMessageColor, 10);" in body
    assert "applyColorAverage(&buttonColor, &black, 8);" in body
    assert "applyColorAugment(&buttonColor, &white" not in body


def test_hover_info_text_boxes_are_wide_and_clamped():
    text = IO_C.read_text()
    body = body_after("short printTextBox")

    assert "#define MIN_DEFAULT_INFO_PANEL_WIDTH    48" in text
    assert "constrainTextBoxBounds(&x2, &width);" in body
    assert "*width = min(*width, COLS - 2 * TEXT_BOX_PADDING);" in text
    assert "*x = min(*x, COLS - TEXT_BOX_PADDING - *width);" in text


def test_ascii_popups_clear_dungeon_context_before_rendering():
    body = body_after("void plotCharWithColor")

    assert "inputChar < 256" in body
    assert "clearDisplayContext(loc);" in body
    assert "displayContexts[loc.window_x][loc.window_y].uiOverlay = true;" in body


def test_cursor_hover_keeps_description_without_redrawing_map_tile():
    body = body_after("void hiliteCursorCell")

    assert "plotCharWithColor(" not in body
    assert "markDisplayContextCursorOverlay(" not in body


if __name__ == "__main__":
    test_text_box_uses_shared_popup_palette()
    test_print_text_box_normalizes_legacy_interface_color_to_popup_palette()
    test_item_and_monster_details_use_popup_palette_directly()
    test_text_box_buttons_are_subtle_not_bright_chrome()
    test_hover_info_text_boxes_are_wide_and_clamped()
    test_ascii_popups_clear_dungeon_context_before_rendering()
    test_cursor_hover_keeps_description_without_redrawing_map_tile()
    print("hud popup checks passed")
