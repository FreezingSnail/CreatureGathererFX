#pragma once

#include <stdint.h>

#include "../../item/Inventory.hpp"
#include "../../item/ItemIds.hpp"
#include "../../lib/uint24.h"
#include "../../save/Compaction.hpp"

// Overworld lure state for the M2/M3 lure-zone slice. Plain file statics keep
// the deposit charge, selected lure id, owning chunk, the material picker, and
// the world inventory out of WorldTransient, so the mode overlay does not grow.
// StepEvent drives decay and Encounter reads tableOffset() for lure-biased
// table selection.
namespace LureZone {

enum class BoxResult : uint8_t;

constexpr uint8_t LURE_NONE = 0xFF;
// Encounter::select() sentinel: no active lure, use the zone's base table.
constexpr uint8_t INERT_OFFSET = 0xFF;
constexpr uint16_t NO_CHUNK = 0xFFFF;

// A lure id packs the type (low two bits, the table selector) and the tier
// (charge class) so a single byte travels through the inventory item id.
constexpr uint8_t lureId(uint8_t type, uint8_t tier) {
    return static_cast<uint8_t>((type & 0x03u) | (tier << 2));
}
constexpr uint8_t lureType(uint8_t id) { return id & 0x03u; }
constexpr uint8_t lureTier(uint8_t id) { return static_cast<uint8_t>(id >> 2); }

// Deposit charge (in steps) per tier. Forward the authored item model so the
// zone charge tracks item::lureChargeOf (16/32/64) instead of a separate scale.
constexpr uint8_t lureChargeOf(uint8_t tier) {
    return item::lureChargeOf(tier < 2 ? tier : 2);
}

// Reset the zone to inert.
void clear();

// Deposit a lure: sets the id, its tier charge, and the current player chunk
// that owns the zone. A LURE_NONE id clears instead.
void deposit(uint8_t id);

// One overworld step: decay the charge by one, clearing the lure on expiry.
void onStep();

bool active();
uint8_t id();
uint8_t charge();
// The owning chunk recorded at deposit; NO_CHUNK while inert.
uint16_t zoneChunk();
// Lure type (0..3) while active, INERT_OFFSET otherwise.
uint8_t tableOffset();

// The one Player-owned world inventory. World deposits, the material picker
// and the v3 save snapshot all read this single bag.
item::Inventory &inventory();

// --- Material picker ------------------------------------------------------
// The picker lives over the world: up to five visible rows filtered to
// ItemKind::Lure, resolved itemNameAddr caches filled on open and scroll only.
constexpr uint8_t PICKER_ROWS = 5;

constexpr uint8_t PICKER_BTN_UP = 1u << 0;
constexpr uint8_t PICKER_BTN_DOWN = 1u << 1;
constexpr uint8_t PICKER_BTN_A = 1u << 2;
constexpr uint8_t PICKER_BTN_B = 1u << 3;

bool pickerOpen();
// LS6 empty-compatible-list hint address (generated LureText GATHER copy).
uint24_t stationGatherHint();
void openPicker();
// P11 starter choice: opens the same picker/preview/confirm flow but the
// offered group is the generated starter triple (group 0) instead of the
// selected lure's type + 1. Confirm still spends exactly one unit of the
// previewed lure through the P09 boxCommit; a starter installs party slot 1.
void openPickerStarter();
// LS6 station placement list: reuse the existing picker modal/list
// presentation filtered by the station's compatible lure-type mask. Returns
// the compatible lure count; pickerInput A places the selected lure through
// LureStation and closes, B cancels without reserving.
void openStationPicker(uint8_t site, uint8_t row, uint8_t typeMask);
// LS6 station-ready offer cache: populate the existing three-row offer cache
// from the station row's generated group triple at the ready-entry transition.
// Reuses the picker's cache and boxCommit path (which revalidates the station
// row mapping when the session was opened by a station).
bool openStationOffers(uint8_t row, uint8_t site, uint8_t lureId);
uint8_t boxOfferRoute();
uint8_t boxOfferDrawCursor();
uint8_t boxOfferDrawReward();
BoxResult drawStationReward(uint8_t route, uint8_t lureId, uint8_t choice);
void setBoxOfferCursor(uint8_t cursor);
void closePicker();
// Freeze-world input while the modal box flow is open (P10). Page order is
// picker -> offers -> confirm. A on the picker sets the cursor lure for
// preview (no spend); A on offers opens confirmation; a fresh A on confirm
// calls boxCommit exactly once and returns to the picker with the one-shot
// result state set (resultFlash()). Any fresh button edge on the
// picker clears the flash (a stored flash also resets the box session for
// the next preview); B on the picker closes to the world. Preview,
// scrolling, cancellation and held buttons spend nothing. There is no
// deposit dispatch: the old picker-spend path is replaced (P10).
bool pickerInput(uint8_t buttons);
bool pickerFeedback();

// --- Modal box preview pages (P10) ----------------------------------------
enum class BoxPage : uint8_t { Picker, Offers, Confirm };
BoxPage boxPage();
// The lure chosen for preview, its derived offer group (lure type + 1),
// and the cached offer identity. Row data is false outside the three
// offer rows (0..2). Species/level/name addresses are cached on offer
// entry; steady frames and views read no FX metadata.
bool boxOfferRow(uint8_t row, uint8_t &species, uint24_t &name, uint8_t &width);
// Lean view form used by the renderer (width resolved from species).
bool boxOfferName(uint8_t row, uint8_t &species, uint24_t &name);
uint8_t boxOfferCursor();
uint8_t boxOfferLure();
uint8_t boxOfferGroup();
BoxResult boxResult();
// True while the last commit's result state is pending dismissal.
bool resultFlash();
// P11 transition hand-off: the BoxResult of the last confirmed commit, or
// BOX_RESULT_NONE when no commit has run since the previous take. World
// consumes it once to dispatch the authored chosen/refused global, then
// closes the picker. Direct LureZone callers (P10 tests) may ignore it.
constexpr uint8_t BOX_RESULT_NONE = 0xFF;
uint8_t takePendingResult();
uint8_t pickerCount();
uint8_t pickerCursor();
uint8_t pickerWindow();
// Cached visible row; returns false when the row has no lure entry.
bool pickerRow(uint8_t row, uint8_t &id, uint8_t &parts, uint24_t &name0,
               uint24_t &name1);

// --- Box exchange transaction (P09, input-independent) --------------------
// One confirmed box choice exchanges exactly one lure unit for one stored
// creature. The caller (P10 preview UI / P11 script wiring) supplies the
// confirmed offer identity; this interface owns no input device. Preview,
// scrolling and cancellation never call boxCommit and spend nothing.
//
// Groups index the generated Rewards::offerSpecies triples: 0 is the starter
// triple, 1..4 are lure types 0..3. Choice indexes the triple (0..2).
// `species` is the previewed species snapshot; BOX_NO_SPECIES means no
// snapshot, so the species is derived from (group, choice) at commit.
constexpr uint8_t BOX_GROUP_STARTER = 0;
constexpr uint8_t BOX_OFFER_GROUPS = 5;
constexpr uint8_t BOX_OFFER_CHOICES = 3;
constexpr uint8_t BOX_NO_SPECIES = 0xFF;

// Stored/CollectionFull/JournalBlocked intentionally mirror
// StoreAddResult values 0/2/3 so the refusal mapping is a single cast.
enum class BoxResult : uint8_t {
    Stored = 0,       // lure spent once, creature stored at slotOut
    InvalidOffer,     // lure/group/choice outside the generated offer space
    CollectionFull,   // 128 slots occupied; SAVE cannot free space
    JournalBlocked,   // journal pressure; SAVE and retry the same offer
    AlreadyStored,    // a commit already succeeded this preview session
    NoLure,           // the named lure is absent at commit
    StaleOffer,       // preview identity no longer matches the actual offer
    NoPartyVacancy,   // starter commit while party slot 1 is occupied
};

struct BoxOffer {
    uint8_t lureItemId; // item::lureId(type, tier) spent on success
    uint8_t group;      // BOX_GROUP_STARTER or lureType + 1
    uint8_t choice;     // 0..2 within the group triple
    uint8_t species;    // previewed species, or BOX_NO_SPECIES
};
// FF-2/FF-3 field direct result sentinel in BoxOffer.lureItemId (0xFF is
// already LureZone's no-lure sentinel): group=species, choice=level and
// species carries an optional real lure id to spend/restore (BOX_NO_SPECIES
// for no lure); normal lure/offer validation still applies to every real id.
constexpr uint8_t BOX_FIELD_LURE = 0xFF;

// Clear the exactly-once guard so a new preview session may commit again.
// openPicker() calls this; a refused commit never sets the guard, so the
// same offer can be retried after SAVE without a reset.
void boxReset();

// Atomically spend one unit of offer.lureItemId for the offered species:
// revalidates indices, the previewed species snapshot,
// starter vacancy and bag quantity, reads the actual species/level/mask,
// then takes one unit and calls storeAddDetailed exactly once. Any refusal
// restores the exact unit and leaves bag, records, slots, HP and flags
// unchanged; slotOut is 255 on refusal (the stored species is the record
// at slotOut). On success a starter (group 0) is also installed into party
// slot 1 from the returned slot; later recruits stay in the collection.
// No save, callback or success event happens inside the transaction (P11
// owns the chosen dispatch).
BoxResult boxCommit(BoxOffer offer, uint8_t &slotOut);



// --- Boot intro card (retired at P10, inert stubs) --------------------------
// Formerly a six-line card frozen over the world at wedge boot; retired to
// reclaim flash for the wired box flow. P11 owns the scripted opening.
void showIntro();
void dismissIntro();
bool introActive();
void introInput(uint8_t buttons);

// Draws the picker and any active message; defined in LureZoneView.cpp so the
// host/world suites do not pull the Arduboy renderer.
void drawOverlay();

} // namespace LureZone
