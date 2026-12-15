#include "LureStation.hpp"

#include "LureZone.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/FxRead.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../player/Player.hpp"
#include "../../save/SaveFile.hpp"
#if !defined(TEST) && !defined(FX_READ_COUNTER)
#include "../../fxdata.h"
#endif

extern Player player;

namespace LureStation {
namespace {

uint8_t sSite = NO_SITE;
uint8_t sLure = LURE_NONE;
uint8_t sSteps = 0;
uint8_t sTracks = 0;
uint8_t sReady = 0;
uint8_t sOpenRow = 0;
Page sPage = Page::Closed;
uint8_t sOpenSite = 0;
uint8_t sPendingResult = LureZone::BOX_RESULT_NONE;
#if !defined(TEST) && !defined(FX_READ_COUNTER)
uint8_t sRowBuf[9];
#endif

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
    readBytes(Stations::tracks + row, &sTracks, 1);
    readBytes(Stations::ready + row, &sReady, 1);
#endif
}

void applySnapshot(uint8_t identity, uint8_t steps) {
    if (identity == 0) {
        clearActive();
        return;
    }
    const uint8_t site = static_cast<uint8_t>(identity >> 5);
    const uint8_t lure = static_cast<uint8_t>((identity & 0x1F) - 1);
    uint8_t row;
    if (!rowForSite(site, row)) {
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
    uint8_t species = 0;
    uint24_t name = 0;
    if (sSite == sOpenSite && sSteps >= sReady && cursor < 3 &&
        item::heldLure() == sLure && LureZone::boxOfferLure() == sLure &&
        LureZone::boxOfferName(cursor, species, name)) {
        const LureZone::BoxOffer offer{
            sLure, LureZone::boxOfferGroup(), cursor, species};
        uint8_t slot = 255;
        item::setHeldLure(LURE_NONE);
        result = static_cast<uint8_t>(LureZone::boxCommit(offer, slot));
        if (result != static_cast<uint8_t>(LureZone::BoxResult::Stored))
            item::setHeldLure(sLure);
    }
    FxReadCounter::transitionCurrent();
    sPendingResult = result;
    if (result == static_cast<uint8_t>(LureZone::BoxResult::Stored))
        clearActive();
    sPage = Page::Closed;
}

} // namespace

bool rowForSite(uint8_t siteId, uint8_t &row) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    if (siteId >= 2) return false;
    row = siteId;
    return true;
#else
    // The descriptor row layout keeps count followed by the siteId array.
    readBytes(Stations::count, sRowBuf, 9);
    const uint8_t count = sRowBuf[0];
    for (uint8_t r = 0; r < count; ++r) {
        if (sRowBuf[1 + r] == siteId) {
            row = r;
            return true;
        }
    }
    return false;
#endif
}

__attribute__((noinline)) void groupTriple(uint8_t row, uint8_t lureType,
                                           uint8_t *species) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    for (uint8_t i = 0; i < 3; ++i)
        species[i] = kFixtureSpecies[row * 12u + lureType * 3u + i];
#else
    readBytes(Stations::groupSpecies +
                  static_cast<uint8_t>(row * 12u + lureType * 3u),
              species, 3);
#endif
}

uint8_t groupMask(uint8_t row) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    FxReadCounter::record();
    return kFixtureMask[row];
#else
    uint8_t mask = 0;
    readBytes(Stations::groupMask + row, &mask, 1);
    return mask;
#endif
}

void reset() { applySnapshot(0, 0); }

void capture(uint8_t &identity, uint8_t &steps) {
    identity = sSite == NO_SITE ? 0
                                : static_cast<uint8_t>((sSite << 5) | (sLure + 1));
    steps = sSite == NO_SITE ? 0 : sSteps;
}

void restore(uint8_t identity, uint8_t steps) { applySnapshot(identity, steps); }

uint8_t phase(uint8_t siteId) {
    if (siteId == sSite) {
        if (sSteps >= sReady) return static_cast<uint8_t>(Phase::Ready);
        if (sSteps >= sTracks) return static_cast<uint8_t>(Phase::Tracks);
        return static_cast<uint8_t>(Phase::Baited);
    }
#if defined(TEST) || defined(FX_READ_COUNTER)
    uint8_t row;
    if (!rowForSite(siteId, row)) return static_cast<uint8_t>(Phase::Invalid);
#endif
    return sSite == NO_SITE ? static_cast<uint8_t>(Phase::Empty)
                            : static_cast<uint8_t>(Phase::Busy);
}

uint8_t activeSite() { return sSite; }
uint8_t activeLure() { return sLure; }
uint8_t activeSteps() { return sSteps; }
bool active() { return sSite != NO_SITE; }
// LS4 pocketProps adoption: frame 4 empty, 5 baited, 6 tracks, 7 ready.
uint8_t boxFrame() {
    return sSite == NO_SITE ? 4 : static_cast<uint8_t>(4 + phase(sSite));
}

void onManualStep() {
    if (sSite == NO_SITE || sSteps >= sReady) return;
    ++sSteps;
}

void open(uint8_t siteId) {
    sPendingResult = LureZone::BOX_RESULT_NONE;
    sPage = Page::Closed;
    sOpenSite = siteId;
    uint8_t row = 0;
    if (sSite != NO_SITE) {
        if (sSite != siteId)
            sPage = Page::Busy;
        else if (sSteps < sReady)
            sPage = Page::Status;
        else if (LureZone::openStationOffers(sOpenRow, siteId, sLure)) {
            LureZone::setBoxOfferCursor(0);
            sPage = Page::Reveal;
        }
    } else if (rowForSite(siteId, row)) {
        LureZone::openStationPicker(siteId, row, groupMask(row));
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
    const uint8_t a = LureZone::PICKER_BTN_A;
    const uint8_t b = LureZone::PICKER_BTN_B;
    if (buttons & b) {
        if (sPage == Page::WithdrawConfirm)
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
        else if (page == static_cast<uint8_t>(Page::WithdrawConfirm))
            withdraw();
        else if (next <= static_cast<uint8_t>(Page::WithdrawConfirm)) {
            if (page == static_cast<uint8_t>(Page::Reveal))
                LureZone::setBoxOfferCursor(0);
            sPage = static_cast<Page>(next);
        } else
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

} // namespace LureStation
