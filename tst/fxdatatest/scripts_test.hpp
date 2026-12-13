#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/TilePropertyWindow.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/World.hpp"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/item/KeyItems.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/engine/menu/DialogMenu.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/plants/PlantGamestate.hpp"
#include "src/vm/ScriptVM.hpp"
#include "src/vm/opcodes.hpp"

// Generated flag ids (defined by the World.cpp include of the flags mirror);
// tests use the symbols, never literal indices. At the packet .8 cutover
// the lexical generated order is flag_beta_complete, flag_caught, flag_door.
extern uint16_t flag_beta_complete;
extern uint16_t flag_caught;
extern uint16_t flag_door;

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
    for (uint8_t flag = 0; flag < 8; ++flag) gameState.clearFlag(flag);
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
        test.expectEq(dialogMenu.head().type, SCRIPT_TEXT,
                      F("script dialog is script text"));
        test.expectEq(dialogMenu.head().textAddress ==
                          static_cast<uint24_t>(textIndex),
                      true, F("script dialog text index"));
    }
}

// Chunk 0 dormant fixture, converted at .8 prep to guarded stand records:
// (1,1) warp (0,0) under flag_door, then (2,2) warp (2,2) under
// flag_beta_complete (stand order, first exact record wins).
inline void expectRealScriptSlot(FxTest &test, uint8_t *slot) {
    const uint8_t expected[] = {
        1, 1, 1, 7, 16, static_cast<uint8_t>(flag_door), 3, 5, 0, 0, 0,
        1, 2, 2, 7, 16, static_cast<uint8_t>(flag_beta_complete), 3, 5, 2, 2, 0,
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

    gameState.setFlag(flag_door);
    request = vm.runLocal(slot, To1D(1, 1), To1D(1, 2), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::Warp),
                  F("flag_door dormant record returns a warp"));
    test.expectEq(request.a, static_cast<uint8_t>(0), F("dormant warp x"));
    test.expectEq(request.b, static_cast<uint8_t>(0), F("dormant warp y"));
    test.expectEq(gameState.playerLocation, To1D(1, 1),
                  F("core warp leaves caller location intact"));

    gameState.clearFlag(flag_door);
    gameState.setFlag(flag_beta_complete);
    request = vm.runLocal(slot, To1D(2, 2), To1D(2, 3), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::Warp),
                  F("beta-complete dormant record returns a warp"));
    test.expectEq(request.a, static_cast<uint8_t>(2), F("dormant warp2 x"));
    test.expectEq(request.b, static_cast<uint8_t>(2), F("dormant warp2 y"));

    clearFlags();
}

// The shipped guide interaction from every side, on the real packed cart.
// This is the packet .8 acceptance path: west and north failed silently
// against the .1 control (single-chunk dispatch).
inline void testGuideWorld(FxTest &test) {
    const uint8_t approaches[][3] = {
        {16, 5, static_cast<uint8_t>(Direction::UP)},
        {15, 4, static_cast<uint8_t>(Direction::RIGHT)},
        {16, 3, static_cast<uint8_t>(Direction::DOWN)},
        {17, 4, static_cast<uint8_t>(Direction::LEFT)},
    };
    for (uint8_t index = 0; index < 4; ++index) {
        clearFlags();
        facePlayer(approaches[index][0], approaches[index][1],
                   static_cast<Direction>(approaches[index][2]));
        const uint16_t before = gameState.playerLocation;
        pressInteract();
        // Generated uncaught guide response is text 1 (see scripts.hpp
        // blob2 and the host-guard text framing). The A-press transition
        // reads, each declared via transitionExact on this frame only:
        // 1 slot + 1 say text-count validation + 4 dialog-prepare lookups
        // (count, offset, length, text bytes in DialogMenu::prepareHead).
        expectDialogText(test, 1, F("guide queues from every side"));
        test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(6),
                      F("guide A transition reads are slot+say+dialog"));
        test.expectEq(gameState.playerLocation, before,
                      F("guide A does not warp"));
        dialogMenu.clear();
        releaseButtons();
    }

    // Dismissal contract on the south approach: held A neither dismisses
    // nor retriggers, one fresh A dismisses with no slot read, a held A
    // after dismissal stays silent, and a fresh A talks again.
    clearFlags();
    facePlayer(16, 5, Direction::UP);
    pressInteract();
    expectDialogText(test, 1, F("talk again setup queues guide text"));

    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    WorldEngine::runMap(worldState());
    test.expectEq(dialogMenu.peek(), true, F("held A does not dismiss dialog"));

    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.expectEq(dialogMenu.peek(), false, F("fresh A dismisses guide dialog"));
    test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(0),
                  F("dismissal reads no script slot"));

    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    WorldEngine::interact();
    test.expectEq(dialogMenu.peek(), false,
                  F("held A after dismissal does not retrigger"));

    pressInteract();
    expectDialogText(test, 1, F("fresh A talks to the guide again"));
    dialogMenu.clear();
    releaseButtons();

    // Caught branch: guarded say text 0, then guarded stop — exactly one
    // dialog queues.
    clearFlags();
    gameState.setFlag(flag_caught);
    facePlayer(16, 5, Direction::UP);
    pressInteract();
    expectDialogText(test, 0, F("caught guide response is text 0"));
    dialogMenu.popMenu();
    releaseButtons();

    // Wrong facing never talks: west-side player facing away, and a
    // south-side player facing away from the guide.
    clearFlags();
    facePlayer(15, 4, Direction::LEFT);
    pressInteract();
    test.expectEq(dialogMenu.peek(), false, F("west wrong-facing A is silent"));
    test.expectEq(FxReadCounter::count(), static_cast<uint16_t>(1),
                  F("wrong-facing A reads one slot and stops"));

    facePlayer(16, 5, Direction::DOWN);
    pressInteract();
    test.expectEq(dialogMenu.peek(), false,
                  F("south wrong-facing A is silent"));
    releaseButtons();
    clearFlags();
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
    facePlayer(14, 3, Direction::UP);
    seedFacedProps(14, 2, TileProps::PROP_PLANTABLE);
    pressInteract();
    test.expectEq(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                  static_cast<uint8_t>(1),
                  F("script plot plants stage 1 at .10"));
    test.expectEq(FxReadCounter::count() > 0, true,
                  F("script plot reads its slot"));
    expectDialogText(test, 3, F("script plot queues Growing"));
    dialogMenu.clear();
    releaseButtons();

    // Rest (packet .9): the face script owns the tile now — one slot
    // read, heal of the occupied party via the Heal request, and the
    // scripted Party rested dialog queued by the same dispatch.
    player.basic();
    player.creatureHPs[0] = 0;
    facePlayer(9, 4, Direction::RIGHT);
    pressInteract();
    test.expectEq(player.creatureHPs[0], player.party[0].hp,
                  F("script rest heals the occupied party"));
    test.expectEq(FxReadCounter::count() > 0, true,
                  F("script rest reads its slot"));
    expectDialogText(test, 2, F("script rest queues Party rested"));
    dialogMenu.clear();
    releaseButtons();

    // Boss completed (packet .16): the face record owns the tile. The
    // slot is read, the reminder say queues (text 6) and stops, and no
    // battle starts — no native ending message remains.
    player.basic();
    clearFlags();
    gameState.setFlag(flag_beta_complete);
    gameState.state = GameState_t::WORLD;
    facePlayer(20, 9, Direction::RIGHT);
    pressInteract();
    test.expectEq(gameState.state, GameState_t::WORLD, F("boss stays"));
    expectDialogText(test, 6, F("boss reminder"));
    dialogMenu.clear();
    releaseButtons();

    // Boss unmet: the face record returns Train 24 and World enters the
    // trainer battle from it at normal (unmutated) HP on both sides.
    clearFlags();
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
// return typed requests, rest heal yields a Heal request after queuing
// its say, the plot record yields Plant/Harvest requests with the stage
// guards and ok says driven by caller-supplied facts (packet .10), and
// the boss record's guarded say+stop runs on real bytes.
inline void testVmTerminalAndUnhandled(FxTest &test, ScriptVm &vm,
                                       uint8_t *slot) {
    const uint16_t chunk1 = Chunk::chunkOfLocation(To1D(9, 2));
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts, chunk1), slot, 128);

    EventRequest request = vm.runLocal(slot, To1D(8, 2), To1D(9, 2),
                                       EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::Picker),
                  F("box record returns a picker request"));

    clearFlags();
    player.basic();
    player.creatureHPs[0] = 0;
    request = vm.runLocal(slot, To1D(9, 4), To1D(10, 4), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::Heal),
                  F("rest face record yields a Heal request"));
    test.expectEq(dialogMenu.peek(), true,
                  F("rest heal continues to its say"));
    expectDialogText(test, 2, F("rest VM queues Party rested"));
    dialogMenu.clear();
    // The VM itself does not heal on the Heal-request path; World applies
    // it (proven end-to-end in the precedence case above).
    test.expectEq(player.creatureHPs[0], static_cast<uint8_t>(0),
                  F("VM leaves the heal to its consumer"));

    // Default facts supply no plot stage: every stage guard is false,
    // the unguarded harvest executes, probes not-ok, queues Bag full,
    // and yields Harvest(0, not-ok) for the World consumer.
    item::inventoryClear(player.inventory);
    request = vm.runLocal(slot, To1D(13, 2), To1D(14, 2), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::Harvest),
                  F("plot record yields a Harvest request at .10"));
    test.expectEq(request.a, static_cast<uint8_t>(FIRST_BETA_PLOT_INDEX),
                  F("default facts harvest plot 0"));
    test.expectEq(request.b, static_cast<uint8_t>(0),
                  F("default facts harvest not-ok"));
    expectDialogText(test, 5, F("default facts queue Bag full"));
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
        expectDialogText(test, 3, F("just-planted plot queues Growing"));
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
        expectDialogText(test, 4, F("mature harvest queues Lure picked"));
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
        expectDialogText(test, 3, F("growing plot queues Growing"));
        dialogMenu.clear();
    }

    const uint16_t chunk66 = Chunk::chunkOfLocation(To1D(20, 9));
    FX::readDataBytes(Chunk::scriptSlotAddr(scripts, chunk66), slot, 128);
    clearFlags();
    request = vm.runLocal(slot, To1D(20, 9), To1D(21, 9), EventFacts());
    test.expectEq(request.kind,
                  static_cast<uint8_t>(EventRequestKind::Train),
                  F("boss train"));
    test.expectEq(request.a, static_cast<uint8_t>(24), F("boss row"));

    gameState.setFlag(flag_beta_complete);
    request = vm.runLocal(slot, To1D(20, 9), To1D(21, 9), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                  F("boss stops"));
    expectDialogText(test, 6, F("boss text"));
    clearFlags();

    // An out-of-range say index queues nothing and ends cleanly.
    memset(slot, 0, 128);
    const uint8_t invalidSay[] = {2, 16, 4, 4, 1, 0xFF, 0xFF, 0};
    memcpy(slot, invalidSay, sizeof(invalidSay));
    request = vm.runLocal(slot, To1D(15, 4), To1D(16, 4), EventFacts());
    test.expectEq(request.kind, static_cast<uint8_t>(EventRequestKind::None),
                  F("invalid say ends with no request"));
    test.expectEq(dialogMenu.peek(), false,
                  F("say past the text table queues nothing"));
    test.expectEq(readScriptTextCount() > 6, true,
                  F("generated text table is populated"));
}

// Global slots on the packed cart: start (2048) is the live packet .9
// cue body (say; end-to-end through WorldEngine::fireStart in the beta
// area suite); refused (2052) and defeat (2054) are the live packet .11
// bodies, wild_win (2050) is the live packet .12 body (material;
// heals; xp; ...) and deposit (2049), stored (2051) and missed (2053)
// are the live packet .13 bodies, and trainer_win (2055) is the live
// packet .16 body, each dispatched by World at its transition.
inline void testGlobalStopBodies(FxTest &test, ScriptVm &vm, uint8_t *slot) {
    test.expectEq(Chunk::scriptSlotOffset(2055) ==
                      static_cast<uint24_t>(2055) * 128,
                  true, F("slot offset"));
    test.expectEq(Chunk::scriptSlotOffset(2055) > 0x010000, true,
                  F("slot above 16 bits"));
    for (uint8_t index = 0; index < 8; ++index) {
        FX::readDataBytes(Chunk::globalScriptSlotAddr(scripts, index), slot,
                          Chunk::SCRIPT_SLOT_BYTES);
        clearFlags();
        dialogMenu.clear();
        const EventRequest request = vm.runGlobal(slot, EventFacts());
        if (index == 0) {
            test.expectEq(request.kind,
                          static_cast<uint8_t>(EventRequestKind::None),
                          F("global body returns no request"));
            test.expectEq(slot[0], static_cast<uint8_t>(EventOpcode::Say),
                          F("start global starts with say"));
            expectDialogText(test, 7, F("start global queues its cue"));
            dialogMenu.clear();
            continue;
        }
        if (index == 2) {
            // Packet .12 wild_win: material; heals; xp; ... Executed
            // here with default facts (species 0): the grants run and
            // the won say queues; real grant amounts are proven by the
            // win_exp/beta_area suites.
            test.expectEq(request.kind,
                          static_cast<uint8_t>(EventRequestKind::None),
                          F("wild_win body returns no request"));
            test.expectEq(slot[0], static_cast<uint8_t>(EventOpcode::Material),
                          F("wild_win global starts with material"));
            test.expectEq(slot[1], static_cast<uint8_t>(EventOpcode::Heals),
                          F("wild_win global continues with heals"));
            test.expectEq(dialogMenu.peek(), true,
                          F("wild_win global queues its say"));
            dialogMenu.clear();
            continue;
        }
        if (index == 4 || index == 6) {
            // Live packet .11 bodies start with the guided guard;
            // defeat additionally returns its start warp.
            test.expectEq(slot[0], static_cast<uint8_t>(EventOpcode::IfGuided),
                          F("live global starts with guided guard"));
            test.expectEq(dialogMenu.peek(), true,
                          F("live global queues its say"));
            if (index == 6) {
                test.expectEq(request.kind,
                              static_cast<uint8_t>(EventRequestKind::Warp),
                              F("defeat global returns warp"));
                test.expectEq(request.a, static_cast<uint8_t>(12),
                              F("defeat warp x is start"));
            } else {
                test.expectEq(request.kind,
                              static_cast<uint8_t>(EventRequestKind::None),
                              F("refused global returns no request"));
            }
            dialogMenu.clear();
            continue;
        }
        if (index == 1) {
            // Packet .13 deposit: caught guard, two instruction says,
            // then the typed Wild request (9, 3, gather).
            test.expectEq(slot[0], static_cast<uint8_t>(EventOpcode::IfFlag),
                          F("deposit starts with caught guard"));
            test.expectEq(request.kind,
                          static_cast<uint8_t>(EventRequestKind::Wild),
                          F("deposit body returns wild"));
            test.expectEq(dialogMenu.peek(), true,
                          F("deposit queues its instructions"));
            dialogMenu.clear();
            continue;
        }
        if (index == 3) {
            // Packet .13 stored: caught guard, set flag, two prompts.
            test.expectEq(slot[0], static_cast<uint8_t>(EventOpcode::IfFlag),
                          F("stored starts with caught guard"));
            test.expectEq(dialogMenu.peek(), true,
                          F("stored queues its prompts"));
            dialogMenu.clear();
            continue;
        }
        if (index == 5) {
            // Packet .13 missed with guided supplied false (the loop's
            // default facts): both guarded ops skip, nothing queues.
            test.expectEq(slot[0],
                          static_cast<uint8_t>(EventOpcode::IfGuided),
                          F("missed starts with guided guard"));
            test.expectEq(dialogMenu.peek(), false,
                          F("unguided missed queues nothing"));
            continue;
        }
        if (index == 7) {
            // Packet .16 trainer_win at the high slot (2055 = 2048+7,
            // offset 263040 > 0xFFFF, asserted above): both effects are
            // guarded by `if trainer 24`. With the boss row fact the VM
            // sets the generated completion flag and queues the ending
            // say; with any other trainer row nothing happens.
            test.expectEq(slot[1], static_cast<uint8_t>(24), F("tw row"));
            test.expectEq(slot[4], static_cast<uint8_t>(flag_beta_complete),
                          F("tw flag"));
            EventFacts bossFacts;
            bossFacts.trainer = 24;
            vm.runGlobal(slot, bossFacts);
            test.expectEq(gameState.getFlag(flag_beta_complete), true,
                          F("tw sets"));
            dialogMenu.clear();
            clearFlags();
            EventFacts otherFacts;
            otherFacts.trainer = 23;
            vm.runGlobal(slot, otherFacts);
            test.expectEq(gameState.getFlag(flag_beta_complete), false,
                          F("tw other"));
            continue;
        }
        test.expectEq(request.kind,
                      static_cast<uint8_t>(EventRequestKind::None),
                      F("global body returns no request"));
        test.expectEq(slot[0], static_cast<uint8_t>(EventOpcode::Stop),
                      F("global slot starts with stop"));
        test.expectEq(slot[1], static_cast<uint8_t>(EventOpcode::End),
                      F("global stop body ends"));
        test.expectEq(dialogMenu.peek(), false,
                      F("global stop queues no dialog"));
    }
}

// The popup renderer path retained from the legacy suite: an active
// script-text popup blocks a fresh A in runMap (dismissal, no slot read).
inline void testPopupBlocksScript(FxTest &test) {
    PopUpDialog dialog = {};
    dialog.type = SCRIPT_TEXT;
    dialogMenu.pushMenu(dialog);
    arduboy.clear();
    dialogMenu.drawPopMenu();

    clearFlags();
    gameState.playerLocation = To1D(12, 7);
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::DOWN);
    dialogMenu.pushMenu(dialog);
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
// World; a tier-2 picker spend closes once, charges 64, reads exactly
// the deposit slot, and held A never spends twice.
inline void testPlotAndPickerWorld(FxTest &test) {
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
    expectDialogText(test, 5, F("full bag queues Bag full"));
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
    expectDialogText(test, 4, F("retry queues Lure picked"));
    releaseButtons();
    dialogMenu.clear();

    // Tier-2 picker spend through the real box record and runMap branch.
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(0, 2), 1);
    LureZone::clear();
    LureZone::closePicker();
    facePlayer(9, 3, Direction::UP);
    pressInteract();
    test.expectEq(LureZone::pickerOpen(), true, F("box opens picker"));
    releaseButtons();
    // Held A (no fresh edge) spends nothing and dispatches nothing.
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.expectEq(LureZone::pickerOpen(), true, F("held A keeps picker open"));
    test.expectEq(LureZone::active(), false, F("held A spends nothing"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("held A reads nothing"));
    // Fresh A spends exactly one, closes once, dispatches deposit
    // (the slot plus the two instruction says' text-table reads:
    // 7 counted reads, all declared transition work -- see
    // test_readcounter), and leaves the zone active at charge 64.
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    releaseButtons();
    test.expectEq(LureZone::pickerOpen(), false, F("spend closes picker"));
    test.expectEq(LureZone::id(), LureZone::lureId(0, 2), F("tier2 zone id"));
    test.expectEq(LureZone::charge(), static_cast<uint8_t>(64),
                  F("tier2 charge is 64"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       item::lureId(0, 2)),
                  static_cast<uint8_t>(0), F("exactly one lure spent"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(7),
                  F("deposit dispatch transition reads"));
    // Held A after the spend cannot reopen or spend a second time.
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    WorldEngine::runMap(worldState());
    releaseButtons();
    test.expectEq(LureZone::pickerOpen(), false, F("held A after spend inert"));
    test.expectEq(LureZone::charge(), static_cast<uint8_t>(64),
                  F("zone unchanged by held A"));
    // Packet .13 cleanup: dismiss the two instruction dialogs with
    // fresh edges, let the latched request start its lesson battle,
    // then abandon it so no latch or dialog leaks into later cases.
    for (uint8_t i = 0; i < 2; ++i) {
        arduboy.currentButtonState = A_BUTTON;
        arduboy.previousButtonState = 0;
        WorldEngine::runMap(worldState());
        releaseButtons();
    }
    WorldEngine::runMap(worldState());
    exitBattle();
    gameState.state = GameState_t::WORLD;
    dialogMenu.clear();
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
