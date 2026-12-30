#pragma once

#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
#include "src/FXDataFake.hpp"
#include "../src/GameState.hpp"
#include "../src/engine/world/FieldSource.hpp"
#include "../src/engine/world/TreasureData.hpp"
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

uint8_t lureCount(uint8_t id) {
    return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
}
void addLure(uint8_t id, uint8_t count) {
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, id, count);
}

void resetAll() {
    LureZone::takeJoinedSpecies();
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
    memset(saveState.flags, 0, sizeof(saveState.flags));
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

void edge(uint8_t buttons) {
    FxReadCounter::resetFrame();
    worldInteractionFake::pickerButtons = buttons;
    worldInteractionFake::pressedA = buttons & LureZone::PICKER_BTN_A;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pressedA = false;
    worldInteractionFake::pickerButtons = 0;
}

constexpr uint8_t accept = LureZone::PICKER_BTN_A;
constexpr uint8_t cancel = LureZone::PICKER_BTN_B;
constexpr uint8_t down = LureZone::PICKER_BTN_DOWN;
constexpr uint8_t up = LureZone::PICKER_BTN_UP;

void openSource(uint8_t source) {
    faceField();
    fieldRequest(source);
    edge(accept);
}

uint8_t selected() {
    uint8_t species = 255;
    uint24_t name = 0;
    LureZone::boxOfferName(LureStation::cursor(), species, name);
    return species;
}

void preview(uint8_t source, uint8_t slot) {
    openSource(source);
    edge(accept);
    edge(accept);
    while (slot--) edge(down);
}

// Stop at the station result so the host can verify the exact refusal code.
// Device journeys exercise world dispatch and the subsequent VM dialogue.
uint8_t commit() {
    LureStation::input(accept);
    if (LureStation::page() == LureStation::Page::Reveal) LureStation::input(accept);
    return LureStation::takePendingResult();
}

} // namespace field_source_test_detail

inline void FieldSourceSuite(TestRunner &runner) {
    using namespace field_source_test_detail;
    using Page = LureStation::Page;
    using Result = LureZone::BoxResult;
    TestSuite suite("Fishing and fossil visits");
    Test test("Field picker and deterministic browsing");
    const uint8_t sponge = item::lureId(1, 2);
    const uint8_t other = item::lureId(0, 2);
    const uint8_t expected[2][4] = {
        {3,14,15,9},
        {7,18,24}
    };
    for (uint8_t source : {0, 1}) {
        resetAll();
        addLure(other, 2);
        openSource(source);
        test.assert(LureZone::pickerOpen(), true, "missing bait opens picker");
        test.assert(LureZone::pickerCount(), 0, "non-Sponge unavailable");
        edge(accept);
        test.assert(LureStation::active(), false, "cannot start empty visit");
        if (LureZone::pickerOpen()) edge(cancel);
        test.assert(occupiedRecords(), 0, "missing bait stores nothing");
        test.assert(lureCount(other), 2, "wrong lure left alone");
    }
    for (uint8_t source : {0, 1}) {
        const uint8_t count = source ? 3 : 4;
        resetAll();
        addLure(other, 2);
        addLure(sponge, 1);
        openSource(source);
        test.assert(LureZone::pickerCount(), 1, "only Sponge offered");
        edge(accept);
        test.assert(LureStation::page(), Page::Reveal, "selection immediately reveals");
        test.assert(FxReadCounter::exact(1), true, "only the selected pool is read");
        test.assert(item::heldLure(), sponge, "only selected bait held");
        test.assert(LureZone::boxOfferRoute(), LureStation::NO_ROUTE, "field has no station mark");
        test.assert(LureStation::drawAvailable(), false, "no field DRAW");
        const uint16_t location = gameState.playerLocation;
        edge(0);
        test.assert(FxReadCounter::count(), 0, "steady reveal reads nothing");
        test.assert(LureStation::page(), Page::Reveal, "held input does not confirm");
        edge(accept);
        test.assert(LureStation::page(), Page::Choice, "reveal skipped");
        edge(up);
        test.assert(selected(), expected[source][count - 1], "UP wraps to last slot");
        for (uint8_t i = 0; i <= count; ++i) {
            edge(down);
            test.assert(selected(), expected[source][i % count], "DOWN visits every authored slot and wraps");
            test.assert(FxReadCounter::markUpdate(), true, "scroll uses transition reads only");
        }
        edge(LureZone::PICKER_BTN_RIGHT);
        test.assert(LureStation::page(), Page::Choice, "field has no DRAW");
        edge(cancel);
        test.assert(LureStation::openOverlay(), false, "cancel closes visit");
        test.assert(collectionMenuWorldOpen(), false, "cancel does not leak to menu");
        test.assert(item::heldLure(), LureStation::LURE_NONE, "cancel releases lure");
        test.assert(gameState.playerLocation, location, "visit freezes movement");
        test.assert(LureZone::takeJoinedSpecies(), uint8_t(255), "cancel has no profile");
        test.assert(occupiedRecords(), 0, "cancel stores nothing");
        test.assert(journalCount(), 0, "cancel writes nothing");
        preview(source, 0);
        test.assert(selected(), expected[source][0], "no reroll on reopen");
        test.assert(commit(), static_cast<uint8_t>(Result::Stored), "one successful KEEP");
        test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE, "one-shot result");
        test.assert(LureZone::takeJoinedSpecies(), expected[source][0], "first visitor profile");
        test.assert(occupiedRecords(), 1, "one record");
        test.assert(lureCount(sponge), 0, "one Sponge spent");
        test.assert(lureCount(other), 2, "other stack unchanged");
        StoreRecord record = {};
        test.assert(storeRead(0, record), true, "record readable");
        test.assert(record.id, expected[source][0], "stores selected species");
        test.assert(record.exp, levelExpThreshold(4), "level minimum");
        test.assert(record.attackMask, readCreatureMask(record.id), "attack mask matches species");
        test.assert(record.hpEncoded, 0, "full HP");
        test.assert(record.reserved[0] | record.reserved[1] | record.reserved[2], 0, "reserved zero");
        test.assert(player.party[0].occupied(), false, "field leaves party empty");
    }
    suite.addTest(test);

    Test pools("Field bait selects the matching pool even after filtering");
    for (bool both : {false, true}) {
        resetAll();
        if (both) addLure(sponge, 1);
        addLure(13, 1);
        openSource(0);
        pools.assert(LureZone::pickerCount(), both ? 2 : 1, "only owned compatible baits");
        if (both) edge(down);
        edge(accept);
        pools.assert(item::heldLure(), 13, "second bait held");
        pools.assert(LureZone::boxOfferCount(), 1, "single visitor");
        for (uint8_t i = 0; i < 16; ++i) edge(0);
        pools.assert(LureStation::page(), Page::Choice, "one reveal interval");
        edge(down);
        pools.assert(selected(), 81, "singleton cursor stays put");
        pools.assert(commit(), static_cast<uint8_t>(Result::Stored), "one visitor committed");
        StoreRecord caught = {};
        pools.assert(storeRead(0, caught) && caught.id == 81 &&
                     caught.exp == levelExpThreshold(7), true, "second pool level and species");
        pools.assert(lureCount(13), 0, "second bait spent once");
        pools.assert(lureCount(sponge), both ? 1 : 0, "first bait unchanged");
    }
    resetAll();
    addLure(21, 1);
    preview(2, 1);
    pools.assert(LureZone::boxOfferCount(), 2, "two visitors");
    pools.assert(selected(), 102, "second visitor");
    LureZone::setBoxOfferCursor(2);
    pools.assert(commit(), static_cast<uint8_t>(Result::StaleOffer), "padding cannot be kept");
    pools.assert(lureCount(21), 1, "invalid choice costs nothing");
    resetAll();
    addLure(sponge, 1);
    openSource(0);
    edge(accept);
    for (uint8_t i = 0; i < 64; ++i) {
        pools.assert(LureStation::revealStep(), i >> 4, "reveal follows pool length");
        edge(0);
    }
    pools.assert(LureStation::page(), Page::Choice, "fourth reveal completes");
    edge(up);
    pools.assert(selected(), 9, "fourth visitor selected");
    pools.assert(commit(), static_cast<uint8_t>(Result::Stored), "fourth visitor committed");
    pools.assert(LureZone::takeJoinedSpecies(), uint8_t(9), "fourth visitor profile");
    suite.addTest(pools);

    Test refusal("Full collection and journal pressure restore bait");
    for (uint8_t source : {0, 1}) {
        for (bool full : {false, true}) {
            resetAll();
            StoreRecord fill = {};
            fill.id = 0;
            fill.exp = 27;
            fill.attackMask = 2;
            uint8_t slot = 255;
            const uint8_t records = full ? STORE_CAPACITY : 16;
            for (uint8_t i = 0; i < records; ++i) {
                refusal.assert(storeAdd(fill, slot), true, "fill collection");
                if (full && (i & 15) == 15) bareSave();
            }
            addLure(other, 2);
            addLure(sponge, 1);
            const uint8_t choice = source ? 2 : 3;
            preview(source, choice);
            refusal.assert(commit(), static_cast<uint8_t>(full ? Result::CollectionFull : Result::JournalBlocked),
                           "precise failure");
            refusal.assert(LureZone::takeJoinedSpecies(), uint8_t(255), "refusal has no profile");
            refusal.assert(item::heldLure(), LureStation::LURE_NONE, "failed visit closes");
            refusal.assert(lureCount(sponge), 1, "unspent bait");
            refusal.assert(lureCount(other), 2, "other stack intact");
            refusal.assert(occupiedRecords(), records, "no partial record");
            refusal.assert(journalCount(), full ? 0 : 16, "no partial write");
            if (full) continue;
            bareSave();
            player.party[0].id = 0;
            player.party[0].level = 20;
            preview(source, choice);
            refusal.assert(commit(), static_cast<uint8_t>(Result::Stored), "SAVE allows retry");
            StoreRecord retried = {};
            refusal.assert(storeRead(16, retried), true, "retry readable");
            refusal.assert(retried.id, expected[source][choice], "scrolled species stored");
            refusal.assert(retried.exp, levelExpThreshold(6), "maximum level clamp");
            refusal.assert(lureCount(sponge), 0, "successful retry spends once");
        }
    }
    suite.addTest(refusal);

    Test regress("Cross-source inventory and record persistence");
    resetAll();
    addLure(sponge, 3);
    LureStation::open(0);
    LureZone::pickerInput(accept);
    regress.assert(item::heldLure(), sponge, "box reserves bait");
    LureStation::input(cancel);
    LureZone::deposit(LureZone::lureId(1, 0));
    const uint8_t charge = LureZone::charge();
    for (uint8_t source : {0, 1}) {
        preview(source, 2);
        regress.assert(commit(), static_cast<uint8_t>(Result::Stored), "field can spend released bait");
    }
    regress.assert(LureZone::active(), true, "deposit remains active");
    regress.assert(LureZone::id(), LureZone::lureId(1, 0), "unchanged deposit");
    regress.assert(LureZone::charge(), charge, "unchanged charge");
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) SaveController::advance();
    player = Player();
    gameState.playerLocation = 0;
    regress.assert(SaveController::load(), true, "reload field records");
    regress.assert(lureCount(sponge), 1, "changed bag persists");
    regress.assert(LureStation::active(), false, "no active visit on reload");
    for (uint8_t source : {0, 1}) {
        StoreRecord record = {};
        regress.assert(storeRead(source, record), true, "record persists");
        regress.assert(record.id, expected[source][2], "species persists");
        regress.assert(record.exp, levelExpThreshold(4), "level persists");
        regress.assert(record.attackMask, readCreatureMask(record.id), "mask persists");
    }
    resetAll();
    addLure(sponge, 1);
    preview(0, 2);
    regress.assert(commit(), static_cast<uint8_t>(Result::Stored), "field before ordinary box");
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

    suite.addTest(regress);

    // Check the packed lookup against the original save order and rewards.
    Test chests("Every chest ID resolves its coordinate and reward");
    resetAll();
    memset(saveState.flags, 0, sizeof(saveState.flags));
    chests.assert(FieldSource::tryChest(0), false, "non-chest tile opens nothing");
    chests.assert(FieldSource::chestOpened(0), false, "non-chest tile is not opened");
    chests.assert(FieldSource::tryChest(72u | (133u << 8)), false,
                  "Salvage Hold chest still dispatches its Hook script");
    constexpr uint8_t chestRows = sizeof(treasureData) / sizeof(treasureData[0]);
    for (uint8_t i = 0; i < chestRows; ++i) {
        const uint16_t tile = static_cast<uint16_t>(
            pgm_read_byte(&treasureData[i][0]) |
            (static_cast<uint16_t>(pgm_read_byte(&treasureData[i][1])) << 8));
        const uint8_t reward = pgm_read_byte(&treasureData[i][2]);
        chests.assert(FieldSource::chestOpened(tile), false, "chest starts unopened");
        FxReadCounter::resetFrame();
        chests.assert(FieldSource::tryChest(tile), true, "chest coordinate found");
        chests.assert(FxReadCounter::exact(1) && FxReadCounter::markUpdate(), true,
                      "one declared chest interaction read");
        chests.assert(progressBit(CHEST_BIT_BASE + i), true, "original chest save bit");
        chests.assert(FieldSource::outcome(),
                      static_cast<uint8_t>(FieldSource::Treasure + reward),
                      "chest reward matches its row");
        chests.assert(FieldSource::chestOpened(tile), true, "chest marked opened");
        FieldSource::dismiss();
    }
    suite.addTest(chests);
    runner.addTestSuite(suite);
}
