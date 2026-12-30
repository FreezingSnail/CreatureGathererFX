#pragma once

#include "test.hpp"
#include "fxdatatest/flag_operand.hpp"
#include "beta_area_flow_test.hpp"
#include "../src/engine/battle/DuelView.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/engine/battle/BattleFlow.hpp"
#include "../src/engine/battle/BattlePresets.hpp"
#include "../src/engine/battle/BattleSession.hpp"
#include "../src/GameState.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/globals.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/SaveFile.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/engine/world/LureStation.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/StepEvent.hpp"
#include "../src/engine/world/Encounter.hpp"
#include "../src/engine/world/TileProps.hpp"
#include "../src/engine/world/TilePropertyWindow.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/player/Player.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "../src/vm/opcodes.hpp"
#include "src/WorldInteractionFake.hpp"
#include <stddef.h>
#include <string.h>
#include "../src/save/FlashBackend.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_gift;
extern uint16_t flag_lesson;
extern uint16_t flag_started;
extern uint16_t flag_zzzzzzzzzzzz_guild_seed;
extern uint16_t flag_zzzzzzzzzzzz_guild_moon;
extern uint16_t flag_zzzzzzzzzzzz_guild_scale;

namespace lure_station_test_detail {

inline SaveFile emptySnapshot() {
    SaveFile s = {};
    memset(s.partySlots, 255, 3);
    return s;
}

inline void resetWorld() {
    flashFakeReset();
    storeFresh();
    player = Player();
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    item::setHeldLure(LureStation::LURE_NONE);
    LureStation::reset();
    dialogMenu.clear();
    gameState.state = GameState_t::WORLD;
    memset(saveState.flags, 0, sizeof(saveState.flags));
    worldInteractionFake::reset();
}

inline void placeLure(uint8_t site, uint8_t lureId) {
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lureId, 1);
    LureStation::open(site);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
}

inline void saveController() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) {
        SaveController::advance();
    }
}

inline void offerLevelFixture() {
    fxDataFake::dataBase = Rewards::offerSpecies;
    memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    const uint8_t triples[15] = {0, 3, 6, 9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9};
    memcpy(fxDataFake::dataBytes, triples, sizeof(triples));
    fxDataFake::dataBytes[15] = 3;
}

inline void bareSave() {
    SaveFile state = {};
    memset(state.partySlots, 255, 3);
    saveBegin();
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i)
        saveStepAdvance(state);
}

inline uint8_t occupiedRecordCount() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord rec = {};
        if (storeRead(slot, rec) && rec.id != 255) ++count;
    }
    return count;
}

} // namespace lure_station_test_detail

inline void LureStationContractTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    test.assert(offsetof(SaveFile, flags), static_cast<size_t>(2), "flags offset 2");
    test.assert(offsetof(SaveFile, partySlots), static_cast<size_t>(32), "party offset 32");
    test.assert(offsetof(SaveFile, coins), static_cast<size_t>(85), "coins offset 85");
    test.assert(static_cast<uint8_t>(sizeof(SaveFile)), static_cast<uint8_t>(176), "size 176");
    test.assert(static_cast<uint8_t>(sizeof(SaveFile::flags)), static_cast<uint8_t>(30), "240 story bits");
    test.assert(static_cast<uint8_t>(SAVE_VERSION), static_cast<uint8_t>(15), "current save version");

    SaveFile snap = emptySnapshot();
    for (uint8_t i = 0; i < STORY_FLAG_BYTES; ++i) snap.flags[i] = static_cast<uint8_t>(0x80 | i);
    snap.coins = 0xFE; // one-byte wallet in the snapshot byte 85
    test.assert(saveFileValid(snap), true, "valid flags + wallet snapshot");
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    for (uint8_t i = 0; i < STORY_FLAG_BYTES; ++i)
        test.assert(wire[2 + i], snap.flags[i], "story flag byte round-trips");
    test.assert(wire[85], 0xFE, "wire offset 85 wallet");
    SaveFile decoded = {};
    saveFileDecode(wire, decoded);
    test.assert(decoded.coins, 0xFE, "wallet decode");
    test.assert(saveFileValid(decoded), true, "decoded snapshot validates");

    uint8_t seen[STORY_FLAG_BYTES] = {};
    for (uint16_t id = 0; id < 240; ++id) {
        test.assert(id < STORY_FLAG_BYTES * 8, true, "flag inside 240-bit limit");
        const uint8_t byte = static_cast<uint8_t>(id / 8);
        test.assert(byte < STORY_FLAG_BYTES, true, "flag byte < 30");
        test.assert((flagMask(id) & (flagMask(id) - 1)) == 0, true, "single mask");
        test.assert((seen[byte] & flagMask(id)) == 0, true, "unique story flag");
        seen[byte] |= flagMask(id);
    }
    for (uint8_t bits : seen) test.assert(bits, static_cast<uint8_t>(0xff), "all bits used");
    test.assert(flag_beta_complete < 240 && flag_shellstone_complete < 240 && flag_gift < 240 &&
                flag_lesson < 240 && flag_started < 240, true, "generated flags < 240");
    suite.addTest(test);
}

inline void LureStationStateTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Empty), "empty phase");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Empty), "empty site 1");
    test.assert(LureStation::phase(2), static_cast<uint8_t>(LureStation::Phase::Invalid), "invalid site");
    test.assert(LureStation::boxFrame(), 4, "idle box frame");

    const uint8_t lure = item::lureId(0, 1); // item 1
    LureStation::open(0); // empty bag: explain GATHER list, no placement
    test.assert(LureZone::pickerOpen(), true, "empty bag opens explain list");
    test.assert(LureStation::openOverlay(), false, "station overlay closed");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(0),
                "empty bag has no compatible lure row");
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureZone::pickerOpen(), false, "explain A closes");
    test.assert(LureStation::active(), false, "empty bag cannot place");
    test.assert(item::inventoryNonZeroCount(player.inventory),
                static_cast<uint8_t>(0), "empty bag stays unchanged");
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "picker cancel leaves box idle");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "picker cancel holds nothing");
    LureStation::open(0);
    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(2), "route and offer level");
    test.assert(LureZone::pickerOpen(), false, "selection closes picker");
    test.assert(LureStation::page(), LureStation::Page::Reveal, "selection immediately reveals");
    test.assert(item::heldLure(), lure, "session reserves selected lure");
    test.assert(LureStation::boxFrameForSite(0), 4, "own prop remains idle");
    test.assert(LureStation::boxFrameForSite(1), 4, "other prop remains idle");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Empty), "no deployment");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Empty), "no busy site");
    LureStation::input(LureZone::PICKER_BTN_UP);
    test.assert(LureStation::page(), LureStation::Page::Reveal, "Up leaves reveal unchanged");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "cancel clears selection");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "cancel frees lure");
    test.assert(LureZone::boxOfferRoute(), LureStation::NO_ROUTE, "cancel discards cached route");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE, "cancel queues nothing");
    suite.addTest(test);
}

inline void LureStationPhaseContractTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    // LS1/LS2 encoding contract (VM execution/decoding binds in LS6).
    test.assert(static_cast<uint8_t>(EventOpcode::Station), 27, "station opcode 27");
    test.assert(static_cast<uint8_t>(EventOpcode::IfStation), 28, "if-station opcode 28");
    test.assert(LureStation::OP_STATION, 27, "LureStation station opcode");
    test.assert(LureStation::OP_IF_STATION, 28, "LureStation if-station opcode");
    test.assert(static_cast<uint8_t>(LureStation::Phase::Empty), 0, "phase empty 0");
    test.assert(static_cast<uint8_t>(LureStation::Phase::Baited), 1, "phase baited 1");
    test.assert(static_cast<uint8_t>(LureStation::Phase::Tracks), 2, "phase tracks 2");
    test.assert(static_cast<uint8_t>(LureStation::Phase::Ready), 3, "phase ready 3");
    test.assert(static_cast<uint8_t>(LureStation::Phase::Busy), 4, "phase busy 4");
    suite.addTest(test);
}

inline void LureStationHeldInventoryTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, item::COUNT_MAX);
    placeLure(0, lure);
    // placeLure added one more unit from 99, capped at 99 total.
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 99, "full stack stays 99");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 98, "held stack spendable 98");
    test.assert(item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 5), 0, "pickup refused at full stack");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 99, "raw stays 99");
    test.assert(item::inventoryTake(player.inventory, item::ItemKind::Lure, lure, item::COUNT_MAX), false, "take cannot consume reserved unit");
    test.assert(item::inventoryTake(player.inventory, item::ItemKind::Lure, lure, 98), true, "take spendable 98");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "one held unit remains");
    test.assert(item::inventoryTake(player.inventory, item::ItemKind::Lure, lure, 1), false, "last unit held");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "cancel clears visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "cancel adds nothing");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "cancel releases hold");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE), "held cleared");
    suite.addTest(test);
}

inline void LureStationEncounterTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    const uint8_t lure = item::lureId(0, 1);
    // Cancel before entering a wild encounter.
    resetWorld();
    player.basic();
    player.creatureHPs[0] = player.party[0].hp;
    placeLure(0, lure);
    LureStation::input(LureZone::PICKER_BTN_B);
    uint8_t *cache = worldState().zoneTableCache;
    memset(cache, 0, Encounter::CACHE_BYTES);
    for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) cache[slot] = slot;
    cache[Encounter::ROW_MIN_OFFSET] = 2;
    cache[Encounter::ROW_MAX_OFFSET] = 5;
    cache[Encounter::CACHE_VALID_OFFSET] = 1;
    {
        uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                      [TilePropertyWindow::WINDOW_WIDTH];
        for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
            for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col)
                cells[row][col] = TileProps::packTile(
                    1, TileProps::PROP_WALKABLE | TileProps::PROP_ENCOUNTER);
        TilePropertyWindow window(worldState().propertyWindow);
        window.begin(6, 0);
        for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
            window.writeRow(row, cells[row]);
    }
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = To1D(9, 2);
    StepEventTest::setEncounterRng(+[](uint8_t, uint8_t) -> uint8_t { return 0; });
    onStep(static_cast<uint16_t>(To1D(9, 2)));
    StepEventTest::setEncounterRng(nullptr);
    test.assert(gameState.state, GameState_t::BATTLE, "step starts encounter");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "battle inherits no reservation");
    exitBattle();
    gameState.state = GameState_t::WORLD;
    suite.addTest(test);
}

inline void LureStationDurableStateTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    player.basic();
    player.creatureHPs[0] = static_cast<uint8_t>(player.party[0].hp - 1);
    SaveController::seedParty();
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 3);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 4, 2);
    item::keyItemUnlock(player.keyItems, 5);
    placeLure(0, lure);
    const uint8_t leadId = player.party[0].id;
    const uint8_t leadHP = player.creatureHPs[0];
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 4,
                "placement reserves from raw total without changing it");

    saveController();
    SaveFile saved = {};
    test.assert(saveFileLoad(saved), true, "visit save loads");
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(saved, 0, wire, SAVE_SNAPSHOT_BYTES);
    test.assert(wire[24], 0, "unused high flag byte");
    test.assert(wire[25], 0, "unused final flag byte");
    test.assert(saveFileValid(saved), true, "saved visit validates");
    test.assert(saved.lures[lure], 4, "held lure stays in saved total");
    test.assert(saved.consumables[4], 2, "consumables captured");

    // Mutate live state, then reload: station and unrelated totals restore.
    LureStation::reset();
    player = Player();
    test.assert(SaveController::load(), true, "visit reloads");
    test.assert(LureStation::active(), false, "reload starts idle");
    test.assert(LureStation::boxFrame(), 4, "reload idle frame");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "reload releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 4, "reload restores raw total");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 4, "reload frees entire stack");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Consumable, 4), 2, "reload restores consumables");
    test.assert(item::keyItemUnlocked(player.keyItems, 5), true, "reload restores key item");
    test.assert(player.party[0].id, leadId, "reload keeps stable lead");
    test.assert(player.creatureHPs[0], leadHP, "reload keeps stable party HP");

    // Idle visits save and reload as idle without touching totals.
    resetWorld();
    player.basic();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 2);
    saveController();
    SaveFile idleSaved = {};
    test.assert(saveFileLoad(idleSaved), true, "idle save loads");
    test.assert(LureStation::active(), false, "idle restore idle");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 2,
                "idle reload keeps inventory");
    suite.addTest(test);
}

inline void LureStationCutRecoveryTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    player.basic();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, item::lureId(0, 1), 1);
    // Baseline committed checkpoint outside a visit.
    saveController();
    const uint8_t lure = item::lureId(0, 1);
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    // Cut before commit: previous checkpoint (idle) stays authoritative.
    flashFakeSetWriteLimit(save_test_detail::SAVE_COMMIT_CUT - 1);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) SaveController::advance();
    flashFakeSetWriteLimit(-1);
    test.assert(SaveController::load(), true, "pre-commit station cut reloads");
    test.assert(LureStation::active(), false, "pre-commit cut keeps prior idle visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1,
                "pre-commit cut keeps prior bag");
    // A different wallet distinguishes the committed checkpoint.
    player.coins = 17;
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    flashFakeSetWriteLimit(save_test_detail::SAVE_COMMIT_CUT);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) SaveController::advance();
    flashFakeSetWriteLimit(-1);
    test.assert(SaveController::load(), true, "committed station cut reloads");
    test.assert(player.coins, 17, "committed cut publishes wallet");
    test.assert(LureStation::active(), false, "committed cut stays idle");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "committed cut releases hold");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1,
                "committed cut frees entire stack");
    suite.addTest(test);
}

inline void LureStationHeldDisplayTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    item::Inventory bag = {};
    item::inventoryClear(bag);
    item::inventoryAdd(bag, item::ItemKind::Lure, 1, 1); // held-only stack
    item::inventoryAdd(bag, item::ItemKind::Lure, 2, 2); // spendable 1 after hold
    item::inventoryAdd(bag, item::ItemKind::Consumable, 3, 1);
    item::setHeldLure(1);
    test.assert(item::inventoryNonZeroCount(bag), static_cast<uint8_t>(2),
                "held-only stack excluded from row count");
    item::ItemKind kind = item::ItemKind::Key;
    uint8_t id = 0xFF;
    test.assert(item::inventoryNthNonZero(bag, 0, kind, id), true, "first spendable row");
    test.assert(id, static_cast<uint8_t>(2), "held stack skipped in list order");
    test.assert(kind, static_cast<uint8_t>(item::ItemKind::Lure), "first row is lure");
    test.assert(item::inventoryNthNonZero(bag, 1, kind, id), true, "second row");
    test.assert(kind, static_cast<uint8_t>(item::ItemKind::Consumable), "second row consumable");
    test.assert(item::inventoryNthNonZero(bag, 2, kind, id), false, "held-only row absent");
    InventoryMenu menu = {};
    inventoryMenuOpen(menu, bag);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(2), "bag page count excludes held stack");
    test.assert(menu.bagIds[0], static_cast<uint8_t>(2), "bag page skips held-only row");
    test.assert(menu.bagIds[1], static_cast<uint8_t>(25), "second cached row is consumable 3");
    bag.lures[1] = 0; // keep only the held raw-2 stack + consumable
    item::setHeldLure(2); // raw 2 -> spendable 1 count draw
    inventoryMenuWorldInput(INVENTORY_MENU_B, true, bag);
    test.assert(item::inventorySpendableCount(bag, item::ItemKind::Lure, 2),
                static_cast<uint8_t>(1), "held stack spendable count 1");
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    inventoryMenuWorldDraw(bag);
    inventoryMenuWorldInput(INVENTORY_MENU_B, false, bag);
    uint8_t heldPixels[Arduboy2Base::BUFFER_BYTES];
    memcpy(heldPixels, Arduboy2Base::sBuffer, sizeof(heldPixels));
    // Reference bag with the same visible items and raw count 1 (no hold).
    item::Inventory ref = {};
    item::inventoryClear(ref);
    item::inventoryAdd(ref, item::ItemKind::Lure, 2, 1);
    item::inventoryAdd(ref, item::ItemKind::Consumable, 3, 1);
    item::setHeldLure(item::LURE_COUNT + 1);
    inventoryMenuWorldInput(INVENTORY_MENU_B, true, ref);
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    inventoryMenuWorldDraw(ref);
    inventoryMenuWorldInput(INVENTORY_MENU_B, false, ref);
    test.assert(memcmp(heldPixels, Arduboy2Base::sBuffer, sizeof(heldPixels)) == 0,
                true, "bag draw shows spendable held count");

    // Battle result footer count uses spendable post-grant count.
    LureStation::reset();
    item::setHeldLure(item::LURE_COUNT + 1);
    beta_flow_test_detail::freshGame();
    LureStation::reset();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2, 1);
    item::setHeldLure(2);
    item::setBattleInventory(&player.inventory);
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    beta_flow_test_detail::installBetaDrawPair(9, 2, 75);
    battleSession().setRng({beta_flow_test_detail::betaGatherHitRng});
    battleSession().beginWild(9, 3, true, 2);
    beta_flow_test_detail::gatherRound();
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                static_cast<uint8_t>(2), "gather granted raw second unit");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, 2),
                static_cast<uint8_t>(1), "granted unit remains spendable");
    test.assert(duel::drawLureCache().itemId, static_cast<uint8_t>(2), "dialogue lure id cached");
    test.assert(duel::drawLureCache().count, static_cast<uint8_t>(1),
                "dialogue count subtracts held lure");
    LureStation::reset();
    item::setHeldLure(LureStation::LURE_NONE);
    suite.addTest(test);
}

inline void LureStationPlacementTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);

    // Empty/unsupported bag: explain GATHER, leave bag unchanged, no hold.
    resetWorld();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(4, 0), 2);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 4, 1);
    LureStation::open(0);
    test.assert(LureZone::pickerOpen(), true, "unsupported bag explain list");
    test.assert(LureStation::openOverlay(), false, "unsupported bag station overlay");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(0),
                "unsupported lure type filtered from station list");
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.assert(LureZone::pickerOpen(), false, "no-lure explain closes");
    test.assert(LureStation::active(), false, "no-lure leaves station idle");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     item::lureId(4, 0)), static_cast<uint8_t>(2),
                "unsupported bag unchanged");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Consumable, 4),
                static_cast<uint8_t>(1), "consumable unchanged");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                "no-lure holds nothing");

    // Site 1 only supports type 0: a type-1 lure is unsupported there.
    resetWorld();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(1, 0), 2);
    LureStation::open(1);
    test.assert(LureZone::pickerOpen(), true, "site 1 unsupported list");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(0),
                "site 1 filters type 1 lure");
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), false, "unsupported site lure not placed");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     item::lureId(1, 0)), static_cast<uint8_t>(2),
                "unsupported site bag unchanged");

    // Single compatible lure: name shown via shared row list, A places, B
    // cancels without reserving.
    resetWorld();
    const uint8_t lureA = item::lureId(0, 0);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lureA, 2);
    LureStation::open(0);
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(1),
                "one compatible lure row");
    uint8_t id = 0xFF;
    uint24_t labelAddr = 0;
    test.assert(LureZone::pickerRow(0, id, labelAddr), true,
                "single lure row cached");
    test.assert(id, lureA, "single row lure id");
    test.assert(labelAddr != 0, true, "single row name resolved");
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "place B cancels");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                "place cancel holds nothing");
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), true, "single lure placed");
    test.assert(LureStation::activeSite(), 0, "single lure site");
    test.assert(LureStation::activeLure(), lureA, "single lure id");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lureA),
                static_cast<uint8_t>(2), "placement keeps raw total");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, lureA),
                static_cast<uint8_t>(1), "placement reserves one unit");

    // Many compatible lures: list order, cursor/window scrolling, selected
    // lure placed; unsupported type stays filtered out and bag counts intact.
    resetWorld();
    const uint8_t unsupported = item::lureId(4, 0);
    for (uint8_t lure = 0; lure < 6; ++lure)
        item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, unsupported, 1);
    LureStation::open(0);
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(6),
                "six compatible lure rows");
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(0),
                "cursor starts first row");
    LureZone::pickerInput(LureZone::PICKER_BTN_UP);
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(0),
                "cursor clamps at first row");
    for (uint8_t i = 0; i < 5; ++i)
        LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(5),
                "cursor reaches sixth row");
    test.assert(LureZone::pickerWindow(), static_cast<uint8_t>(1),
                "window scrolls to keep cursor visible");
    test.assert(LureZone::pickerRow(0, id, labelAddr), true,
                "scrolled top row cached");
    test.assert(id, static_cast<uint8_t>(1), "scrolled top row is second lure");
    LureZone::pickerInput(LureZone::PICKER_BTN_UP);
    test.assert(LureZone::pickerCursor(), static_cast<uint8_t>(4),
                "cursor moves up one");
    test.assert(LureZone::pickerWindow(), static_cast<uint8_t>(1),
                "window stays while cursor in view");
    LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::activeLure(), static_cast<uint8_t>(5),
                "selected sixth compatible lure placed");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 5),
                static_cast<uint8_t>(1), "selected lure raw total kept");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, 5),
                static_cast<uint8_t>(0), "selected lure held");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, 0),
                static_cast<uint8_t>(1), "other lure rows remain spendable");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                     unsupported), static_cast<uint8_t>(1),
                "unsupported lure remains in bag");

    // Site 1 only offers type 0 rows even with mixed compatible bag.
    resetWorld();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(1, 0), 2);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lureA, 1);
    LureStation::open(1);
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(1),
                "site 1 keeps only supported type row");
    test.assert(LureZone::pickerRow(0, id, labelAddr), true,
                "site 1 filtered row cached");
    test.assert(id, lureA, "site 1 filtered row is type 0");
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::activeSite(), 1, "site 1 placed");
    test.assert(LureStation::activeLure(), lureA, "site 1 placed supported lure");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure,
                                              item::lureId(1, 0)),
                static_cast<uint8_t>(2), "site 1 leaves unsupported stack spendable");
    suite.addTest(test);
}

inline void LureStationStationTriplesTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 2);
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "site 0 immediate reveal");
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    test.assert(LureZone::boxOfferName(0, s0, n0), true, "site 0 offer 0");
    test.assert(LureZone::boxOfferName(1, s1, n1), true, "site 0 offer 1");
    test.assert(LureZone::boxOfferName(2, s2, n2), true, "site 0 offer 2");
    test.assert(s0, static_cast<uint8_t>(9), "site 0 triple 0");
    test.assert(s1, static_cast<uint8_t>(0), "site 0 triple 1");
    test.assert(s2, static_cast<uint8_t>(6), "site 0 triple 2");
    test.assert(n0 == creatureLabels + s0 * 160u && n1 == creatureLabels + s1 * 160u &&
                n2 == creatureLabels + s2 * 160u, true, "site 0 species labels");
    test.assert(LureZone::boxOfferLure(), lure, "site 0 offer lure");
    test.assert(LureZone::boxOfferGroup(), static_cast<uint8_t>(1),
                "site 0 offer group");
    // Cancel and re-enter: same triple, no reroll on cancel.
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "cancel ends session");
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    uint8_t r0 = 0, r1 = 0, r2 = 0;
    uint24_t m0 = 0, m1 = 0, m2 = 0;
    LureZone::boxOfferName(0, r0, m0);
    LureZone::boxOfferName(1, r1, m1);
    LureZone::boxOfferName(2, r2, m2);
    test.assert(r0 == s0 && r1 == s1 && r2 == s2, true,
                "re-entry keeps same triple");
    test.assert(m0 == n0 && m1 == n1 && m2 == n2, true,
                "re-entry keeps same label addresses");
    // Re-selecting the same lure after cancellation yields the same triple.
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Choice,
                "skip reaches choice");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "cancel ends session");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "choice cancel releases hold");
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    LureZone::boxOfferName(0, r0, m0);
    test.assert(r0, static_cast<uint8_t>(9), "post-choice cancel same triple");

    // Cancel and select the same lure at the other box.
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, lure),
                static_cast<uint8_t>(2), "cancel releases hold");
    LureStation::open(1);
    test.assert(LureZone::pickerOpen(), true, "site 1 placement list opens");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(1),
                "one compatible lure at site 1");
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::activeSite(), 1, "site 1 active");
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "site 1 immediate reveal");
    LureZone::boxOfferName(0, r0, m0);
    LureZone::boxOfferName(1, r1, m1);
    LureZone::boxOfferName(2, r2, m2);
    test.assert(r0, static_cast<uint8_t>(10), "site 1 triple 0");
    test.assert(r1, static_cast<uint8_t>(13), "site 1 triple 1");
    test.assert(r2, static_cast<uint8_t>(12), "site 1 triple 2");
    test.assert(r0 != s0 && r1 != s1 && r2 != s2, true,
                "same lure maps differently at site 1");
    // Save/reload on site 1: stable triple, no reroll.
    saveController();
    LureStation::reset();
    item::inventoryClear(player.inventory);
    test.assert(SaveController::load(), true, "site 1 reloads");
    test.assert(LureStation::active(), false, "reload clears site 1");
    LureStation::open(1);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "reopen after reload reveal");
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    test.assert(s0 == r0 && s1 == r1 && s2 == r2, true,
                "reload keeps same station triple");
    suite.addTest(test);
}

inline void LureStationCommitTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    offerLevelFixture();
    resetWorld();
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 2);
    recordOwned(0); // middle visitor is in the Compendium, even without a live copy
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "immediate reveal before recruit");
    // Reveal A skip -> Choice; incoming edge must not also select.
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Choice,
                "skip enters choice without selecting");
    test.assert(LureZone::boxOfferCursor(), static_cast<uint8_t>(0),
                "skip keeps cursor at first row");
    test.assert(worldOverlayRows.field.level, uint8_t(3), "preview uses packed KEEP level");
    test.assert(speciesStatus(9), uint8_t('S'), "first visitor seen without KEEP");
    test.assert(speciesStatus(0), uint8_t('O'), "preview preserves ever-owned middle visitor");
    test.assert(speciesStatus(6), uint8_t('S'), "skipped third visitor still marked seen");
    LureStation::input(LureZone::PICKER_BTN_UP);
    test.assert(LureStation::cursor(), uint8_t(2), "box wraps up like field");
    LureStation::input(LureZone::PICKER_BTN_DOWN);
    test.assert(LureStation::cursor(), uint8_t(0), "box wraps down like field");
    test.assert(player.inventory.lures[lure], uint8_t(2), "preview stock includes held copy");
    // Select third offer (species 6 at site 0 group 0).
    LureStation::input(LureZone::PICKER_BTN_DOWN);
    LureStation::input(LureZone::PICKER_BTN_DOWN);
    test.assert(LureZone::boxOfferCursor(), static_cast<uint8_t>(2),
                "choice cursor moves to third offer");
    LureStation::input(LureZone::PICKER_BTN_RIGHT);
    test.assert(LureStation::page(), LureStation::Page::Choice, "no DRAW on this visitor");
    test.assert(item::heldLure(), lure, "Right keeps hold");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0), "Right stores nothing");
    LureStation::input(LureZone::PICKER_BTN_A);
    // LS7: success stages the joining cue; the Stored outcome publishes
    // only when the cue closes (fresh edge here), exactly once.
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "success stages joining cue");
    test.assert(LureStation::active(), false, "join clears the visit");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                "join cue holds outcome");
    LureStation::input(LureZone::PICKER_BTN_A);
    const uint8_t result = LureStation::takePendingResult();
    test.assert(result, static_cast<uint8_t>(LureZone::BoxResult::Stored),
                "KEEP stores once");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                "outcome consumed once");
    test.assert(LureStation::active(), false, "success clears visit");
    test.assert(LureStation::openOverlay(), false, "success closes overlay");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                "success releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "success spends exactly one unit");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "remaining unit spendable");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(1),
                "exactly one record stored");
    StoreRecord record = {};
    test.assert(storeRead(0, record), true, "recruit stored at stable slot 0");
    test.assert(record.id, static_cast<uint8_t>(6), "selected third species stored");
    test.assert(record.exp, levelExpThreshold(3), "station offer level used");
    test.assert(player.party[0].occupied(), false,
                "regular recruit stays in COLLECTION, not party");
    test.assert(player.party[1].occupied(), false,
                "regular recruit installs no party member");
    // With remaining lure, re-entry is the placement list, not an immediate
    // offer or duplicate outcome.
    LureStation::open(0);
    test.assert(LureZone::pickerOpen(), true,
                "re-entry after recruit opens placement list");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(1),
                "remaining lure listed for placement");
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(1),
                "re-entry stored nothing");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                "re-entry dispatches no outcome");
    test.assert(getFlagById(gameState, flag_zzzzzzzzzzzz_guild_seed) ||
                getFlagById(gameState, flag_zzzzzzzzzzzz_guild_moon) ||
                getFlagById(gameState, flag_zzzzzzzzzzzz_guild_scale), false, "ordinary KEEP gives no Guild credit");
    suite.addTest(test);
}

inline void LureStationRevalidateRefusalTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    const uint8_t lure = item::lureId(0, 1);
    auto toChoice = []() {
        LureStation::input(LureZone::PICKER_BTN_A); // reveal skip
    };

    // Stale cursor: cursor outside 0..2 is rejected without spending.
    resetWorld();
    placeLure(0, lure);
    LureStation::input(LureZone::PICKER_BTN_A);
    LureZone::setBoxOfferCursor(3);
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::StaleOffer),
                "stale cursor rejected");
    test.assert(LureStation::active(), false, "stale cursor clears session");
    test.assert(LureStation::openOverlay(), false, "stale cursor closes");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "stale cursor releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "stale cursor spends nothing");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0),
                "stale cursor stores nothing");

    // Reload during choice invalidates both the choice and the hold.
    resetWorld();
    placeLure(0, lure);
    toChoice();
    LureStation::reset();
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::openOverlay(), false, "restore closes choice");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE, "no stale outcome");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "restore releases bait");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0), "restore stores nothing");

    // Stale reserved identity: held lure lost.
    resetWorld();
    placeLure(0, lure);
    toChoice();
    item::setHeldLure(LureStation::LURE_NONE);
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::StaleOffer),
                "missing reserved hold rejected at commit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "stale hold spends nothing");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0),
                "stale hold stores nothing");

    // Stale offer cache: cache identity replaced after reveal.
    resetWorld();
    placeLure(0, lure);
    toChoice();
    test.assert(LureZone::openStationOffers(0, 0, item::lureId(1, 0)), true,
                "replace station offer cache");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::StaleOffer),
                "stale cached lure identity rejected");
    test.assert(LureStation::active(), false, "stale cache clears session");
    test.assert(LureStation::openOverlay(), false, "stale cache closes");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "stale cache releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "stale cache spends nothing");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0),
                "stale cache stores nothing");

    // Station commit re-derives species from the station row: direct stale
    // species snapshot and unsupported station group refuse without spending.
    offerLevelFixture();
    resetWorld();
    placeLure(0, lure);
    uint8_t slot = 77;
    test.assert(static_cast<uint8_t>(LureZone::boxCommit(
                    LureZone::BoxOffer{lure, 1, 0, 3}, slot)),
                static_cast<uint8_t>(LureZone::BoxResult::StaleOffer),
                "station stale species snapshot rejected");
    test.assert(slot, static_cast<uint8_t>(255), "stale species no slot");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "stale species spends nothing");
    // Site 1 does not support lure type 1 (group 2): unsupported triple refuses.
    LureStation::input(LureZone::PICKER_BTN_B);
    const uint8_t water = item::lureId(1, 0);
    resetWorld();
    placeLure(1, water);
    // Site 1 mask 0x01 filters type 1 out, so placement row list is empty and
    // no active visit exists; a direct station offer open reports unsupported.
    test.assert(LureStation::active(), false,
                "unsupported site group cannot be placed");
    test.assert(LureZone::openStationOffers(1, 1, water), false,
                "unsupported station group offer refused");

    // JournalBlocked refusal releases the lure; SAVE drains the
    // journal; retry stores exactly one record and spends one unit.
    offerLevelFixture();
    resetWorld();
    StoreRecord filler = {};
    filler.id = 0;
    filler.exp = levelExpThreshold(3);
    filler.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.assert(storeWrite(i, filler), true, "pending filler write");
    const uint16_t pendingCount = journalCount();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);
    placeLure(0, lure);
    toChoice();
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::JournalBlocked),
                "journal refusal result");
    test.assert(LureStation::active(), false, "journal refusal clears session");
    test.assert(LureStation::openOverlay(), false, "journal refusal closes");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "journal refusal releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(2), "journal refusal keeps raw total");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, lure),
                static_cast<uint8_t>(2), "journal refusal frees stack");
    test.assert(journalCount(), pendingCount, "journal refusal writes nothing");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                "refusal outcome consumed once");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(16),
                "journal refusal stores nothing");
    // SAVE, reload, and retry the same station choice.
    saveController();
    LureStation::reset();
    item::inventoryClear(player.inventory);
    test.assert(SaveController::load(), true, "refusal checkpoint reloads");
    test.assert(LureStation::active(), false, "retry starts idle");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(2), "reload keeps raw lure total");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, lure),
                static_cast<uint8_t>(2), "reload frees stack");
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    toChoice();
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "retry success stages joining cue");
    test.assert(LureStation::active(), false, "retry join cleared visit");
    LureStation::input(LureZone::PICKER_BTN_A); // dismiss cue, publishes Stored
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::Stored),
                "retry after SAVE stores");
    test.assert(LureStation::active(), false, "retry clears visit");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE),
                "retry releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "retry spends exactly one");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(17),
                "retry adds exactly one record");
    StoreRecord retried = {};
    test.assert(storeRead(16, retried), true, "retry uses next stable slot");
    test.assert(retried.id, static_cast<uint8_t>(9), "retry stores offered species");

    // CollectionFull refusal releases the lure and writes nothing.
    resetWorld();
    StoreRecord fill = {};
    fill.id = 0;
    fill.exp = 27;
    fill.attackMask = 2;
    uint8_t fillSlot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        test.assert(storeAdd(fill, fillSlot), true, "fill collection slot");
        if ((i & 15) == 15) bareSave();
    }
    test.assert(journalCount(), static_cast<uint16_t>(0), "full store saved clean");
    placeLure(0, lure);
    toChoice();
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::CollectionFull),
                "full collection station refusal");
    test.assert(LureStation::active(), false, "collection full clears session");
    test.assert(LureStation::openOverlay(), false, "collection full closes");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "collection full releases hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "collection full keeps raw total");
    test.assert(journalCount(), static_cast<uint16_t>(0),
                "collection full writes nothing");
    test.assert(item::inventorySpendableCount(player.inventory,
                                              item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "full refusal frees lure");
    suite.addTest(test);
}

inline void LureStationRevealTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    const uint8_t lure = item::lureId(0, 1);
    offerLevelFixture();
    resetWorld();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);
    placeLure(0, lure);
    test.assert(LureStation::page(), LureStation::Page::Reveal, "immediate reveal");
    test.assert(LureStation::revealStep(), static_cast<uint8_t>(0),
                "reveal starts first front");
    uint8_t triple[3] = {};
    uint24_t names[3] = {};
    FxReadCounter::resetFrame();
    for (uint8_t i = 0; i < 3; ++i) {
        uint8_t width = 0;
        test.assert(LureZone::boxOfferRow(i, triple[i], names[i], width), true,
                    "reveal offer row");
        test.assert(8 + width, 88, "label ends where the status badge begins");
        test.assert(names[i], uint24_t(creatureLabels + triple[i] * 160u), "label address");
    }
    test.assert(FxReadCounter::exact(0), true, "resolving labels needs no metadata");

    // Watched path: one front per 16 idle frames, in offered order.
    for (uint8_t i = 0; i < 15; ++i) LureStation::input(0);
    test.assert(LureStation::revealStep(), static_cast<uint8_t>(0),
                "first front holds");
    LureStation::input(0);
    test.assert(LureStation::revealStep(), static_cast<uint8_t>(1),
                "second front next");
    for (uint8_t i = 0; i < 16; ++i) LureStation::input(0);
    test.assert(LureStation::revealStep(), static_cast<uint8_t>(2),
                "third front next");
    uint8_t shown = 0;
    uint24_t shownName = 0;
    test.assert(LureZone::boxOfferName(LureStation::revealStep(), shown, shownName),
                true, "shown front cached");
    test.assert(shown, triple[2], "fronts follow offered order");
    test.assert(shownName, names[2], "shown label matches offer");

    // Cancel mid-reveal and select again to restart the watch.
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::openOverlay(), false, "reveal B backs out");
    test.assert(LureStation::active(), false, "cancel ends session");
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::revealStep(), static_cast<uint8_t>(0),
                "re-entry restarts reveal");

    // Skipped path: one fresh A lands on Choice (never Confirm), same triple.
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Choice,
                "skip lands on choice, not confirm");
    test.assert(LureZone::boxOfferCursor(), static_cast<uint8_t>(0),
                "skip edge does not select");
    for (uint8_t i = 0; i < 3; ++i) {
        uint8_t s = 0;
        uint24_t n = 0;
        LureZone::boxOfferName(i, s, n);
        test.assert(s, triple[i], "skip keeps same species");
        test.assert(n, names[i], "skip keeps same names");
    }
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::active(), false, "cancel ends session");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0),
                "skip spends nothing");

    // Watched path completes into the same Choice without any edge.
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    for (uint8_t i = 0; i < 48; ++i) LureStation::input(0);
    test.assert(LureStation::page(), LureStation::Page::Choice,
                "watched reveal completes to choice");
    test.assert(LureZone::boxOfferCursor(), static_cast<uint8_t>(0),
                "watched completion cursor first");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0),
                "watching spends nothing");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "watched commit stages join cue");
    test.assert(LureStation::active(), false, "join cue visit cleared");
    test.assert(LureStation::active(), false, "commit clears visit");
    for (uint8_t i = 0; i < 47; ++i) LureStation::input(0);
    test.assert(LureStation::page(), LureStation::Page::Reveal,
                "join cue holds through tick");
    test.assert(LureStation::active(), false, "join cue still cleared");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                "join holds outcome until expiry");
    LureStation::input(0);
    test.assert(LureStation::openOverlay(), false, "join expiry closes");
    test.assert(LureStation::takePendingResult(),
                static_cast<uint8_t>(LureZone::BoxResult::Stored),
                "join expiry publishes stored once");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE,
                "stored outcome consumed once");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(1),
                "watched path stores exactly one");
    StoreRecord rec = {};
    test.assert(storeRead(0, rec), true, "watched recruit slot");
    test.assert(rec.id, triple[0], "watched recruit is first offer");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "watched path spends one unit");
    suite.addTest(test);
}

inline void LureStationGuildTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    offerLevelFixture();
    const uint16_t flags[] = {flag_zzzzzzzzzzzz_guild_seed,
                              flag_zzzzzzzzzzzz_guild_moon,
                              flag_zzzzzzzzzzzz_guild_scale};
    const uint8_t sites[] = {3, 2, 6};
    const uint8_t a = LureZone::PICKER_BTN_A;
    auto selectVisitor = [&](uint8_t n, uint8_t visitor) {
        // These sites are outside the two-site picker fixture. Use the
        // picker's ordinary handoff and the full special-route fixture.
        LureStation::placeSelected(sites[n], sites[n], 19 + n);
        LureStation::input(a);
        LureZone::setBoxOfferCursor(visitor);
        test.assert(LureStation::page(), LureStation::Page::Choice, "rare KEEP ready");
    };
    auto check = [&](uint8_t earned) {
        uint8_t expected[sizeof(saveState.flags)] = {};
        for (uint8_t i = 0; i < 3; ++i)
            if (earned & (1u << i)) expected[flagByte(flags[i])] |= flagMask(flags[i]);
        test.assert(memcmp(saveState.flags, expected, sizeof(expected)), 0, "only earned KEEP flags set");
    };

    for (uint8_t start = 0; start < 3; ++start) {
        for (uint8_t stride = 1; stride <= 2; ++stride) {
            resetWorld();
            uint8_t earned = 0;
            for (uint8_t i = 0; i <= 3; ++i) {
                const uint8_t n = (start + stride * i) % 3;
                item::inventoryAdd(player.inventory, item::ItemKind::Lure, 19 + n, 1);
                selectVisitor(n, i % 3);
                check(earned);
                LureStation::input(a);
                LureStation::input(a);
                test.assert(LureStation::takePendingResult(), LureZone::BoxResult::Stored, "rare KEEP stored");
                earned |= 1u << n;
                check(earned);
            }
            test.assert(storeRemove(0), true, "release early recruit");
            saveController();
            memset(saveState.flags, 0, sizeof(saveState.flags));
            test.assert(SaveController::load(), true, "restore after release");
            check(7);
        }
    }

    resetWorld();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 19, 1);
    LureStation::placeSelected(2, 2, 19);
    test.assert(LureStation::active(), false, "wrong site refuses Old Seed");
    selectVisitor(0, 0);
    LureStation::input(LureZone::PICKER_BTN_B);
    check(0);
    selectVisitor(0, 0);
    item::setHeldLure(LureStation::LURE_NONE);
    LureStation::input(a);
    test.assert(LureStation::takePendingResult(), LureZone::BoxResult::StaleOffer, "stale KEEP refused");
    check(0);

    StoreRecord filler = {};
    filler.id = 29; // Obtaining an Old Seed visitor another way is insufficient.
    filler.exp = 27;
    filler.attackMask = 2;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        test.assert(storeWrite(slot, filler), true, "fill store");
        if ((slot & 15) == 15) bareSave();
    }
    selectVisitor(0, 0);
    LureStation::input(a);
    test.assert(LureStation::takePendingResult(), LureZone::BoxResult::CollectionFull, "full KEEP refused");
    check(0);
    test.assert(storeRemove(0), true, "make room");
    selectVisitor(0, 0);
    LureStation::input(a);
    check(1);
    suite.addTest(test);
}

inline void LureStationDrawTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    const uint8_t lure = item::lureId(2, 1); // Trail Wind route 2
    for (uint8_t row = 0; row < 3; ++row) {
        resetWorld();
        placeLure(0, lure);
        LureStation::input(LureZone::PICKER_BTN_A);
        LureZone::setBoxOfferCursor(row);
        LureStation::input(LureZone::PICKER_BTN_B);
        test.assert(LureStation::openOverlay(), false, "B cancels every row");
        test.assert(item::heldLure(), LureStation::LURE_NONE, "B releases bait");
        test.assert(player.inventory.lures[lure], 1, "B spends nothing");
    }
    resetWorld();
    placeLure(0, lure);
    LureStation::input(LureZone::PICKER_BTN_A);
    LureStation::input(LureZone::PICKER_BTN_DOWN);
    LureStation::input(LureZone::PICKER_BTN_RIGHT);
    test.assert(LureStation::page(), LureStation::Page::DrawConfirm, "full-stack test reaches DRAW preview");
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 12, item::COUNT_MAX);
    test.assert(LureStation::drawFull(), true, "reward stack filled before confirmation");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::openOverlay(), false, "failed DRAW closes");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "failed DRAW releases hold");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "failed DRAW refunds nothing and spends nothing");
    test.assert(player.inventory.lures[12], item::COUNT_MAX, "failed DRAW leaves reward stack unchanged");
    test.assert(item::lureRouteUsed(2), false, "failed DRAW leaves route unused");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE, "failed DRAW queues no KEEP outcome");
    resetWorld();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 2);
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.assert(LureStation::drawAvailable(), false, "unmatched visitor cannot draw");
    test.assert(LureZone::boxOfferDrawCursor(), static_cast<uint8_t>(1),
                "draw visitor cursor");
    test.assert(LureStation::drawReward(), static_cast<uint8_t>(12),
                "draw reward lure");
    test.assert(item::lureRouteUsed(2), false, "route unused before draw");
    LureStation::input(LureZone::PICKER_BTN_A); // Reveal -> Choice
    LureZone::setBoxOfferCursor(1);
    test.assert(LureStation::drawAvailable(), true, "matched visitor can draw");
    LureStation::input(LureZone::PICKER_BTN_RIGHT); // matched visitor -> DRAW
    test.assert(LureStation::page(), LureStation::Page::DrawConfirm,
                "Right opens draw only on matched visitor");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 12),
                static_cast<uint8_t>(0), "preview does not grant reward");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::page(), LureStation::Page::Choice,
                "B cancels draw preview");
    test.assert(item::lureRouteUsed(2), false, "cancel does not mark route");
    LureStation::input(LureZone::PICKER_BTN_RIGHT);
    test.assert(LureStation::page(), LureStation::Page::DrawConfirm,
                "draw preview can reopen");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), false, "draw consumes completed visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, 12),
                static_cast<uint8_t>(1), "draw grants reward lure");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                static_cast<uint8_t>(1), "draw consumes held bait");
    test.assert(item::lureRouteUsed(2), true, "draw marks route used");
    test.assert(item::heldLure(), LureStation::LURE_NONE, "draw releases bait");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE, "draw queues no KEEP outcome");
    test.assert(occupiedRecordCount(), static_cast<uint8_t>(0), "draw recruits nobody");
    test.assert(getFlagById(gameState, flag_zzzzzzzzzzzz_guild_seed) ||
                getFlagById(gameState, flag_zzzzzzzzzzzz_guild_moon) ||
                getFlagById(gameState, flag_zzzzzzzzzzzz_guild_scale), false, "DRAW gives no Guild credit");
    suite.addTest(test);
}

inline void LureStationSuite(TestRunner &runner) {
    TestSuite suite("Lure station contract");
    LureStationContractTest(suite);
    LureStationStateTest(suite);
    LureStationPhaseContractTest(suite);
    LureStationHeldInventoryTest(suite);
    LureStationEncounterTest(suite);
    LureStationDurableStateTest(suite);
    LureStationCutRecoveryTest(suite);
    LureStationHeldDisplayTest(suite);
    LureStationPlacementTest(suite);
    LureStationStationTriplesTest(suite);
    LureStationCommitTest(suite);
    LureStationRevealTest(suite);
    LureStationDrawTest(suite);
    LureStationGuildTest(suite);
    LureStationRevalidateRefusalTest(suite);
    lure_station_test_detail::resetWorld();
    runner.addTestSuite(suite);
}
