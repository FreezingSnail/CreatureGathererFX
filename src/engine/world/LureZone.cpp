#include "LureZone.hpp"

#include "../menu/InventoryMenu.hpp"

#include "Chunk.hpp"
#include "LureStation.hpp"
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

// One shared world-overlay row page (A16). Defined here because the host
// world-test binary links this unit but not the menu renderer; the root
// menu's BAG page overlays the same 41 bytes. See InventoryMenu.hpp.
WorldOverlayRows worldOverlayRows;
static_assert(LureZone::PICKER_ROWS == 5,
              "lure picker row cache is sized for five visible rows");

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
uint8_t gPickerMask = 0xFF;
// LS6 station session identity (placement list or ready offers): sentinel
// 0xFF = ordinary box preview/selection. Never both modes at once.
constexpr uint8_t STATION_NONE = 0xFF;
uint8_t gStationSite = STATION_NONE;
uint8_t gStationRow = 0;
__attribute__((always_inline)) inline uint8_t lureTypeOf(uint8_t id) {
    return static_cast<uint8_t>((id * 86u) >> 8);
}
// Visible picker rows live in the shared world-overlay page; the picker's
// cursor/window/count stay here so closing another overlay cannot move them.

// P10 modal preview state. Offer rows (species, name address, capped width)
// and the level/lure-name snapshot are cached on offer entry only.
uint8_t gBoxPage = static_cast<uint8_t>(LureZone::BoxPage::Picker);
uint8_t gOfferLure = 0;
uint8_t gOfferCursor = 0;
uint8_t gOfferSpecies[LureZone::BOX_OFFER_CHOICES];
uint24_t gOfferName[LureZone::BOX_OFFER_CHOICES];
uint8_t gBoxResult = static_cast<uint8_t>(LureZone::BoxResult::Stored);
#if defined(TEST) || defined(FX_READ_COUNTER)
// LS6 retired the picker result word; the typed result stays in gBoxResult/
// gPendingResult. Only host/device fixtures read resultFlash().
bool gResultFlash = false;
#endif
// P11: the starter picker flag and the one-shot commit result World consumes
// to dispatch the authored chosen/refused global (0xFF = no pending result).
bool gPickerStarter = false;
uint8_t gPendingResult = LureZone::BOX_RESULT_NONE;



// Exactly-once guard: one successful commit per preview session. A second
// commit in the same session refuses without spending (the modal box flow
// confirms one choice, then closes); boxReset() (also called by
// openPicker) starts a new session. Refusals never set the guard, so the
// same offer can be retried after SAVE.
bool gBoxDone = false;

// One shared byte-read expansion for the offer reads in boxCommit and
// enterOffers (each inline FxRead::bytes expansion costs ~25B at -Os).
__attribute__((noinline)) void readBytes(uint24_t address, uint8_t *destination,
                                         size_t length) {
    FxRead::bytes(address, destination, length);
}

// Scans the filtered, spendable lure stacks by ascending id once; updates
// gPickerCount, fills the visible window rows and returns the two name-table
// lookups resolved per visible row so the caller can declare its transition.
uint8_t refreshPickerRows() {
#if defined(TEST) || defined(FX_READ_COUNTER)
    uint8_t reads = 0;
#endif
    for (uint8_t row = 0; row < LureZone::PICKER_ROWS; ++row)
        worldOverlayRows.lure.parts[row] = 0;
    uint8_t count = 0;
    uint8_t row = 0;
    uint8_t mask = gPickerMask;
    for (uint8_t type = 0, base = 0; type < 8; ++type, base += 3, mask >>= 1) {
        if ((mask & 1) == 0) continue;
        for (uint8_t id = base; id < static_cast<uint8_t>(base + 3); ++id) {
            if (item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, id) == 0)
                continue;
            if (count >= gPickerWindow && row < LureZone::PICKER_ROWS) {
                const uint8_t tier = static_cast<uint8_t>(id - base);
                worldOverlayRows.lure.id[row] = id;
                worldOverlayRows.lure.parts[row] = 2;
                worldOverlayRows.lure.name[row][0] = FxRead::indexed24(
                    LureTierNames::LureTierNames, tier);
                worldOverlayRows.lure.name[row][1] = FxRead::indexed24(
                    LureTypeNames::LureTypeNames, type);
#if defined(TEST) || defined(FX_READ_COUNTER)
                reads = static_cast<uint8_t>(reads + 2);
#endif
                ++row;
            }
            ++count;
        }
    }
    gPickerCount = count;
#if defined(TEST) || defined(FX_READ_COUNTER)
    return reads;
#else
    return 0;
#endif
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
    if (gLureId == LURE_NONE) return;
    if (gLureCharge > 0) --gLureCharge;
    // Expiry clears the id so the zone reverts to the base table.
    if (gLureCharge == 0) gLureId = LURE_NONE;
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

uint24_t stationGatherHint() { return lureTextIntroGather; }

void boxReset() {
    gBoxDone = false;
    gStationSite = STATION_NONE;
}

BoxResult boxCommit(BoxOffer offer, uint8_t &slotOut) {
    const uint8_t lure = offer.lureItemId;
    const uint8_t group = offer.group;
    const uint8_t choice = offer.choice;
    uint8_t species;
    uint8_t offerLevel;
    slotOut = 255;
    if (lure == BOX_FIELD_LURE) {
        species = group;
        offerLevel = choice;
    } else {
        if (lure >= item::LURE_COUNT || choice >= BOX_OFFER_CHOICES ||
            group >= BOX_OFFER_GROUPS)
            return BoxResult::InvalidOffer;
        if (gBoxDone) return BoxResult::AlreadyStored;
        if (group == BOX_GROUP_STARTER && storePartySlot(0) != 255)
            return BoxResult::NoPartyVacancy;
        if (gStationSite != STATION_NONE) {
            if (group == BOX_GROUP_STARTER) return BoxResult::InvalidOffer;
            uint8_t triple[BOX_OFFER_CHOICES];
            LureStation::groupTriple(gStationRow,
                                     static_cast<uint8_t>(group - 1), triple);
            species = triple[choice];
            readBytes(Rewards::offerLevel, &offerLevel, 1);
        } else {
            uint8_t offers[BOX_OFFER_GROUPS * BOX_OFFER_CHOICES + 1];
            readBytes(Rewards::offerSpecies, offers, sizeof(offers));
            species = offers[group * BOX_OFFER_CHOICES + choice];
            offerLevel = offers[sizeof(offers) - 1];
        }
        if (offer.species != BOX_NO_SPECIES && offer.species != species)
            return BoxResult::StaleOffer;
        if (item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                          lure) == 0)
            return BoxResult::NoLure;
        --player.inventory.lures[lure];
    }
    StoreRecord record = {};
    record.id = species;
    record.exp = levelExpThreshold(offerLevel);
    record.attackMask = readCreatureMask(species);
    const StoreAddResult added = storeAddDetailed(record, slotOut);
    if (added != StoreAddResult::Stored) {
        if (lure != BOX_FIELD_LURE) ++player.inventory.lures[lure];
        return static_cast<BoxResult>(added);
    }
    if (lure != BOX_FIELD_LURE) {
        gBoxDone = true;
        const uint8_t slot = slotOut;
        if (offer.group == BOX_GROUP_STARTER) {
            Creature &lead = player.party[0];
            lead.load(record);
            player.creatureHPs[0] = lead.hp;
            storeAssign(0, slot, lead.hp);
        }
    }
    return BoxResult::Stored;
}

namespace {
__attribute__((noinline)) void openPickerCommon(bool starter, uint8_t mask) {
    boxReset();
    gPickerStarter = starter;
    gPendingResult = BOX_RESULT_NONE;
#if defined(TEST) || defined(FX_READ_COUNTER)
    gResultFlash = false;
#endif
    gPickerOpen = true;
    gPickerMask = mask;
    gBoxPage = static_cast<uint8_t>(BoxPage::Picker);
    gPickerCursor = 0;
    gPickerWindow = 0;
    refreshPickerRows();
    FxReadCounter::transitionCurrent();
}
} // namespace

void openPicker() { openPickerCommon(false, 0xFF); }

void openPickerStarter() { openPickerCommon(true, 0xFF); }

void openStationPicker(uint8_t site, uint8_t row, uint8_t typeMask) {
    openPickerCommon(false, typeMask);
    gStationSite = site;
    gStationRow = row;
}

void setBoxOfferCursor(uint8_t cursor) { gOfferCursor = cursor; }

void closePicker() {
    gPickerOpen = false;
    gPickerStarter = false;
}

// P10: cache the three offers for the cursor lure. The group is derived
// from the selected lure (type + 1; P09 groups 1..4). Each preview entry
// resets the box session (boxReset below; openPicker also resets). The
// offer bytes and the three species
// names are the only FX reads, declared at this transition. The name-cache
// step is one shared noinline body: the loop must not unroll three copies
// of the indexed24 lookup into pickerInput (measured 468B for enterOffers).
namespace {

__attribute__((noinline)) void cacheOfferNames() {
    uint24_t *name = gOfferName;
    for (uint8_t i = 0; i < BOX_OFFER_CHOICES; ++i)
        *name++ = readCreatureNameAddress(gOfferSpecies[i]);
}

void loadOffers(uint8_t group) {
    gStationSite = STATION_NONE;
    readBytes(Rewards::offerSpecies +
                  static_cast<uint8_t>(group * BOX_OFFER_CHOICES),
              gOfferSpecies, BOX_OFFER_CHOICES);
    cacheOfferNames();
    FxReadCounter::transitionExact(4);
}

void enterOffers() {
    // Cursor is clamped inside the count by clampPicker/openPicker, so
    // only the empty bag needs its own guard here.
    if (gPickerCount == 0) return;
    const uint8_t row =
        static_cast<uint8_t>(gPickerCursor - gPickerWindow);
    const uint8_t itemId = worldOverlayRows.lure.id[row];
    // One box session per preview entry (refusals never set the guard, so
    // a refusal retry re-entering here starts clean).
    boxReset();
    gOfferLure = itemId;
    gOfferCursor = 0;
    const uint8_t type = lureTypeOf(itemId);
    const uint8_t group =
        gPickerStarter ? BOX_GROUP_STARTER : static_cast<uint8_t>(type + 1);
    if (!gPickerStarter && type >= 4) {
        // No generated offer group exists for lure types 4..7.
        gBoxResult = static_cast<uint8_t>(BoxResult::InvalidOffer);
#if defined(TEST) || defined(FX_READ_COUNTER)
        gResultFlash = true;
#endif
        return;
    }
    loadOffers(group);
    gBoxPage = static_cast<uint8_t>(BoxPage::Offers);
}

// P10: confirm spends through the P09 transaction exactly once.
void confirmBox() {
    const BoxOffer offer{gOfferLure, boxOfferGroup(), gOfferCursor,
                         gOfferSpecies[gOfferCursor]};
    uint8_t slot;
    const BoxResult result = boxCommit(offer, slot);
    FxReadCounter::transitionCurrent();
    gPendingResult = static_cast<uint8_t>(result);
    gBoxResult = gPendingResult;
#if defined(TEST) || defined(FX_READ_COUNTER)
    gResultFlash = true;
#endif
    gBoxPage = static_cast<uint8_t>(BoxPage::Picker);
}

} // namespace

bool openStationOffers(uint8_t row, uint8_t site, uint8_t lureId) {
    if (lureId >= item::LURE_COUNT) return false;
    const uint8_t type = lureTypeOf(lureId);
    if (type >= 4) return false;
    boxReset();
    gPickerStarter = false;
    gOfferLure = lureId;
    gOfferCursor = 0;
    LureStation::groupTriple(row, type, gOfferSpecies);
    if (gOfferSpecies[0] == 0xFF) {
        FxReadCounter::transitionCurrent();
        return false;
    }
    cacheOfferNames();
    gStationSite = site;
    gStationRow = row;
    gBoxPage = static_cast<uint8_t>(BoxPage::Offers);
    FxReadCounter::transitionCurrent();
    return true;
}

bool pickerInput(uint8_t buttons) {
    if (!gPickerOpen) return false;
    const BoxPage page = static_cast<BoxPage>(gBoxPage);
#if defined(TEST) || defined(FX_READ_COUNTER)
    if (page == BoxPage::Picker && gResultFlash && buttons != 0)
        gResultFlash = false; // any fresh edge dismisses the result word
#endif
    if (buttons & PICKER_BTN_B) {
        // Page order Picker<Offers<Confirm: B steps back exactly one.
        if (page == BoxPage::Picker)
            closePicker();
        else
            gBoxPage = static_cast<uint8_t>(static_cast<uint8_t>(page) - 1);
        return false;
    }
    if (buttons & PICKER_BTN_A) {
        if (page == BoxPage::Picker) {
            if (gStationSite != STATION_NONE) {
                if (gPickerCount != 0) {
                    const uint8_t row =
                        static_cast<uint8_t>(gPickerCursor - gPickerWindow);
                    LureStation::placeSelected(gStationSite, gStationRow,
                                               worldOverlayRows.lure.id[row]);
                }
                closePicker();
            } else {
                enterOffers();
            }
        } else if (page == BoxPage::Offers) {
            gBoxPage = static_cast<uint8_t>(BoxPage::Confirm);
        } else {
            confirmBox();
        }
    } else if (buttons & (PICKER_BTN_UP | PICKER_BTN_DOWN)) {
        uint8_t &cursor =
            page == BoxPage::Offers ? gOfferCursor : gPickerCursor;
        const uint8_t limit =
            page == BoxPage::Offers ? BOX_OFFER_CHOICES : gPickerCount;
        if (buttons & PICKER_BTN_UP) {
            if (cursor > 0) --cursor;
        } else if (static_cast<uint8_t>(cursor + 1) < limit) {
            ++cursor;
        }
        if (page == BoxPage::Picker) {
            const uint8_t before = gPickerWindow;
            clampPicker();
            if (before != gPickerWindow) {
                FxReadCounter::transitionExact(refreshPickerRows());
            }
        }
    }
    return false;
}

bool pickerFeedback() { return false; }

BoxPage boxPage() { return static_cast<BoxPage>(gBoxPage); }

bool boxOfferRow(uint8_t row, uint8_t &species, uint24_t &name, uint8_t &width) {
    if (row >= BOX_OFFER_CHOICES || gOfferName[row] == 0) return false;
    species = gOfferSpecies[row];
    name = gOfferName[row];
    width = readCreatureNameWidth(species);
    return true;
}

bool boxOfferName(uint8_t row, uint8_t &species, uint24_t &name) {
    // Internal invariant: callers pass a clamped cursor or loop row 0..2.
    species = gOfferSpecies[row];
    name = gOfferName[row];
    return name != 0;
}

uint8_t boxOfferCursor() { return gOfferCursor; }
uint8_t boxOfferLure() { return gOfferLure; }
uint8_t boxOfferGroup() {
    return gPickerStarter ? BOX_GROUP_STARTER
                          : static_cast<uint8_t>(lureTypeOf(gOfferLure) + 1);
}

BoxResult boxResult() { return static_cast<BoxResult>(gBoxResult); }
bool resultFlash() {
#if defined(TEST) || defined(FX_READ_COUNTER)
    return gResultFlash;
#else
    return false;
#endif
}
uint8_t takePendingResult() {
    const uint8_t result = gPendingResult;
    gPendingResult = BOX_RESULT_NONE;
    return result;
}
uint8_t pickerCount() { return gPickerCount; }
uint8_t pickerCursor() { return gPickerCursor; }
uint8_t pickerWindow() { return gPickerWindow; }

bool pickerRow(uint8_t row, uint8_t &id, uint8_t &parts, uint24_t &name0,
               uint24_t &name1) {
    if (row >= PICKER_ROWS || worldOverlayRows.lure.parts[row] == 0)
        return false;
    id = worldOverlayRows.lure.id[row];
    parts = worldOverlayRows.lure.parts[row];
    name0 = worldOverlayRows.lure.name[row][0];
    name1 = worldOverlayRows.lure.name[row][1];
    return true;
}

// The boot intro card and the short-message toast are retired at P10 to
// reclaim flash for the wired box flow (the P11 scripted opening replaces
// the card). The API stays as inert stubs so the sketch boot seam and host
// fixtures keep compiling; introActive() is constantly false, so the world
// input branch and overlay intro/message draws are eliminated at link time.
void showIntro() {}
void dismissIntro() {}
bool introActive() { return false; }
void introInput(uint8_t) {}

} // namespace LureZone
