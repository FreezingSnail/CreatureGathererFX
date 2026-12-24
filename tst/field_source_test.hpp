#pragma once

#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
#include "src/FXDataFake.hpp"
#include "../src/GameState.hpp"
#include "../src/engine/world/FieldSource.hpp"
#include "../src/engine/world/LureStation.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/creature/LevelCurve.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/lib/ReadData.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"
#include <string.h>


namespace field_source_test_detail {

uint8_t hostSlot = 1;
uint8_t hostRngCalls = 0;
uint8_t hostRngLower = 0xFF;
uint8_t hostRngUpper = 0xFF;
uint8_t hostRng(uint8_t lower, uint8_t upper) {
    ++hostRngCalls;
    hostRngLower = lower;
    hostRngUpper = upper;
    return hostSlot;
}
void resetHostRng() {
    hostRngCalls = 0;
    hostRngLower = 0xFF;
    hostRngUpper = 0xFF;
}
uint8_t lureCount(uint8_t id) {
    return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
}
void addLure(uint8_t id, uint8_t count) {
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, id, count);
}

void resetAll() {
    flashFakeReset();
    storeFresh();
    player = Player();
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    FieldSource::reset();
    LureStation::reset();
    LureZone::closePicker();
    LureZone::clear();
    dialogMenu.clear();
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState = GameState();
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((7U << 8) | 64U);
    for (uint8_t i = 0; i < 6 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    worldInteractionFake::reset();
}

void faceField() {
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::RIGHT);
}

uint8_t occupiedRecords() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id != 255) ++count;
    }
    return count;
}

void bareSave() {
    SaveFile state = {};
    memset(state.partySlots, 255, 3);
    saveBegin();
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i)
        saveStepAdvance(state);
}

void fieldRequest(uint8_t source) {
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Field);
    worldInteractionFake::requestA = source;
}

void worldAFrame() {
    worldInteractionFake::pressedA = true;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pressedA = false;
}

// Existing transaction cases press A through both the new preview and its
// confirmation. Preview-specific cases use worldAFrame() directly.
void freshFrame() {
    worldAFrame();
    if (FieldSource::outcome() == FieldSource::Preview) worldAFrame();
}

} // namespace field_source_test_detail

inline void FieldSourceSuite(TestRunner &runner) {
    using namespace field_source_test_detail;
    TestSuite suite("Field source fossil direct result");
    Test test("FF-2 field source fossil consumer");

    // Preview is read-only. B declines a sampled fossil without storing it;
    // the same preview can instead be accepted with a fresh A.
    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 2;
    FieldSource::setRngForTest(hostRng);
    FxReadCounter::resetFrame();
    worldAFrame();
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Preview),
                "fossil action opens a preview");
    test.assert(FieldSource::previewSpecies(), static_cast<uint8_t>(15),
                "preview identifies the sampled fossil");
    test.assert(occupiedRecords(), static_cast<uint8_t>(0),
                "preview stores no fossil");
    test.assert(journalCount(), static_cast<uint16_t>(0),
                "preview writes no journal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                "preview reads only source definition and offer row");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = 0;
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Closed),
                "fresh B declines the fossil preview");
    test.assert(occupiedRecords(), static_cast<uint8_t>(0),
                "declined fossil is not stored");
    test.assert(journalCount(), static_cast<uint16_t>(0),
                "decline writes no journal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "decline frame performs no data reads");

    resetAll();
    addLure(item::lureId(1, 2), 1);
    faceField();
    fieldRequest(1);
    hostSlot = 1;
    FieldSource::setRngForTest(hostRng);
    worldAFrame();
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Preview),
                "fishing action opens a preview");
    test.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(1),
                "fishing preview spends no lure");
    test.assert(occupiedRecords(), static_cast<uint8_t>(0),
                "fishing preview stores no creature");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = 0;
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Closed),
                "fresh B declines the fishing preview");
    test.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(1),
                "declining fishing preserves the selected lure");
    test.assert(occupiedRecords(), static_cast<uint8_t>(0),
                "declining fishing stores nothing");

    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 2;
    FieldSource::setRngForTest(hostRng);
    worldAFrame();
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Preview),
                "accepted sample begins on a preview");
    worldAFrame();
    test.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Stored),
                "fresh A accepts the preview");
    test.assert(occupiedRecords(), static_cast<uint8_t>(1),
                "accept stores exactly one fossil");
    test.assert(journalCount(), static_cast<uint16_t>(1),
                "accept publishes one store record");

    // Success: the first fresh A samples a preview; the helper's next fresh A
    // accepts it, builds a box-compatible record and opens the result page.
    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 2; // fixture fossil row slot 2 -> species 15
    FieldSource::setRngForTest(hostRng);
    FxReadCounter::resetFrame();
    freshFrame();
    test.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "fossil success outcome");
    test.assert(FieldSource::dialogOpen(), true, "outcome page open");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                "fixture reads the definition and table row, local mask is free");
    test.assert(FxReadCounter::markUpdate(), true,
                "field transition leaves zero update reads");
    StoreRecord stored = {};
    test.assert(storeRead(0, stored), true, "stored record readable");
    test.assert(stored.id, static_cast<uint8_t>(15), "selected species stored");
    test.assert(stored.exp, levelExpThreshold(4), "empty party clamps to min level 4");
    test.assert(stored.attackMask, readCreatureMask(15), "attack mask matches box encoding");
    test.assert(stored.hpEncoded, static_cast<uint8_t>(0), "full HP encoding");
    test.assert(stored.reserved[0] | stored.reserved[1] | stored.reserved[2],
                static_cast<uint8_t>(0), "reserved bytes zero");
    test.assert(occupiedRecords(), static_cast<uint8_t>(1), "one record stored");
    test.assert(player.party[0].occupied(), false, "field never installs a party member");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 0),
                static_cast<uint8_t>(0), "fossil consumes no bag item");
    test.assert(FLAG_BIT_ARRAY[0], static_cast<uint8_t>(0), "no flag set");
    test.assert(gameState.playerLocation, static_cast<uint16_t>((7U << 8) | 64U),
                "field does not move the player");
    test.assert(dialogMenu.peek(), false, "outcome is its own fixed page");

    // Fresh B while the outcome page is open must neither open the root menu
    // nor dismiss/re-trigger the field source.
    const uint8_t runBeforeB = worldInteractionFake::readCount;
    const uint16_t scriptsBeforeB = worldInteractionFake::runCount;
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    worldInteractionFake::pressedA = false;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), false,
                "fresh B cannot open root menu over outcome page");
    test.assert(collectionMenuWorldPage(), CollectionPage::Closed,
                "root menu stays closed over outcome page");
    test.assert(FieldSource::dialogOpen(), true,
                "fresh B does not dismiss outcome page");
    test.assert(worldInteractionFake::readCount, runBeforeB,
                "fresh B reads no script");
    test.assert(worldInteractionFake::runCount, scriptsBeforeB,
                "fresh B does not re-trigger source");
    test.assert(occupiedRecords(), static_cast<uint8_t>(1),
                "fresh B stores nothing");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "fresh B blocked frame reads no metadata");
    worldInteractionFake::pickerButtons = 0;

    // World freezes while the page is open: held direction/fresh A-off frame
    // reads nothing and cannot trigger another source roll or step.
    const uint8_t searchesBefore = worldInteractionFake::readCount;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "frozen outcome frame reads no metadata");
    test.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "outcome persists while no fresh A arrives");
    test.assert(worldInteractionFake::readCount, searchesBefore,
                "frozen page does not rerun the script");
    test.assert(occupiedRecords(), static_cast<uint8_t>(1),
                "held frame stores nothing");

    // Fresh A dismisses the page once; the dismissing edge never triggers a
    // second field action on the same frame.
    freshFrame();
    test.assert(FieldSource::dialogOpen(), false, "fresh A dismisses the page");
    test.assert(worldInteractionFake::readCount, searchesBefore,
                "dismiss frame does not rerun the script");
    test.assert(occupiedRecords(), static_cast<uint8_t>(1),
                "dismiss frame stores nothing");

    // Repeatable on the next fresh A; party average clamps to level_max 6.
    player.party[0].id = 0;
    player.party[0].level = 10;
    faceField();
    fieldRequest(0);
    FxReadCounter::resetFrame();
    freshFrame();
    test.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "repeat fossil scan stores again");
    test.assert(occupiedRecords(), static_cast<uint8_t>(2),
                "repeat scan adds one stable slot");
    StoreRecord second = {};
    storeRead(1, second);
    test.assert(second.id, static_cast<uint8_t>(15), "repeat species roll");
    test.assert(second.exp, levelExpThreshold(6), "party average clamps to max level 6");
    FieldSource::dismiss();
    faceField();
    fieldRequest(0);

    // CollectionFull refusal: 128 occupied slots, no write, full page.
    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 0;
    FieldSource::setRngForTest(hostRng);
    StoreRecord fill = {};
    fill.id = 0;
    fill.exp = 27;
    fill.attackMask = 2;
    uint8_t fillSlot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        test.assert(storeAdd(fill, fillSlot), true, "fill collection");
        if ((i & 15) == 15) bareSave();
    }
    FxReadCounter::resetFrame();
    freshFrame();
    test.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::CollectionFull),
                "full collection reports full page");
    test.assert(occupiedRecords(), static_cast<uint8_t>(STORE_CAPACITY),
                "full refusal keeps collection size");
    test.assert(journalCount(), static_cast<uint16_t>(0),
                "full refusal writes no journal");
    test.assert(FLAG_BIT_ARRAY[0], static_cast<uint8_t>(0), "full refusal sets no flag");

    // JournalBlocked refusal: 16 pending writes, refusing page, no store
    // change; after SAVE the same source retries and stores one record.
    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 1; // fossil row slot 1 -> species 14
    FieldSource::setRngForTest(hostRng);
    StoreRecord filler = {};
    filler.id = 0;
    filler.exp = 27;
    filler.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.assert(storeWrite(i, filler), true, "pending filler write");
    test.assert(journalCount(), static_cast<uint16_t>(16), "journal full at 16 pending");
    FxReadCounter::resetFrame();
    freshFrame();
    test.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::JournalBlocked),
                "journal blockade reports save-retry page");
    test.assert(journalCount(), static_cast<uint16_t>(16),
                "journal refusal writes nothing");
    test.assert(occupiedRecords(), static_cast<uint8_t>(16),
                "journal refusal stores nothing");
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) SaveController::advance();
    test.assert(journalCount(), static_cast<uint16_t>(0), "SAVE drains the journal");
    FieldSource::dismiss();
    faceField();
    fieldRequest(0);
    freshFrame();
    test.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "retry after SAVE stores");
    StoreRecord retried = {};
    storeRead(16, retried);
    test.assert(retried.id, static_cast<uint8_t>(14), "retry species slot 1");
    test.assert(retried.exp, levelExpThreshold(4), "retry clamped level 4");
    test.assert(occupiedRecords(), static_cast<uint8_t>(17), "retry adds one record");

    suite.addTest(test);

    Test fish("FF-3 fishing bait tier and refund");
    // Missing water lure: one def read, need-lure page, no roll/store/bag
    // change; non-water lures do not satisfy the check.
    resetAll();
    addLure(item::lureId(0, 2), 3); // spirit lures are ignored
    addLure(item::lureId(2, 2), 2); // wind lures are ignored
    addLure(item::lureId(3, 1), 4); // earth lures are ignored
    faceField();
    fieldRequest(1);
    hostSlot = 1;
    resetHostRng();
    FieldSource::setRngForTest(hostRng);
    FxReadCounter::resetFrame();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::NeedLure),
                "missing water lure shows need-lure page");
    fish.assert(FieldSource::dialogOpen(), true, "need-lure page is open");
    fish.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "missing lure reads only the def");
    fish.assert(FxReadCounter::markUpdate(), true,
                "missing lure def read declared transition");
    fish.assert(hostRngCalls, static_cast<uint8_t>(0),
                "missing lure draws no RNG");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(0),
                "missing lure stores nothing");
    fish.assert(journalCount(), static_cast<uint16_t>(0),
                "missing lure writes no journal");
    fish.assert(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(3),
                "missing lure keeps spirit stack");
    fish.assert(lureCount(item::lureId(2, 2)), static_cast<uint8_t>(2),
                "missing lure keeps wind stack");
    fish.assert(lureCount(item::lureId(3, 1)), static_cast<uint8_t>(4),
                "missing lure keeps earth stack");
    fish.assert(FLAG_BIT_ARRAY[0], static_cast<uint8_t>(0),
                "missing lure sets no flag");
    // Fresh B cannot dismiss the missing-lure page or open the root menu.
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = 0;
    fish.assert(collectionMenuWorldOpen(), false,
                "fresh B cannot open menu over need-lure page");
    fish.assert(FieldSource::dialogOpen(), true,
                "fresh B keeps need-lure page");
    fish.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "blocked need-lure frame zero reads");
    freshFrame(); // fresh A dismisses only
    fish.assert(FieldSource::dialogOpen(), false,
                "fresh A dismisses need-lure page");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(0),
                "dismiss stores nothing");

    // Tier selection: highest-tier water lure wins (5 -> 4 -> 3) while other
    // lure types are ignored; each row resolves its own species at the
    // clamped level, draws one bounded 0..9 roll, and consumes exactly one
    // lure unit.
    resetAll();
    addLure(item::lureId(1, 0), 1); // water crude (id 3)
    addLure(item::lureId(1, 1), 1); // water fine (id 4)
    addLure(item::lureId(1, 2), 1); // water pure (id 5)
    addLure(item::lureId(0, 2), 5); // higher non-water stack ignored
    hostSlot = 1;
    FieldSource::setRngForTest(hostRng);

    faceField();
    fieldRequest(1);
    resetHostRng();
    FxReadCounter::resetFrame();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "tier2 cast stores");
    fish.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                "fixture reads the definition and table row, local mask is free");
    fish.assert(FxReadCounter::markUpdate(), true,
                "fish cast leaves zero update reads");
    fish.assert(hostRngCalls, static_cast<uint8_t>(1),
                "fish cast draws once");
    fish.assert(hostRngLower, static_cast<uint8_t>(0),
                "fish roll lower bound 0");
    fish.assert(hostRngUpper, static_cast<uint8_t>(9),
                "fish roll upper bound 9");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                "tier2 cast consumes water pure");
    fish.assert(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(1),
                "tier2 cast keeps lower water tiers");
    fish.assert(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(5),
                "fish cast ignores other lure types");
    StoreRecord rec = {};
    storeRead(0, rec);
    fish.assert(rec.id, static_cast<uint8_t>(18),
                "tier2 row species from slot 1");
    fish.assert(rec.exp, levelExpThreshold(4),
                "empty party clamps to row min level 4");
    fish.assert(rec.attackMask, readCreatureMask(18),
                "fish record attack mask matches box");
    fish.assert(rec.hpEncoded, static_cast<uint8_t>(0),
                "fish record full HP encoding");
    fish.assert(player.party[0].occupied(), false,
                "fish never installs a party member");
    fish.assert(gameState.playerLocation,
                static_cast<uint16_t>((7U << 8) | 64U),
                "fish does not move player");

    // Modal freeze while the fishing outcome page is open.
    const uint8_t readsBeforeModal = worldInteractionFake::readCount;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "fish outcome persists while frozen");
    fish.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "frozen fish page zero reads");
    fish.assert(worldInteractionFake::readCount, readsBeforeModal,
                "frozen fish page reruns no script");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(1),
                "frozen fish page stores nothing");
    freshFrame(); // fresh A dismiss
    fish.assert(FieldSource::dialogOpen(), false, "fresh A dismisses fish page");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(1),
                "fish dismiss stores nothing");

    // Tier1 selection at party average level 5 (in-range, no clamp).
    player.party[0].id = 0;
    player.party[0].level = 5;
    faceField();
    fieldRequest(1);
    resetHostRng();
    FxReadCounter::resetFrame();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "tier1 cast stores");
    fish.assert(hostRngCalls, static_cast<uint8_t>(1),
                "tier1 cast draws once");
    fish.assert(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(0),
                "tier1 cast consumes water fine");
    fish.assert(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(1),
                "tier1 cast keeps water crude");
    storeRead(1, rec);
    fish.assert(rec.id, static_cast<uint8_t>(17),
                "tier1 row species from slot 1");
    fish.assert(rec.exp, levelExpThreshold(5),
                "party average level 5 resolves in row range");
    FieldSource::dismiss();

    // Tier0 selection with high-level party clamps to row max 6.
    player.party[0].level = 10;
    faceField();
    fieldRequest(1);
    resetHostRng();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "tier0 cast stores");
    fish.assert(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(0),
                "tier0 cast consumes water crude");
    storeRead(2, rec);
    fish.assert(rec.id, static_cast<uint8_t>(6),
                "tier0 row species from slot 1");
    fish.assert(rec.exp, levelExpThreshold(6),
                "high party average clamps to row max level 6");
    fish.assert(hostRngUpper, static_cast<uint8_t>(9),
                "every cast roll upper bound 9");
    FieldSource::dismiss();

    // No water lure left: missing page, no roll/store, repeatable source
    // still refuses cleanly.
    resetHostRng();
    faceField();
    fieldRequest(1);
    FxReadCounter::resetFrame();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::NeedLure),
                "exhausted water lures need-lure page");
    fish.assert(hostRngCalls, static_cast<uint8_t>(0),
                "exhausted lures draw no RNG");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(3),
                "exhausted lures store nothing");
    FieldSource::dismiss();

    // RNG slot 9 is accepted from the 0..9 range.
    addLure(item::lureId(1, 2), 1);
    hostSlot = 9;
    faceField();
    fieldRequest(1);
    resetHostRng();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "slot9 cast stores");
    fish.assert(hostRngLower, static_cast<uint8_t>(0),
                "slot9 roll lower bound 0");
    fish.assert(hostRngUpper, static_cast<uint8_t>(9),
                "slot9 roll upper bound 9");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                "slot9 cast consumes its water lure");
    storeRead(3, rec);
    fish.assert(rec.id, static_cast<uint8_t>(24),
                "slot9 selects final tier2 row slot");
    fish.assert(rec.exp, levelExpThreshold(6),
                "slot9 cast clamps high party to max level 6");
    FieldSource::dismiss();

    // CollectionFull refusal: exact highest-tier lure restored, collection
    // and other bag stacks unchanged, full page.
    resetAll();
    addLure(item::lureId(1, 0), 2);
    addLure(item::lureId(1, 1), 1);
    addLure(item::lureId(1, 2), 2);
    addLure(item::lureId(0, 2), 3);
    StoreRecord fullFill = {};
    fullFill.id = 0;
    fullFill.exp = 27;
    fullFill.attackMask = 2;
    uint8_t fullSlot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        fish.assert(storeAdd(fullFill, fullSlot), true, "fill fish collection");
        if ((i & 15) == 15) bareSave();
    }
    faceField();
    fieldRequest(1);
    hostSlot = 1;
    FieldSource::setRngForTest(hostRng);
    resetHostRng();
    FxReadCounter::resetFrame();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::CollectionFull),
                "fish full collection reports full page");
    fish.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                "fixture reads the definition and table row, local mask is free");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(STORE_CAPACITY),
                "fish full refusal keeps collection size");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(2),
                "fish full refusal restores exact tier2 lure");
    fish.assert(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(1),
                "fish full refusal keeps tier1 lure");
    fish.assert(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(2),
                "fish full refusal keeps tier0 lure");
    fish.assert(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(3),
                "fish full refusal keeps other lure stack");
    fish.assert(journalCount(), static_cast<uint16_t>(0),
                "fish full refusal writes no journal");
    fish.assert(FLAG_BIT_ARRAY[0], static_cast<uint8_t>(0),
                "fish full refusal sets no flag");
    FieldSource::dismiss();

    // JournalBlocked refusal: exact highest-tier lure restored, journal and
    // collection unchanged; SAVE drains then retry stores and spends one.
    resetAll();
    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 2);
    addLure(item::lureId(1, 2), 1);
    StoreRecord pendingFiller = {};
    pendingFiller.id = 0;
    pendingFiller.exp = 27;
    pendingFiller.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        fish.assert(storeWrite(i, pendingFiller), true, "fish pending filler");
    fish.assert(journalCount(), static_cast<uint16_t>(16),
                "fish journal full at 16 pending");
    faceField();
    fieldRequest(1);
    hostSlot = 1;
    FieldSource::setRngForTest(hostRng);
    resetHostRng();
    FxReadCounter::resetFrame();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::JournalBlocked),
                "fish journal refusal reports save-retry page");
    fish.assert(journalCount(), static_cast<uint16_t>(16),
                "fish journal refusal writes nothing");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(16),
                "fish journal refusal stores nothing");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(1),
                "fish journal refusal restores exact tier2 lure");
    fish.assert(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(2),
                "fish journal refusal keeps tier1 lure");
    fish.assert(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(1),
                "fish journal refusal keeps tier0 lure");
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i)
        SaveController::advance();
    fish.assert(journalCount(), static_cast<uint16_t>(0),
                "fish SAVE drains journal");
    FieldSource::dismiss();
    player.party[0].id = 0;
    player.party[0].level = 1; // average 1 clamps to min level 4
    faceField();
    fieldRequest(1);
    resetHostRng();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "fish retry after SAVE stores");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                "fish retry consumes exact highest-tier lure");
    fish.assert(lureCount(item::lureId(1, 1)), static_cast<uint8_t>(2),
                "fish retry keeps lower tier lure");
    storeRead(16, rec);
    fish.assert(rec.id, static_cast<uint8_t>(18),
                "fish retry stores tier2 row species");
    fish.assert(rec.exp, levelExpThreshold(4),
                "fish retry clamps to min level 4");
    fish.assert(occupiedRecords(), static_cast<uint8_t>(17),
                "fish retry adds one record");
    fish.assert(hostRngLower, static_cast<uint8_t>(0),
                "fish retry roll lower bound 0");
    fish.assert(hostRngUpper, static_cast<uint8_t>(9),
                "fish retry roll upper bound 9");

    // Held station bait is never consumed by fishing: a held-only water stack
    // refuses with NeedLure and keeps the active visit; with one extra raw unit
    // fishing spends that unit and preserves the held one and site progress.
    resetAll();
    addLure(item::lureId(1, 2), 1);
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    fish.assert(LureStation::activeSite(), static_cast<uint8_t>(0),
                "held lure reserves station site 0");
    fish.assert(LureStation::activeLure(), item::lureId(1, 2),
                "held lure is the water tier-2 stack");
    fish.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure,
                                              item::lureId(1, 2)),
                static_cast<uint8_t>(0), "held water lure is not spendable");
    faceField();
    fieldRequest(1);
    resetHostRng();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::NeedLure),
                "fishing refuses to consume the held lure");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(1),
                "held-only lure stays in raw total");
    fish.assert(LureStation::active(), true, "held visit survives fishing refusal");
    fish.assert(item::heldLure(), item::lureId(1, 2), "held lure stays held");
    FieldSource::dismiss();

    addLure(item::lureId(1, 2), 1);
    faceField();
    fieldRequest(1);
    resetHostRng();
    freshFrame();
    fish.assert(FieldSource::outcome(),
                static_cast<uint8_t>(FieldSource::Stored),
                "fishing spends the extra spendable water lure");
    fish.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(1),
                "held water lure remains after fishing");
    fish.assert(item::heldLure(), item::lureId(1, 2),
                "station still holds its lure after fishing");
    fish.assert(LureStation::activeSite(), static_cast<uint8_t>(0),
                "active station site survives fishing");
    fish.assert(LureStation::activeSteps(), static_cast<uint8_t>(0),
                "station step count survives fishing");
    FieldSource::dismiss();
    LureStation::withdraw();

    suite.addTest(fish);

    Test regress("FF-7 field reload persistence and box/gather regression");
    // Reload persistence: fossil + fish direct results and the post-fish bag
    // survive an explicit WORLDS save and simulated RAM reboot through the real
    // v3 checkpoint path; the field outcome does not persist as an open page.
    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 2; // fixture fossil row slot 2 -> species 15
    FieldSource::setRngForTest(hostRng);
    freshFrame();
    regress.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Stored),
                   "reload fixture fossil stores");
    FieldSource::dismiss();
    addLure(item::lureId(1, 0), 2);
    addLure(item::lureId(1, 2), 1);
    addLure(item::lureId(0, 2), 3);
    hostSlot = 1; // fixture fish tier2 row slot 1 -> species 18
    faceField();
    fieldRequest(1);
    FxReadCounter::resetFrame();
    freshFrame();
    regress.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Stored),
                   "reload fixture fish stores");
    regress.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                   "reload fish consumes tier2");
    regress.assert(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(2),
                   "reload fish keeps lower tier");
    regress.assert(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(3),
                   "reload fish keeps other lure type");
    FieldSource::dismiss();
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 1024 &&
                             gameState.state == GameState_t::SAVING; ++frame)
        SaveController::advance();
    regress.assert(gameState.state, GameState_t::WORLD,
                   "reload checkpoint completes");
    const uint16_t savedLocation = gameState.playerLocation;
    player = Player();
    item::inventoryClear(player.inventory);
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    FieldSource::reset();
    dialogMenu.clear();
    regress.assert(SaveController::load(), true, "reload checkpoint loads");
    regress.assert(gameState.playerLocation, savedLocation,
                   "reload restores location");
    regress.assert(FieldSource::dialogOpen(), false,
                   "reload leaves no open field outcome page");
    regress.assert(lureCount(item::lureId(1, 2)), static_cast<uint8_t>(0),
                   "reload restores spent water tier2 stack");
    regress.assert(lureCount(item::lureId(1, 0)), static_cast<uint8_t>(2),
                   "reload restores lower water stack");
    regress.assert(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(3),
                   "reload restores other lure stack");
    StoreRecord reloadedFossil = {};
    StoreRecord reloadedFish = {};
    regress.assert(storeRead(0, reloadedFossil), true, "reload restores fossil record");
    regress.assert(reloadedFossil.id, static_cast<uint8_t>(15),
                   "reload keeps fossil species");
    regress.assert(reloadedFossil.exp, levelExpThreshold(4),
                   "reload keeps fossil clamped level");
    regress.assert(storeRead(1, reloadedFish), true, "reload restores fish record");
    regress.assert(reloadedFish.id, static_cast<uint8_t>(18),
                   "reload keeps fish species");
    regress.assert(reloadedFish.exp, levelExpThreshold(4),
                   "reload keeps fish clamped level");
    regress.assert(player.party[0].occupied(), false,
                   "reload keeps party empty (field never installs)");
    regress.assert(occupiedRecords(), static_cast<uint8_t>(2),
                   "reload restores both field records");

    // Box regression: after a field direct result, a normal lure box exchange
    // still spends exactly one selected lure and stores its generated offer,
    // leaving the field record intact.
    resetAll();
    faceField();
    fieldRequest(0);
    hostSlot = 2;
    FieldSource::setRngForTest(hostRng);
    freshFrame();
    regress.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Stored),
                   "box fixture fossil stores");
    FieldSource::dismiss();
    const uint24_t savedBase = fxDataFake::dataBase;
    uint8_t savedBytes[sizeof(fxDataFake::dataBytes)];
    memcpy(savedBytes, fxDataFake::dataBytes, sizeof(savedBytes));
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t triples[15] = {0, 3, 6, 9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9};
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3; // generated shared offer level
    addLure(item::lureId(0, 2), 1);
    LureZone::boxReset();
    uint8_t boxSlot = 255;
    const LureZone::BoxResult boxResult = LureZone::boxCommit(
        LureZone::BoxOffer{item::lureId(0, 2), 1, 0, LureZone::BOX_NO_SPECIES},
        boxSlot);
    regress.assert(static_cast<uint8_t>(boxResult),
                   static_cast<uint8_t>(LureZone::BoxResult::Stored),
                   "normal box exchange still stores");
    regress.assert(boxSlot, static_cast<uint8_t>(1),
                   "normal box exchange uses next stable slot");
    regress.assert(lureCount(item::lureId(0, 2)), static_cast<uint8_t>(0),
                   "normal box exchange spends one selected lure");
    StoreRecord boxed = {};
    StoreRecord fieldRecord = {};
    regress.assert(storeRead(1, boxed), true, "normal box record readable");
    regress.assert(boxed.id, static_cast<uint8_t>(9), "normal box stores offer species");
    regress.assert(boxed.exp, levelExpThreshold(3), "normal box stores offer level");
    regress.assert(storeRead(0, fieldRecord), true, "field record still readable");
    regress.assert(fieldRecord.id, static_cast<uint8_t>(15),
                   "normal box leaves field record intact");
    regress.assert(occupiedRecords(), static_cast<uint8_t>(2),
                   "field plus box records coexist");
    fxDataFake::dataBase = savedBase;
    memcpy(fxDataFake::dataBytes, savedBytes, sizeof(savedBytes));

    // Gather regression: an active lure-zone deposit and its decay state
    // survive a field action untouched.
    resetAll();
    LureZone::deposit(LureZone::lureId(1, 0));
    const uint8_t gatherCharge = LureZone::charge();
    faceField();
    fieldRequest(0);
    hostSlot = 2;
    FieldSource::setRngForTest(hostRng);
    freshFrame();
    regress.assert(FieldSource::outcome(), static_cast<uint8_t>(FieldSource::Stored),
                   "gather fixture fossil stores");
    FieldSource::dismiss();
    regress.assert(LureZone::active(), true,
                   "field leaves gather lure zone active");
    regress.assert(LureZone::id(), LureZone::lureId(1, 0),
                   "field leaves gather lure id unchanged");
    regress.assert(LureZone::charge(), gatherCharge,
                   "field leaves gather lure charge unchanged");
    regress.assert(LureZone::tableOffset(), static_cast<uint8_t>(1),
                   "field leaves gather lure type offset unchanged");
    LureZone::clear();

    suite.addTest(regress);
    runner.addTestSuite(suite);
}
