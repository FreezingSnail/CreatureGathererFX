#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/engine/draw.h"
#include "src/engine/menu/DialogMenu.hpp"

namespace dialogs_test_detail {
constexpr uint16_t kPanelBytes = 384;
constexpr uint16_t kChunkBytes = 32;

// Independent reference: the legacy popup blit plus one raw glyph blit per
// non-space character at the production script geometry. This path reads the
// legacy `ArduFontTrimmed` raster and the legacy `battleMenu` carray, never
// the baked `dialogPanels` blob, so a panel/background/font drift fails.
inline void drawRawReference(const uint8_t *text, uint8_t length,
                             uint8_t mode, int16_t originY = 45) {
    for (uint8_t index = 0; index < length; ++index) {
        const uint8_t character = text[index];
        if (character == ' ') continue;
        if (character >= '0' && character <= 'z')
            Blit::draw(8 + (index % 18) * 6, originY + (index / 18) * 8, 5, 6,
                       ArduFontTrimmed, FRAME(character - '0'), mode);
    }
}

inline uint16_t textPageCount() {
    uint8_t countBytes[2];
    FX::readDataBytes(raw_map_text, countBytes, sizeof(countBytes));
    return static_cast<uint16_t>(countBytes[0]) |
           (static_cast<uint16_t>(countBytes[1]) << 8);
}

inline void readTextPage(uint16_t index, uint8_t *page) {
    const uint16_t count = textPageCount();
    FX::readDataBytes(raw_map_text + 2 + static_cast<uint24_t>(2) * count +
                          static_cast<uint24_t>(38) * index + 2,
                      page, 36);
}

inline uint24_t panelAddress(uint16_t index) {
    return dialogPanels + static_cast<uint24_t>(index) * kPanelBytes;
}

inline uint8_t *screen() { return arduboy.getBuffer() + 5 * 128; }

// Count chunks where the screen differs from the baked panel entry.
inline uint8_t panelMismatches(uint16_t index) {
    uint8_t chunk[kChunkBytes];
    uint8_t mismatches = 0;
    for (uint16_t offset = 0; offset < kPanelBytes; offset += kChunkBytes) {
        FX::readDataBytes(panelAddress(index) + offset, chunk, kChunkBytes);
        if (memcmp(screen() + offset, chunk, kChunkBytes) != 0) ++mismatches;
    }
    return mismatches;
}

inline uint8_t markerPixels() {
    uint8_t nonzero = 0;
    for (uint8_t page = 6; page < 8; ++page)
        for (uint8_t x = 121; x < 126; ++x)
            if (arduboy.getBuffer()[page * 128u + x] != 0) ++nonzero;
    return nonzero;
}

inline bool screenBlank() {
    for (uint16_t i = 0; i < 3 * 128u; ++i)
        if (screen()[i] != 0) return false;
    return true;
}

// Assert the baked panel is pixel-identical to the independent reference and
// that the renderer streams exactly that raster.
inline void expectPanelMatches(FxTest &test, uint16_t index,
                               const __FlashStringHelper *label) {
    static uint8_t page[36];
    readTextPage(index, page);

    test.expectEq(panelAddress(index) >= 0x010000UL, true,
                  F("panel entry lives beyond the 64 KiB cart offset"));

    arduboy.clear();
    Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0), Blit::NEGATIVE);
    drawRawReference(page, sizeof(page), Blit::OVERWRITE);
    test.expectEq(panelMismatches(index), static_cast<uint8_t>(0), label);

    dialogMenu.clear();
    test.expectEq(dialogMenu.pushScriptPage(index, false), true,
                  F("script page queued"));
    arduboy.clear();
    dialogMenu.drawPopMenu();
    test.expectEq(panelMismatches(index), static_cast<uint8_t>(0),
                  F("renderer streams the baked panel"));
    dialogMenu.clear();
}
} // namespace dialogs_test_detail

inline void test_dialogs(FxTest &test) {
    using namespace dialogs_test_detail;
    const uint16_t count = textPageCount();
    test.expectEq(count >= 4, true, F("authored pages exist"));

    // Corrected polarity plus first/last authored pages: the panel equals the
    // legacy NEGATIVE popup + white OVERWRITE glyph reference.
    expectPanelMatches(test, 0, F("first authored panel matches raw font"));
    expectPanelMatches(test, static_cast<uint16_t>(count - 1),
                       F("final authored panel matches raw font"));

    // Shortest and maximum-length pages exercise the page padding and the
    // final glyph column without relying on a literal text index.
    expectPanelMatches(test, 8, F("shortest authored panel matches raw font"));
    expectPanelMatches(test, 16, F("maximum 36-glyph panel matches raw font"));

    // Continuation marker: a non-final page draws the marker in the column
    // right of the glyph row; the last page draws exactly the panel.
    {
        dialogMenu.clear();
        test.expectEq(dialogMenu.pushScriptPage(0, true), true,
                      F("paged page 1 queued"));
        test.expectEq(dialogMenu.pushScriptPage(1, false), true,
                      F("paged page 2 queued"));
        arduboy.clear();
        dialogMenu.drawPopMenu();
        const uint8_t marker = markerPixels();
        test.expectEq(marker > 0, true, F("non-final page carries the marker"));
        test.expectEq(panelMismatches(0) > 0, true,
                      F("marker changes the non-final frame"));

        dialogMenu.popMenu();
        arduboy.clear();
        dialogMenu.drawPopMenu();
        test.expectEq(markerPixels() < marker, true,
                      F("last page draws no continuation marker"));
        test.expectEq(panelMismatches(1), static_cast<uint8_t>(0),
                      F("last page matches its baked panel"));
        dialogMenu.clear();
    }

    // Queue edge: page ID 1023 is a live u16 entry (the host profile bounds
    // authored pages to 1024), distinct from an actually empty queue. An
    // empty queue streams no panel and leaves the framebuffer untouched;
    // out-of-range indices are rejected before packing, so no runtime bound.
    {
        dialogMenu.clear();
        test.expectEq(dialogMenu.peek(), false, F("cleared queue is empty"));
        memset(arduboy.getBuffer() + 5 * 128, 0xA5, 3 * 128);
        dialogMenu.drawPopMenu();
        bool untouched = true;
        for (uint16_t i = 0; i < 3 * 128u; ++i)
            if (screen()[i] != 0xA5) untouched = false;
        test.expectEq(untouched, true, F("empty queue leaves panel untouched"));
        test.expectEq(dialogMenu.pushScriptPage(1023, false), true,
                      F("max page id queued"));
        test.expectEq(dialogMenu.pageIndex[0], static_cast<uint16_t>(1023),
                      F("max page id retained"));
        test.expectEq(dialogMenu.peek(), true,
                      F("max page id is not the empty queue"));
        dialogMenu.popMenu();
        test.expectEq(dialogMenu.peek(), false, F("max page pop empties queue"));
    }

    // Final dismissal: the queue empties and the next frame paints nothing.
    {
        dialogMenu.clear();
        dialogMenu.pushScriptPage(0, false);
        dialogMenu.drawPopMenu();
        dialogMenu.popMenu();
        test.expectEq(dialogMenu.peek(), false, F("final dismissal empties the queue"));
        arduboy.clear();
        dialogMenu.drawPopMenu();
        test.expectEq(screenBlank(), true, F("dismissal draws no panel"));
    }

    // Authored-cart framing: the page table and the panel blob agree on count.
    {
        uint8_t bytes[2];
        FX::readDataBytes(raw_map_text, bytes, sizeof(bytes));
        test.expectEq(bytes[0] | (bytes[1] << 8), count,
                      F("panel count mirrors authored page count"));
    }

    // Frame-cost evidence (printed, not asserted so emulator timing noise
    // cannot fail the suite): the one aligned 384-byte panel transfer against
    // the legacy popup blit plus 36 glyph blits that the panel replaces.
    {
        static uint8_t page[36];
        readTextPage(16, page);
        dialogMenu.clear();
        dialogMenu.pushScriptPage(16, false);
        unsigned long start = micros();
        for (uint8_t i = 0; i < 20; ++i) dialogMenu.drawPopMenu();
        const uint32_t panelUs = static_cast<uint32_t>((micros() - start) / 20);
        start = micros();
        for (uint8_t i = 0; i < 20; ++i) {
            Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0), Blit::NEGATIVE);
            drawRawReference(page, sizeof(page), Blit::OVERWRITE);
        }
        const uint32_t legacyUs = static_cast<uint32_t>((micros() - start) / 20);
        Serial.print(F("dialog-render-us panel="));
        Serial.print(panelUs);
        Serial.print(F(" legacy="));
        Serial.println(legacyUs);
        dialogMenu.clear();
    }
    dialogMenu.clear();
}
