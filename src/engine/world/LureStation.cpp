#include "LureStation.hpp"

#include "LureZone.hpp"
#include "../../engine/menu/InventoryMenu.hpp"
#include "../../item/ItemIds.hpp"
#include "../../item/ItemNames.hpp"
#include "../../lib/FxReadCounter.hpp"
#include "../../player/Player.hpp"
#include "../../save/SaveFile.hpp"

extern Player player;

namespace LureStation {
namespace {

uint8_t sSite = NO_SITE;
uint8_t sLure = LURE_NONE;
uint8_t sSteps = 0;
uint8_t sTracks = 0;
uint8_t sReady = 0;
Page sPage = Page::Closed;
uint8_t sOpenSite = 0;
uint8_t sPendingResult = LureZone::BOX_RESULT_NONE;

// LS2 two-site fixture thresholds (site 0 town 6/12, site 1 shore 8/14) for
// host/device candidate proofs. Shipping uses the fixture defaults until LS6
// binds the generated Stations rows; no frame or step reads metadata.
#if defined(TEST) || defined(FX_READ_COUNTER)
const uint8_t kFixtureTracks[2] = {6, 8};
const uint8_t kFixtureReady[2] = {12, 14};
#endif

void cacheSite(uint8_t site) {
#if defined(TEST) || defined(FX_READ_COUNTER)
    sTracks = kFixtureTracks[site];
    sReady = kFixtureReady[site];
#else
    (void)site;
    sTracks = TRACKS_STEPS;
    sReady = READY_STEPS;
#endif
}

void clearActive() {
    sSite = NO_SITE;
    sLure = LURE_NONE;
    sSteps = 0;
    item::setHeldLure(LURE_NONE);
}

void applySnapshot(uint8_t identity, uint8_t steps) {
    if (identity == 0) {
        clearActive();
        return;
    }
    sSite = static_cast<uint8_t>(identity >> 5);
    sLure = static_cast<uint8_t>((identity & 0x1F) - 1);
    cacheSite(sSite);
    sSteps = steps > sReady ? sReady : steps;
    item::setHeldLure(sLure);
}

void place(uint8_t site, uint8_t lureId) {
    sSite = site;
    sLure = lureId;
    sSteps = 0;
    cacheSite(site);
    item::setHeldLure(lureId);
    sPage = Page::Closed;
}

void commitChoice() {
    uint8_t species = 0;
    uint24_t name = 0;
    const uint8_t group = static_cast<uint8_t>(item::lureTypeOf(sLure) + 1);
    uint8_t result;
    if (!LureZone::boxOfferName(LureZone::boxOfferCursor(), species, name) ||
        LureZone::boxOfferLure() != sLure ||
        LureZone::boxOfferGroup() != group) {
        result = static_cast<uint8_t>(LureZone::BoxResult::StaleOffer);
    } else {
        const LureZone::BoxOffer offer{sLure, group, LureZone::boxOfferCursor(), species};
        uint8_t slot = 255;
        // The station's own commit is the one permitted spender of its held
        // unit; any refusal restores the hold with the visit preserved.
        item::setHeldLure(LURE_NONE);
        result = static_cast<uint8_t>(LureZone::boxCommit(offer, slot));
        if (result != static_cast<uint8_t>(LureZone::BoxResult::Stored))
            item::setHeldLure(sLure);
    }
    FxReadCounter::transitionCurrent();
    sPendingResult = result;
    if (result == static_cast<uint8_t>(LureZone::BoxResult::Stored)) clearActive();
    sPage = Page::Closed;
}

uint8_t progressPhase() {
    if (sSteps >= sReady) return static_cast<uint8_t>(Phase::Ready);
    if (sSteps >= sTracks) return static_cast<uint8_t>(Phase::Tracks);
    return static_cast<uint8_t>(Phase::Baited);
}

} // namespace

void reset() { applySnapshot(0, 0); }

void capture(uint8_t &identity, uint8_t &steps) {
    identity = sSite == NO_SITE ? 0 : static_cast<uint8_t>((sSite << 5) | (sLure + 1));
    steps = sSite == NO_SITE ? 0 : sSteps;
}

void restore(uint8_t identity, uint8_t steps) { applySnapshot(identity, steps); }

uint8_t phase(uint8_t siteId) {
    if (siteId >= SITE_COUNT) return static_cast<uint8_t>(Phase::Invalid);
    if (sSite == NO_SITE) return static_cast<uint8_t>(Phase::Empty);
    if (siteId != sSite) return static_cast<uint8_t>(Phase::Busy);
    return progressPhase();
}

uint8_t activeSite() { return sSite; }
uint8_t activeLure() { return sLure; }
uint8_t activeSteps() { return sSteps; }
bool active() { return sSite != NO_SITE; }
// LS4 pocketProps adoption: frame 4 empty, 5 baited, 6 tracks, 7 ready.
uint8_t boxFrame() {
    if (sSite == NO_SITE) return 4;
    return static_cast<uint8_t>(4 + progressPhase());
}

void onManualStep() {
    if (sSite == NO_SITE || sSteps >= sReady) return;
    ++sSteps;
}

void open(uint8_t siteId) {
    sPendingResult = LureZone::BOX_RESULT_NONE;
    if (siteId >= SITE_COUNT) return;
    sOpenSite = siteId;
    if (sSite != NO_SITE) {
        if (sSite != siteId) return;
        if (sSteps < sReady) {
            sPage = Page::Status;
            return;
        }
        if (!LureZone::openStationOffers(sLure)) return;
        LureZone::setBoxOfferCursor(0);
        sPage = Page::Reveal;
        return;
    }
    // LS1/LS3 reduced fixture path: choose the first compatible lure stack.
    // LS6 owns the full picker/status copy and station-specific groups.
    uint8_t id = 0;
    for (; id < STATION_LURE_MAX; ++id)
        if (player.inventory.lures[id] != 0) break;
    if (id == STATION_LURE_MAX) return;
    const item::ItemName name = item::itemNameAddr(item::ItemKind::Lure, id);
    worldOverlayRows.lure.id[0] = id;
    worldOverlayRows.lure.parts[0] = name.parts;
    worldOverlayRows.lure.name[0][0] = name.part[0];
    worldOverlayRows.lure.name[0][1] = name.part[1];
    FxReadCounter::transitionExact(name.parts);
    sPage = Page::Place;
}

bool openOverlay() { return sPage != Page::Closed; }

void close() { sPage = Page::Closed; }

void withdraw() {
    clearActive();
    close();
}

void input(uint8_t buttons) {
    if (sPage == Page::Closed) return;
    const uint8_t a = LureZone::PICKER_BTN_A;
    const uint8_t b = LureZone::PICKER_BTN_B;
    if (sPage == Page::Place) {
        if (buttons & b) close();
        else if (buttons & a) place(sOpenSite, worldOverlayRows.lure.id[0]);
    } else if (sPage == Page::Status) {
        if (buttons & b) close();
        else if (buttons & a) sPage = Page::WithdrawConfirm;
    } else if (sPage == Page::Reveal) {
        if (buttons & b) close();
        else if (buttons & LureZone::PICKER_BTN_UP)
            sPage = Page::WithdrawConfirm;
        else if (buttons & a) {
            sPage = Page::Choice;
            LureZone::setBoxOfferCursor(0);
        }
    } else if (sPage == Page::WithdrawConfirm) {
        if (buttons & b)
            sPage = sSteps >= sReady ? Page::Reveal : Page::Status;
        else if (buttons & a) withdraw();
    } else if (sPage == Page::Choice) {
        if (buttons & b) close();
        else if (buttons & LureZone::PICKER_BTN_UP) {
            if (LureZone::boxOfferCursor() > 0)
                LureZone::setBoxOfferCursor(static_cast<uint8_t>(LureZone::boxOfferCursor() - 1));
        } else if (buttons & LureZone::PICKER_BTN_DOWN) {
            if (LureZone::boxOfferCursor() < 2)
                LureZone::setBoxOfferCursor(static_cast<uint8_t>(LureZone::boxOfferCursor() + 1));
        } else if (buttons & a) {
            sPage = Page::Confirm;
        }
    } else if (sPage == Page::Confirm) {
        if (buttons & b) sPage = Page::Choice;
        else if (buttons & a) commitChoice();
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
