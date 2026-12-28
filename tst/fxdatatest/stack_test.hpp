#pragma once

#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/audio/Audio.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/World.hpp"
#include "src/fxdata.h"
#include "src/flags/flag_bit_array.hpp"
#include "src/item/Inventory.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveFile.hpp"
#include "src/vm/ScriptVM.hpp"
#include "src/vm/opcodes.hpp"
#include <string.h>

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_lesson;

namespace stack_fx_test_detail {
extern "C" uint8_t __bss_end;

constexpr uint8_t PAINT_BYTE = 0xC5;
constexpr uint8_t PAINT_MARGIN = 64;
// Preserve the project's 150 B minimum reserve after budgeting 69 B for the
// USB ISR. Painted figures at A01 (AUDIO=0, no audio timer live): mode
// transition 461 B, save chain 380 B, menu chain 316 B.
// rhs7: the menu chain is measured with the same paint after the save chain.
// Linking the real world/collection/heal menu paths also links their file
// statics, so __bss_end (the base of every headroom number here) moves up; the
// menu-chain print separates that from the save-chain figure.
constexpr uint16_t MIN_HEADROOM = 219;

inline uint16_t paintStack()
{
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = static_cast<uint16_t>(SP) - PAINT_MARGIN;
    for (volatile uint8_t *cursor = reinterpret_cast<volatile uint8_t *>(base);
         reinterpret_cast<uint16_t>(cursor) < top; ++cursor) {
        *cursor = PAINT_BYTE;
    }
    return top;
}

inline uint16_t lowWater(uint16_t base, uint16_t top)
{
    if (top <= base) {
        return base;
    }
    for (volatile uint8_t *cursor = reinterpret_cast<volatile uint8_t *>(base);
         reinterpret_cast<uint16_t>(cursor) < top; ++cursor) {
        if (*cursor != PAINT_BYTE) {
            return reinterpret_cast<uint16_t>(cursor);
        }
    }
    return top;
}

// Decimal only: the hex form duplicated every number and pulled the AVR hex
// formatter into the sketch for no measurement value (A01 label trim).
inline void printAddress(const __FlashStringHelper *name, uint16_t value)
{
    Serial.print(name);
    Serial.print('=');
    Serial.println(value);
}

// Keep the large save snapshot off test_stack's entry frame so the paint starts
// above the live stack. The snapshot is allocated only for the save chain,
// which is measured on its own before the menu chain runs.
__attribute__((noinline)) inline SaveStep runSave()
{
    SaveFile state = {};
#if CGFX_AUDIO
    // The save flash window runs with music paused so its measured stack does
    // not include the audio timer ISR.
    audio::pause();
#endif
    saveBegin();
    SaveStep step = SaveStep::Idle;
    // The v3 checkpoint verifies both 4096-byte regions in 64-byte chunks, so a
    // full save needs well over the former 64-step bound.
    for (uint16_t attempts = 0; attempts < 256 && saveInProgress(); ++attempts) {
        step = saveStepAdvance(state);
        FX::waitWhileBusy();
    }
#if CGFX_AUDIO
    audio::resume();
#endif
    return step;
}

inline StoreRecord menuCreature(uint8_t id, uint16_t exp, uint8_t hpEncoded)
{
    StoreRecord record = {};
    record.id = id;
    record.exp = exp;
    record.attackMask = 2;
    record.hpEncoded = hpEncoded;
    return record;
}

// rhs7: the world BAG/COLLECTION root, list and party-slot pages plus the
// confirmed swap run through the same entry points WorldEngine::update calls:
// collectionMenuWorldInput()/collectionMenuWorldApplyChoice() with the real
// bag and collection caches, the real v3 store and FX lookups. The store is
// provisioned the same way the collection device suite does it (erase both
// checkpoint sectors, start fresh, add two instances) because the painted suite
// otherwise starts from an uninitialised store. Rows are ascending stable
// slots: row 0 is the outgoing member, row 1 the incoming duplicate. No
// shipping code runs differently; this frame only adds call depth below the
// paint.
__attribute__((noinline)) inline void runWorldMenuChain()
{
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
    storeFresh();
    player = Player();
    item::Inventory &bag = LureZone::inventory();
    item::inventoryAdd(bag, item::ItemKind::Lure, item::lureId(0, 0), 1);

    // Outgoing member in party slot 0, unassigned duplicate of the same species
    // one stable slot later: the confirmed swap mirrors the outgoing HP and
    // installs the incoming record, exactly like the shipping collection page.
    StoreRecord outgoing = menuCreature(3, 126, 8); // 7 current HP
    StoreRecord incoming = menuCreature(3, 200, 4); // 3 current HP
    uint8_t outgoingSlot = 255;
    uint8_t incomingSlot = 255;
    storeAdd(outgoing, outgoingSlot);
    storeAdd(incoming, incomingSlot);
    storeAssign(0, outgoingSlot, 7);
    player.party[0].load(outgoing);
    player.creatureHPs[0] = 7;
    player.party[1].id = 255;
    player.creatureHPs[1] = 0;
    player.party[2].id = 255;
    player.creatureHPs[2] = 0;

    // Fresh B opens the root; A opens the bag page over the file-static bag
    // cache; the bag draw is the world overlay's own render call.
    collectionMenuWorldInput(INVENTORY_MENU_B, true, bag);
    collectionMenuWorldDraw(bag);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldDraw(bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    collectionMenuWorldDraw(bag); // zoom
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);

    // Open the storage list from the town interaction.
    collectionMenuOpenStorage();
    collectionMenuWorldDraw(bag);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_UP, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);

    // A opens the party-slot page for the incoming row; the slot cursor moves
    // before the confirm, so the chosen party slot is 1.
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_UP, false, bag);
    collectionMenuWorldDraw(bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    // The world update consumes the confirmed choice on the following frame.
    collectionMenuWorldApplyChoice(player);
    collectionMenuWorldDraw(bag);
    // The fixture reaches the full swap path (outgoing HP mirror + incoming
    // install); its oracles stay proven by the collection host/device suites.
    // List -> root -> closed so a battle entry never runs behind the overlay.
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);

    // P09: box exchange commit depth (offer reads -> take -> storeAddDetailed
    // -> journal append); oracles stay in test_box_commit/beta_area suites.
    item::inventoryAdd(bag, item::ItemKind::Lure, item::lureId(1, 0), 1);
    LureZone::boxReset();
    uint8_t boxSlot = 255;
    LureZone::boxCommit(LureZone::BoxOffer{item::lureId(1, 0), 2, 0, 6},
                        boxSlot);
}

// SS-2: paint the shop list open/scroll/buy/draw path through the same
// World menu entry points (fixture Shops rows in FX_READ_COUNTER builds).
__attribute__((noinline)) inline void runShopChain()
{
    player = Player();
    item::inventoryClear(player.inventory);
    player.coins = 50;
    shopMenuReset();
    shopMenuOpen(0);
    drawShopMenu();
    shopMenuInput(INVENTORY_MENU_DOWN);
    shopMenuInput(INVENTORY_MENU_DOWN);
    shopMenuInput(INVENTORY_MENU_DOWN);
    shopMenuInput(INVENTORY_MENU_DOWN);
    drawShopMenu();
    shopMenuInput(INVENTORY_MENU_A);
    shopMenuInput(INVENTORY_MENU_B);
}

// Paint picker cancellation, the VM guard, reveal, choice, confirmation and store.
__attribute__((noinline)) inline void runStationChain()
{
    player = Player();
    item::inventoryClear(player.inventory);
    LureStation::reset();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(0, 1), 1);
    LureStation::open(0);
    LureZone::drawOverlay();
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    LureStation::open(0);
    LureZone::drawOverlay();
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    LureStation::drawOverlay();
    LureStation::input(LureZone::PICKER_BTN_B);
    static const uint8_t stationGuard[] = {28, 0, 0, 2, 27, 0, 0};
    ScriptVm vm;
    vm.runBody(stationGuard, static_cast<uint8_t>(sizeof(stationGuard)),
               EventFacts());
    // biug.4: paint runBody -> IfDefeated -> progressBit (noinline) so the
    // station-chain headroom below covers the new guard's call frame.
    // Body: IfDefeated row0 skip1 Stop; Train 0; End. Row 0 marked so the
    // guard passes through progressBit either way.
    progressBit(0, true);
    static const uint8_t defeatedBody[] = {
        static_cast<uint8_t>(EventOpcode::IfDefeated), 0, 1,
        static_cast<uint8_t>(EventOpcode::Stop),
        static_cast<uint8_t>(EventOpcode::Train), 0,
        static_cast<uint8_t>(EventOpcode::End)};
    vm.runBody(defeatedBody, static_cast<uint8_t>(sizeof(defeatedBody)),
               EventFacts());
    LureStation::open(0);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    LureStation::drawOverlay();
    // LS7 watched reveal: paint each front, then idle-tick into Choice.
    for (uint8_t tick = 0; tick < 48; ++tick) {
        LureStation::input(0);
        if ((tick & 15) == 0) LureStation::drawOverlay();
    }
    LureStation::drawOverlay();
    LureStation::input(LureZone::PICKER_BTN_A);
    LureStation::drawOverlay();
    LureStation::input(LureZone::PICKER_BTN_B);
    LureStation::input(LureZone::PICKER_BTN_A);
    LureStation::drawOverlay();
    LureStation::input(LureZone::PICKER_BTN_A);
    LureStation::drawOverlay(); // LS7 joining cue paint
    LureStation::input(LureZone::PICKER_BTN_A);
}

// Paint both Tower paths. The rental win is injected so the trade page
// is always painted. Drive a real, under-levelled own-party battle all the
// way to the callback, including the concealed and result frames.
__attribute__((noinline)) inline bool runArenaChain()
{
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
    player.party[0].loadSpecies(0, 1);
    player.creatureHPs[0] = 1;
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((98U << 8) | 147U);
    arena::shipping::request(0);
    for (uint8_t i = 0; i < 4; ++i) {
        arena::shipping::draw();
        arena::shipping::update(MENU_EDGE_A);
    }
    if (!arena::shipping::battleActive()) return false;
    arena::shipping::finishBattle(battle::Outcome::Win);
    arena::shipping::draw();
    arena::shipping::update(MENU_EDGE_A);
    arena::shipping::draw();
    arena::shipping::update(MENU_EDGE_B);
    arena::shipping::update(MENU_EDGE_B);
    if (gameState.state != GameState_t::WORLD) return false;
    arena::shipping::request(0);
    arena::shipping::update(RIGHT_BUTTON);
    if (!arena::shipping::battleActive()) return false;
    for (uint16_t i = 0; i < 2048 && gameState.state == GameState_t::BATTLE; ++i)
        BattleFlow::update(i & 1 ? MENU_EDGE_A : 0, arena::shipping::finishBattle);
    if (gameState.state != GameState_t::ARENA || arena::shipping::battleActive())
        return false;
    arena::shipping::draw();
    arena::shipping::update(MENU_EDGE_B);
    return gameState.state == GameState_t::WORLD && player.creatureHPs[0] == 1;
}

// GS-3: paint the growth/evolve/learn transition depth on the real packed cart
// (wild-win award + kit/learn loop, then storeEvolve kit/learn), paint-only;
// growth_test/arena/win_exp own the functional oracles.
__attribute__((noinline)) inline void runGrowthChain()
{
    storeFresh();
    StoreRecord record = {};
    record.id = 15;
    record.exp = static_cast<uint16_t>(levelExpThreshold(14) - 1);
    record.attackMask = 8;
    storeWrite(0, record);
    player.party[0].load(record);
    player.creatureHPs[0] = player.party[0].hp;
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;
    storeAssign(0, 0, player.creatureHPs[0]);
    BattleFlow::awardWildXp(1);
    record.exp = levelExpThreshold(14);
    storeWrite(1, record);
    storeEvolve(1);
}

__attribute__((noinline)) inline void measureModeTransition(FxTest &test)
{
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = paintStack();
    enterBattle();
    const uint16_t low = lowWater(base, top);
    const uint16_t headroom = low - base;
    printAddress(F("mode transition headroom"), headroom);
    test.expectEq(headroom >= MIN_HEADROOM, true,
                  F("mode transition >= 219 B"));
}
} // namespace stack_fx_test_detail

using namespace stack_fx_test_detail;

inline void test_stack(FxTest &test)
{
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = paintStack();

    exitBattle();
    // P02 relocation (continued): the .8 synthetic runLocal paint segment
    // (hand-built face record -> Warp request) also stood here and was
    // relocated out with the guide segment below. It was paint-only (no
    // oracle) and a strict depth subset: the boss interact segment below
    // paints runLocal record scan -> runBody on the real packed cart with
    // slot reads and say/request handling on top, before the save
    // measurement. VM record/runBody behavior stays functionally proven
    // by testvm and the device scripts suites.

    // P02 relocation: the guide-interact paint segment (fresh A west of the
    // guide through WorldEngine::interact) was relocated out of this suite
    // with the defeat segment above to restore the test_stack sketch flash
    // margin. It carried no oracle of its own (paint only): the boss face
    // interact below paints the same interact -> slot read -> runLocal ->
    // say -> request-consumption chain before the save measurement, and
    // the guide behavior itself stays functionally proven by the host
    // beta_area_flow guide-cell asserts and the device world suites.

    // P02 relocation (continued): the .9 rest-interact + start-global paint
    // segment was also relocated for flash margin. Its paint-only
    // paths are subsets of what remains below:
    // the boss face interact paints slot read -> runLocal guards ->
    // request consumption, the picker-spend dispatch below paints the
    // runGlobal heals leg including healParty on the dispatch path, and
    // fireStart's runGlobal say depth is repainted by the trainer_win
    // runGlobal. Rest/start behavior stays functionally proven by the
    // host beta_area_flow rest asserts and the device world suites.

    // P08 relocation: the packet .10 picker-spend paint segment (runMap
    // picker branch -> pickerInput A -> deposit dispatch global slot read
    // -> runGlobal) stood here and was relocated out to restore the
    // test_stack sketch flash margin after the P08 battle-text reader
    // landed. It carried no unique oracle: the spend/dispatch behavior
    // stays proven by the device beta_area deposit segment and the host
    // lure-zone/beta-area flow suites, and runGlobal say depth is still
    // painted by the script-dialog segment below.

    // P01/P02 relocation: the packet .11 defeat paint segment and the .12
    // wild_win dispatch paint segment that stood here were relocated out of
    // this suite (test_stack sketch exceeded the flashable image; see
    // vxr9/01 and vxr9/02 reports). The boss segment below paints the same
    // BattleFlow::update -> terminal -> runMap dispatchBattleResult/
    // runGlobal frames before the save measurement, so the save headroom
    // still covers that depth. The defeat oracles this segment carried
    // ("defeat returns" to WORLD, "defeat warps" to To1D(12,4)) stay proven
    // functionally, strictly stronger, by the device suite
    // duel_session_integration_test (rigLose + BattleFlow loop: "loss
    // returns to world", then world frame "defeat warps to start" + heal +
    // "Party recovered" say + fires-once), scripts_test (defeat warp
    // request 12,4) and the host beta_area_flow defeat matrix. The wild_win
    // material/heals/xp legs stay device-proven by test_win_exp (device)
    // and the host win/XP suites.

    // P08 relocation: the packet .16 boss paint segment (face Train ->
    // interact -> beginTrainer 24 -> BattleFlow loop -> trainer_win
    // runMap dispatch) stood here and was relocated out for the same
    // flash margin. Its oracle stays proven, strictly stronger, by the
    // duel_session_integration boss blocks ("boss win ending immediately",
    // completion flag and ending dismissal through the same frames); the
    // BattleFlow::update terminal depth it painted is repainted by the
    // battle-text segment below, which drives a real battle to WORLD
    // through the same submit/advance/terminal frames.

    // Paint the packet P08 battle-text path before the save measurement:
    // eligible ordinary wild entry -> battle_open FX-offset stream
    // (validate + execute passes, page enqueue, head prepare) -> frozen
    // pops -> the fight's submit/advance/terminal frames to WORLD.
    player.basic();
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    clearFlagById(gameState, flag_gift);
    clearFlagById(gameState, flag_lesson);
    gameState.playerLocation = To1D(12, 4);
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginWild(9, 3, true, 2);
    // P12: battle_open queues its three lesson pages and sets the lesson
    // flag; the flow's own entry dispatch below then sees the taught
    // state. The reader depth is painted by the same FX-offset stream.
    ScriptVm battleTextVm;
    test.expectEq(battleTextVm.runBattleSlot(scripts, 6),
                  static_cast<uint8_t>(3), F("battle text entry"));
    dialogMenu.clear();
    BattleFlow::update(0);
    dialogMenu.drawPopMenu();
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD, F("battle text exits"));
    test.expectEq(dialogMenu.peek(), false, F("no dialog leak"));
    dialogMenu.clear();

    dialogMenu.pushScriptPage(0);
    dialogMenu.drawPopMenu();
    dialogMenu.clear();

    // P02 relocation (continued): the standalone duel-advance paint segment
    // (beginTrainer(0) + manual submitIntent/advance loop to exitReady +
    // syncPlayerHp + exitBattle) also stood here and was relocated out to
    // restore the sketch margin. It was paint-only (no oracle): the boss
    // segment above already paints submitIntent + advance() to the
    // terminal boundary through BattleFlow::update (the same concealed
    // interval, result dwell and KO frames), enterBattle/exitBattle depth
    // is painted at this suite's entry above, and duel advance/sync
    // behavior stays functionally proven by the device duel_session and
    // duel_ui suites. World mode is already restored by the boss terminal.

    // The save chain is measured alone first: world mode is restored, and the
    // world/collection/heal chain below runs afterwards so its deeper frames do
    // not contaminate this existing number.
    const SaveStep step = runSave();
    const uint16_t saveLow = lowWater(base, top);
    const uint16_t saveHeadroom = saveLow - base;
    printAddress(F("stack base"), base);
    printAddress(F("stack top"), top);
    printAddress(F("stack low"), saveLow);
    printAddress(F("stack headroom"), saveHeadroom);
    test.expectEq(static_cast<uint8_t>(step), static_cast<uint8_t>(SaveStep::Done),
                  F("save completes"));
    test.expectEq(saveLow > base, true, F("stack above globals"));
    test.expectEq(saveHeadroom >= MIN_HEADROOM, true, F("stack headroom >= 219 B"));

    // GS-3: the paint-only rhs7 duel action/Heal picker chain was retired from
    // this sketch when the growth/evolve/learn paint segment exceeded the
    // 29696-byte sketch limit; its functional Heal-picker oracles remain in
    // the device test_duel_ui suite (and test_duel_resources), and the
    // station/shop/arena/growth paints retain their own headroom checks.
    // The shop and arena paints live in test_stack_shop/test_stack_arena so
    // the AUDIO=1 profile stays within the 29696-byte flash limit; the wildcard
    // gate and fxtest-spike run those companion sketches alongside this one.
    runWorldMenuChain();
    const uint16_t stationTop = paintStack();
    runStationChain();
    const uint16_t stationLow = lowWater(base, stationTop);
    const uint16_t stationHeadroom = stationLow - base;
    printAddress(F("station chain low"), stationLow);
    printAddress(F("station chain headroom"), stationHeadroom);
    test.expectEq(stationHeadroom >= MIN_HEADROOM, true,
                  F("station chain headroom >= 219 B"));
    const uint16_t growthTop = paintStack();
    runGrowthChain();
    const uint16_t growthLow = lowWater(base, growthTop);
    const uint16_t growthHeadroom = growthLow - base;
    printAddress(F("growth chain low"), growthLow);
    printAddress(F("growth chain headroom"), growthHeadroom);
    test.expectEq(growthHeadroom >= MIN_HEADROOM, true,
                  F("growth chain headroom >= 219 B"));
    const uint16_t menuLow = lowWater(base, top);
    const uint16_t menuHeadroom = menuLow - base;
    printAddress(F("menu chain low"), menuLow);
    printAddress(F("menu chain headroom"), menuHeadroom);
    test.expectEq(menuHeadroom >= MIN_HEADROOM, true,
                  F("menu chain headroom >= 219 B"));
}

inline void test_stack_shop(FxTest &test)
{
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = paintStack();
    runShopChain();
    const uint16_t low = lowWater(base, top);
    const uint16_t headroom = low - base;
    printAddress(F("shop chain low"), low);
    printAddress(F("shop chain headroom"), headroom);
    test.expectEq(headroom >= MIN_HEADROOM, true,
                  F("shop chain headroom >= 219 B"));
}

inline void test_stack_arena(FxTest &test)
{
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = paintStack();
    const bool completed = runArenaChain();
    const uint16_t low = lowWater(base, top);
    const uint16_t headroom = low - base;
    test.expectEq(completed, true, F("tower BattleFlow callback"));
    printAddress(F("arena chain low"), low);
    printAddress(F("arena chain headroom"), headroom);
    test.expectEq(headroom >= MIN_HEADROOM, true,
                  F("arena chain headroom >= 219 B"));
}
