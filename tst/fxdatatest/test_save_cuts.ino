#include "harness/fx_globals.hpp"
#include "flag_operand.hpp"
#include "save_test.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"

extern uint16_t flag_gift;

namespace {
using namespace save_fx_test_detail;

void runLessonSave()
{
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
}

StoreRecord lessonRecord(uint16_t exp, uint8_t hpEncoded, uint8_t mask)
{
    StoreRecord record = {};
    record.id = 9;
    record.exp = exp;
    record.hpEncoded = hpEncoded;
    record.attackMask = mask;
    return record;
}

// Packet .15 torn checkpoint: checkpoint A (lesson incomplete, party slot
// 0 = older species-9 instance at 7 HP) is published, the RAM state then
// swaps in the new species-9 instance (slot 1, 17 HP) and sets the lesson
// flag, and a second publication is cut at the calibrated commit boundary.
// The recovered snapshot must be one whole checkpoint, never a mix.
inline __attribute__((noinline)) void test_save_cuts_lesson(FxTest &test)
{
    fresh();
    gameState.flags = FLAG_BIT_ARRAY;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState.state = GameState_t::WORLD;
    player = Player();
    player.party[1].id = 255;
    player.party[2].id = 255;
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;

    StoreRecord older = lessonRecord(100, 8, 0x02); // 7 HP
    uint8_t olderSlot = 255;
    test.expectEq(storeAdd(older, olderSlot), true, F("torn seed added"));
    test.expectEq(storeAssign(0, olderSlot, 7), true, F("torn seed assigned"));
    player.party[0].load(older);
    player.creatureHPs[0] = 7;
    clearFlagById(gameState, flag_gift);
    runLessonSave(); // checkpoint A

    StoreRecord freshRecord = lessonRecord(300, 18, 0x08); // 17 HP
    uint8_t newSlot = 255;
    test.expectEq(storeAdd(freshRecord, newSlot), true, F("torn new added"));
    StoreRecord outgoing = older;
    outgoing.hpEncoded = 6; // exact outgoing live HP 5 at swap time
    test.expectEq(storeWrite(olderSlot, outgoing), true, F("torn mirror") );
    test.expectEq(storeAssign(0, newSlot, 17), true, F("torn swap assigned"));
    player.party[0].load(freshRecord);
    player.creatureHPs[0] = 17;
    setFlagById(gameState, flag_gift);

    cutBegin(5231);
    runLessonSave();
    cutEnd();
    test.expectEq(SaveController::load(), true, F("torn cut reboots"));
    const bool cutA = getFlagById(gameState, flag_gift) == 0 &&
                      storePartySlot(0) == olderSlot &&
                      player.creatureHPs[0] == 7;
    const bool cutB = getFlagById(gameState, flag_gift) == 1 &&
                      storePartySlot(0) == newSlot &&
                      player.creatureHPs[0] == 17;
    test.expectEq(cutA || cutB, true, F("torn save is one whole checkpoint"));

    // Rebuild the swapped RAM state (the journal replay above may already
    // have installed the new record) and cut past the commit boundary.
    StoreRecord probe = {};
    if (!storeRead(newSlot, probe) || probe.exp != 300) {
        uint8_t again = 255;
        test.expectEq(storeAdd(freshRecord, again), true, F("torn new re-added"));
        newSlot = again;
    }
    if (storePartySlot(0) != newSlot) {
        test.expectEq(storeWrite(olderSlot, outgoing), true, F("torn mirror 2"));
        test.expectEq(storeAssign(0, newSlot, 17), true, F("torn swap 2"));
        player.party[0].load(freshRecord);
        player.creatureHPs[0] = 17;
        setFlagById(gameState, flag_gift);
    }
    cutBegin(SAVE_COMMIT_CUT);
    runLessonSave();
    cutEnd();
    test.expectEq(SaveController::load(), true, F("committed cut reboots"));
    test.expectEq(getFlagById(gameState, flag_gift), 1, F("committed keeps lesson"));
    test.expectEq(storePartySlot(0), newSlot, F("committed keeps new slot"));
    test.expectEq(player.creatureHPs[0], 17, F("committed keeps exact HP"));
    test.expectEq(player.party[0].attackMask, 0x08,
                  F("committed keeps instance moves"));
    test.expectEq(storeRead(olderSlot, probe), true, F("committed outgoing read"));
    test.expectEq(storeInstanceHP(probe), 5, F("committed outgoing HP exact"));
}

inline __attribute__((noinline)) void test_save_cuts_station(FxTest &test)
{
    using namespace save_fx_test_detail;
    fresh();
    LureStation::reset();
    player = Player();
    item::inventoryClear(player.inventory);
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0x0309;
    auto runController = [&]() {
        SaveController::begin(GameState_t::WORLD);
        for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
            SaveController::advance();
            FX::waitWhileBusy();
        }
    };
    // Baseline checkpoint carries legacy zero station bytes.
    runController();
    SaveFile idle = {};
    test.expectEq(saveFileLoad(idle), true, F("station baseline loads"));
    test.expectEq(idle.stationIdentity, 0, F("station baseline identity zero"));
    test.expectEq(idle.stationProgress, 0, F("station baseline progress zero"));

    // Active visit after traversal; cut before commit keeps idle checkpoint.
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    for (uint8_t i = 0; i < 4; ++i) LureStation::onManualStep();
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure, lure),
                  0, F("station cut visit reserves lure"));
    cutBegin(SAVE_COMMIT_CUT - 1);
    runController();
    cutEnd();
    test.expectEq(SaveController::load(), true, F("pre-commit station cut reloads"));
    test.expectEq(LureStation::active(), false, F("pre-commit cut keeps old idle visit"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                  1, F("pre-commit cut keeps raw bag"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure, lure),
                  1, F("pre-commit cut releases old hold"));

    // Rebuild the visit; cut at commit publishes the visit atomically.
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    for (uint8_t i = 0; i < 4; ++i) LureStation::onManualStep();
    cutBegin(SAVE_COMMIT_CUT);
    runController();
    cutEnd();
    LureStation::reset();
    test.expectEq(SaveController::load(), true, F("committed station cut reloads"));
    test.expectEq(LureStation::activeSite(), 0, F("committed cut restores site"));
    test.expectEq(LureStation::activeLure(), lure, F("committed cut restores lure"));
    test.expectEq(LureStation::activeSteps(), 4, F("committed cut restores progress"));
    test.expectEq(item::heldLure(), lure, F("committed cut rebuilds hold"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure),
                  1, F("committed cut keeps raw total"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure, lure),
                  0, F("committed cut reserves held unit"));
    SaveFile committed = {};
    test.expectEq(saveFileLoad(committed), true, F("committed station snapshot loads"));
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(committed, 0, wire, SAVE_SNAPSHOT_BYTES);
    test.expectEq(wire[8], 2, F("committed station wire identity"));
    test.expectEq(wire[9], 4, F("committed station wire progress"));
    LureStation::reset();
}
} // namespace

// Interrupted-write "cut" proofs: journal/checkpoint publication and capture
// cuts (CreatureGathererFX-5j1n split out of test_save so both suites keep flash
// headroom). Each cut performs full checkpoint verify/erase cycles.
void setup()
{
    fxTestSetup();
    FxTest test;
    test_save_cuts(test);
    test_save_cuts_lesson(test);
    test_save_cuts_station(test);
    test.report(F("test_save_cuts"));
}
void loop() { exit(0); }
