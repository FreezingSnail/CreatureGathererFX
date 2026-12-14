#include "DialogMenu.hpp"
#include "../../common.hpp"
#include "../../fxdata.h"
#include "../../lib/Text.hpp"
#include "../draw.h"
#include <Arduboy2.h>
#include <ArduboyFX.h>

namespace {
// A panel is 128x24 at y=40: exactly three framebuffer pages, so one aligned
// 384-byte cart read fills sBuffer[5*128..8*128). cgfx-tools bakes the
// production popup and both glyph rows into that raster.
constexpr uint8_t kPanelFirstPage = 5;
constexpr uint16_t kPanelBytes = 384;
// Continuation marker: the column right of the eighteenth glyph column and
// the second text row, matching the pre-A13 renderer.
constexpr uint8_t kMarkerX = 121;
constexpr uint8_t kMarkerY = 53;

void drawScriptPanel(uint16_t index, bool more) {
    const uint24_t address =
        dialogPanels + static_cast<uint24_t>(index) * kPanelBytes;
    // Raster streaming stays outside the metadata budget, like the previous
    // popup and glyph blits.
    FX::readDataBytes(address,
                      Arduboy2Base::sBuffer + kPanelFirstPage * 128u,
                      kPanelBytes);
    if (more) drawGlyph(kMarkerX, kMarkerY, '>', Blit::OVERWRITE);
}
} // namespace

void DialogMenu::prepareHead() {
    headValid = false;
    if (!peek()) return;
    // The authored page count is the panel count: one panel per text page.
    const uint16_t count = ReadFXu16(raw_map_text);
    FxReadCounter::transitionExact(1);
    headValid = pageIndex[0] < count;
}

void DialogMenu::drawPopMenu() {
    if (!peek() || !headValid) return;
    drawScriptPanel(pageIndex[0], (moreMask & 1) != 0);
}
