#pragma once
#include "DialogMenu.hpp"
#include "../../fxdata.h"
#include "../draw.h"
#include "../world/Event.hpp"
#include <ArduboyFX.h>
#include "../../common.hpp"
#include "../../lib/Text.hpp"

#define WHITETEXT 1

namespace {
// Static widths include spaces retained by the legacy strings parser in
// data/text/strings.txt; generated bitmaps have no dimension prefix.

// A dialog page is two rows of eighteen 5-pixel glyphs. Every authored page
// is space-padded to this fixed size (cgfx-tools build_text_bin), so the
// renderer reads one page with a single fixed-stride lookup instead of
// resolving an offset and a length per page.
constexpr uint8_t kScriptPageBytes = 36;
// Fixed text.bin record: u16 LE authored length followed by the padded page.
constexpr uint8_t kScriptRecordBytes = 2 + kScriptPageBytes;

uint8_t loadScriptText(uint16_t index, uint8_t *text, uint8_t &lookups) {
    const uint16_t count = ReadFXu16(raw_map_text);
    ++lookups;
    if (index >= count) return 0;

    const uint24_t pageBase = raw_map_text + 2 +
                              static_cast<uint24_t>(2) * count;
    const uint24_t pageStart =
        pageBase + static_cast<uint24_t>(kScriptRecordBytes) * index + 2;
    FxRead::bytes(pageStart, text, kScriptPageBytes);
    ++lookups;
    return kScriptPageBytes;
}

void drawScriptText(const uint8_t *text, int16_t x, int16_t y, uint8_t mode) {
    uint8_t column = 0;
    int16_t glyphY = y;
    for (uint8_t i = 0; i < kScriptPageBytes; ++i) {
        drawGlyph(x + column * 6, glyphY, text[i], mode);
        if (++column == 18) {
            column = 0;
            glyphY += 8;
        }
    }
}
} // namespace

void DialogMenu::prepareHead() {
    if (!peek()) return;
    if (head().type == SCRIPT_TEXT) {
        uint8_t lookups = 0;
        head().width = loadScriptText(static_cast<uint16_t>(head().textAddress),
                                      scriptText, lookups);
        FxReadCounter::transitionExact(lookups);
    } else if (head().type == TEXT) {
        const FxRead::SpriteHeader header = FxRead::spriteHeader(head().textAddress);
        head().width = header.width;
        head().height = header.height;
        FxReadCounter::transitionExact(1);
    }
}

void DialogMenu::drawPopMenu() {
    if (!peek()) return;
    PopUpDialog curMenu = head();
    const bool inverted = curMenu.type == SCRIPT_TEXT;
    Blit::draw(0, 40, 128, 24, battleMenu, FRAME(0),
               inverted ? Blit::NEGATIVE : Blit::OVERWRITE);

    switch (curMenu.type) {
    case TEXT: {
        // Event::load supplies a direct address in the separate raw ASCII event format.
        Blit::draw(curMenu.x + 8, curMenu.y + 2,
                                  curMenu.width, curMenu.height, curMenu.textAddress, FRAME(WHITETEXT), Blit::OVERWRITE);
        break;
    }
    case SCRIPT_TEXT: {
        // fontTrimmed packed bits are white ink on a black cell, so draw
        // them OVERWRITE on the black popup: white strokes on black.
        // NEGATIVE inverted ink/background, rendering glyphs as unreadable
        // inverted blobs (the mirrored-text playtest defect).
        // A rejected/empty page leaves the resident buffer untouched, so the
        // prepared width gates the glyph pass instead of drawing stale text.
        if (curMenu.width) {
            drawScriptText(scriptText, curMenu.x + 8, curMenu.y + 2,
                           Blit::OVERWRITE);
        }
        // Continuation marker (packet P07): a further page of this say
        // span is queued behind the head, so one fresh A reveals it. The
        // column right of the eighteenth glyph column never holds a glyph
        // of the current page, and the last page carries no marker.
        if (pageMore[0]) {
            drawGlyph(curMenu.x + 121, curMenu.y + 10, '>', Blit::OVERWRITE);
        }
        break;
    }
    default:
        break;
    }
}
