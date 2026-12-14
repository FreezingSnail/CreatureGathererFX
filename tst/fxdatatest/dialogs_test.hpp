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
                             uint8_t mode, int16_t originY = 42) {
    for (uint8_t index = 0; index < length; ++index) {
        const uint8_t character = text[index];
        if (character == ' ') continue;
        if (character >= '0' && character <= 'z')
            Blit::draw(8 + (index % 18) * 6, originY + (index / 18) * 8, 5, 6,
                       ArduFontTrimmed, FRAME(character - '0'), mode);
    }
}

inline void expectScriptTextMatches(FxTest &test, const uint8_t *text,
                                    uint8_t length,
                                    const __FlashStringHelper *label) {
    dialogMenu.clear();
    const PopUpDialog scriptText{0, 40, 128, 24, 0, SCRIPT_TEXT};
    dialogMenu.pushMenu(scriptText);
    uint8_t page[36];
    memset(page, ' ', sizeof(page));
    if (length) memcpy(page, text, length);
    memcpy(dialogMenu.scriptText, page, sizeof(page));
    dialogMenu.head().width = length ? sizeof(page) : 0;

    arduboy.clear();
    dialogMenu.drawPopMenu();
    const uint16_t actual = textSignature();

    arduboy.clear();
    Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0), Blit::NEGATIVE);
    // fontTrimmed packed bits are white ink (1) on a black cell, so the
    // intended white-on-black dialog glyphs are drawn OVERWRITE, not
    // NEGATIVE (which inverted ink/background and made glyphs unreadable).
    drawRawReference(page, length ? sizeof(page) : 0, Blit::OVERWRITE);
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
        uint8_t page[36];
        memset(page, ' ', sizeof(page));
        memcpy(page, pageText, sizeof(pageText) - 1);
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
        memcpy(dialogMenu.scriptText, page, sizeof(page));
        dialogMenu.head().width = sizeof(page);
        arduboy.clear();
        dialogMenu.drawPopMenu();
        const uint16_t withMarker = dialogs_test_detail::textSignature();
        const uint16_t markerBytes = markerRectBytes();

        dialogMenu.popMenu();
        memcpy(dialogMenu.scriptText, page, sizeof(page));
        dialogMenu.head().width = sizeof(page);
        arduboy.clear();
        dialogMenu.drawPopMenu();
        const uint16_t lastPage = dialogs_test_detail::textSignature();
        test.expectEq(withMarker != lastPage, true,
                      F("non-final page frame carries the marker"));
        test.expectEq(markerRectBytes() < markerBytes, true,
                      F("last page draws no continuation marker"));

        dialogMenu.clear();
        dialogMenu.pushScriptPage(1, false);
        memcpy(dialogMenu.scriptText, page, sizeof(page));
        dialogMenu.head().width = sizeof(page);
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
        uint8_t glyphPage[36];
        memset(glyphPage, ' ', sizeof(glyphPage));
        memcpy(glyphPage, glyphText, sizeof(glyphText) - 1);
        memcpy(dialogMenu.scriptText, glyphPage, sizeof(glyphPage));
        dialogMenu.head().width = sizeof(glyphPage);
        arduboy.clear();
        dialogMenu.drawPopMenu();
        for (uint8_t i = 0; i < sizeof(expectedColumns); ++i) {
            test.expectEqIdx(arduboy.getBuffer()[5 * 128 + 8 + i],
                             expectedColumns[i],
                             F("script glyph column page5"), i);
        }
        dialogMenu.clear();
    }

    // Authored-cart fixture: the first and last authored pages render through
    // the fixed-stride reader exactly like the independent raw glyph path,
    // including their first and last glyph columns. The page bytes are read
    // again through FX for the reference, so this does not compare the
    // renderer against its own staging buffer.
    {
        uint8_t countBytes[2];
        FX::readDataBytes(raw_map_text, countBytes, sizeof(countBytes));
        const uint16_t count = static_cast<uint16_t>(countBytes[0]) |
                               (static_cast<uint16_t>(countBytes[1]) << 8);
        test.expectEq(count > 0, true, F("authored text pages exist"));
        const uint16_t indices[2] = {0, static_cast<uint16_t>(count - 1)};
        for (uint8_t k = 0; k < 2; ++k) {
            const uint16_t index = indices[k];
            uint8_t page[36];
            const uint24_t pageAddress =
                raw_map_text + 2 + static_cast<uint24_t>(2) * count +
                static_cast<uint24_t>(38) * index + 2;
            FX::readDataBytes(pageAddress, page, sizeof(page));

            dialogMenu.clear();
            test.expectEq(dialogMenu.pushScriptPage(index, false), true,
                          F("authored page queued"));
            test.expectEq(dialogMenu.head().width, 36,
                          F("authored page resolves fixed width"));

            arduboy.clear();
            dialogMenu.drawPopMenu();
            const uint16_t actual = dialogs_test_detail::textSignature();

            arduboy.clear();
            Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0),
                       Blit::NEGATIVE);
            // The queued page sits at the production script geometry
            // (y = 43), so its first glyph row starts at y + 2.
            dialogs_test_detail::drawRawReference(page, sizeof(page),
                                                  Blit::OVERWRITE,
                                                  dialogMenu.head().y + 2);
            test.expectEq(actual, dialogs_test_detail::textSignature(),
                          F("authored page matches raw font"));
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
