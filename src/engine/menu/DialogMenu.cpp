#include "DialogMenu.hpp"
#include "../../player/Player.hpp"
#include "../../lib/Blit.hpp"
#include "../PpGlyph.hpp"
#include "../../common.hpp"
#include "../../fxdata.h"
#include "../draw.h"
#include <Arduboy2.h>
#include <string.h>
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
        const uint8_t frame = (report >> 11) & 15;
        const uint8_t kind = frame & 3;
        uint8_t *panel = Arduboy2Base::sBuffer + kPanelFirstPage * 128u;
        if (kind == 3) {
            FX::readDataBytes(xpPanels + uint16_t(frame) * kPanelBytes, panel, kPanelBytes);
            return;
        }
        extern Player player;
        constexpr uint24_t rows = xpPanels + 12 * kPanelBytes;
        const uint8_t count = visibleCount();
        if (count < 3) memset(panel, 0, kPanelBytes);
        for (uint8_t i = 0; i < count; ++i) {
            const uint16_t entry = pageIndex[i];
            const uint8_t slot = (entry >> 13) & 3;
            const auto &member = player.party[slot];
            const uint16_t id = slot * 128u + member.id;
            FX::readDataBytes(rows + (uint24_t(id) << 7), panel, 128);
            const uint8_t y = 41 + i * 8;
            Blit::draw(89, y, 20, 6, xpAmounts, entry & 0x7ff, Blit::OVERWRITE);
            PpGlyph::number(116, y, member.level);
            panel += 128;
            if (kind) {
                const uint8_t special = (kind - 1) * 32 + newMoves[slot];
                FX::readDataBytes(rows + 3UL * 128 * 128 + (uint16_t(special) << 8),
                                  panel, 256);
            }
        }
        return;
    }
    const uint24_t address =
        dialogPanels + static_cast<uint24_t>(pageIndex[0]) * kPanelBytes;
    // Raster streaming stays outside the metadata budget, like the previous
    // popup and glyph blits.
    FX::readDataBytes(address,
                      Arduboy2Base::sBuffer + kPanelFirstPage * 128u,
                      kPanelBytes);
    if (report >= BattlePanels::Hit && report < BattlePanels::Recovery)
        PpGlyph::number(56, 53, duel::drawLureCache().count);
}
