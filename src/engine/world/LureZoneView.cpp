#include "LureZone.hpp"
#include <string.h>
#ifdef __AVR__
#include <avr/pgmspace.h>
#endif
#include "../../common.hpp"
#include "../../player/Player.hpp"
#include "LureStation.hpp"
#include "FieldSource.hpp"
#include "../../item/Inventory.hpp"
#include "../../engine/menu/InventoryMenu.hpp"
#include "../../player/Player.hpp"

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

// One picker lure row: stack count at x1, fixed-width name label at x17.
void drawLureRow(uint8_t id, uint24_t name0, uint24_t name1, uint8_t y,
                 uint8_t frame) {
    PpGlyph::number(1, static_cast<uint8_t>(y + 1),
                    item::inventorySpendableCount(
                        LureZone::inventory(), item::ItemKind::Lure, id));
    drawText(17, y, name0, duel::lurePartWidth(id, 0), frame);
    (void)name1;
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
            uint8_t parts;
            uint24_t name0;
            uint24_t name1;
            if (!LureZone::pickerRow(row, id, parts, name0, name1)) break;
            const uint8_t y = static_cast<uint8_t>(12 + row * 9);
            const uint8_t frame =
                static_cast<uint8_t>(window + row) == cursor ? 1 : 0;
            drawLureRow(id, name0, name1, y, frame);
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
    // Cache is populated on offer entry with authored names; no guard.
    uint8_t species;
    uint24_t name;
    LureZone::boxOfferName(row, species, name);
    drawText(nameX, y, name, readCreatureNameWidth(species), 0);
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
    uint8_t species;
    uint24_t name;
    LureZone::boxOfferName(row, species, name);
    Blit::draw(8, 8, 48, 48, battleSprites48 + 4, FRAME(species * 2),
               Blit::PLUSMASK);
    Blit::draw(72, 24, 16, 16, pocketProps + 4, FRAME(cue), Blit::OVERWRITE);
}

// Offers and confirmation share one screen: the cost header shows the
// one-lure cost, three offer rows follow, selection is the '>' marker,
// and confirmation drops the marker as its armed state. A commits /
// settles, B steps back one screen (lureTextFooter).
void drawOffers(bool confirm, LureStation::Page station = LureStation::Page::Closed) {
    Blit::fillScreen();
    drawGlyph(0, 0, '1', Blit::OVERWRITE);
    drawText(8, 0, lureTextPrompt, 45, 0);
    const uint8_t cursor = LureZone::boxOfferCursor();
    for (uint8_t row = 0; row < LureZone::BOX_OFFER_CHOICES; ++row) {
        const uint8_t y = static_cast<uint8_t>(12 + row * 12);
        if (!confirm && row == cursor) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawOfferIdentity(row, y, 8);
    }
    if (station != LureStation::Page::Closed && !confirm && LureStation::drawAvailable()) {
        const bool draw = station == LureStation::Page::DrawConfirm;
        const uint8_t frame = LureStation::drawReward() - 12 + (draw ? 10 : 0);
        if (draw && LureStation::drawFull())
            drawText(0, 56, lureTextFull, 45, 0);
        else
            Blit::draw(0, 56, 128, 8, lureDrawLabels, FRAME(frame), Blit::OVERWRITE);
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
    if (p > Page::Confirm && p != Page::DrawConfirm) {
        Blit::fillScreen();
        drawText(4, 24, lureTextSet, 45, 0);
        return;
    }
    if (p != Page::Reveal) {
        drawOffers(p == Page::Confirm, p);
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
    Blit::fillScreen();
    uint24_t message = fieldRetry;
    if (o == BagFull) {
        drawText(4, 28, lureTextFull, 45, 0);
        return;
    }
    if (o == Stored)
        message = fieldStored;
    else if (o == CollectionFull)
        message = fieldFull;
    else if (o == NeedLure)
        message = fieldNeedLure;
    drawText(0, 28, message, 80, 0);
}

} // namespace FieldSource
