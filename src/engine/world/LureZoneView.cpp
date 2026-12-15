#include "LureZone.hpp"
#include "../../common.hpp"
#include "../../player/Player.hpp"
#include "LureStation.hpp"
#include "../../item/Inventory.hpp"
#include "../../engine/menu/InventoryMenu.hpp"
#include "../../player/Player.hpp"

#include <avr/pgmspace.h>

#include "../PpGlyph.hpp"
#include "../../lib/Blit.hpp"
#include "../../lib/Text.hpp"
#include "../../lib/ReadData.hpp"
#include "../../fxdata.h"
#include "../battle/DuelView.hpp"

extern Player player;
namespace {

// Lure name-part widths live in duel::lurePartWidth (DuelView.hpp) since
// packet P12: the battle result footer and these picker rows resolve the
// same two-part lure names, so one shared copy serves both.

const char journalLabel[] PROGMEM = "SAVE NEEDED";

// Result words indexed by BoxResult value (Stored, InvalidOffer,
// CollectionFull, JournalBlocked, AlreadyStored, NoLure, StaleOffer,
// NoPartyVacancy): packed {address24, width} per result. JournalBlocked
// is the PROGMEM label above (its entry is unused).
struct ResultWord {
    uint24_t address;
    uint8_t width;
};
const ResultWord resultWords[] PROGMEM = {
    {lureTextGathered, 45}, // Stored
    {lureTextEmpty, 45},    // InvalidOffer
    {lureTextFull, 45},     // CollectionFull
    {0, 0},                 // JournalBlocked (label above)
    {lureTextSet, 45},      // AlreadyStored
    {lureTextEmpty, 45},    // NoLure
    {lureTextExpired, 50},  // StaleOffer
    {lureTextFull, 45},     // NoPartyVacancy
};

// One picker lure row: stack count at x1, tier name at x17, type name at
// x66 (the frozen picker geometry).
void drawLureRow(uint8_t id, uint8_t parts, uint24_t name0, uint24_t name1,
                 uint8_t y, uint8_t frame) {
    // Bag counts are <=99 by the inventory contract: a tens+ones digit
    // pair (inside PpGlyph::digit) replaces the general number loop.
    const uint8_t count = item::inventorySpendableCount(
        LureZone::inventory(), item::ItemKind::Lure, id);
    if (count >= 10) PpGlyph::digit(1, static_cast<uint8_t>(y + 1),
                                    static_cast<uint8_t>(count / 10));
    PpGlyph::digit(static_cast<uint8_t>(count >= 10 ? 5 : 1),
                   static_cast<uint8_t>(y + 1),
                   static_cast<uint8_t>(count % 10));
    drawText(17, y, name0, duel::lurePartWidth(id, 0), frame);
    if (parts > 1) drawText(66, y, name1, duel::lurePartWidth(id, 1), frame);
}

void drawPicker() {
    Blit::fillRect(0, 0, 128, 64, BLACK);
    if (LureZone::resultFlash()) {
        const LureZone::BoxResult flashResult = LureZone::boxResult();
        if (flashResult == LureZone::BoxResult::JournalBlocked) {
            uint8_t x = 0;
            char character;
            const char *text = journalLabel;
            while ((character = static_cast<char>(pgm_read_byte(text++))) != '\0') {
                drawGlyph(x, 0, static_cast<uint8_t>(character), Blit::OVERWRITE);
                x = static_cast<uint8_t>(x + 5);
            }
        } else {
            const uint32_t packed =
                pgm_read_dword(&resultWords[static_cast<uint8_t>(flashResult)]);
            drawText(0, 0, static_cast<uint24_t>(packed & 0xFFFFFFu),
                     static_cast<uint8_t>(packed >> 24), 0);
        }
    } else {
        drawText(0, 0, LureZone::pickerFeedback() ? lureTextSet : lureTextPrompt, 45, 0);
    }

    if (LureZone::pickerCount() == 0) {
        drawText(0, 24, lureTextEmpty, 45, 0);
    } else {
        const uint8_t cursor = LureZone::pickerCursor();
        const uint8_t window = LureZone::pickerWindow();
        for (uint8_t row = 0; row < LureZone::PICKER_ROWS; ++row) {
            uint8_t id;
            uint8_t parts;
            uint24_t name0;
            uint24_t name1;
            if (!LureZone::pickerRow(row, id, parts, name0, name1)) continue;
            const uint8_t y = static_cast<uint8_t>(12 + row * 9);
            const uint8_t frame = static_cast<uint8_t>(window + row) == cursor ? 0 : 1;
            drawLureRow(id, parts, name0, name1, y, frame);
        }
    }
    // No footer on the picker (flash reclaim): the offers screen carries
    // the A/B footer; B here simply backs out.
}

// One cached offer identity at (nameX,y): the <=80px name cell (authored
// names are at most 70px). The offers screen marks selection with '>';
// confirmation drops the marker, leaving the chosen row as the armed
// state. (Offer level is the authored constant in the generated
// offerLevel byte; the frozen P10 packet does not display it.)
void drawOfferIdentity(uint8_t row, uint8_t y, uint8_t nameX) {
    uint8_t species;
    uint24_t name;
    if (!LureZone::boxOfferName(row, species, name)) return;
    drawText(nameX, y, name, readCreatureNameWidth(species), 0);
}

// Offers and confirmation share one screen: the cost header shows the
// one-lure cost, three offer rows follow, selection is the '>' marker,
// and confirmation drops the marker as its armed state. A commits /
// settles, B steps back one screen (lureTextFooter).
void drawOffers(bool confirm) {
    Blit::fillRect(0, 0, 128, 64, BLACK);
    // Cost header: the glyph and prompt name the one-lure cost.
    drawGlyph(0, 0, '1', Blit::OVERWRITE);
    drawText(8, 0, lureTextPrompt, 45, 0);
    for (uint8_t row = 0; row < LureZone::BOX_OFFER_CHOICES; ++row) {
        const uint8_t y = static_cast<uint8_t>(12 + row * 12);
        const bool selected = row == LureZone::boxOfferCursor();
        if (selected && !confirm) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawOfferIdentity(row, y, 8);
    }
    drawText(0, 56, lureTextFooter, 65, 0);
}

} // namespace

namespace LureZone {

void drawOverlay() {
    if (pickerOpen()) {
        switch (boxPage()) {
        case BoxPage::Offers: drawOffers(false); break;
        case BoxPage::Confirm: drawOffers(true); break;
        default: drawPicker(); break;
        }
        return;
    }
}

} // namespace LureZone

namespace LureStation {

void drawOverlay() {
    if (!openOverlay()) return;
    if (page() == Page::Reveal || page() == Page::Choice ||
        page() == Page::Confirm) {
        drawOffers(page() == Page::Confirm);
        return;
    }
    Blit::fillRect(0, 0, 128, 64, BLACK);
    if (worldOverlayRows.lure.parts[0] == 0) return;
    const uint8_t id = worldOverlayRows.lure.id[0];
    drawText(4, 24, worldOverlayRows.lure.name[0][0],
             duel::lurePartWidth(id, 0), FRAME(0));
}

} // namespace LureStation
