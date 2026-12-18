#pragma once

#include <string.h>
#include "flag_operand.hpp"

#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/TilePropertyWindow.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/World.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/item/KeyItems.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/save/Compaction.hpp"
#include "src/engine/menu/DialogMenu.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/plants/PlantGamestate.hpp"
#include "src/vm/ScriptVM.hpp"
#include "src/vm/opcodes.hpp"

// Generated flag ids (defined by the World.cpp include of the flags mirror);
// tests use the symbols, never literal indices. At the packet .8 cutover
// the lexical generated order is flag_beta_complete, flag_gift, flag_door.
extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_door;
extern uint16_t flag_started;
extern uint16_t flag_lesson;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;
extern uint16_t flag_fossil_complete;

#ifdef __AVR__
// The .8 core VM is stateless: no staging cursor or borrowed-slot pointer
// survives on the object. World consumes EventRequest by value instead.
static_assert(sizeof(ScriptVm) == 1,
              "AVR ScriptVm is the stateless event core only");
#endif

namespace scripts_test_detail {

inline uint16_t readScriptTextCount() {
    uint8_t bytes[2];
    FX::readDataBytes(raw_map_text, bytes, sizeof(bytes));
    return static_cast<uint16_t>(bytes[0]) |
           (static_cast<uint16_t>(bytes[1]) << 8);
}

inline void clearFlags() {
    for (uint8_t flag = 0; flag <= 10; ++flag) clearFlagById(gameState, flag);
    dialogMenu.clear();
}

inline void facePlayer(uint8_t x, uint8_t y, Direction facing) {
    gameState.playerLocation = To1D(x, y);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags = static_cast<uint8_t>(facing);
}

// One fresh A edge through the shipped World interaction path.
inline void pressInteract() {
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    FxReadCounter::resetFrame();
    WorldEngine::interact();
}

inline void releaseButtons() {
    arduboy.currentButtonState = arduboy.previousButtonState = 0;
}

// Seed the faced tile's props in the RAM property window (target at
// row 1, col 1), the same seeding the render path performs.
inline void seedFacedProps(uint8_t x, uint8_t y, uint8_t props) {
    TilePropertyWindow window(worldState().propertyWindow);
    window.begin(static_cast<int16_t>(x) - 1, static_cast<int16_t>(y) - 1);
    uint16_t row[TilePropertyWindow::WINDOW_WIDTH] = {};
    row[1] = TileProps::packTile(9, props);
    window.writeRow(1, row);
}

inline void expectDialogText(FxTest &test, uint16_t textIndex,
                             const __FlashStringHelper *label) {
    test.expectEq(dialogMenu.peek(), true, label);
    if (dialogMenu.peek()) {
        test.expectEq(dialogMenu.pageIndex[0] == textIndex,
                      true, F("script dialog text index"));
    }
}

// Chunk 0 dormant fixture, converted at .8 prep to guarded stand records:
// (1,1) warp (0,0) under flag_door, then (2,2) warp (2,2) under
// flag_beta_complete (stand order, first exact record wins).
inline void expectRealScriptSlot(FxTest &test, uint8_t *slot) {
    // Guard operands are the compiler-emitted (saved byte, bit mask) pair:
    // flag_door is bit 1 of byte 0, flag_beta_complete bit 0 of byte 0. The
    // warp guard skip stays the three-byte warp instruction.
    const uint8_t expected[] = {
        1, 1, 1, 8, static_cast<uint8_t>(EventOpcode::IfFlag), 0,
        static_cast<uint8_t>(1u << flag_door), 3,
        static_cast<uint8_t>(EventOpcode::Warp), 0, 0,
        static_cast<uint8_t>(EventOpcode::End),
        1, 2, 2, 8, static_cast<uint8_t>(EventOpcode::IfFlag), 0,
        static_cast<uint8_t>(1u << flag_beta_complete), 3,
        static_cast<uint8_t>(EventOpcode::Warp), 2, 2,
        static_cast<uint8_t>(EventOpcode::End),
        0,
    };
    const uint24_t address = Chunk::scriptSlotAddr(scripts, 0);
    uint8_t addressBytes[sizeof(address)];
    memcpy(addressBytes, &address, sizeof(address));

    test.expectEq(address == scripts, true, F("chunk zero uses scripts base"));
    test.expectEq(addressBytes[sizeof(address) - 1] != 0, true,
                  F("real script slot address is above 0x010000"));

    FX::readDataBytes(address, slot, Chunk::SCRIPT_SLOT_BYTES);
    for (uint8_t index = 0; index < sizeof(expected); ++index) {
        test.expectEqIdx(slot[index], expected[index],
                         F("chunk zero generated script byte"), index);
    }
    test.expectEq(slot[0], static_cast<uint8_t>(EventRecordTag::Stand),
                  F("dormant slot starts with a stand record"));
    test.expectEq(slot[4], static_cast<uint8_t>(EventOpcode::IfFlag),
                  F("dormant warp is flag guarded"));
}

inline void testDormantRunLocal(FxTest &test, ScriptVm &vm, uint8_t *slot) {
    clearFlags();
    gameState.playerLocation = To1D(1, 1);

    EventRequest request = vm.runLocal(slot, To1D(1, 1), To1D(1, 2),
                                       EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                  F("dormant warp skips while its flag is clear"));

    setFlagById(gameState, flag_door);
    request = vm.runLocal(slot, To1D(1, 1), To1D(1, 2), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::Warp),
                  F("flag_door dormant record returns a warp"));
    test.expectEq(request.a, static_cast<uint8_t>(0), F("dormant warp x"));
    test.expectEq(request.b, static_cast<uint8_t>(0), F("dormant warp y"));
    test.expectEq(gameState.playerLocation, To1D(1, 1),
                  F("core warp leaves caller location intact"));

    clearFlagById(gameState, flag_door);
    setFlagById(gameState, flag_beta_complete);
    request = vm.runLocal(slot, To1D(2, 2), To1D(2, 3), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::Warp),
                  F("beta-complete dormant record returns a warp"));
    test.expectEq(request.a, static_cast<uint8_t>(2), F("dormant warp2 x"));
    test.expectEq(request.b, static_cast<uint8_t>(2), F("dormant warp2 y"));

    clearFlags();
}
// The shipped guide on the real packed cart: fresh gift (one lure + two
// pages), repeat-talk prevention, refusal at a full bag, paged dismissal and
// the started teaching branch. testvm independently runs all four approaches
// and the real text strings.
inline void testGuideWorld(FxTest &test) {
    clearFlags();
    item::inventoryClear(player.inventory);
    facePlayer(16, 5, Direction::UP);
    pressInteract();
    expectDialogText(test, 5, F("gift page"));
    test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                  F("gift pages"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       item::lureId(0, 1)),
                  static_cast<uint8_t>(1), F("one gift lure"));
    test.expectEq(gameState.playerLocation, To1D(16, 5), F("gift no warp"));
    dialogMenu.clear();
    // Repeat talk: gifted branch, no duplicate.
    pressInteract();
    expectDialogText(test, 3, F("repeat page"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       item::lureId(0, 1)),
                  static_cast<uint8_t>(1), F("no dup gift"));
    dialogMenu.clear();
    // Paged dismissal: one fresh A per page; held A never advances.
    clearFlags();
    item::inventoryClear(player.inventory);
    pressInteract();
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    WorldEngine::runMap(worldState());
    test.expectEq(dialogMenu.peek(), true, F("held A keeps page"));
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    WorldEngine::runMap(worldState());
    test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                  F("fresh A pops one page"));
    WorldEngine::runMap(worldState());
    test.expectEq(dialogMenu.peek(), false, F("last page dismissed"));
    releaseButtons();
    clearFlags();
    releaseButtons();
}
inline void testDoorsWorld(FxTest &test) {
    // Outbound door: stand on (12,7), any facing, warp to (12,9).
    clearFlags();
    facePlayer(12, 7, Direction::DOWN);
    pressInteract();
    test.expectEq(gameState.playerLocation, To1D(12, 9),
                  F("door out warps to the gate"));
    test.expectEq(dialogMenu.peek(), false, F("door out queues no dialog"));
    test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(1),
                  F("door out reads one slot"));
    test.expectEq(
        static_cast<uint8_t>(worldState().motion.directionAndFlags & 0x03),
        static_cast<uint8_t>(Direction::DOWN),
        F("door warp restores facing"));
    releaseButtons();

    // Return door: stand on (12,9) warp to (12,7). Dispatched through
    // interact() directly (the same call runMap makes; runMap's own
    // post-warp sync is covered by the dismissal case above and the
    // beta/world-player runMap suites, and its menu probe reads on this
    // frame are outside the interact transition budget asserted here).
    clearFlags();
    facePlayer(12, 9, Direction::DOWN);
    pressInteract();
    test.expectEq(gameState.playerLocation, To1D(12, 7),
                  F("door in warps back to the door"));
    test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(1),
                  F("door in reads one slot"));
    WorldEngine::syncFromLocation(worldState());
    releaseButtons();

    // Facing a door from beside it does not warp: stand is exact-current
    // only, never a face trigger.
    clearFlags();
    facePlayer(12, 8, Direction::UP);
    pressInteract();
    test.expectEq(gameState.playerLocation, To1D(12, 8),
                  F("facing the door from beside it does not warp"));
    test.expectEq(dialogMenu.peek(), false, F("beside-door A is silent"));
    releaseButtons();

    // Standing on the door facing away still warps (stand ignores facing;
    // the record compares the standing tile only).
    facePlayer(12, 7, Direction::UP);
    pressInteract();
    test.expectEq(gameState.playerLocation, To1D(12, 9),
                  F("stand warp ignores facing direction"));
    releaseButtons();
    clearFlags();
}

// Landmark ownership on device: the compiled face records own their
// tiles (rest packet .9, box/plot packet .10, boss packet .16). Each
// press reads its slot once through World and the returned request is
// the only effect — no native intercept remains to dual-execute.
inline void testNativeLandmarkPrecedence(FxTest &test) {
    // Box (packet .10): the face record owns the tile — one slot read
    // through World and the picker opens from the returned request.
    clearFlags();
    LureZone::closePicker();
    setFlagById(gameState, flag_gift);
    facePlayer(9, 3, Direction::UP);
    seedFacedProps(9, 2, TileProps::PROP_SPARE);
    pressInteract();
    test.expectEq(LureZone::pickerOpen(), true,
                  F("script box opens the picker at .10"));
    test.expectEq(FxReadCounter::count() > 0, true,
                  F("script box reads its slot"));
    test.expectEq(dialogMenu.peek(), false, F("script box queues no dialog"));
    LureZone::closePicker();
    releaseButtons();

    // Plot (packet .10): the face record plants stage 1 through the
    // Plant request and queues Growing in the same dispatch.
    plants = PlantGameState{};
    setFlagById(gameState, flag_started);
    facePlayer(14, 3, Direction::UP);
    seedFacedProps(14, 2, TileProps::PROP_PLANTABLE);
    pressInteract();
    test.expectEq(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                  static_cast<uint8_t>(1),
                  F("script plot plants stage 1 at .10"));
    test.expectEq(FxReadCounter::count() > 0, true,
                  F("script plot reads its slot"));
    expectDialogText(test, 11, F("script plot queues Growing"));
    dialogMenu.clear();
    releaseButtons();

    // Rest (packet .9): the face script owns the tile now — one slot
    // read, the direct in-dispatch heal of the occupied party, and the
    // scripted Party rested dialog queued by the same dispatch.
    player.basic();
    player.creatureHPs[0] = 0;
    facePlayer(9, 4, Direction::RIGHT);
    pressInteract();
    test.expectEq(player.creatureHPs[0], player.party[0].hp,
                  F("script rest heals the occupied party"));
    test.expectEq(FxReadCounter::count() > 0, true,
                  F("script rest reads its slot"));
    expectDialogText(test, 7, F("script rest queues Party rested"));
    dialogMenu.clear();
    releaseButtons();

    // Boss completed (packet .16): the face record owns the tile. The
    // slot is read, the reminder say queues (text 6) and stops, and no
    // battle starts — no native ending message remains.
    player.basic();
    clearFlags();
    setFlagById(gameState, flag_beta_complete);
    gameState.state = GameState_t::WORLD;
    facePlayer(20, 9, Direction::RIGHT);
    pressInteract();
    test.expectEq(gameState.state, GameState_t::WORLD, F("boss stays"));
    expectDialogText(test, 14, F("boss reminder"));
    dialogMenu.clear();
    releaseButtons();

    // Boss unmet: the face record returns Train 24 and World enters the
    // trainer battle from it at normal (unmutated) HP on both sides.
    clearFlags();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    facePlayer(20, 9, Direction::RIGHT);
    pressInteract();
    test.expectEq(gameState.state, GameState_t::BATTLE, F("boss starts"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
    releaseButtons();
    clearFlags();
    plants = PlantGameState{};
}

// VM-level semantics for records World also dispatches live: picker/train
// return typed requests, rest applies a direct party heal during dispatch
// while queueing its say, the plot record yields Plant/Harvest requests with
// the stage guards and ok says driven by caller-supplied facts (packet .10),
// and the boss record's guarded say+stop runs on real bytes.
inline void testVmTerminalAndUnhandled(FxTest &test, ScriptVm &vm,
                                       uint8_t *slot) {
    const uint16_t chunk1 = Chunk::chunkOfLocation(To1D(9, 2));
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts, chunk1), slot, 128);

    EventRequest request = vm.runLocal(slot, To1D(8, 2), To1D(9, 2),
                                       EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::None),
                  F("box without the gift points at the guide"));
    setFlagById(gameState, flag_gift);
    request = vm.runLocal(slot, To1D(8, 2), To1D(9, 2), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::PickerStarter),
                  F("gifted box returns the starter picker request"));

    clearFlags();
    setFlagById(gameState, flag_gift);
    player.basic();
    player.creatureHPs[0] = 0;
    request = vm.runLocal(slot, To1D(9, 4), To1D(10, 4), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::None),
                  F("rest heal ends with no request"));
    test.expectEq(dialogMenu.peek(), true,
                  F("rest heal continues to its say"));
    expectDialogText(test, 7, F("rest VM queues Party rested"));
    dialogMenu.clear();
    // The shared VM executes Heal immediately on the occupied party during
    // dispatch; no Heal request reaches World.
    test.expectEq(player.creatureHPs[0], player.party[0].hp,
                  F("VM heals the occupied party directly"));

    // Default facts supply no plot stage: every stage guard is false,
    // the unguarded harvest executes, probes not-ok, queues Bag full,
    // and yields Harvest(0, not-ok) for the World consumer.
    setFlagById(gameState, flag_started);
    item::inventoryClear(player.inventory);
    request = vm.runLocal(slot, To1D(13, 2), To1D(14, 2), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::Harvest),
                  F("plot record yields a Harvest request at .10"));
    test.expectEq(request.a, static_cast<uint8_t>(FIRST_BETA_PLOT_INDEX),
                  F("default facts harvest plot 0"));
    test.expectEq(request.b, static_cast<uint8_t>(0),
                  F("default facts harvest not-ok"));
    test.expectEq(request.c,
                  static_cast<uint8_t>(FIRST_BETA_HARVEST_ITEM + 1),
                  F("harvest encodes reward item + 1"));
    expectDialogText(test, 13, F("default facts queue Bag full"));
    dialogMenu.clear();

    // Supplied stage fact, empty plot: plant executes, the local stage
    // moves to 1, Growing queues, and Plant yields at the stop. The VM
    // mutates neither stages nor bag (World applies the request).
    {
        EventFacts facts;
        facts.stagePlot = FIRST_BETA_PLOT_INDEX;
        facts.stage = 0;
        request = vm.runLocal(slot, To1D(13, 2), To1D(14, 2), facts);
        test.expectEq(request.kind,
                      static_cast<uint8_t>(EventRequestKind::Plant),
                      F("empty plot yields Plant"));
        test.expectEq(request.a, static_cast<uint8_t>(FIRST_BETA_PLOT_INDEX),
                      F("plant targets plot 0"));
        expectDialogText(test, 11, F("just-planted plot queues Growing"));
        dialogMenu.clear();
    }

    // Supplied stage fact, mature with room: harvest probes ok, Lure
    // picked queues, Harvest(0, ok) yields, and the VM adds nothing.
    {
        EventFacts facts;
        facts.stagePlot = FIRST_BETA_PLOT_INDEX;
        facts.stage = 3;
        request = vm.runLocal(slot, To1D(13, 2), To1D(14, 2), facts);
        test.expectEq(request.kind,
                      static_cast<uint8_t>(EventRequestKind::Harvest),
                      F("mature plot yields Harvest"));
        test.expectEq(request.b, static_cast<uint8_t>(1),
                      F("mature harvest with room is ok"));
        test.expectEq(request.c,
                      static_cast<uint8_t>(FIRST_BETA_HARVEST_ITEM + 1),
                      F("mature harvest encodes reward item + 1"));
        expectDialogText(test, 12, F("mature harvest queues Lure picked"));
        dialogMenu.clear();
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                           FIRST_BETA_HARVEST_ITEM),
                      static_cast<uint8_t>(0),
                      F("VM harvest probe adds nothing"));
    }

    // Supplied stage facts 1 and 2: Growing queues at the matching
    // guard and the body stops; no request, no item.
    for (uint8_t stage = 1; stage <= 2; ++stage) {
        EventFacts facts;
        facts.stagePlot = FIRST_BETA_PLOT_INDEX;
        facts.stage = stage;
        request = vm.runLocal(slot, To1D(13, 2), To1D(14, 2), facts);
        test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                      F("growing plot yields no request"));
        expectDialogText(test, 11, F("growing plot queues Growing"));
        dialogMenu.clear();
    }

    const uint16_t chunk66 = Chunk::chunkOfLocation(To1D(20, 9));
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts, chunk66), slot, 128);
    clearFlags();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    request = vm.runLocal(slot, To1D(20, 9), To1D(21, 9), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::Train),
                  F("boss train"));
    test.expectEq(request.a, static_cast<uint8_t>(24), F("boss row"));

    setFlagById(gameState, flag_beta_complete);
    request = vm.runLocal(slot, To1D(20, 9), To1D(21, 9), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                  F("boss stops"));
    expectDialogText(test, 14, F("boss text"));
    clearFlags();

    // Crystal packed records: A5 departure gate, A6 return, station5, plot5
    // and repeat-safe boss row 29.
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts,
        Chunk::chunkOfLocation(To1D(36, 31))), slot, 128);
    request = vm.runLocal(slot, To1D(36, 31), To1D(36, 32), EventFacts());
    bool w6 = request.kind == static_cast<uint8_t>(EventRequestKind::None);
    setFlagById(gameState, flag_market_complete);
    request = vm.runLocal(slot, To1D(36, 31), To1D(36, 32), EventFacts());
    w6 &= request.kind == static_cast<uint8_t>(EventRequestKind::Warp) &&
          request.a == 36 && request.b == 33;
    test.expectEq(w6, true, F("A5/A6 departure gate"));
    clearFlags();
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts,
        Chunk::chunkOfLocation(To1D(37, 32))), slot, 128);
    request = vm.runLocal(slot, To1D(37, 32), To1D(37, 33), EventFacts());
    test.expectEq(request.kind == static_cast<uint8_t>(EventRequestKind::Warp) &&
                  request.a == 36 && request.b == 30, true,
                  F("A6 return warp"));
    LureStation::reset();
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts,
        Chunk::chunkOfLocation(To1D(40, 33))), slot, 128);
    request = vm.runLocal(slot, To1D(40, 34), To1D(40, 33), EventFacts());
    w6 = request.kind == static_cast<uint8_t>(EventRequestKind::Station) &&
         request.a == 5;
    EventFacts plotFacts;
    plotFacts.stagePlot = 5;
    request = vm.runLocal(slot, To1D(41, 35), To1D(41, 34), plotFacts);
    w6 &= request.kind == static_cast<uint8_t>(EventRequestKind::Plant) &&
          request.a == 5;
    test.expectEq(w6, true, F("Crystal station5/plot5 records"));
    dialogMenu.clear();
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts,
        Chunk::chunkOfLocation(To1D(30, 38))), slot, 128);
    request = vm.runLocal(slot, To1D(29, 38), To1D(30, 38), EventFacts());
    w6 = request.kind == static_cast<uint8_t>(EventRequestKind::Train) &&
         request.a == 29;
    setFlagById(gameState, flag_crystal_complete);
    dialogMenu.clear();
    request = vm.runLocal(slot, To1D(29, 38), To1D(30, 38), EventFacts());
    w6 &= request.kind == static_cast<uint8_t>(EventRequestKind::None) &&
          dialogMenu.peek();
    test.expectEq(w6, true, F("Crystal boss row29"));
    expectDialogText(test, 31, F("Cavern cleared text"));
    dialogMenu.clear();
    clearFlags();

    // A paged say with the maximum u8 page ID (255, encoded as BE-u16
    // 0x00FF) queues it intact; out-of-range indices are rejected by the
    // host profile before packing (world-script-profile-test).
    memset(slot, 0, 128);
    const uint8_t maxPageSay[] = {2, 16, 4, 5, 1, 1, 0, 255, 0};
    memcpy(slot, maxPageSay, sizeof(maxPageSay));
    request = vm.runLocal(slot, To1D(15, 4), To1D(16, 4), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                  F("max-page say ends with no request"));
    test.expectEq(dialogMenu.peek(), true,
                  F("max-page say queues one page"));
    test.expectEq(dialogMenu.pageIndex[0], static_cast<uint16_t>(255),
                  F("max page id retained"));
    dialogMenu.clear();
    test.expectEq(dialogMenu.peek(), false,
                  F("max-page queue clears to empty"));
    test.expectEq(readScriptTextCount() > 6, true,
                  F("generated text table is populated"));
}

// Global slots on the packed cart in plan SS4 order (packet P06):
// start (2048) say cue; wild_win (2049) heals/xp (P05); defeat
// (2050) heal/say/warp; trainer_win (2051) boss-guarded set+say; chosen
// (2052) two says after its guard; refused (2053) one say; battle_open
// (2054) lesson-guarded three says (P12); draw_hit (2055) two says,
// draw_miss (2056) and draw_full (2057) one say each (P12);
// moved/blocked are stop stubs until P13. Compact table form keeps this
// suite inside its flash floor (device sketches share the 29,696 B
// budget with shipping).
inline void testGlobalStopBodies(FxTest &test, ScriptVm &vm, uint8_t *slot) {
    test.expectEq(Chunk::scriptSlotOffset(2059) ==
                      static_cast<uint24_t>(2059) * 128,
                  true, F("slot offset"));
    struct GlobalExpect {
        uint8_t opcode;
        uint8_t headText; // valid when dialogs > 0
        uint8_t dialogs;
    };
    static const GlobalExpect kExpect[12] = {
        {static_cast<uint8_t>(EventOpcode::Say), 16, 1}, // start -> guide
        {static_cast<uint8_t>(EventOpcode::Heals), 0, 0}, // P05: heals+xp only
        {static_cast<uint8_t>(EventOpcode::Heal), 26, 1}, // defeat recovery
        {static_cast<uint8_t>(EventOpcode::IfTrainer), 0, 0},
        {static_cast<uint8_t>(EventOpcode::IfFlag), 21, 2}, // chosen
        {static_cast<uint8_t>(EventOpcode::Say), 23, 2},    // refused
        {static_cast<uint8_t>(EventOpcode::IfFlag), 17, 3}, // battle_open lesson (P12)
        {static_cast<uint8_t>(EventOpcode::Say), 33, 3},    // draw_hit (shifted by Bay..Fossil cleared)
        {static_cast<uint8_t>(EventOpcode::Say), 25, 1},    // draw_miss (LS8)
        {static_cast<uint8_t>(EventOpcode::Say), 36, 1},    // draw_full (shifted by Bay..Fossil cleared)
        {static_cast<uint8_t>(EventOpcode::Stop), 0, 0},    // moved stub
        {static_cast<uint8_t>(EventOpcode::Stop), 0, 0},    // blocked stub
    };
    for (uint8_t index = 0; index < 12; ++index) {
        FX::readDataBytes(Chunk::globalScriptSlotAddr(scripts, index), slot,
                          Chunk::SCRIPT_SLOT_BYTES);
        clearFlags();
        dialogMenu.clear();
        const EventRequest request = vm.runGlobal(slot, EventFacts());
        test.expectEqIdx(slot[0], kExpect[index].opcode,
                         F("global first opcode"), index);
        test.expectEqIdx(dialogMenu.dialogCount, kExpect[index].dialogs,
                         F("global dialog count"), index);
        if (kExpect[index].dialogs > 0) {
            test.expectEqIdx(
                static_cast<uint8_t>(dialogMenu.pageIndex[0]),
                kExpect[index].headText, F("global head text"), index);
        }
        if (index == 2) {
            test.expectEq(request.kind,
                          static_cast<uint8_t>(EventRequestKind::Warp),
                          F("defeat warps"));
            test.expectEq(request.a, static_cast<uint8_t>(12), F("defeat wx"));
            test.expectEq(request.b, static_cast<uint8_t>(4), F("defeat wy"));
        }
        if (index == 4) {
            test.expectEq(getFlagById(gameState, flag_started), true,
                          F("chosen sets started"));
            dialogMenu.popMenu();
            test.expectEq(
                static_cast<uint8_t>(dialogMenu.pageIndex[0]),
                static_cast<uint8_t>(22), F("chosen second prompt"));
        }
        if (index == 6) {
            // P12: the lesson body records flag_lesson on its first run;
            // a second run (the taught state) queues no page.
            test.expectEq(getFlagById(gameState, flag_lesson), true,
                          F("battle_open sets lesson"));
            dialogMenu.clear();
            vm.runGlobal(slot, EventFacts());
            test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(0),
                          F("taught battle_open queues none"));
        }
        if (index == 3) {
            test.expectEq(slot[1], static_cast<uint8_t>(24), F("tw row"));
            test.expectEq(getFlagById(gameState, flag_beta_complete), false,
                          F("tw other"));
            EventFacts bossFacts;
            bossFacts.trainer = 24;
            vm.runGlobal(slot, bossFacts);
            test.expectEq(getFlagById(gameState, flag_beta_complete), true,
                          F("tw sets"));
            test.expectEq(
                static_cast<uint8_t>(dialogMenu.pageIndex[0]),
                static_cast<uint8_t>(14), F("tw ending text"));
            dialogMenu.clear();
            EventFacts marketFacts;
            marketFacts.trainer = 28;
            vm.runGlobal(slot, marketFacts);
            test.expectEq(getFlagById(gameState, flag_market_complete) &&
                          dialogMenu.dialogCount == static_cast<uint8_t>(1) &&
                          dialogMenu.pageIndex[0] == static_cast<uint16_t>(30),
                          true, F("tw market branch"));
            dialogMenu.clear();
            EventFacts crystalFacts;
            crystalFacts.trainer = 29;
            vm.runGlobal(slot, crystalFacts);
            test.expectEq(getFlagById(gameState, flag_crystal_complete) &&
                          dialogMenu.dialogCount == static_cast<uint8_t>(1) &&
                          dialogMenu.pageIndex[0] == static_cast<uint16_t>(31),
                          true, F("tw crystal branch"));
            dialogMenu.clear();
            EventFacts fossilFacts;
            fossilFacts.trainer = 30;
            vm.runGlobal(slot, fossilFacts);
            test.expectEq(getFlagById(gameState, flag_fossil_complete) &&
                          dialogMenu.dialogCount == static_cast<uint8_t>(1) &&
                          dialogMenu.pageIndex[0] == static_cast<uint16_t>(32),
                          true, F("tw fossil branch"));
        }
        dialogMenu.clear();
    }
}

// The popup renderer path retained from the legacy suite: an active
// script-text popup blocks a fresh A in runMap (dismissal, no slot read).
inline void testPopupBlocksScript(FxTest &test) {
    clearFlags();
    gameState.playerLocation = To1D(12, 7);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::DOWN);
    dialogMenu.clear();
    dialogMenu.pushScriptPage(0, false);
    arduboy.clear();
    dialogMenu.drawPopMenu();
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.expectEq(gameState.playerLocation, To1D(12, 7),
                  F("world popup blocks the door script"));
    test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(0),
                  F("world popup avoids script read"));
    test.expectEq(dialogMenu.peek(), false, F("world A dismisses popup"));
    releaseButtons();
    dialogMenu.clear();
}

// Packet .10 end-to-end device proof on the packed cart: a full bag at
// maturity holds (no gain, no reset) and a retry harvests once through
// World; LS8's authored box face opens station site 0, where a fresh A
// reserves the selected lure without spending it and held A never places.
// The delayed visit itself is covered by test_lure_station/view.
inline void testPlotAndPickerWorld(FxTest &test) {
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    plants = PlantGameState{};
    plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
    plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
    plants.plantStages.increment(FIRST_BETA_PLOT_INDEX);
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       FIRST_BETA_HARVEST_ITEM, item::COUNT_MAX);
    facePlayer(14, 3, Direction::UP);
    pressInteract();
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       FIRST_BETA_HARVEST_ITEM),
                  static_cast<uint8_t>(item::COUNT_MAX), F("full bag held"));
    test.expectEq(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                  static_cast<uint8_t>(3), F("maturity held at full bag"));
    expectDialogText(test, 13, F("full bag queues Bag full"));
    releaseButtons();
    dialogMenu.clear();

    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       FIRST_BETA_HARVEST_ITEM,
                       static_cast<uint8_t>(item::COUNT_MAX - 1));
    facePlayer(14, 3, Direction::UP);
    pressInteract();
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       FIRST_BETA_HARVEST_ITEM),
                  static_cast<uint8_t>(item::COUNT_MAX), F("retry harvests once"));
    test.expectEq(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                  static_cast<uint8_t>(1), F("retry resets to planted"));
    expectDialogText(test, 12, F("retry queues Lure picked"));
    releaseButtons();
    dialogMenu.clear();

    // LS8: the authored box face opens station site 0. Empty station shows
    // compatible lures; a fresh A reserves the selected lure (no spend, no
    // immediate recruit), while held A does nothing.
    storeFresh();
    LureStation::reset();
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(0, 2), 1);
    LureZone::clear();
    LureZone::closePicker();
    facePlayer(9, 3, Direction::UP);
    pressInteract();
    test.expectEq(LureZone::pickerOpen(), true, F("box opens station picker"));
    test.expectEq(LureStation::active(), false, F("station idle"));
    releaseButtons();
    // Held A (no fresh edge) reserves nothing and reads nothing.
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.expectEq(LureZone::pickerOpen(), true, F("held A keeps picker open"));
    test.expectEq(LureStation::active(), false, F("held A keeps station idle"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("held A reads nothing"));
    // Fresh A places the selected lure at site 0: reservation, not spend.
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    releaseButtons();
    test.expectEq(LureZone::pickerOpen(), false, F("placement closes picker"));
    test.expectEq(LureStation::active(), true, F("placement reserves visit"));
    test.expectEq(LureStation::activeSite(), static_cast<uint8_t>(0),
                  F("placement site 0"));
    test.expectEq(LureStation::activeLure(), item::lureId(0, 2),
                  F("placement lure"));
    test.expectEq(LureStation::boxFrame(), static_cast<uint8_t>(5),
                  F("baited frame"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       item::lureId(0, 2)),
                  static_cast<uint8_t>(1), F("reserved not spent"));
    test.expectEq(item::inventorySpendableCount(player.inventory,
                                                item::ItemKind::Lure,
                                                item::lureId(0, 2)),
                  static_cast<uint8_t>(0), F("reserved spendable 0"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(2),
                  F("placement reads"));
    test.expectEq(dialogMenu.peek(), false, F("no chosen dialog yet"));
    LureStation::reset();
    LureZone::closePicker();
    LureZone::clear();
}

} // namespace scripts_test_detail

inline void test_scripts(FxTest &test, ScriptVm &vm, uint8_t *slot) {
    using namespace scripts_test_detail;
    expectRealScriptSlot(test, slot);
    testDormantRunLocal(test, vm, slot);
    testGuideWorld(test);
    testDoorsWorld(test);
    testNativeLandmarkPrecedence(test);
    testVmTerminalAndUnhandled(test, vm, slot);
    testPlotAndPickerWorld(test);
    testGlobalStopBodies(test, vm, slot);
    testPopupBlocksScript(test);
    clearFlags();
    LureZone::closePicker();
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    releaseButtons();
}
