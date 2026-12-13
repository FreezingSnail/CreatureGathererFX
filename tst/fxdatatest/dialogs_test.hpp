#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/engine/draw.h"
#include "src/engine/menu/DialogMenu.hpp"

namespace dialogs_test_detail {
inline uint16_t textSignature() {
    uint16_t hash = 1;
    for (uint8_t page = 5; page < 8; ++page)
        for (uint8_t x = 0; x < 128; ++x)
            hash = static_cast<uint16_t>(hash * 33u + arduboy.getBuffer()[page * 128u + x]);
    return hash;
}

inline void drawRawReference(const uint8_t *text, uint8_t length,
                             uint8_t mode) {
    for (uint8_t index = 0; index < length; ++index) {
        const uint8_t character = text[index];
        if (character == ' ') continue;
        if (character >= '0' && character <= 'z')
            Blit::draw(8 + (index % 18) * 6, 42 + (index / 18) * 8, 5, 6,
                       ArduFontTrimmed, FRAME(character - '0'), mode);
    }
}

inline void expectScriptTextMatches(FxTest &test, const uint8_t *text,
                                    uint8_t length,
                                    const __FlashStringHelper *label) {
    dialogMenu.clear();
    const PopUpDialog scriptText{0, 40, 128, 24, 0, SCRIPT_TEXT};
    dialogMenu.pushMenu(scriptText);
    if (length) memcpy(dialogMenu.scriptText, text, length);
    dialogMenu.head().width = length;

    arduboy.clear();
    dialogMenu.drawPopMenu();
    const uint16_t actual = textSignature();

    arduboy.clear();
    Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0), Blit::NEGATIVE);
    // fontTrimmed packed bits are white ink (1) on a black cell, so the
    // intended white-on-black dialog glyphs are drawn OVERWRITE, not
    // NEGATIVE (which inverted ink/background and made glyphs unreadable).
    drawRawReference(text, length, Blit::OVERWRITE);
    test.expectEq(actual, textSignature(), label);
}
} // namespace dialogs_test_detail

inline void test_dialogs(FxTest &test) {
    // Exercise the production renderer with SRAM text, using the independent
    // legacy raw glyph declaration for the expected framebuffer.
    static const uint8_t text[] = "Ab0 cD9 eFgHiJkLmNoPqR";
    const uint8_t textLength = sizeof(text) - 1;
    dialogs_test_detail::expectScriptTextMatches(
        test, text, textLength, F("script glyphs match raw font across wrap"));

    static const uint8_t twoRowText[36] = {
        '0', 'z', '!', '{', ' ', 'A', '0', 'z', '!', '{', ' ', 'A',
        '0', 'z', '!', '{', ' ', 'A', '0', 'z', '!', '{', ' ', 'A',
        '0', 'z', '!', '{', ' ', 'A', '0', 'z', '!', '{', ' ', 'A'
    };
    dialogs_test_detail::expectScriptTextMatches(
        test, twoRowText, sizeof(twoRowText),
        F("script glyph endpoints and unsupported bytes match raw font over two rows"));
    dialogs_test_detail::expectScriptTextMatches(
        test, twoRowText, 0, F("empty script text draws no glyphs"));

    // Exact-width single line: eighteen glyphs fill the row and the
    // final glyph (column 17) is neither dropped nor clipped.
    static const uint8_t exactWidthText[] = "0123456789ABCDEFGH";
    dialogs_test_detail::expectScriptTextMatches(
        test, exactWidthText, sizeof(exactWidthText) - 1,
        F("exact-width 18 glyph page matches raw font"));

    // Paged continuation marker: a non-final page draws the marker in
    // the column right of the glyph row; the last page draws exactly
    // the single-page frame. prepareHead loads the real text on push,
    // so overwrite both pages with one fixed two-glyph page.
    {
        static const uint8_t pageText[] = "AB";
        const auto markerRectBytes = [&]() {
            uint16_t nonzero = 0;
            for (uint8_t page = 6; page < 8; ++page) {
                for (uint8_t x = 121; x < 126; ++x) {
                    if (arduboy.getBuffer()[page * 128u + x] != 0) ++nonzero;
                }
            }
            return nonzero;
        };
        dialogMenu.clear();
        test.expectEq(dialogMenu.pushScriptPage(0, true), true,
                      F("paged page 1 queued"));
        test.expectEq(dialogMenu.pushScriptPage(1, false), true,
                      F("paged page 2 queued"));
        memcpy(dialogMenu.scriptText, pageText, sizeof(pageText) - 1);
        dialogMenu.head().width = sizeof(pageText) - 1;
        arduboy.clear();
        dialogMenu.drawPopMenu();
        const uint16_t withMarker = dialogs_test_detail::textSignature();
        const uint16_t markerBytes = markerRectBytes();

        dialogMenu.popMenu();
        memcpy(dialogMenu.scriptText, pageText, sizeof(pageText) - 1);
        dialogMenu.head().width = sizeof(pageText) - 1;
        arduboy.clear();
        dialogMenu.drawPopMenu();
        const uint16_t lastPage = dialogs_test_detail::textSignature();
        test.expectEq(withMarker != lastPage, true,
                      F("non-final page frame carries the marker"));
        test.expectEq(markerRectBytes() < markerBytes, true,
                      F("last page draws no continuation marker"));

        dialogMenu.clear();
        dialogMenu.pushScriptPage(1, false);
        memcpy(dialogMenu.scriptText, pageText, sizeof(pageText) - 1);
        dialogMenu.head().width = sizeof(pageText) - 1;
        arduboy.clear();
        dialogMenu.drawPopMenu();
        test.expectEq(lastPage, dialogs_test_detail::textSignature(),
                      F("last page matches the single-page frame"));
        dialogMenu.clear();
    }

    // Exact framebuffer columns for asymmetric glyphs, pinned as literals:
    // each byte is the source glyph's column (LSB = top row) shifted by the
    // y=42 page offset (<<2) inside page 5, plus bit0 from the popup's top
    // border row (y=40) already in the buffer. A mirrored column order or
    // an inverted (NEGATIVE) glyph changes these bytes, so this cannot
    // pass by comparing the renderer against itself.
    {
        static const uint8_t glyphText[] = "RPL2";
        static const uint8_t expectedColumns[] = {
            0xFD, 0x25, 0x25, 0xD9, 0x01, 0x01, // R + spacing column
            0xFD, 0x25, 0x25, 0x19, 0x01, 0x01, // P + spacing column
            0xFD, 0x81, 0x81, 0x81, 0x01, 0x01, // L + spacing column
            0xC9, 0xA5, 0xA5, 0x99, 0x01,       // 2
        };
        dialogMenu.clear();
        const PopUpDialog glyphDialog{0, 40, 128, 24, 0, SCRIPT_TEXT};
        dialogMenu.pushMenu(glyphDialog);
        memcpy(dialogMenu.scriptText, glyphText, sizeof(glyphText) - 1);
        dialogMenu.head().width = sizeof(glyphText) - 1;
        arduboy.clear();
        dialogMenu.drawPopMenu();
        for (uint8_t i = 0; i < sizeof(expectedColumns); ++i) {
            test.expectEqIdx(arduboy.getBuffer()[5 * 128 + 8 + i],
                             expectedColumns[i],
                             F("script glyph column page5"), i);
        }
        dialogMenu.clear();
    }

    const PopUpDialog invalidScriptText{0, 43, 128, 24, 0xFFFF, SCRIPT_TEXT};
    test.expectEq(dialogMenu.push(invalidScriptText), true,
                  F("script text dialog queued"));
    test.expectEq(dialogMenu.head().type, SCRIPT_TEXT,
                  F("script text type retained"));
    test.expectEq(dialogMenu.head().width, 0,
                  F("invalid script text resolves to empty"));

    // scripts_test exercises the real authored guide say dispatch through
    // World::interact; this suite keeps the renderer and queue behavior
    // independent of map content.
    dialogMenu.drawPopMenu();
    test.expectEq(dialogMenu.peek(), true,
                  F("drawing leaves queued dialog in place"));
    test.expectEq(dialogMenu.head().textAddress, static_cast<uint24_t>(0xFFFF),
                  F("drawing keeps the prepared head"));

    dialogMenu.clear();
    test.expectEq(dialogMenu.peek(), false, F("clear empties world dialog queue"));
}
