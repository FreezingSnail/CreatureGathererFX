#include "DialogMenu.hpp"
#include "../../common.hpp"
#include "../../fxdata.h"
#include "../draw.h"
#include <Arduboy2.h>
#include <ArduboyFX.h>
#include "../battle/BattlePanels.hpp"
#include "../battle/DuelView.hpp"
#include "../PpGlyph.hpp"

namespace {
// A panel is 128x24 at y=40: exactly three framebuffer pages, so one aligned
// 384-byte cart read fills sBuffer[5*128..8*128). cgfx-tools bakes the
// production popup, both glyph rows and any continuation marker into that
// raster.
constexpr uint8_t kPanelFirstPage = 5;
constexpr uint16_t kPanelBytes = 384;
} // namespace

void DialogMenu::drawPopMenu() {
    if (!peek()) return;
    const uint24_t address =
        dialogPanels + static_cast<uint24_t>(pageIndex[0]) * kPanelBytes;
    // Raster streaming stays outside the metadata budget, like the previous
    // popup and glyph blits.
    FX::readDataBytes(address,
                      Arduboy2Base::sBuffer + kPanelFirstPage * 128u,
                      kPanelBytes);
    if (pageIndex[0] >= BattlePanels::Hit)
        PpGlyph::number(56, 53, duel::drawLureCache().count);
}
