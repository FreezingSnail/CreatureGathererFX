#include "LureZone.hpp"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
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
#include "../../lib/CreatureLabel.hpp"
#include "../../fxdata.h"

extern Player player;
namespace {

// One picker lure row: stack count at x1, fixed-width name label at x17.
void drawLureRow(uint8_t id, uint24_t labelAddr, uint8_t y,
                 uint8_t frame) {
    PpGlyph::number(1, static_cast<uint8_t>(y + 1),
                    item::inventorySpendableCount(
                        LureZone::inventory(), item::ItemKind::Lure, id));
    drawText(17, y, labelAddr, item::ITEM_LABEL_WIDTH, frame);
}

void drawPicker() {
    Blit::fillScreen();
    // LS6 flash reclaim (producer-approved): the picker header always shows
    // the generic prompt; the typed commit result stays in
    // boxResult()/takePendingResult() for World and tests.
    drawText(0, 0, lureTextPrompt, 45, 0);

    if (LureZone::pickerCount() == 0) {
        drawText(0, 24, lureTextEmpty, 45, 0);
        drawText(0, 36, lureTextIntroGather, 95, 0);
    } else {
        const uint8_t cursor = LureZone::pickerCursor();
        const uint8_t window = LureZone::pickerWindow();
        for (uint8_t row = 0; row < LureZone::PICKER_ROWS; ++row) {
            uint8_t id;

            uint24_t labelAddr;

            if (!LureZone::pickerRow(row, id, labelAddr)) break;
            const uint8_t y = static_cast<uint8_t>(12 + row * 9);
            const uint8_t frame =
                static_cast<uint8_t>(window + row) == cursor ? 1 : 0;
            drawLureRow(id, labelAddr, y, frame);
        }
    }
    // Shellstone's Pearl clue is visible even without compatible bait.
    if (LureZone::pickerSite() == 1)
        drawText(0, 56, lureDrawLabels, 128, 22);
}

// Preview already records every visitor as seen. Owned history survives
// a release, matching the two journal marks packed after the 23 labels.
void drawOfferIdentity(uint8_t row, uint8_t y, bool visit) {
    const uint8_t species = LureZone::boxOfferSpecies(row);
    drawText(8, y, CreatureLabel::address(species), CreatureLabel::width, 0);
    if (visit)
        drawText(88, y, lureDrawLabels + 23u * 128, 40, speciesStatus(species) == 'O');
}

// LS7 staged card: one cached offer's 48px front (battleSprites48 frame
// species*2, PLUSMASK) at (8,8) and one LS4 pocketProps cue beside it
// (frame 8 reveal sparkle, 9 joining heart; OVERWRITE on black), matching
// the LS4 reveal/join mock layout. Species comes from the offer cache only:
// no FX metadata read per frame. Names are the Choice screen below.
void drawCreatureCard(uint8_t row, uint8_t cue) {
    Blit::fillScreen();
    // The cache is populated by openStationOffers before Reveal/Join can
    // open, and species is a generated authored byte.
    const uint8_t species = LureZone::boxOfferSpecies(row);
    Blit::draw(8, 8, 48, 48, battleSprites48 + 4, FRAME(species * 2),
               Blit::PLUSMASK);
    Blit::draw(72, 24, 16, 16, pocketProps + 4, FRAME(cue), Blit::OVERWRITE);
}

// The starter picker retains its own confirmation. Station and field
// choices commit KEEP immediately, with a separate preview for DRAW.
void drawOffers(bool confirm, LureStation::Page station = LureStation::Page::Closed) {
    Blit::fillScreen();
    const bool visit = station != LureStation::Page::Closed;
    if (visit) {
        drawText(0, 0, lureDrawLabels, 128, 21);
        // Include the held copy. Cancellation returns it to spendable stock.
        PpGlyph::number(56, 1, player.inventory.lures[LureStation::activeLure()]);
        PpGlyph::number(81, 1, worldOverlayRows.field.level);
    } else {
        drawGlyph(0, 0, '1', Blit::OVERWRITE);
        drawText(8, 0, lureTextPrompt, 45, 0);
    }
    const uint8_t cursor = LureZone::boxOfferCursor();
    for (uint8_t row = 0; row < LureZone::boxOfferCount(); ++row) {
        const uint8_t y = static_cast<uint8_t>(12 + row * 12);
        if (!confirm && row == cursor) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawOfferIdentity(row, y, visit);
    }
    if (visit) {
        const bool draw = station == LureStation::Page::DrawConfirm;
        const uint8_t frame = LureStation::drawAvailable()
            ? LureStation::drawReward() - 12 + (draw ? 10 : 0) : 20;
        if (draw && LureStation::drawFull())
            drawText(0, 56, lureTextFull, 45, 0);
        else
            drawText(0, 56, lureDrawLabels, 128, frame);
    } else {
        drawText(0, 56, lureTextFooter, 65, 0);
    }
}

} // namespace

namespace LureZone {

void drawOverlay() {
    if (!pickerOpen()) return;
    const BoxPage page = boxPage();
    if (page == BoxPage::Picker)
        drawPicker();
    else
        drawOffers(page == BoxPage::Confirm);
}

} // namespace LureZone

namespace LureStation {

void drawOverlay() {
    if (!openOverlay()) return;
    const Page p = page();
    if (p != Page::Reveal) {
        drawOffers(false, p);
        return;
    }
    const bool join = !active();
    drawCreatureCard(join ? LureZone::boxOfferCursor()
                          : LureStation::revealStep(),
                     join ? 9 : 8);
}

} // namespace LureStation

namespace FieldSource {

void drawOverlay() {
    const uint8_t o = outcome();
    if (o == Closed) return;
    if (o >= Treasure) return drawInventoryMenu(worldOverlayRows.bag, player.inventory);
    drawMenuFrame(fieldPages, o - 1);
}

} // namespace FieldSource
