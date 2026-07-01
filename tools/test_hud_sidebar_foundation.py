from pathlib import Path


ROOT = Path(__file__).resolve().parents[1]
IO_C = ROOT / "src" / "brogue" / "IO.c"


def body_after(name):
    text = IO_C.read_text()
    marker = f"static {name}"
    if marker in text:
        start = text.index(marker)
    else:
        marker = name
        start = text.index(marker)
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


def test_sidebar_uses_hud_foundation_helpers():
    text = IO_C.read_text()

    required_helpers = [
        "hudPanelBackColor",
        "hudPanelBorderColor",
        "hudSidebarHeaderColor",
        "hudSidebarEntryColor",
        "hudSidebarFocusColor",
        "hudSidebarColumnColor",
        "hudInnerEdgeColor",
        "drawHudSidebarPanel",
        "drawHudSidebarEdge",
    ]

    missing = [helper for helper in required_helpers if f"static color {helper}" not in text and f"static void {helper}" not in text]
    assert not missing, f"Missing HUD sidebar foundation helpers: {', '.join(missing)}"

    assert "return hudSidebarEntryColor(dim, highlight);" in body_after("color sidebarBackColor")
    assert "return hudSidebarHeaderColor(highlight);" in body_after("color sidebarSectionColor")
    assert "drawHudSidebarPanel(&sidebarBack);" in body_after("void refreshSideBar")
    assert "drawHudSidebarEdge();" in body_after("void refreshSideBar")


def test_sidebar_line_fill_is_width_driven():
    body = body_after("void clearSidebarLine")

    assert '"                    "' not in body
    assert "for (i = 0; i < SIDEBAR_WIDTH; i++)" in body
    assert "hudSidebarColumnColor(backColor, i)" in body
    assert "plotCharWithColor(' '" in body


def test_sidebar_highlight_no_longer_uses_washed_out_button_hover():
    body = body_after("void highlightSidebarBlock")

    assert "buttonHoverColor" not in body
    assert "highlightScreenCell" not in body
    assert "hudSidebarFocusColor" in body
    assert "storeColorComponents(displayBuffer.cells[i][j].backColorComponents" in body


def test_sidebar_edge_is_drawn_as_final_overlay():
    text = IO_C.read_text()
    refresh_body = body_after("void refreshSideBar")
    depth_print = 'printString(buf, max(0, (SIDEBAR_WIDTH - strLenWithoutEscapes(buf)) / 2), ROWS - 1'
    edge_call = "drawHudSidebarEdge();"

    assert "static void drawHudSidebarEdge" in text
    assert depth_print in refresh_body
    assert refresh_body.rindex(edge_call) > refresh_body.index(depth_print)


def test_sidebar_header_entry_and_edge_have_distinct_treatments():
    border_body = body_after("color hudPanelBorderColor")
    header_body = body_after("color hudSidebarHeaderColor")
    entry_body = body_after("color hudSidebarEntryColor")

    assert "return hudInnerEdgeColor();" in border_body
    assert "applyColorAugment(&borderColor, &white" not in border_body
    assert "applyColorAverage(&backColor, &black, 18);" in header_body
    assert "applyColorAverage(&backColor, &black, dim ? 52 : 32);" in entry_body


def test_sidebar_uses_flat_panel_without_internal_column_split():
    column_body = body_after("color hudSidebarColumnColor")
    chrome_body = body_after("color chromeDividerColor")
    inner_edge_body = body_after("color hudInnerEdgeColor")

    assert "darkness = 0;" in column_body
    assert "applyColorAverage(&columnColor, &black, darkness);" in column_body
    assert "20 * x" not in column_body
    assert "SIDEBAR_WIDTH - 2" not in column_body
    assert "applyColorAverage(&edgeColor, &black, 44);" in inner_edge_body
    assert "return hudInnerEdgeColor();" in chrome_body
    assert "applyColorAugment(&dividerColor, &white" not in chrome_body


def test_sidebar_hover_does_not_dim_non_focused_rows():
    refresh_body = body_after("void refreshSideBar")

    assert "(focusEntity && (x != focusX || y != focusY))" not in refresh_body
    assert "printMonsterInfo((creature *) entityList[i],\n                                      printY,\n                                      false," in refresh_body
    assert "printItemInfo((item *) entityList[i],\n                                   printY,\n                                   false," in refresh_body
    assert "printTerrainInfo(x, y,\n                                      printY,\n                                      ((const char *) entityList[i]),\n                                      false," in refresh_body


def test_sidebar_progress_labels_use_high_contrast_text():
    body = body_after("void printProgressBar")

    assert "if (barText[i] != ' ')" in body
    assert "textColor = black;" in body
    assert "applyColorAverage(&textColor, &white, dim ? 24 : 8);" in body


def test_sidebar_entity_rows_use_entry_background_not_section_header_background():
    for function_name in [
        "short printMonsterInfo",
        "short printItemInfo",
        "short printTerrainInfo",
    ]:
        body = body_after(function_name)
        assert "sectionBackColor = sidebarSectionColor(highlight);" not in body
        assert "clearSidebarLine(y, &sectionBackColor)" not in body
        assert "clearSidebarLine(py, &sectionBackColor)" not in body
        assert "&sectionBackColor" not in body


if __name__ == "__main__":
    test_sidebar_uses_hud_foundation_helpers()
    test_sidebar_line_fill_is_width_driven()
    test_sidebar_highlight_no_longer_uses_washed_out_button_hover()
    test_sidebar_edge_is_drawn_as_final_overlay()
    test_sidebar_header_entry_and_edge_have_distinct_treatments()
    test_sidebar_uses_flat_panel_without_internal_column_split()
    test_sidebar_hover_does_not_dim_non_focused_rows()
    test_sidebar_progress_labels_use_high_contrast_text()
    test_sidebar_entity_rows_use_entry_background_not_section_header_background()
    print("hud sidebar foundation checks passed")
