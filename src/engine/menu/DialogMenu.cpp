#include "DialogMenu.hpp"
#include "../../player/Player.hpp"
#include "../../lib/Blit.hpp"
#include "../PpGlyph.hpp"
#include "../../common.hpp"
#include "../../fxdata.h"
#include "../draw.h"
#include <Arduboy2.h>
#include <ArduboyFX.h>
#include "../battle/BattlePanels.hpp"
#include "../battle/DuelView.hpp"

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
    const uint16_t report = pageIndex[0];
    if (report & 0x8000u) {
        // The dialogue queue blocks party edits until the last report closes.
        // Use the committed slot so duplicate species keep distinct levels.
        extern Player player;
        const uint8_t slot = (report >> 13) & 3;
        const uint8_t frame = (report >> 11) & 15;
        FX::readDataBytes(xpPanels + uint24_t(frame) * kPanelBytes,
                          Arduboy2Base::sBuffer + kPanelFirstPage * 128u, kPanelBytes);
        if ((frame & 3) == 3) return; // No per-member values on summary panels.
        Blit::draw(80, 45, 20, 8, xpAmounts, report & 0x7ff, Blit::OVERWRITE);
        PpGlyph::number(44, 53, player.party[slot].level);
        return;
    }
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
