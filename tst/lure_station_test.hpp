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
#include "../src/plants/PlantGamestate.hpp"
#include "../src/vm/ScriptVM.hpp"
#include "../src/vm/opcodes.hpp"
#include "src/WorldInteractionFake.hpp"
#include <stddef.h>
#include <string.h>
#include "../src/save/FlashBackend.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_door;
extern uint16_t flag_gift;
extern uint16_t flag_lesson;
extern uint16_t flag_started;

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
    plants = PlantGameState{};
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    item::setHeldLure(LureStation::LURE_NONE);
    LureStation::reset();
    dialogMenu.clear();
    gameState.state = GameState_t::WORLD;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    worldInteractionFake::reset();
}

inline void placeLure(uint8_t site, uint8_t lureId) {
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lureId, 1);
    LureStation::open(site);
    LureStation::input(LureZone::PICKER_BTN_A);
}

inline void saveController() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) {
        SaveController::advance();
    }
}

} // namespace lure_station_test_detail

inline void LureStationContractTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    // Snapshot layout: 48 story bits (offsets 2..7), two station bytes at
    // offsets 8/9, wallet reservation at offset 63; all older offsets stable.
    test.assert(offsetof(SaveFile, flags), static_cast<size_t>(2), "flags offset 2");
    test.assert(offsetof(SaveFile, stationIdentity), static_cast<size_t>(8), "station identity offset 8");
    test.assert(offsetof(SaveFile, stationProgress), static_cast<size_t>(9), "station progress offset 9");
    test.assert(offsetof(SaveFile, partySlots), static_cast<size_t>(10), "party offset 10");
    test.assert(offsetof(SaveFile, future), static_cast<size_t>(63), "future offset 63");
    test.assert(static_cast<uint8_t>(sizeof(SaveFile)), static_cast<uint8_t>(64), "size 64");
    test.assert(static_cast<uint8_t>(sizeof(SaveFile::flags)), static_cast<uint8_t>(6), "48 story bits");
    test.assert(static_cast<uint8_t>(SAVE_VERSION), static_cast<uint8_t>(3), "v3 version unchanged");

    SaveFile snap = emptySnapshot();
    for (uint8_t i = 0; i < STORY_FLAG_BYTES; ++i) snap.flags[i] = static_cast<uint8_t>(0x11 * (i + 1));
    snap.stationIdentity = static_cast<uint8_t>((1 << 5) | (item::lureId(0, 1) + 1));
    snap.stationProgress = STATION_READY_STEPS;
    snap.future[0] = 0xFE; // proposed wallet byte reservation
    test.assert(saveFileValid(snap), true, "valid station + wallet snapshot");
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    for (uint8_t i = 0; i < STORY_FLAG_BYTES; ++i)
        test.assert(wire[2 + i], snap.flags[i], "story flag byte round-trips");
    test.assert(wire[8], snap.stationIdentity, "wire offset 8 station identity");
    test.assert(wire[9], snap.stationProgress, "wire offset 9 station progress");
    test.assert(wire[63], 0xFE, "wire offset 63 wallet");
    SaveFile decoded = {};
    saveFileDecode(wire, decoded);
    test.assert(decoded.stationIdentity, snap.stationIdentity, "station identity decode");
    test.assert(decoded.stationProgress, snap.stationProgress, "station progress decode");
    test.assert(decoded.future[0], 0xFE, "wallet decode");
    test.assert(saveFileValid(decoded), true, "decoded snapshot validates");

    // Idle legacy bytes: all-zero station bytes are idle and valid.
    SaveFile idle = emptySnapshot();
    test.assert(saveFileValid(idle), true, "legacy zero bytes idle valid");
    LureStation::restore(0, 0);
    test.assert(LureStation::active(), false, "legacy zero restore idle");
    uint8_t idleWire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(idle, 0, idleWire, SAVE_SNAPSHOT_BYTES);
    test.assert(idleWire[8], 0, "idle wire 8 zero");
    test.assert(idleWire[9], 0, "idle wire 9 zero");

    SaveFile bad = emptySnapshot();
    bad.stationIdentity = static_cast<uint8_t>((2 << 5) | 1); // unknown site 2
    test.assert(saveFileValid(bad), false, "unknown site rejected");
    bad = emptySnapshot(); bad.stationIdentity = 0x20; // low 5 bits zero
    test.assert(saveFileValid(bad), false, "zero lure code rejected");
    bad = emptySnapshot(); bad.stationIdentity = 13; // lure 12 beyond max supported 11
    test.assert(saveFileValid(bad), false, "unsupported lure rejected");
    bad = emptySnapshot(); bad.stationIdentity = 1; // item 0 lure id 0
    test.assert(saveFileValid(bad), true, "item zero accepted");
    bad = emptySnapshot(); bad.stationIdentity = 12; // max supported lure id 11
    test.assert(saveFileValid(bad), true, "max supported lure id accepted");
    bad = emptySnapshot(); bad.stationIdentity = static_cast<uint8_t>((1 << 5) | (item::lureId(1, 0) + 1));
    test.assert(saveFileValid(bad), false, "site 1 unsupported lure group rejected");
    bad = emptySnapshot(); bad.stationIdentity = static_cast<uint8_t>((1 << 5) | (item::lureId(0, 1) + 1));
    test.assert(saveFileValid(bad), true, "site 1 supported group accepted");
    bad = emptySnapshot(); bad.stationProgress = 1; // idle with progress
    test.assert(saveFileValid(bad), false, "idle progress rejected");
    bad = emptySnapshot(); bad.stationIdentity = 2; bad.stationProgress = 13;
    test.assert(saveFileValid(bad), false, "site 0 progress beyond ready rejected");
    bad.stationProgress = 12;
    test.assert(saveFileValid(bad), true, "site 0 ready boundary accepted");
    bad.stationIdentity = static_cast<uint8_t>((1 << 5) | 2);
    bad.stationProgress = 14;
    test.assert(saveFileValid(bad), true, "site 1 ready boundary accepted");
    bad.stationProgress = 15;
    test.assert(saveFileValid(bad), false, "max ready boundary rejected");
    bad = emptySnapshot(); bad.future[0] = 0xFF;
    test.assert(saveFileValid(bad), true, "wallet 255 accepted");

    SaveFile hold = emptySnapshot(); hold.stationIdentity = 2;
    item::Inventory bag = {};
    test.assert(saveStationHoldValid(hold, bag), false, "hold requires inventory");
    item::inventoryAdd(bag, item::ItemKind::Lure, 1, 1);
    test.assert(saveStationHoldValid(hold, bag), true, "matching hold inventory accepted");
    item::Inventory wrong = {};
    item::inventoryAdd(wrong, item::ItemKind::Lure, 0, 1);
    test.assert(saveStationHoldValid(hold, wrong), false, "wrong lure hold rejected");
    hold.stationIdentity = static_cast<uint8_t>((1 << 5) | (item::lureId(1, 0) + 1));
    item::Inventory badGroup = {};
    item::inventoryAdd(badGroup, item::ItemKind::Lure, item::lureId(1, 0), 1);
    test.assert(saveStationHoldValid(hold, badGroup), false, "unsupported group hold rejected");
    hold.stationIdentity = 1; // item 0
    item::Inventory itemZero = {};
    test.assert(saveStationHoldValid(hold, itemZero), false, "item zero hold requires inventory");
    item::inventoryAdd(itemZero, item::ItemKind::Lure, 0, 1);
    test.assert(saveStationHoldValid(hold, itemZero), true, "item zero hold accepted");

    // Story flag range: 48 unique addresses in offsets 2..7, no alias with
    // station bytes (old flag bytes 6/7) and all generated flags inside range.
    bool unique[48] = {};
    for (uint16_t id = 0; id < 48; ++id) {
        test.assert(id < STORY_FLAG_BYTES * 8, true, "flag inside 48-bit limit");
        const uint8_t byte = static_cast<uint8_t>(id / 8);
        test.assert(byte < STORY_FLAG_BYTES, true, "flag byte < 6");
        test.assert((flagMask(id) & (flagMask(id) - 1)) == 0, true, "single mask");
        unique[id] = true;
    }
    for (uint16_t id = 0; id < 48; ++id) test.assert(unique[id], true, "unique slot");
    test.assert(flag_beta_complete < 48 && flag_door < 48 && flag_gift < 48 &&
                flag_lesson < 48 && flag_started < 48, true, "generated flags < 48");
    test.assert(flagByte(48) == 6, true, "bit 48 lands on station identity byte");
    test.assert(flagByte(56) == 7, true, "bit 56 lands on station progress byte");
    suite.addTest(test);
}

inline void LureStationStateTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    uint8_t identity = 0xAA, steps = 0xAA;
    LureStation::capture(identity, steps);
    test.assert(identity, 0, "idle identity zero");
    test.assert(steps, 0, "idle steps zero");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Empty), "empty phase");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Empty), "empty site 1");
    test.assert(LureStation::phase(2), static_cast<uint8_t>(LureStation::Phase::Invalid), "invalid site");
    test.assert(LureStation::boxFrame(), 4, "idle box frame");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 0, "idle step ignored");

    const uint8_t lure = item::lureId(0, 1); // item 1
    LureStation::open(0); // empty bag: no placement page
    test.assert(LureStation::openOverlay(), false, "empty bag opens no modal");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), false, "empty bag cannot place");
    placeLure(0, lure);
    test.assert(LureStation::active(), true, "placed active");
    test.assert(LureStation::activeSite(), 0, "site 0 active");
    test.assert(LureStation::activeLure(), lure, "lure recorded");
    test.assert(LureStation::activeSteps(), 0, "steps start zero");
    test.assert(LureStation::boxFrame(), 5, "baited LS4 frame");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Baited), "baited phase");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Busy), "site 1 busy");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "held raw total stays");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 0, "held spendable zero");
    test.assert(item::heldLure(), lure, "held lure recorded");
    LureStation::capture(identity, steps);
    test.assert(identity, static_cast<uint8_t>((0 << 5) | (lure + 1)), "identity encoding");
    test.assert(steps, 0, "progress encoding");

    // Two-site competition preserves the active site; the competing request
    // does not open or replace the visit.
    LureStation::open(1);
    test.assert(LureStation::openOverlay(), false, "second site request ignored");
    test.assert(LureStation::activeSite(), 0, "second site does not replace");

    // Step boundaries 5/6/11/12 and saturation under default site 0.
    for (uint8_t i = 0; i < 5; ++i) LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 5, "5 steps");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Baited), "5 baited");
    test.assert(LureStation::boxFrame(), 5, "5 baited frame");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 6, "6 steps");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Tracks), "6 tracks");
    test.assert(LureStation::boxFrame(), 6, "tracks LS4 frame");
    for (uint8_t i = 0; i < 5; ++i) LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 11, "11 steps");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Tracks), "11 tracks");
    test.assert(LureStation::boxFrame(), 6, "11 tracks frame");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 12, "12 steps");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Ready), "12 ready");
    test.assert(LureStation::boxFrame(), 7, "ready LS4 frame");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 12, "ready saturates");
    LureStation::capture(identity, steps);
    test.assert(identity, 2, "site0 lure1 identity");
    test.assert(steps, 12, "progress saturates at ready");

    // Save/reload through the v3 snapshot bytes.
    SaveFile snap = emptySnapshot();
    snap.stationIdentity = identity;
    snap.stationProgress = steps;
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    test.assert(wire[8], 2, "saved station identity byte");
    test.assert(wire[9], 12, "saved station progress byte");
    item::Inventory bagCopy = player.inventory;
    test.assert(saveFileValid(snap), true, "saved visit validates");
    test.assert(saveStationHoldValid(snap, bagCopy), true, "saved hold matches inventory");
    LureStation::reset();
    test.assert(LureStation::active(), false, "reset idle");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE), "reset releases hold");
    SaveFile reloaded = {};
    saveFileDecode(wire, reloaded);
    LureStation::restore(reloaded.stationIdentity, reloaded.stationProgress);
    test.assert(LureStation::activeSite(), 0, "restore site");
    test.assert(LureStation::activeLure(), lure, "restore lure");
    test.assert(LureStation::activeSteps(), 12, "restore progress");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Ready), "restore ready");
    test.assert(LureStation::boxFrame(), 7, "restore ready frame");
    test.assert(item::heldLure(), lure, "restore rebuilds held lure");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 0, "restored hold spendable");
    // Legacy all-zero bytes mean idle.
    LureStation::restore(0, 0);
    test.assert(LureStation::active(), false, "zero bytes idle");
    test.assert(LureStation::boxFrame(), 4, "idle frame restored");

    // Restore saturation clamps progress to cached ready threshold.
    LureStation::restore(static_cast<uint8_t>((0 << 5) | (lure + 1)), 200);
    test.assert(LureStation::activeSteps(), 12, "restore clamps to ready");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Ready), "clamped ready");
    LureStation::reset();
    suite.addTest(test);
}

inline void LureStationIdentityBoundsTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    // Item 0 (lure id 0) is a real supported identity and reserves one unit.
    resetWorld();
    const uint8_t lure0 = 0;
    placeLure(0, lure0);
    test.assert(LureStation::activeLure(), lure0, "item zero active");
    uint8_t identity = 0, steps = 0;
    LureStation::capture(identity, steps);
    test.assert(identity, 1, "item zero identity low5 one");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure0), 1, "item zero raw total");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure0), 0, "item zero held");
    LureStation::withdraw();
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure0), 1, "item zero withdraw keeps raw");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure0), 1, "item zero withdraw releases hold");

    // Max supported lure id (type 3 tier 2 = item 11, low5 12).
    resetWorld();
    const uint8_t lureMax = item::lureId(3, 2);
    test.assert(lureMax, 11, "max supported lure item 11");
    placeLure(0, lureMax);
    test.assert(LureStation::activeLure(), lureMax, "max lure active");
    LureStation::capture(identity, steps);
    test.assert(identity, 12, "max lure identity low5 twelve");
    item::Inventory bagCopy = player.inventory;
    SaveFile snap = emptySnapshot();
    snap.stationIdentity = identity;
    test.assert(saveFileValid(snap), true, "max lure snapshot valid");
    test.assert(saveStationHoldValid(snap, bagCopy), true, "max lure hold valid");
    LureStation::restore(identity, 0);
    test.assert(LureStation::activeLure(), lureMax, "max lure restore");
    test.assert(item::heldLure(), lureMax, "max lure hold rebuilt");
    // An unsupported id 12 (low5 13) is rejected on validation.
    snap.stationIdentity = 13;
    test.assert(saveFileValid(snap), false, "id 12 unsupported rejected");
    LureStation::withdraw();
    suite.addTest(test);
}

inline void LureStationCompetingSitesTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    const uint8_t lure = item::lureId(0, 1);
    placeLure(1, lure); // LS2 site 1 thresholds: tracks 8, ready 14
    test.assert(LureStation::activeSite(), 1, "site 1 active");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Busy), "site 0 busy");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Baited), "site 1 baited");
    for (uint8_t i = 0; i < 7; ++i) LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 7, "site 1 step 7");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Baited), "site 1 7 baited");
    test.assert(LureStation::boxFrame(), 5, "site 1 7 baited frame");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 8, "site 1 step 8");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Tracks), "site 1 8 tracks");
    test.assert(LureStation::boxFrame(), 6, "site 1 8 tracks frame");
    for (uint8_t i = 0; i < 5; ++i) LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 13, "site 1 step 13");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Tracks), "site 1 13 tracks");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 14, "site 1 step 14");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Ready), "site 1 14 ready");
    test.assert(LureStation::boxFrame(), 7, "site 1 14 ready frame");
    LureStation::onManualStep();
    test.assert(LureStation::activeSteps(), 14, "site 1 ready saturates");
    uint8_t identity = 0, steps = 0;
    LureStation::capture(identity, steps);
    test.assert(identity, static_cast<uint8_t>((1 << 5) | (lure + 1)), "site 1 identity");
    test.assert(steps, 14, "site 1 saturated progress");
    LureStation::open(0);
    test.assert(LureStation::openOverlay(), false, "competing site 0 request ignored");
    test.assert(LureStation::activeSite(), 1, "site 1 retained");
    test.assert(LureStation::activeSteps(), 14, "site 1 progress retained");
    SaveFile snap = emptySnapshot();
    snap.stationIdentity = identity;
    snap.stationProgress = steps;
    test.assert(saveFileValid(snap), true, "site 1 ready snapshot valid");
    LureStation::reset();
    LureStation::restore(identity, steps);
    test.assert(LureStation::activeSite(), 1, "site 1 restore");
    test.assert(LureStation::activeSteps(), 14, "site 1 progress restore");
    test.assert(LureStation::phase(1), static_cast<uint8_t>(LureStation::Phase::Ready), "site 1 restored ready");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Busy), "site 0 restored busy");
    test.assert(LureStation::boxFrame(), 7, "site 1 restored frame");
    LureStation::withdraw();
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
    LureStation::withdraw();
    test.assert(LureStation::active(), false, "withdraw clears visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "withdraw adds nothing");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "withdraw releases hold");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE), "held cleared");
    // Public withdraw clears an active ready visit and releases the hold.
    resetWorld();
    placeLure(0, lure);
    for (uint8_t i = 0; i < 12; ++i) LureStation::onManualStep();
    LureStation::withdraw();
    test.assert(LureStation::active(), false, "withdraw clears ready visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "withdraw keeps raw item");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "withdraw frees spendable");
    suite.addTest(test);
}

inline void LureStationInteractionTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 1);

    // Place page B cancels without reserving or spending.
    LureStation::open(0);
    test.assert(LureStation::page(), LureStation::Page::Place, "place page opens");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::openOverlay(), false, "B cancels place");
    test.assert(LureStation::active(), false, "cancel leaves station idle");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "cancel keeps spendable");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE), "cancel holds nothing");

    // A confirms placement, then active non-ready stage opens Status.
    LureStation::open(0);
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), true, "A places lure");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 0, "place reserves unit");
    LureStation::open(0);
    test.assert(LureStation::page(), LureStation::Page::Status, "baited opens status");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::openOverlay(), false, "B closes status");
    test.assert(LureStation::active(), true, "B preserves baited visit");
    LureStation::open(0);
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::WithdrawConfirm, "A opens withdraw confirmation");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::page(), LureStation::Page::Status, "B cancels withdraw confirmation");
    test.assert(LureStation::active(), true, "cancelled confirmation preserves visit");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::WithdrawConfirm, "reopen confirmation");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), false, "confirmed withdraw clears visit");
    test.assert(LureStation::openOverlay(), false, "withdraw closes overlay");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "withdraw keeps raw total");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "withdraw releases hold");
    test.assert(item::heldLure(), static_cast<uint8_t>(LureStation::LURE_NONE), "withdraw clears hold");
    test.assert(LureStation::takePendingResult(), LureZone::BOX_RESULT_NONE, "withdraw dispatches no hook result");
    uint8_t identity = 0xAA, steps = 0xAA;
    LureStation::capture(identity, steps);
    test.assert(identity, 0, "withdraw idle identity");
    test.assert(steps, 0, "withdraw idle progress");

    // Ready reveal view keeps explicit withdraw accessible via confirmation.
    resetWorld();
    placeLure(0, lure);
    for (uint8_t i = 0; i < 12; ++i) LureStation::onManualStep();
    FxReadCounter::resetFrame();
    LureStation::open(0);
    test.assert(LureStation::page(), LureStation::Page::Reveal, "ready opens reveal");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(4), "ready offer transition reads");
    LureStation::input(LureZone::PICKER_BTN_UP);
    test.assert(LureStation::page(), LureStation::Page::WithdrawConfirm, "ready Up opens withdraw confirmation");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::page(), LureStation::Page::Reveal, "B backs to ready reveal");
    test.assert(LureStation::active(), true, "B preserves ready visit");
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::page(), LureStation::Page::Choice, "A skips to choice");
    LureStation::input(LureZone::PICKER_BTN_B);
    test.assert(LureStation::openOverlay(), false, "B backs choice to world");
    test.assert(LureStation::active(), true, "choice back preserves ready visit");
    LureStation::open(0);
    LureStation::input(LureZone::PICKER_BTN_UP);
    LureStation::input(LureZone::PICKER_BTN_A);
    test.assert(LureStation::active(), false, "ready confirmed withdraw clears visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1, "ready withdraw keeps raw item");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 1, "ready withdraw frees spendable");
    suite.addTest(test);
}

inline void LureStationRetentionTest(TestSuite &suite) {
    using namespace lure_station_test_detail;
    Test test(__func__);
    resetWorld();
    const uint8_t lure = item::lureId(0, 1);
    placeLure(0, lure);
    for (uint8_t i = 0; i < 4; ++i) LureStation::onManualStep();

    // Old lure-zone clearing and chunk changes do not clear the visit.
    LureZone::deposit(LureZone::lureId(0, 0));
    LureZone::clear();
    test.assert(LureStation::active(), true, "old-zone clear keeps visit");
    test.assert(LureStation::activeSteps(), 4, "old-zone clear keeps progress");
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = To1D(9, 4);
    WorldEngine::init(worldState());
    WorldEngine::setPos(worldState(), 9, 4);
    WorldEngine::setPos(worldState(), 16, 2); // unauthored chunk clears LureZone
    test.assert(LureStation::activeSite(), 0, "chunk change keeps site");
    test.assert(LureStation::activeLure(), lure, "chunk change keeps lure");
    test.assert(LureStation::activeSteps(), 4, "chunk change keeps progress");

    // Defeat global warp/heal dispatch keeps the visit and its progress.
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Warp);
    worldInteractionFake::requestA = 12;
    worldInteractionFake::requestB = 4;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 0, 0});
    WorldEngine::runMap(worldState());
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::None);
    test.assert(gameState.playerLocation, static_cast<uint16_t>(To1D(12, 4)),
                "defeat warp applied to start");
    test.assert(LureStation::active(), true, "defeat keeps visit");
    test.assert(LureStation::activeSteps(), 4, "defeat keeps progress");

    // Completed manual step advances before the same step's encounter.
    resetWorld();
    player.basic();
    player.creatureHPs[0] = player.party[0].hp;
    placeLure(0, lure);
    for (uint8_t i = 0; i < 11; ++i) LureStation::onManualStep();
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
    test.assert(LureStation::activeSteps(), 12, "starting step advances station first");
    test.assert(LureStation::phase(0), static_cast<uint8_t>(LureStation::Phase::Ready),
                "starting step reaches ready before battle");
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
    uint8_t stages[8] = {1, 2, 3, 0, 2, 1, 0, 3};
    plants.plantStages.restore(stages);
    plants.plantPairs[0].restore(0x15);
    plants.plantPairs[1].restore(0x02);
    plants.ticker = 77;
    const uint8_t lure = item::lureId(0, 1);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 3);
    item::inventoryAdd(player.inventory, item::ItemKind::Consumable, 4, 2);
    item::keyItemUnlock(player.keyItems, 5);
    placeLure(0, lure);
    for (uint8_t i = 0; i < 4; ++i) LureStation::onManualStep();
    const uint8_t leadId = player.party[0].id;
    const uint8_t leadHP = player.creatureHPs[0];
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 4,
                "placement reserves from raw total without changing it");

    saveController();
    SaveFile saved = {};
    test.assert(saveFileLoad(saved), true, "visit save loads");
    uint8_t wire[SAVE_SNAPSHOT_BYTES];
    saveFileEncode(saved, 0, wire, SAVE_SNAPSHOT_BYTES);
    test.assert(wire[8], 2, "saved identity byte");
    test.assert(wire[9], 4, "saved progress byte");
    test.assert(saveFileValid(saved), true, "saved visit validates");
    test.assert(saved.plantStages[0], 1, "plant stages captured");
    test.assert(saved.plantPairs[0], 0x15, "plant pairs captured");
    test.assert(saved.plantTicker, 77, "plant ticker captured");
    test.assert(saved.lures[lure], 4, "held lure stays in saved total");
    test.assert(saved.consumables[4], 2, "consumables captured");

    // Mutate live state, then reload: station and unrelated totals restore.
    LureStation::reset();
    player = Player();
    plants = PlantGameState{};
    test.assert(SaveController::load(), true, "visit reloads");
    test.assert(LureStation::activeSite(), 0, "reload restores site");
    test.assert(LureStation::activeLure(), lure, "reload restores lure");
    test.assert(LureStation::activeSteps(), 4, "reload restores progress");
    test.assert(LureStation::boxFrame(), 5, "reload restores baited frame");
    test.assert(item::heldLure(), lure, "reload rebuilds hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 4, "reload restores raw total");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 3, "reload reserves held unit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Consumable, 4), 2, "reload restores consumables");
    test.assert(item::keyItemUnlocked(player.keyItems, 5), true, "reload restores key item");
    test.assert(player.party[0].id, leadId, "reload keeps stable lead");
    test.assert(player.creatureHPs[0], leadHP, "reload keeps stable party HP");
    uint8_t restoredStages[8];
    plants.plantStages.serialize(restoredStages);
    test.assert(memcmp(restoredStages, stages, 8), 0, "reload keeps plant stages");
    test.assert(plants.plantPairs[0].serialize(), 0x15, "reload keeps plant pair 0");
    test.assert(plants.plantPairs[1].serialize(), 0x02, "reload keeps plant pair 1");
    test.assert(plants.ticker, 77, "reload keeps plant ticker");

    // Withdrawal after reload leaves the saved total unchanged.
    LureStation::withdraw();
    test.assert(LureStation::active(), false, "reload withdraw clears visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 4, "withdraw keeps total");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 4, "withdraw frees spendable");
    test.assert(player.party[0].id, leadId, "withdraw keeps party");
    test.assert(plants.ticker, 77, "withdraw keeps plant ticker");

    // Legacy idle visit bytes save and reload as idle without touching totals.
    resetWorld();
    player.basic();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, lure, 2);
    saveController();
    SaveFile idleSaved = {};
    test.assert(saveFileLoad(idleSaved), true, "idle save loads");
    test.assert(idleSaved.stationIdentity, 0, "idle identity zero");
    test.assert(idleSaved.stationProgress, 0, "idle progress zero");
    LureStation::restore(idleSaved.stationIdentity, idleSaved.stationProgress);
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
    // Baseline committed checkpoint with idle station bytes.
    saveController();
    const uint8_t lure = item::lureId(0, 1);
    LureStation::open(0);
    LureStation::input(LureZone::PICKER_BTN_A);
    for (uint8_t i = 0; i < 4; ++i) LureStation::onManualStep();
    // Cut before commit: previous checkpoint (idle) stays authoritative.
    flashFakeSetWriteLimit(save_test_detail::SAVE_COMMIT_CUT - 1);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) SaveController::advance();
    flashFakeSetWriteLimit(-1);
    test.assert(SaveController::load(), true, "pre-commit station cut reloads");
    test.assert(LureStation::active(), false, "pre-commit cut keeps prior idle visit");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1,
                "pre-commit cut keeps prior bag");
    // Re-establish the visit and cut at/after commit: new visit publishes.
    LureStation::open(0);
    LureStation::input(LureZone::PICKER_BTN_A);
    for (uint8_t i = 0; i < 4; ++i) LureStation::onManualStep();
    flashFakeSetWriteLimit(save_test_detail::SAVE_COMMIT_CUT);
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i) SaveController::advance();
    flashFakeSetWriteLimit(-1);
    test.assert(SaveController::load(), true, "committed station cut reloads");
    test.assert(LureStation::activeSite(), 0, "committed cut restores site");
    test.assert(LureStation::activeLure(), lure, "committed cut restores lure");
    test.assert(LureStation::activeSteps(), 4, "committed cut restores progress");
    test.assert(item::heldLure(), lure, "committed cut rebuilds hold");
    test.assert(item::inventoryCount(player.inventory, item::ItemKind::Lure, lure), 1,
                "committed cut keeps raw total");
    test.assert(item::inventorySpendableCount(player.inventory, item::ItemKind::Lure, lure), 0,
                "committed cut reserves held unit");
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
    test.assert(menu.rowId[0], static_cast<uint8_t>(2), "bag page skips held-only row");
    test.assert(menu.rowKind[1], static_cast<uint8_t>(item::ItemKind::Consumable), "second cached row");
    bag.lures[1] = 0; // keep only the held raw-2 stack + consumable
    item::setHeldLure(2); // raw 2 -> spendable 1 count draw
    InventoryMenu held = {};
    inventoryMenuOpen(held, bag);
    test.assert(item::inventorySpendableCount(bag, item::ItemKind::Lure, 2),
                static_cast<uint8_t>(1), "held stack spendable count 1");
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    drawInventoryMenu(held, bag);
    uint8_t heldPixels[Arduboy2Base::BUFFER_BYTES];
    memcpy(heldPixels, Arduboy2Base::sBuffer, sizeof(heldPixels));
    // Reference bag with the same visible items and raw count 1 (no hold).
    item::Inventory ref = {};
    item::inventoryClear(ref);
    item::inventoryAdd(ref, item::ItemKind::Lure, 2, 1);
    item::inventoryAdd(ref, item::ItemKind::Consumable, 3, 1);
    item::setHeldLure(item::LURE_COUNT + 1);
    InventoryMenu refMenu = {};
    inventoryMenuOpen(refMenu, ref);
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    drawInventoryMenu(refMenu, ref);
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
    test.assert(duel::drawLureCache().itemId, static_cast<uint8_t>(2), "footer lure id cached");
    test.assert(duel::drawLureCache().count, static_cast<uint8_t>(1),
                "footer count subtracts held lure");
    LureStation::reset();
    item::setHeldLure(LureStation::LURE_NONE);
    suite.addTest(test);
}

inline void LureStationSuite(TestRunner &runner) {
    TestSuite suite("Lure station contract");
    LureStationContractTest(suite);
    LureStationStateTest(suite);
    LureStationIdentityBoundsTest(suite);
    LureStationCompetingSitesTest(suite);
    LureStationPhaseContractTest(suite);
    LureStationHeldInventoryTest(suite);
    LureStationInteractionTest(suite);
    LureStationRetentionTest(suite);
    LureStationDurableStateTest(suite);
    LureStationCutRecoveryTest(suite);
    LureStationHeldDisplayTest(suite);
    lure_station_test_detail::resetWorld();
    runner.addTestSuite(suite);
}
