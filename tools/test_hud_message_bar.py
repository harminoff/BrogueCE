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


def test_closed_message_bar_uses_solid_panel_palette():
    text = IO_C.read_text()
    body = body_after("color messageBackColor")

    assert "static color messagePanelBackColor" in text
    assert "static color messagePanelActiveBackColor" in text
    assert "return active ? messagePanelActiveBackColor() : messagePanelBackColor();" in body
    assert "12 * age" not in body
    assert "(void) age;" in body


def test_expanded_message_archive_uses_same_panel_family():
    text = IO_C.read_text()
    archive_body = body_after("color messageArchiveBackColor")
    chrome_body = body_after("color messageArchiveChromeColor")
    border_body = body_after("color messageArchiveBorderColor")
    row_body = body_after("color messageArchiveRowColor")

    assert "return messagePanelBackColor();" in archive_body
    assert "return hudInnerEdgeColor();" in chrome_body
    assert "return hudPanelBorderColor();" in border_body
    assert "return messageArchiveBackColor(0, height);" in row_body
    assert "(void) newest;" in row_body
    assert "messageArchiveTitleColor" in text
    assert "messageArchiveFooterTextColor" in text


def test_expanded_message_archive_keeps_text_consistent():
    body = body_after("void drawMessageArchive")

    assert "messageTextColor = messageArchiveTextColor();" in body
    assert "messageArchiveTitleColor()" in body
    assert "messageArchiveFooterTextColor()" in body
    assert "fadePercent =" not in body
    assert "foreColorComponents[k]" not in body


def test_more_prompt_uses_message_palette():
    text = IO_C.read_text()

    assert "messageMoreBackColor" in text
    assert "messageMoreTextColor" in text
    assert 'printString("--MORE--", COLS - 8, MESSAGE_LINES-1, &moreTextColor, &moreBackColor, 0);' in text


if __name__ == "__main__":
    test_closed_message_bar_uses_solid_panel_palette()
    test_expanded_message_archive_uses_same_panel_family()
    test_expanded_message_archive_keeps_text_consistent()
    test_more_prompt_uses_message_palette()
    print("hud message bar checks passed")
