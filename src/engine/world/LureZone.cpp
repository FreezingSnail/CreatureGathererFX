#include "LureZone.hpp"

#include "Chunk.hpp"
#include "../../GameState.hpp"
#include "../../player/Player.hpp"
#include "../../save/Compaction.hpp"
#include "../../creature/LevelCurve.hpp"
#include "../../lib/ReadData.hpp"
#include "../../item/ItemNames.hpp"
#include "../../lib/FxRead.hpp"
#include "../../fxdata.h"

extern GameState gameState;
extern Player player;

namespace {
uint8_t gLureId = LureZone::LURE_NONE;
uint8_t gLureCharge = 0;
uint16_t gLureZoneChunk = LureZone::NO_CHUNK;

// Material picker and message state. The cursor/window mirror the shared
// ListView contract without pulling its module into the world-test binary.
bool gPickerOpen = false;
uint8_t gPickerCount = 0;
uint8_t gPickerCursor = 0;
uint8_t gPickerWindow = 0;
bool gPickerFeedback = false;
uint8_t gPickerRowId[LureZone::PICKER_ROWS];
uint8_t gPickerRowParts[LureZone::PICKER_ROWS];
uint24_t gPickerRowName[LureZone::PICKER_ROWS][2];

uint24_t gMessageAddr = 0;
uint8_t gMessageWidth = 0;
uint8_t gMessageTimer = 0;

bool gIntroActive = false;

// Exactly-once guard: one successful commit per preview session. A second
// commit in the same session refuses without spending (the modal box flow
// confirms one choice, then closes); boxReset() (also called by
// openPicker) starts a new session. Refusals never set the guard, so the
// same offer can be retried after SAVE.
bool gBoxDone = false;

// Lures precede consumables in inventoryNthNonZero, so the lure-only list is
// that walk with non-lure kinds skipped.
uint8_t lureCount(const item::Inventory &inv) {
    uint8_t total = 0;
    for (uint8_t n = 0;; ++n) {
        item::ItemKind kind;
        uint8_t id;
        if (!item::inventoryNthNonZero(inv, n, kind, id)) break;
        if (kind == item::ItemKind::Lure) ++total;
    }
    return total;
}

bool lureNth(const item::Inventory &inv, uint8_t n, uint8_t &idOut) {
    for (uint8_t k = 0;; ++k) {
        item::ItemKind kind;
        uint8_t id;
        if (!item::inventoryNthNonZero(inv, k, kind, id)) return false;
        if (kind != item::ItemKind::Lure) continue;
        if (n-- == 0) {
            idOut = id;
            return true;
        }
    }
}

// Returns the name-table lookups this window resolved (a lure name is two
// parts) so the caller can declare its transition.
uint8_t refreshPickerRows() {
    uint8_t reads = 0;
    for (uint8_t row = 0; row < LureZone::PICKER_ROWS; ++row) {
        gPickerRowId[row] = 0;
        gPickerRowParts[row] = 0;
        gPickerRowName[row][0] = 0;
        gPickerRowName[row][1] = 0;
        const uint8_t nth = static_cast<uint8_t>(gPickerWindow + row);
        if (nth >= gPickerCount) continue;
        uint8_t id;
        if (!lureNth(player.inventory, nth, id)) continue;
        const item::ItemName name = item::itemNameAddr(item::ItemKind::Lure, id);
        reads = static_cast<uint8_t>(reads + name.parts);
        gPickerRowId[row] = id;
        gPickerRowParts[row] = name.parts;
        gPickerRowName[row][0] = name.part[0];
        gPickerRowName[row][1] = name.part[1];
    }
    return reads;
}

// Keeps the cursor inside the list and the window following the cursor.
void clampPicker() {
    if (gPickerCount == 0) {
        gPickerCursor = 0;
        gPickerWindow = 0;
        return;
    }
    if (gPickerCursor >= gPickerCount) gPickerCursor = static_cast<uint8_t>(gPickerCount - 1);
    if (gPickerCursor < gPickerWindow) gPickerWindow = gPickerCursor;
    else if (gPickerCursor >= static_cast<uint8_t>(gPickerWindow + LureZone::PICKER_ROWS))
        gPickerWindow = static_cast<uint8_t>(gPickerCursor - LureZone::PICKER_ROWS + 1);
}
} // namespace

namespace LureZone {

void clear() {
    gLureId = LURE_NONE;
    gLureCharge = 0;
    gLureZoneChunk = NO_CHUNK;
}

void deposit(uint8_t id) {
    if (id == LURE_NONE) {
        clear();
        return;
    }
    gLureId = id;
    gLureCharge = lureChargeOf(lureTier(id));
    gLureZoneChunk = Chunk::chunkOfLocation(gameState.playerLocation);
}

void onStep() {
    if (gMessageTimer) --gMessageTimer;
    if (gLureId == LURE_NONE) return;
    if (gLureCharge > 0) --gLureCharge;
    // Expiry clears the id so the zone reverts to the base table.
    if (gLureCharge == 0) {
        gLureId = LURE_NONE;
        showMessage(lureTextExpired, 50, 40);
    }
}

bool active() { return gLureId != LURE_NONE; }
uint8_t id() { return gLureId; }
uint8_t charge() { return gLureCharge; }
uint16_t zoneChunk() { return gLureZoneChunk; }

uint8_t tableOffset() {
    return active() ? lureType(gLureId) : INERT_OFFSET;
}

item::Inventory &inventory() { return player.inventory; }

bool pickerOpen() { return gPickerOpen; }

void boxReset() { gBoxDone = false; }

BoxResult boxCommit(const BoxOffer &offer, uint8_t &slotOut) {
    const uint8_t lure = offer.lureItemId;
    const uint8_t group = offer.group;
    const uint8_t choice = offer.choice;
    slotOut = 255;
    if (lure >= item::LURE_COUNT || choice >= BOX_OFFER_CHOICES ||
        group * BOX_OFFER_CHOICES + choice >=
            BOX_OFFER_GROUPS * BOX_OFFER_CHOICES)
        return BoxResult::InvalidOffer;
    if (gBoxDone) return BoxResult::AlreadyStored;
    // The confirmed (lure, group, choice) triple is the identity: the
    // species and level are re-derived from the generated tables below and
    // the previewed species snapshot is revalidated against them, so a
    // stale preview can never store a different species. (The starter
    // group is stage-selected, not lure-derived; P10 derives each regular
    // group from the selected lure type.)
    // The store party slot is the vacancy authority (P01 invariant: a live
    // vacancy publishes 255 here and an occupied slot names its record).
    if (group == BOX_GROUP_STARTER && storePartySlot(0) != 255)
        return BoxResult::NoPartyVacancy;
    // All FX reads happen before the spend, at this transition only. One
    // read covers the offer triples and the shared level byte that follows
    // them (Rewards::offerLevel immediately after offerSpecies). The stored
    // species is the actual generated byte for the confirmed (group,
    // choice), never a stale preview snapshot.
    uint8_t offers[BOX_OFFER_GROUPS * BOX_OFFER_CHOICES + 1];
    FxRead::bytes(Rewards::offerSpecies, offers, sizeof(offers));
    const uint8_t species = offers[group * BOX_OFFER_CHOICES + choice];
    if (offer.species != BOX_NO_SPECIES && offer.species != species)
        return BoxResult::StaleOffer;
    StoreRecord record = {};
    record.id = species;
    record.exp = levelExpThreshold(offers[sizeof(offers) - 1]);
    record.attackMask = readCreatureMask(species);
    // hpEncoded stays 0 from the zero-init: legacy full-HP encoding.
    // The synchronous exchange: take exactly one unit, one storeAdd, and
    // restore that exact unit on refusal. Nothing else runs in between.
    // The lure id was bounds-checked above, so the bag byte is direct.
    uint8_t &lureCount = player.inventory.lures[lure];
    if (lureCount == 0) return BoxResult::NoLure;
    --lureCount;
    const StoreAddResult added = storeAddDetailed(record, slotOut);
    if (added != StoreAddResult::Stored) {
        ++lureCount;
        // InvalidRecord (the generated species byte was the tombstone)
        // folds into InvalidOffer; the other values align by design.
        return added == StoreAddResult::InvalidRecord
            ? BoxResult::InvalidOffer
            : static_cast<BoxResult>(added);
    }
    gBoxDone = true;
    const uint8_t slot = slotOut;
    if (group == BOX_GROUP_STARTER) {
        // First member only, installed after the store write succeeds.
        Creature &lead = player.party[0];
        lead.load(record);
        player.creatureHPs[0] = lead.hp;
        storeAssign(0, slot, lead.hp);
    }
    return BoxResult::Stored;
}

void openPicker() {
    boxReset();
    gPickerOpen = true;
    gPickerFeedback = false;
    gPickerCursor = 0;
    gPickerWindow = 0;
    gPickerCount = lureCount(player.inventory);
    FxReadCounter::transitionExact(refreshPickerRows());
}

void closePicker() {
    gPickerOpen = false;
    gPickerFeedback = false;
}

bool pickerDeposit() {
    if (!gPickerOpen || gPickerCount == 0 || gPickerCursor >= gPickerCount) return false;
    uint8_t itemId;
    if (!lureNth(player.inventory, gPickerCursor, itemId)) return false;
    if (!item::inventoryTake(player.inventory, item::ItemKind::Lure, itemId, 1)) return false;
    // Convert the inventory lure id (type * 3 + tier) into the zone encoding.
    deposit(lureId(item::lureTypeOf(itemId), item::lureTierOf(itemId)));
    // Close-on-success (design §4.2): the spend ends picker input before
    // World dispatches the deposit global, so the closing picker resolves
    // no further rows (the next open refreshes them). The count is RAM
    // only and stays accurate for callers reading it after the close.
    gPickerCount = lureCount(player.inventory);
    closePicker();
    return true;
}

bool pickerInput(uint8_t buttons) {
    if (!gPickerOpen) return false;
    if (buttons & PICKER_BTN_B) {
        closePicker();
        return false;
    }
    if (buttons & PICKER_BTN_A) {
        return pickerDeposit();
    }
    if (buttons & PICKER_BTN_UP) {
        if (gPickerCursor > 0) --gPickerCursor;
        gPickerFeedback = false;
        const uint8_t before = gPickerWindow;
        clampPicker();
        // Only a scrolled window changes which lure names are visible; an
        // in-window cursor move keeps the cache and reads nothing.
        if (before != gPickerWindow)
            FxReadCounter::transitionExact(refreshPickerRows());
    } else if (buttons & PICKER_BTN_DOWN) {
        if (static_cast<uint8_t>(gPickerCursor + 1) < gPickerCount) ++gPickerCursor;
        gPickerFeedback = false;
        const uint8_t before = gPickerWindow;
        clampPicker();
        if (before != gPickerWindow)
            FxReadCounter::transitionExact(refreshPickerRows());
    }
    return false;
}

bool pickerFeedback() { return gPickerFeedback; }
uint8_t pickerCount() { return gPickerCount; }
uint8_t pickerCursor() { return gPickerCursor; }
uint8_t pickerWindow() { return gPickerWindow; }

bool pickerRow(uint8_t row, uint8_t &id, uint8_t &parts, uint24_t &name0,
               uint24_t &name1) {
    if (row >= PICKER_ROWS || gPickerRowParts[row] == 0) return false;
    id = gPickerRowId[row];
    parts = gPickerRowParts[row];
    name0 = gPickerRowName[row][0];
    name1 = gPickerRowName[row][1];
    return true;
}

void showMessage(uint24_t text, uint8_t width, uint8_t steps) {
    gMessageAddr = text;
    gMessageWidth = width;
    gMessageTimer = steps;
}

bool messageActive() { return gMessageTimer != 0 && gMessageAddr != 0; }
uint24_t messageAddr() { return gMessageAddr; }
uint8_t messageWidth() { return gMessageWidth; }

void showIntro() { gIntroActive = true; }
void dismissIntro() { gIntroActive = false; }
bool introActive() { return gIntroActive; }

void introInput(uint8_t buttons) {
    if (buttons & (PICKER_BTN_UP | PICKER_BTN_DOWN | PICKER_BTN_A | PICKER_BTN_B))
        gIntroActive = false;
}

} // namespace LureZone
