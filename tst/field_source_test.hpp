#pragma once

#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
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
#include "../src/plants/PlantGamestate.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"
#include <string.h>


namespace field_source_test_detail {

uint8_t hostSlot = 1;
uint8_t hostRng(uint8_t, uint8_t) { return hostSlot; }

void resetAll() {
    flashFakeReset();
    storeFresh();
    player = Player();
    plants = PlantGameState{};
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

void freshFrame() {
    worldInteractionFake::pressedA = true;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pressedA = false;
}

} // namespace field_source_test_detail

inline void FieldSourceSuite(TestRunner &runner) {
    using namespace field_source_test_detail;
    TestSuite suite("Field source fossil direct result");
    Test test("FF-2 field source fossil consumer");

    // Success: one fresh-A Field request reads 4B def + 12B row (fixture),
    // rolls the species, builds a box-compatible record at the clamped level,
    // stores through storeAddDetailed and opens one frozen outcome page.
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
                "def and row reads counted");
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

    // Fishing def is not resolved in the fossil-only FF-2 slice: one def read,
    // no row, no roll, no store record, no page.
    FxReadCounter::resetFrame();
    resetAll();
    faceField();
    fieldRequest(1);
    FieldSource::setRngForTest(hostRng);
    freshFrame();
    test.assert(FieldSource::dialogOpen(), false, "fish source has no FF-2 page");
    test.assert(occupiedRecords(), static_cast<uint8_t>(0), "fish source stores nothing");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "fish path reads only the def");
    test.assert(FxReadCounter::markUpdate(), true, "fish def read declared transition");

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
    runner.addTestSuite(suite);
}
