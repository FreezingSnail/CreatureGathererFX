#include "LureStation.hpp"

#include "LureZone.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../player/Player.hpp"
#include "../../save/SaveFile.hpp"
#if !defined(TEST)
#include "../../fxdata.h"
#endif

extern Player player;

namespace LureStation {
namespace {

uint8_t sSite = NO_SITE;
uint8_t sLure = LURE_NONE;
uint8_t sSteps = 0;
#if defined(TEST) || defined(FX_READ_COUNTER)
uint8_t sTracks = 0;
uint8_t sReady = 0;
#else
// The native route compiler verifies the shared 6/12 cadence at every site.
constexpr uint8_t sTracks = TRACKS_STEPS;
constexpr uint8_t sReady = READY_STEPS;
#endif
uint8_t sOpenRow = 0;
Page sPage = Page::Closed;
uint8_t sOpenSite = 0;
uint8_t sPendingResult = LureZone::BOX_RESULT_NONE;
// LS7 staging tick, advanced by idle input(0) frames (World calls input
// once per frame): 48 frames over the three reveal fronts (~1s at 52fps);
// the joining cue expires after the same span. A fresh edge never ticks,
// so a skip or dismiss edge cannot also advance/confirm on the same call.
constexpr uint8_t REVEAL_TICKS = 48;
uint8_t sTick = 0;


#if defined(TEST) || defined(FX_READ_COUNTER)
// LS2 two-site fixture rows (site 0 town 6/12 groups 0..3; site 1 shore
// 8/14 group 0 with a distinct triple for the same lure type).
const uint8_t kFixtureTracks[2] = {6, 8};
const uint8_t kFixtureReady[2] = {12, 14};
const uint8_t kFixtureMask[2] = {0x0F, 0x01};
const uint8_t kFixtureSpecies[24] = {
    9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9,
    10, 13, 12, 255, 255, 255, 255, 255, 255, 255, 255, 255,
};
const uint8_t kFixtureSpecialSites[10] = {2, 5, 3, 2, 6, 3, 1, 3, 2, 6};
#ifdef TEST
const uint8_t kFixtureSpecialRoutes[50] = {
    64, 32, 39, 0, 14, 52, 49, 51, 0, 17, 36, 35, 75, 0, 20,
    34, 33, 25, 0, 14, 63, 58, 59, 0, 18, 61, 36, 38, 0, 19,
    45, 42, 43, 0, 21, 29, 107, 104, 255, 255, 66, 67, 117, 255, 255,
    95, 112, 103, 255, 255};
#endif
#else
__attribute__((noinline)) void readBytes(uint24_t address, uint8_t *dst,
                                         uint8_t length) {
    FxRead::bytes(address, dst, length);
}
#endif

void clearActive() {
    sSite = NO_SITE;
    sLure = LURE_NONE;
    sSteps = 0;
    item::setHeldLure(LURE_NONE);
}

void cacheSite(uint8_t row) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    FxReadCounter::record();
    sTracks = kFixtureTracks[row];
    sReady = kFixtureReady[row];
#else
    (void)row;
#endif
}

void applySnapshot(uint8_t identity, uint8_t steps) {
    if (identity == 0) {
        clearActive();
        return;
    }
    const uint8_t site = static_cast<uint8_t>(identity >> 5);
    const uint8_t lure = static_cast<uint8_t>((identity & 0x1F) - 1);
    const uint8_t row = rowForSite(site);
    if (row == NO_ROW || routeForLure(site, lure) == NO_ROUTE) {
        clearActive();
        return;
    }
    sSite = site;
    sLure = lure;
    sOpenRow = row;
    cacheSite(row);
    sSteps = steps > sReady ? sReady : steps;
    item::setHeldLure(lure);
}

void place(uint8_t site, uint8_t row, uint8_t lureId) {
    sSite = site;
    sLure = lureId;
    sOpenRow = row;
    cacheSite(row);
    sSteps = 0;
    item::setHeldLure(lureId);
    sPage = Page::Closed;
}

void commitChoice() {
    uint8_t result = static_cast<uint8_t>(LureZone::BoxResult::StaleOffer);
    const uint8_t cursor = LureZone::boxOfferCursor();
    if (sSite == sOpenSite && sSteps >= sReady && cursor < 3 &&
        item::heldLure() == sLure && LureZone::boxOfferLure() == sLure) {
        // Offer cache was populated by openStationOffers with a generated
        // nonzero species/name triple; the cursor is clamped to 0..2.
        uint8_t species;
        uint24_t name;
        LureZone::boxOfferName(cursor, species, name);
        const LureZone::BoxOffer offer{
            sLure, LureZone::boxOfferGroup(), cursor, species};
        uint8_t slot;
        item::setHeldLure(LURE_NONE);
        result = static_cast<uint8_t>(LureZone::boxCommit(offer, slot));
        if (result != static_cast<uint8_t>(LureZone::BoxResult::Stored))
            item::setHeldLure(sLure);
    }
    FxReadCounter::transitionCurrent();
    if (result == static_cast<uint8_t>(LureZone::BoxResult::Stored)) {
        item::markLureRoute(LureZone::boxOfferRoute());
        // LS7: hold the Stored outcome behind the brief joining cue (Reveal
        // page with the visit cleared); input() publishes it when the cue
        // closes. Refusals close at once (visit/hold intact, retry reopens
        // the same ready offers).
        clearActive();
        sTick = 0;
        sPage = Page::Reveal;
    } else {
        sPendingResult = result;
        sPage = Page::Closed;
    }
}

void commitDraw() {
    const uint8_t cursor = LureZone::boxOfferCursor();
    const LureZone::BoxResult result = static_cast<LureZone::BoxResult>(
        LureZone::drawStationReward(LureZone::boxOfferRoute(), sLure, cursor));
    FxReadCounter::transitionCurrent();
    if (result == LureZone::BoxResult::Stored) {
        clearActive();
        sPage = Page::Closed;
    }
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
    for (uint8_t i = 0; i < 3; ++i) out[i] = kFixtureSpecies[base + i];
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

void reset() { applySnapshot(0, 0); }

void capture(uint8_t &identity, uint8_t &steps) {
    identity = 0;
    steps = 0;
    if (sSite != NO_SITE) {
        identity = static_cast<uint8_t>((sSite << 5) | (sLure + 1));
        steps = sSteps;
    }
}

void restore(uint8_t identity, uint8_t steps) { applySnapshot(identity, steps); }

uint8_t phase(uint8_t siteId) {
    if (siteId == sSite) {
        uint8_t p = 1;
        if (sSteps >= sTracks) ++p;
        if (sSteps >= sReady) ++p;
        return p;
    }
#if defined(TEST) || defined(FX_READ_COUNTER)
    if (rowForSite(siteId) == NO_ROW)
        return static_cast<uint8_t>(Phase::Invalid);
#endif
    return static_cast<uint8_t>(sSite == NO_SITE ? Phase::Empty : Phase::Busy);
}

uint8_t activeSite() { return sSite; }
uint8_t activeLure() { return sLure; }
uint8_t activeSteps() { return sSteps; }
bool active() { return sSite != NO_SITE; }
// LS4 pocketProps adoption: frame 4 empty, 5 baited, 6 tracks, 7 ready.
uint8_t boxFrame() {
    return sSite == NO_SITE ? 4 : static_cast<uint8_t>(4 + phase(sSite));
}
// Per-site map prop: an active visit draws progress only on its own box;
// every other site's box keeps the shared empty frame.
uint8_t boxFrameForSite(uint8_t site) {
    return sSite == site ? boxFrame() : 4;
}

void onManualStep() {
    if (sSite == NO_SITE || sSteps >= sReady) return;
    ++sSteps;
}

void open(uint8_t siteId) {
    sPendingResult = LureZone::BOX_RESULT_NONE;
    sPage = Page::Closed;
    sOpenSite = siteId;
    if (sSite == NO_SITE) {
        const uint8_t row = rowForSite(siteId);
        if (row != NO_ROW)
            LureZone::openStationPicker(siteId, row, groupMask(row));
    } else if (sSite != siteId) {
        sPage = Page::Busy;
    } else if (sSteps < sReady) {
        sPage = Page::Status;
    } else if (LureZone::openStationOffers(sOpenRow, siteId, sLure)) {
        LureZone::setBoxOfferCursor(0);
        sTick = 0;
        sPage = Page::Reveal;
    }
    FxReadCounter::transitionCurrent();
}

void placeSelected(uint8_t siteId, uint8_t row, uint8_t lureId) {
    place(siteId, row, lureId);
    FxReadCounter::transitionCurrent();
}

bool openOverlay() { return sPage != Page::Closed; }

void close() { sPage = Page::Closed; }

void withdraw() {
    clearActive();
    close();
}

void input(uint8_t buttons) {
    const uint8_t page = static_cast<uint8_t>(sPage);
    if (page == static_cast<uint8_t>(Page::Closed)) return;
    if (buttons == 0) {
        // Idle frame tick: watched reveal shows one front per 16 frames and
        // lands on Choice (cursor already 0 from open()); the joining cue
        // (visit cleared) expires after the same span and publishes the
        // held Stored outcome once.
        if (sPage == Page::Reveal && ++sTick >= REVEAL_TICKS) {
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
        if (sPage == Page::DrawConfirm) {
            sPage = Page::Choice;
        } else if (sPage == Page::Choice && drawAvailable()) {
            sPage = Page::DrawConfirm;
        } else if (sPage == Page::WithdrawConfirm)
            sPage = sSteps >= sReady ? Page::Reveal : Page::Status;
        else if (sPage == Page::Confirm)
            sPage = Page::Choice;
        else
            close();
        return;
    }
    if (buttons & a) {
        // Reveal/Choice/Confirm/Status/WithdrawConfirm advance to page + 1;
        // Confirm and withdraw are actions, Busy backs out.
        const uint8_t next = static_cast<uint8_t>(page + 1);
        if (page == static_cast<uint8_t>(Page::Confirm))
            commitChoice();
        else if (page == static_cast<uint8_t>(Page::DrawConfirm))
            commitDraw();
        else if (page == static_cast<uint8_t>(Page::WithdrawConfirm))
            withdraw();
        else if (next <= static_cast<uint8_t>(Page::WithdrawConfirm))
            sPage = static_cast<Page>(next);
        else
            close();
        return;
    }
    if (page == static_cast<uint8_t>(Page::Reveal)) {
        if (buttons & LureZone::PICKER_BTN_UP)
            sPage = Page::WithdrawConfirm;
    } else if (page == static_cast<uint8_t>(Page::Choice)) {
        if (buttons & LureZone::PICKER_BTN_UP) {
            if (LureZone::boxOfferCursor() > 0)
                LureZone::setBoxOfferCursor(
                    static_cast<uint8_t>(LureZone::boxOfferCursor() - 1));
        } else if (buttons & LureZone::PICKER_BTN_DOWN) {
            if (LureZone::boxOfferCursor() < 2)
                LureZone::setBoxOfferCursor(
                    static_cast<uint8_t>(LureZone::boxOfferCursor() + 1));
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
    // No-draw rows use 255. The cursor can only be 0..2.
    return LureZone::boxOfferCursor() == LureZone::boxOfferDrawCursor();
}

uint8_t drawReward() { return LureZone::boxOfferDrawReward(); }
bool drawFull() {
    const uint8_t reward = drawReward();
    return reward < item::LURE_COUNT && player.inventory.lures[reward] >= 99;
}

} // namespace LureStation
