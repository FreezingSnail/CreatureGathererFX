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

#ifdef __AVR__
static const uint8_t kLureTierWidth[3] PROGMEM = {30, 25, 25};
static const uint8_t kLureTypeWidth[8] PROGMEM = {35, 30, 25, 30, 25, 50, 30, 30};
#define LURE_WIDTH_AT(t, i) pgm_read_byte((t) + (i))
#else
static const uint8_t kLureTierWidth[3] = {30, 25, 25};
static const uint8_t kLureTypeWidth[8] = {35, 30, 25, 30, 25, 50, 30, 30};
#define LURE_WIDTH_AT(t, i) ((t)[(i)])
#endif

// One picker lure row: stack count at x1, tier name at x17, type name at
// x66 (the frozen picker geometry). Every cached visible row is a full
// two-part lure name and ids are 0..23, so widths index the tables directly.
void drawLureRow(uint8_t id, uint24_t name0, uint24_t name1, uint8_t y,
                 uint8_t frame) {
    PpGlyph::number(1, static_cast<uint8_t>(y + 1),
                    item::inventorySpendableCount(
                        LureZone::inventory(), item::ItemKind::Lure, id));
    const uint8_t type = static_cast<uint8_t>((id * 86u) >> 8);
    const uint8_t tier =
        static_cast<uint8_t>(id - static_cast<uint8_t>(type * 3));
    drawText(17, y, name0, LURE_WIDTH_AT(kLureTierWidth, tier), frame);
    drawText(66, y, name1, LURE_WIDTH_AT(kLureTypeWidth, type), frame);
}

// Shared full-screen black fill: one noinline call site per overlay page
// instead of repeating the seven-argument fillRect setup in each page.
__attribute__((noinline)) void fillScreenBlack() {
    Blit::fillRect(0, 0, 128, 64, BLACK);
}

void drawPicker() {
    fillScreenBlack();
    // LS6 flash reclaim (producer-approved): the picker header always shows
    // the generic prompt; the typed commit result stays in
    // boxResult()/takePendingResult() for World and tests.
    drawText(0, 0, LureZone::pickerFeedback() ? lureTextSet : lureTextPrompt, 45, 0);

    if (LureZone::pickerCount() == 0) {
        drawText(0, 24, lureTextEmpty, 45, 0);
        drawText(0, 36, LureZone::stationGatherHint(), 95, 0);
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
                static_cast<uint8_t>(window + row) == cursor ? 0 : 1;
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
    fillScreenBlack();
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
void drawOffers(bool confirm) {
    fillScreenBlack();
    // Cost header: the glyph and prompt name the one-lure cost.
    drawGlyph(0, 0, '1', Blit::OVERWRITE);
    drawText(8, 0, lureTextPrompt, 45, 0);
    const uint8_t cursor = LureZone::boxOfferCursor();
    for (uint8_t row = 0; row < LureZone::BOX_OFFER_CHOICES; ++row) {
        const uint8_t y = static_cast<uint8_t>(12 + row * 12);
        if (!confirm && row == cursor) drawGlyph(0, y, '>', Blit::OVERWRITE);
        drawOfferIdentity(row, y, 8);
    }
    drawText(0, 56, lureTextFooter, 65, 0);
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
    if (p > Page::Confirm) {
        fillScreenBlack();
        drawText(4, 24, lureTextSet, 45, 0);
        return;
    }
    if (p != Page::Reveal) {
        drawOffers(p == Page::Confirm);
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
    fillScreenBlack();
    if (o == Stored)
        drawText(0, 28, fieldStored, 80, 0);
    else if (o == CollectionFull)
        drawText(0, 28, fieldFull, 80, 0);
    else
        drawText(0, 28, fieldRetry, 80, 0);
}

} // namespace FieldSource
