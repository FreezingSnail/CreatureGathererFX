#include <avr/pgmspace.h>
#include "LureStation.hpp"

#include "LureZone.hpp"
#include "FieldSource.hpp"
#include "../../flags/flag_bit_array.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../player/Player.hpp"
#if !defined(TEST)
#include "../../fxdata.h"
#endif

extern Player player;
// Generated definitions live in World.cpp.
extern uint16_t flag_zzzzzzzzzzzz_guild_seed;
extern uint16_t flag_zzzzzzzzzzzz_guild_moon;
extern uint16_t flag_zzzzzzzzzzzz_guild_scale;

namespace LureStation {
namespace {

uint8_t sSite = NO_SITE;
uint8_t sLure = LURE_NONE;
Page sPage = Page::Closed;
uint8_t sPendingResult = LureZone::BOX_RESULT_NONE;
// LS7 staging tick, advanced by idle input(0) frames (World calls input
// once per frame): 16 frames for each visible visitor;
// the joining cue expires after 48 frames. A fresh edge never ticks,
// so a skip or dismiss edge cannot also advance/confirm on the same call.
constexpr uint8_t REVEAL_TICKS = 48;
uint8_t sTick = 0;


#if defined(TEST) || defined(FX_READ_COUNTER)
const uint8_t kFixtureMask[2] = {0x0F, 0x01};
const uint8_t kFixtureSpecies[24] PROGMEM = {
    9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9,
    10, 13, 12, 255, 255, 255, 255, 255, 255, 255, 255, 255,
};
const uint8_t kFixtureSpecialSites[10] = {2, 5, 3, 2, 6, 3, 1, 3, 2, 6};
#ifdef TEST
const uint8_t kFixtureSpecialRoutes[50] = {
    64, 32, 39, 0, 14, 52, 49, 51, 0, 17, 36, 35, 75, 0, 20,
    34, 33, 25, 0, 14, 63, 58, 59, 0, 18, 61, 36, 38, 0, 19,
    45, 42, 43, 0, 21, 29, 107, 80, 255, 255, 66, 65, 117, 255, 255,
    95, 112, 103, 255, 255};
#endif
#else
__attribute__((noinline)) void readBytes(uint24_t address, uint8_t *dst,
                                         uint8_t length) {
    FxRead::bytes(address, dst, length);
}
#endif

void clearActive() {
    LureZone::endStationVisit();
    sSite = NO_SITE;
    sLure = LURE_NONE;
    item::setHeldLure(LURE_NONE);
}

inline void markGuildKeep(uint8_t id) {
    FLAG_BIT_ARRAY[id >> 3] |= static_cast<uint8_t>(1u << (id & 7));
}

void commitChoice() {
    uint8_t result = static_cast<uint8_t>(LureZone::BoxResult::StaleOffer);
    const uint8_t cursor = LureZone::boxOfferCursor();
    if (active() && cursor < LureZone::boxOfferCount() &&
        item::heldLure() == sLure && LureZone::boxOfferLure() == sLure) {
        // Offer cache was populated by openStationOffers with a generated
        // visitor pool. Reject a stale cursor before reading the card.
        uint8_t species;
        uint24_t name;
        LureZone::boxOfferName(cursor, species, name);
        const LureZone::BoxOffer offer{
            sLure, LureZone::boxOfferGroup(), cursor, species};
        uint8_t slot;
        item::setHeldLure(LURE_NONE);
        result = static_cast<uint8_t>(LureZone::boxCommit(offer, slot));
    }
    FxReadCounter::transitionCurrent();
    if (result == static_cast<uint8_t>(LureZone::BoxResult::Stored)) {
        const uint8_t route = LureZone::boxOfferRoute();
        item::markLureRoute(route);
        // Only box offers have a validated site/lure route. A field KEEP
        // with the same bait and a DRAW on the box both bypass this award.
        if (route != NO_ROUTE) {
            if (sLure == 19) markGuildKeep(flag_zzzzzzzzzzzz_guild_seed);
            if (sLure == 20) markGuildKeep(flag_zzzzzzzzzzzz_guild_moon);
            if (sLure == 21) markGuildKeep(flag_zzzzzzzzzzzz_guild_scale);
        }
        // Publish Stored after the joining cue.
        clearActive();
        sTick = 0;
        sPage = Page::Reveal;
    } else {
        sPendingResult = result;
        close();
    }
}

void commitDraw() {
    // DRAW never dispatches the creature recruitment event.
    LureZone::drawStationReward(LureZone::boxOfferRoute(), sLure, cursor());
    FxReadCounter::transitionCurrent();
    close();
}

} // namespace

uint8_t rowForSite(uint8_t siteId) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    return siteId < 2 ? siteId : NO_ROW;
#else
    // The compiler requires every station 0..6 in ascending order.
    return siteId < SITE_COUNT ? siteId : NO_ROW;
#endif
}

uint8_t routeForLure(uint8_t siteId, uint8_t lureId) {
    if (siteId >= SITE_COUNT) return NO_ROUTE;
    if (lureId < 12)
        return static_cast<uint8_t>(siteId * 4u + lureId / 3u);
    if (lureId >= 22) return NO_ROUTE;
#if defined(TEST) || defined(FX_READ_COUNTER)
    const uint8_t allowedSite = kFixtureSpecialSites[lureId - 12];
#else
    uint8_t allowedSite = NO_SITE;
    readBytes(lureSites + static_cast<uint8_t>(lureId - 12), &allowedSite, 1);
#endif
    return allowedSite == siteId
               ? static_cast<uint8_t>(28 + lureId - 12)
               : NO_ROUTE;
}

void routeData(uint8_t route, uint8_t out[5]) {
    if (route >= 38) {
        for (uint8_t i = 0; i < 5; ++i) out[i] = 0xFF;
        return;
    }
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    if (route >= 28) {
#ifdef TEST
        const uint8_t base = static_cast<uint8_t>((route - 28) * 5);
        for (uint8_t i = 0; i < 5; ++i) out[i] = kFixtureSpecialRoutes[base + i];
#else
        FX::readDataBytes(lureRoutes + route * 5u, out, 5);
#endif
        return;
    }
    const uint8_t site = static_cast<uint8_t>(route >> 2);
    const uint8_t group = static_cast<uint8_t>(route & 3u);
    if (site >= 2) {
        for (uint8_t i = 0; i < 5; ++i) out[i] = 0xFF;
        return;
    }
    const uint8_t base = static_cast<uint8_t>(site * 12u + group * 3u);
    for (uint8_t i = 0; i < 3; ++i) out[i] = pgm_read_byte(&kFixtureSpecies[base + i]);
    out[3] = out[4] = 0xFF;
    // Trail Wind: Cloud is the one visitor that can draw Amber.
    if (route == 2) { out[3] = 1; out[4] = 12; }
#else
    readBytes(lureRoutes + static_cast<uint8_t>(route * 5u), out, 5);
#endif
}

uint8_t groupMask(uint8_t row) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    return kFixtureMask[row];
#else
    // All four common groups are required by lure_routes::load.
    return 0x0f;
#endif
}

void reset() {
    close();
    sPendingResult = LureZone::BOX_RESULT_NONE;
}

uint8_t phase(uint8_t siteId) {
    return static_cast<uint8_t>(rowForSite(siteId) == NO_ROW
                                    ? Phase::Invalid : Phase::Empty);
}

uint8_t activeSite() { return sSite; }
uint8_t activeLure() { return sLure; }
bool active() { return sSite != NO_SITE; }
uint8_t boxFrame() { return 4; }
uint8_t boxFrameForSite(uint8_t) { return boxFrame(); }

void open(uint8_t siteId) {
    reset();
    const uint8_t row = rowForSite(siteId);
    if (row != NO_ROW)
        LureZone::openStationPicker(siteId, row, groupMask(row));
    FxReadCounter::transitionCurrent();
}

void placeSelected(uint8_t siteId, uint8_t row, uint8_t lureId) {
    if (!LureZone::openStationOffers(row, siteId, lureId)) return;
    sSite = siteId;
    sLure = lureId;
    item::setHeldLure(lureId);
    sTick = 0;
    sPage = Page::Reveal;
}

bool openOverlay() { return sPage != Page::Closed; }

void close() {
    clearActive();
    sPage = Page::Closed;
}


void input(uint8_t buttons) {
    if (!openOverlay()) return;
    if (buttons == 0) {
        // Idle frame tick: watched reveal shows one front per 16 frames and
        // lands on Choice (cursor reset on preview); the joining cue
        // (visit cleared) expires after 48 frames and publishes the
        // held Stored outcome once.
        if (sPage == Page::Reveal && ++sTick >= (active() ? LureZone::boxOfferCount() * 16 : REVEAL_TICKS)) {
            if (active()) {
                sPage = Page::Choice;
            } else {
                sPage = Page::Closed;
                sPendingResult =
                    static_cast<uint8_t>(LureZone::BoxResult::Stored);
            }
        }
        return;
    }
    if (sPage == Page::Reveal && !active()) {
        // Joining cue: any fresh edge closes it and publishes Stored once.
        sPage = Page::Closed;
        sPendingResult = static_cast<uint8_t>(LureZone::BoxResult::Stored);
        return;
    }
    const uint8_t a = LureZone::PICKER_BTN_A;
    const uint8_t b = LureZone::PICKER_BTN_B;
    if (buttons & b) {
        if (sPage == Page::DrawConfirm || sPage == Page::Confirm)
            sPage = Page::Choice;
        else if (sPage == Page::Choice && drawAvailable())
            sPage = Page::DrawConfirm;
        else
            close();
        return;
    }
    if (buttons & a) {
        if (sPage == Page::Confirm)
            commitChoice();
        else if (sPage == Page::DrawConfirm)
            commitDraw();
        else
            sPage = sPage == Page::Reveal ? Page::Choice : Page::Confirm;
        return;
    }
    if (sPage == Page::Choice) {
        const uint8_t current = LureZone::boxOfferCursor();
        const uint8_t last = LureZone::boxOfferCount() - 1;
        const bool wrap = FieldSource::isField(sSite);
        if (buttons & LureZone::PICKER_BTN_UP) {
            if (current || wrap) LureZone::setBoxOfferCursor(current ? current - 1 : last);
        } else if (buttons & LureZone::PICKER_BTN_DOWN) {
            if (current < last || wrap) LureZone::setBoxOfferCursor(current < last ? current + 1 : 0);
        }
    }
}

uint8_t takePendingResult() {
    const uint8_t result = sPendingResult;
    sPendingResult = LureZone::BOX_RESULT_NONE;
    return result;
}

Page page() { return sPage; }
uint8_t cursor() { return LureZone::boxOfferCursor(); }
uint8_t revealStep() { return static_cast<uint8_t>(sTick >> 4); }

bool drawAvailable() {
    // No-draw rows use 255. The cursor can only be 0..3.
    return LureZone::boxOfferCursor() == LureZone::boxOfferDrawCursor();
}

uint8_t drawReward() { return LureZone::boxOfferDrawReward(); }
bool drawFull() {
    const uint8_t reward = drawReward();
    return reward < item::LURE_COUNT && player.inventory.lures[reward] >= 99;
}

} // namespace LureStation
