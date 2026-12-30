#include "LureZone.hpp"
#include "../../common.hpp"
#include "../../player/Player.hpp"
#include "../../save/SaveFile.hpp"
#include "LureStation.hpp"
#include "FieldSource.hpp"
#include "../menu/CollectionMenu.hpp"
#include "../../item/Inventory.hpp"
#include "../../engine/menu/InventoryMenu.hpp"
#include "../../item/ItemNames.hpp"

#include "../PpGlyph.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/Text.hpp"
#include "../../fxdata.h"

extern Player player;
namespace {
// After the legacy field outcomes and portraits, cgfx-tools packs three
// picker states per site, reveal and join cards, and the cached offers.
static_assert(questPages - fieldPages == 980UL * 1024, "Regenerate the offer cards");

void drawPicker() {
    using namespace LureZone;
    const uint8_t site = pickerSite();
    uint8_t frame = 133 + (site == 255 ? 7 : FieldSource::isField(site) ? 8 + (site & 15) : site);
    if (!pickerCount()) {
        frame += 19;
        for (uint8_t n : player.inventory.lures) {
            if (n) { frame += 19; break; }
        }
    }
    drawMenuFrame(fieldPages, frame);
    for (uint8_t row = 0; row < PICKER_ROWS; ++row) {
        uint8_t id;
        uint24_t label;
        if (!pickerRow(row, id, label)) break;
        const uint8_t y = 8 + row*8;
        PpGlyph::number(1, y+1, player.inventory.lures[id]);
        drawText(17, y, label, item::ITEM_LABEL_WIDTH, pickerWindow()+row == pickerCursor());
    }
}
} // namespace

namespace LureZone {

void drawOverlay() {
    if (!pickerOpen()) return;
    if (boxPage() == BoxPage::Picker) return drawPicker();
    drawMenuFrame(fieldPages, (boxPage() == BoxPage::Confirm ? 461 : 446)
                  + boxOfferGroup()*3 + boxOfferCursor());
}

} // namespace LureZone

namespace LureStation {

void drawOverlay() {
    using namespace LureZone;
    if (!openOverlay()) return;
    if (page() == Page::Reveal) {
        const bool join = !LureStation::active();
        drawMenuFrame(fieldPages, (join ? 318 : 190) +
                      boxOfferSpecies(join ? boxOfferCursor() : revealStep()));
        return;
    }
    drawMenuFrame(fieldPages, 476 + worldOverlayRows.field.art*4 + boxOfferCursor());
    PpGlyph::number(112, 1, player.inventory.lures[activeLure()]);
    for (uint8_t row = 0; row < boxOfferCount(); ++row) {
        const uint8_t species = boxOfferSpecies(row);
        drawText(88, 8+row*8, lureDrawLabels + 23u * 128, 40, speciesStatus(species) == 'O');
    }
    if (drawAvailable()) {
        const bool draw = page() == Page::DrawConfirm;
        const uint8_t frame = drawReward() - 12 + (draw ? 10 : 0);
        if (draw && drawFull())
            drawText(0, 56, lureTextFull, 45, 0);
        else
            drawText(0, 56, lureDrawLabels, 128, frame);
    }
}

} // namespace LureStation

namespace FieldSource {

void drawOverlay() {
    const uint8_t o = outcome();
    if (o == Closed) return;
    if (o >= Treasure) {
        const uint8_t reward = o - Treasure;
        const uint8_t index = reward & 128 ? reward - 128 + 22 : reward;
        drawMenuFrame(duelPanels + 256 + 12UL * 128 * 128, index);
        PpGlyph::number(91, 38, item::inventorySpendableCount(player.inventory,
            reward & 128 ? item::ItemKind::Consumable : item::ItemKind::Lure, reward & 127));
        return;
    }
    drawMenuFrame(fieldPages, o - 1);
}

} // namespace FieldSource
