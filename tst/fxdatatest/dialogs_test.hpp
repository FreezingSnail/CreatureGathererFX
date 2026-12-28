#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "generated/script_data.hpp"
#include "src/vm/opcodes.hpp"
#include "src/lib/Text.hpp"
#include "src/fxdata.h"
#include "src/engine/draw.h"
#include "src/engine/menu/DialogMenu.hpp"
#include "src/engine/battle/BattlePanels.hpp"
#include "src/engine/battle/DuelView.hpp"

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
inline void expectPanelMatches(FxTest &test, uint16_t index, bool more,
                               const __FlashStringHelper *label) {
    static uint8_t page[36];
    readTextPage(index, page);

    test.expectEq(panelAddress(index) >= 0x010000UL, true,
                  F("panel entry lives beyond the 64 KiB cart offset"));

    arduboy.clear();
    Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0), Blit::NEGATIVE);
    drawRawReference(page, sizeof(page), Blit::OVERWRITE);
    if (more) drawGlyph(121, 53, '>', Blit::OVERWRITE);
    test.expectEq(panelMismatches(index), static_cast<uint8_t>(0), label);

    dialogMenu.clear();
    test.expectEq(dialogMenu.pushScriptPage(index), true,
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

    // Read an actual two-page Say from the start of a local handler.
    // The span position independently determines which marker to expect.
    uint16_t first = count, last = count;
    for (uint16_t slot = 0; slot < EventFixture::globalSlotBase && first == count; ++slot) {
        const uint24_t base = scripts + static_cast<uint24_t>(slot) * EventFixture::scriptSlotBytes;
        for (uint8_t offset = 0; offset < EventFixture::scriptSlotBytes; ) {
            uint8_t record[10];
            FX::readDataBytes(base + offset, record, sizeof(record));
            if (!record[0]) break;
            if (record[4] == static_cast<uint8_t>(EventOpcode::Say) && record[5] == 2) {
                first = (static_cast<uint16_t>(record[6]) << 8) | record[7];
                last = (static_cast<uint16_t>(record[8]) << 8) | record[9];
                break;
            }
            offset += 4 + record[3];
        }
    }
    test.expectEq(first < count && last < count, true, F("packed two-page Say"));
    if (first >= count || last >= count) return;
    expectPanelMatches(test, first, true, F("continuing panel matches raw font and marker"));
    expectPanelMatches(test, last, false, F("terminal panel matches raw font"));
    {
        dialogMenu.clear();
        test.expectEq(dialogMenu.pushScriptPage(first), true,
                      F("paged page 1 queued"));
        test.expectEq(dialogMenu.pushScriptPage(last), true,
                      F("paged page 2 queued"));
        arduboy.clear();
        dialogMenu.drawPopMenu();
        const uint8_t marker = markerPixels();
        test.expectEq(marker > 0, true, F("non-final page carries the marker"));
        test.expectEq(panelMismatches(first) == 0, true,
                      F("marker is part of the baked frame"));

        dialogMenu.popMenu();
        arduboy.clear();
        dialogMenu.drawPopMenu();
        test.expectEq(markerPixels() < marker, true,
                      F("last page draws no continuation marker"));
        test.expectEq(panelMismatches(last), static_cast<uint8_t>(0),
                      F("last page matches its baked panel"));
        dialogMenu.clear();
    }

    // Recompose both direct panels from the original font and popup.
    {
        test.expectEq(BattlePanels::Wild, count, F("names follow script pages"));
        const char *wild = "Wild encounter    SquibbleSnail";
        const char *hit = "Drew Bell         In bag:";
        for (uint8_t draw = 0; draw < 2; ++draw) {
            const char *text = draw ? hit : wild;
            const uint16_t id = draw ? BattlePanels::Hit + 2 : BattlePanels::Wild;
            arduboy.clear();
            Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0), Blit::NEGATIVE);
            drawRawReference(reinterpret_cast<const uint8_t *>(text), strlen(text),
                             Blit::OVERWRITE);
            test.expectEq(panelMismatches(id), 0, F("direct panel matches glyphs"));
            dialogMenu.pushScriptPage(id);
            duel::drawLureCache().count = 99;
            arduboy.clear();
            dialogMenu.drawPopMenu();
            test.expectEq(panelMismatches(id) != 0, draw, F("only draw adds count"));
            dialogMenu.popMenu();
        }
        duel::clearDrawLure();
    }

    // Queue edge: page ID 1535 is a live u16 entry (the host profile bounds
    // authored pages to 1536), distinct from an actually empty queue. An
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
        test.expectEq(dialogMenu.pushScriptPage(1535), true,
                      F("max page id queued"));
        test.expectEq(dialogMenu.pageIndex[0], static_cast<uint16_t>(1535),
                      F("max page id retained"));
        test.expectEq(dialogMenu.peek(), true,
                      F("max page id is not the empty queue"));
        dialogMenu.popMenu();
        test.expectEq(dialogMenu.peek(), false, F("max page pop empties queue"));
    }

    // Final dismissal: the queue empties and the next frame paints nothing.
    {
        dialogMenu.clear();
        dialogMenu.pushScriptPage(first);
        dialogMenu.drawPopMenu();
        dialogMenu.popMenu();
        test.expectEq(dialogMenu.peek(), false, F("final dismissal empties the queue"));
        arduboy.clear();
        dialogMenu.drawPopMenu();
        test.expectEq(screenBlank(), true, F("dismissal draws no panel"));
    }

    // Frame-cost evidence (printed, not asserted so emulator timing noise
    // cannot fail the suite): the one aligned 384-byte panel transfer against
    // the legacy popup blit plus 36 glyph blits that the panel replaces.
    {
        static uint8_t page[36];
        readTextPage(last, page);
        dialogMenu.clear();
        dialogMenu.pushScriptPage(last);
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
