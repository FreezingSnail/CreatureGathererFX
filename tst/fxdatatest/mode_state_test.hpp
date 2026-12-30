#pragma once

#include "duel_test_pair.hpp"
#include "flag_operand.hpp"
#include <string.h>

#include "fxtest.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattlePanels.hpp"
#include "src/engine/battle/DuelView.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleState.hpp"
#include "src/engine/battle/ActionResult.hpp"
#include "src/engine/world/Chunk.hpp"
#include "src/engine/world/Encounter.hpp"
#include "src/engine/world/World.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"
#include "src/vm/ScriptVM.hpp"
#include "src/vm/opcodes.hpp"

extern uint16_t flag_gift;
extern uint16_t flag_lesson;

inline void testBattleText(FxTest &test);

inline void test_mode_state(FxTest &test)
{
    test.expectEq(sizeof(WorldTransient), 198, F("world payload size"));
    test.expectEq(sizeof(ModeState), sizeof(WorldTransient), F("AVR mode union size"));
    test.expectEq(alignof(WorldTransient), 1, F("world payload alignment"));
    // A15: the battle-only bag page cache lives in the battle arm, not in
    // standalone static SRAM, and the world-sized union is unchanged.
    test.expectEq(sizeof(battle::BattleUi), 27, F("battle UI union stays 27 bytes"));
    test.expectEq(sizeof(battle::BattleMode),
                  sizeof(battle::BattleSession) + sizeof(battle::BattleUi) +
                      sizeof(InventoryMenu),
                  F("battle arm owns the 35-byte bag cache"));
    test.expectEq(sizeof(battle::BattleMode) <= 191, true,
                  F("battle arm stays inside the 191-byte cap"));
    test.expectEq(sizeof(battle::Combatant), 7, F("AVR duel combatant size"));
    test.expectEq(sizeof(battle::BattleState), 78, F("AVR duel battle state size"));
#ifdef CGFX_BATTLE_COMPACT_RESULT
    // Sizes track the ActionResult.hpp contracts (8 compact / 29 resident
    // after P04 added gatherAttempt); the stale 7/28 expectations failed
    // this suite in the default profile before P08.
    test.expectEq(sizeof(battle::ActionResult), 8, F("compact action result size"));
    test.expectEq(sizeof(battle::BattleSession), 106, F("compact battle session size"));
#else
    test.expectEq(sizeof(battle::ActionResult), 29, F("AVR action result size"));
#endif

    gameState.playerLocation = 0x4C4E;
    player.party[0].id = 13;
    player.creatureHPs[0] = 81;
    memset(&player.inventory, 0x5A, sizeof(player.inventory));

    for (uint8_t i = 0; i < sizeof(worldState().script); ++i) {
        worldState().script[i] = static_cast<uint8_t>(0xA5 ^ i);
    }
    memset(worldState().propertyWindow, 0xB6, sizeof(worldState().propertyWindow));
    memset(worldState().zoneTableCache, 0xC7, sizeof(worldState().zoneTableCache));

    enterBattle();
    test.expectEq(battleSession().isActive(), false, F("fresh battle session is inactive"));
    test.expectEq(battleSession().awaitingPlayer(), false,
                  F("fresh battle session has no pending choice"));
    test.expectEq(player.creatureHPs[0], 81, F("battle entry preserves player HP"));

    exitBattle();
    test.expectEq(gameState.playerLocation, 0x4C4E, F("persistent location retained"));
    test.expectEq(Chunk::chunkOfLocation(gameState.playerLocation),
                  Chunk::chunkOfLocation(0x4C4E), F("persistent chunk retained"));
    test.expectEq(player.party[0].id, 13, F("party retained"));
    test.expectEq(player.creatureHPs[0], 81, F("player HP retained"));
    for (uint8_t i = 0; i < sizeof(player.inventory); ++i) {
        test.expectEq(reinterpret_cast<const uint8_t *>(&player.inventory)[i], 0x5A,
                      F("inventory retained"));
    }
    test.expectEq(WorldEngine::location(), 0x4C4E, F("world resynced from location"));

    worldState().activateScript();
    for (uint8_t i = 0; i < sizeof(worldState().script); ++i) {
        test.expectEq(worldState().script[i], 0, F("script slot cleared"));
    }
    for (uint8_t i = 0; i < sizeof(worldState().propertyWindow); ++i) {
        test.expectEq(worldState().propertyWindow[i], 0, F("property window cleared"));
    }
    // exitBattle() value-initialises the world, so the battle round trip is a
    // world re-entry: the chunk-change transition loads the derived row for
    // the player's chunk. Read the packed row independently and prove the
    // cache holds exactly that payload after the transition.
    const uint16_t chunk = Chunk::chunkOfLocation(0x4C4E);
    uint8_t packedRow[Encounter::ROW_BYTES] = {};
    FX::readDataBytes(encounter_rows +
                          (static_cast<uint24_t>(chunk) << Encounter::ROW_SHIFT),
                      packedRow, sizeof(packedRow));
    test.expectEq(packedRow[Encounter::ROW_PRESENT_OFFSET], 1,
                  F("authored row for the player chunk"));
    for (uint8_t i = 0; i < Encounter::ROW_BYTES; ++i) {
        test.expectEq(worldState().zoneTableCache[i], packedRow[i],
                      F("cache holds the packed chunk row"));
    }
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_VALID_OFFSET], 1,
                  F("zone cache valid after world re-entry"));

    // Authored coverage ends at the area bounds: crossing into a chunk with no
    // authored zone still invalidates the cache (Encounter::load failure).
    WorldEngine::setPos(worldState(), 0, 0);
    for (uint8_t i = 0; i < Encounter::CACHE_BYTES; ++i) {
        test.expectEq(worldState().zoneTableCache[i], 0, F("zoneless chunk clears the cache"));
    }

    testBattleText(test);
}

namespace battle_text_test_detail {

uint8_t hitRng(uint8_t) { return 0; }
uint8_t missRng(uint8_t bound) { return bound == 0 ? 0 : static_cast<uint8_t>(bound - 1); }

void beginEligibleWild(uint8_t (*rng)(uint8_t), bool clearLesson = true) {
    battle::applyPlayerPreset(player, BattlePresets::opening);
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    if (clearLesson) clearFlagById(gameState, flag_lesson);
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({rng});
    battleSession().beginWild(9, 3, true, 2);
}

// Dispatch-frame + one fresh A per page + menu-build frame.
void ackEntryText() {
    BattleFlow::update(0);
    for (uint8_t i = 0; i < 8 && dialogMenu.peek(); ++i)
        BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(0);
}

void finishByLoop() {
    // Fresh A both commits choices and acknowledges battle text pages
    // while they freeze the flow (packet P12 draw pages included).
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame)
        BattleFlow::update(dialogMenu.peek() || battleSession().awaitingPlayer()
                               ? MENU_EDGE_A
                               : 0);
}

// One-member player rigged to faint to the foe's committed reply.
void rigFaintToReply() {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
    state.active[0].attackMask = static_cast<uint8_t>(
        1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
    state.active[0].hp = 1;
    state.partyCount[0] = 1;
}

} // namespace battle_text_test_detail

// Packet P08/P12: battle text scripts at entry and after a committed draw.
// The shipped P12 bodies teach at battle_open once (flag_lesson gate) and
// report each draw result (draw_hit/draw_miss/draw_full); the reader subset
// and its rejection matrix remain proven by the custom RAM bodies below.
inline void testBattleText(FxTest &test) {
    using namespace battle_text_test_detail;

    // --- Entry name followed by four lessons, frozen, no turn spent ---------
    beginEligibleWild(hitRng);
    {
        const battle::BattleState &state = battleSession().state();
        const uint8_t heroHp = state.active[0].hp;
        const uint8_t foeHp = state.active[1].hp;
        FxReadCounter::resetFrame();
        BattleFlow::update(0); // entry dispatch transition
        test.expectEq(FxReadCounter::markUpdate(), true,
                      F("entry dispatch reads are transition reads"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(5),
                      F("intro and four lessons"));
        test.expectEq(dialogMenu.pageIndex[0], BattlePanels::Wild + 9, F("wild species"));
        test.expectEq(getFlagById(gameState, flag_lesson), true,
                      F("battle_open records the lesson flag"));
        test.expectEq(modeState.battle.ui.menu.initialized(), false,
                      F("no choice menu behind lesson pages"));
        test.expectEq(state.round, static_cast<uint8_t>(1),
                      F("entry text spends no turn"));
        test.expectEq(state.active[0].hp, heroHp, F("entry keeps hero HP"));
        test.expectEq(state.active[1].hp, foeHp, F("entry keeps foe HP"));
        // Frozen frames: no edge pops nothing, no timer or round advances,
        // steady frames read nothing.
        for (uint8_t i = 0; i < 3; ++i) {
            FxReadCounter::resetFrame();
            BattleFlow::update(0);
            test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                          F("frozen battle frame reads nothing"));
        }
        BattleFlow::update(MENU_EDGE_B);
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(5),
                      F("B cannot skip lesson pages"));
        test.expectEq(battleSession().awaitingPlayer(), true,
                      F("lesson pages keep the fresh choice pending"));
        BattleFlow::update(MENU_EDGE_A); // fresh A pops exactly one page
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(4),
                      F("one fresh A pops one lesson page"));
        test.expectEq(battleSession().isResultDwell(), false,
                      F("page pop selects no action"));
        BattleFlow::update(0); // held A (no edge) pops nothing more
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(4),
                      F("held A cannot advance lesson pages"));
        BattleFlow::update(MENU_EDGE_A);
        BattleFlow::update(MENU_EDGE_A);
        BattleFlow::update(MENU_EDGE_A);
        BattleFlow::update(MENU_EDGE_A);
        test.expectEq(dialogMenu.peek(), false, F("last lesson page acked"));
        test.expectEq(state.round, static_cast<uint8_t>(1),
                      F("lesson dismissal spends no turn"));
        test.expectEq(state.active[0].hp, heroHp, F("lesson keeps hero HP"));
        test.expectEq(state.active[1].hp, foeHp, F("lesson keeps foe HP"));
        BattleFlow::update(0); // menu builds on the frame after the ack
        test.expectEq(modeState.battle.ui.menu.initialized(), true,
                      F("choice menu builds after ack"));
    }

    // --- Duplicate delivery is harmless (same state) ---------------------
    {
        ScriptVm vm;
        const uint8_t heroHp = battleSession().state().active[0].hp;
        const uint8_t foeHp = battleSession().state().active[1].hp;
        test.expectEq(vm.runBattleSlot(scripts, 6), static_cast<uint8_t>(0),
                      F("taught lesson battle_open queues none"));
        test.expectEq(vm.runBattleSlot(scripts, 8), static_cast<uint8_t>(1),
                      F("draw_miss queues its retry page"));
        dialogMenu.clear();
        test.expectEq(battleSession().state().active[0].hp, heroHp,
                      F("duplicate keeps hero HP"));
        test.expectEq(battleSession().state().active[1].hp, foeHp,
                      F("duplicate keeps foe HP"));
        test.expectEq(battleSession().state().round, static_cast<uint8_t>(1),
                      F("duplicate keeps the round"));
    }

    // --- Custom RAM bodies: accepted battle subset executes --------------
    // Illegal battle bodies (non-text opcodes, non-battle guards,
    // guard-before-guard/End, out-of-range pages) are rejected at host
    // ingestion by check-world-script-profile and its permanent suite
    // (tools/tests/world-script-profile_test.cpp); the shared interpreter
    // decodes only the accepted subset here.
    {
        ScriptVm vm;
        const uint8_t say = static_cast<uint8_t>(EventOpcode::Say);
        const uint8_t setF = static_cast<uint8_t>(EventOpcode::SetFlag);
        const uint8_t stop = static_cast<uint8_t>(EventOpcode::Stop);
        const uint8_t end = static_cast<uint8_t>(EventOpcode::End);
        // Valid text-only body: say {text0}, set flag_gift, stop.
        const uint8_t valid[] = {say, 1, 0, 0, setF, flagByte(flag_gift),
                                 flagMask(flag_gift), stop, end};
        clearFlagById(gameState, flag_gift);
        dialogMenu.clear();
        test.expectEq(vm.runBattleBody(valid, sizeof(valid)),
                      static_cast<uint8_t>(1), F("valid battle body queues"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                      F("valid battle body page"));
        test.expectEq(getFlagById(gameState, flag_gift), true,
                      F("flag_gift set"));
        dialogMenu.clear();
        // Duplicate RAM delivery: same result, flag already set.
        test.expectEq(vm.runBattleBody(valid, sizeof(valid)),
                      static_cast<uint8_t>(1), F("duplicate RAM body queues"));
        dialogMenu.clear();
        clearFlagById(gameState, flag_gift);

        // False flag guard skips its say; the following say still queues.
        // flag_lesson is set by the entry leg above; clear it so the guard
        // deterministically starts false.
        clearFlagById(gameState, flag_lesson);
        const uint8_t ifFlag = static_cast<uint8_t>(EventOpcode::IfFlag);
        const uint8_t guarded[] = {ifFlag, flagByte(flag_lesson),
                                   flagMask(flag_lesson), 4, say, 1, 0, 1,
                                   say, 1, 0, 2, end};
        dialogMenu.clear();
        test.expectEq(vm.runBattleBody(guarded, sizeof(guarded)),
                      static_cast<uint8_t>(1), F("false guard skips one say"));
        test.expectEq(dialogMenu.pageIndex[0],
                      static_cast<uint16_t>(2), F("unguarded say queues"));
        dialogMenu.clear();
        // True guard runs both says in authored order; clear the flag again
        // for the reload-state leg below.
        setFlagById(gameState, flag_lesson);
        test.expectEq(vm.runBattleBody(guarded, sizeof(guarded)),
                      static_cast<uint8_t>(2), F("true guard runs both says"));
        test.expectEq(dialogMenu.pageIndex[0], static_cast<uint16_t>(1),
                      F("true guard first say"));
        test.expectEq(dialogMenu.pageIndex[1], static_cast<uint16_t>(2),
                      F("true guard second say"));
        dialogMenu.clear();
        clearFlagById(gameState, flag_lesson);
    }
    finishByLoop();
    test.expectEq(gameState.state, GameState_t::WORLD, F("entry battle exits"));
    test.expectEq(dialogMenu.peek(), false, F("no pages leak from entry battle"));
    {
        // Packet P12: a second eligible battle with the lesson flag retained
        // (the reload state; the guarded-body leg above cleared it, so it
        // is restored here exactly as a SAVE reload would) queues no
        // lesson and builds the menu at entry.
        setFlagById(gameState, flag_lesson);
        beginEligibleWild(hitRng, false);
        BattleFlow::update(0);
        test.expectEq(dialogMenu.dialogCount, 1, F("no repeated lesson"));
        test.expectEq(dialogMenu.pageIndex[0], BattlePanels::Wild + 9, F("repeat wild"));
        BattleFlow::update(MENU_EDGE_A);
        BattleFlow::update(0);
        test.expectEq(modeState.battle.ui.menu.initialized(), true,
                      F("taught entry builds the choice menu"));
        finishByLoop();
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("taught battle exits"));
        test.expectEq(dialogMenu.peek(), false, F("taught battle leaks none"));
    }
    {
        // Back in world mode the script slot is world-owned again: prove
        // the battle reader never borrows it by leaving a sentinel pattern
        // in every byte across a dispatch.
        ScriptVm vm;
        for (uint8_t i = 0; i < sizeof(worldState().script); ++i)
            worldState().script[i] = static_cast<uint8_t>(0xA5 ^ i);
        test.expectEq(vm.runBattleSlot(scripts, 8), static_cast<uint8_t>(1),
                      F("draw_miss dispatch in world mode"));
        dialogMenu.clear();
        bool slotSafe = true;
        for (uint8_t i = 0; i < sizeof(worldState().script); ++i)
            slotSafe &= worldState().script[i] == static_cast<uint8_t>(0xA5 ^ i);
        test.expectEq(slotSafe, true, F("battle reader spares world slot"));
    }

    // --- Hit followed by KO: grant retained, pages acked, no leak --------
    beginEligibleWild(hitRng);
    rigFaintToReply();
    {
        const uint8_t lureBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 2);
        ackEntryText();
        BattleFlow::update(MENU_EDGE_B);
        BattleFlow::update(MENU_EDGE_A); // committed GATHER, zero roll hits
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      static_cast<uint8_t>(lureBefore + 1),
                      F("hit grants before the reply"));
        bool showedHit = false;
        for (uint16_t frame = 0;
             frame < 600 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(0);
            if (dialogMenu.peek()) {
                showedHit = true;
                break;
            }
        }
        test.expectEq(showedHit, true, F("draw_hit pages show after the round"));
        test.expectEq(dialogMenu.dialogCount, 1, F("one hit panel"));
        test.expectEq(dialogMenu.pageIndex[0], BattlePanels::Hit + 2, F("KO hit lure"));
        BattleFlow::update(0);
        test.expectEq(dialogMenu.dialogCount, 1, F("held A keeps hit panel"));
        finishByLoop();
        test.expectEq(gameState.state, GameState_t::WORLD, F("hit+KO exits"));
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      static_cast<uint8_t>(lureBefore + 1),
                      F("hit lure retained through KO"));
        test.expectEq(dialogMenu.peek(), false, F("hit+KO leaks no pages"));
    }

    // --- Miss followed by KO: draw_miss page acked before terminal -------
    beginEligibleWild(missRng);
    rigFaintToReply();
    {
        const uint8_t lureBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 2);
        ackEntryText();
        BattleFlow::update(MENU_EDGE_B);
        BattleFlow::update(MENU_EDGE_A); // committed GATHER, bound-1 misses
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      lureBefore, F("miss grants nothing"));
        bool showedMiss = false;
        for (uint16_t frame = 0;
             frame < 600 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(0);
            if (dialogMenu.peek()) {
                showedMiss = true;
                break;
            }
        }
        test.expectEq(showedMiss, true, F("draw_miss page shows"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                      F("draw_miss queues its retry page"));
        finishByLoop();
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("miss+KO exits after the ack"));
        test.expectEq(dialogMenu.peek(), false, F("miss+KO leaks no pages"));
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      lureBefore, F("miss+KO grants nothing"));
    }

    // --- Full stack: draw_full page shows, no turn spent -----------------
    beginEligibleWild(hitRng);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 2, 99);
    ackEntryText();
    BattleFlow::update(MENU_EDGE_B);
    BattleFlow::update(MENU_EDGE_A); // GATHER refused: stack full
    test.expectEq(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                  static_cast<uint8_t>(battle::GatherAttempt::Full),
                  F("full stack attempt"));
    test.expectEq(battleSession().state().round, static_cast<uint8_t>(1),
                  F("full refusal spends no turn"));
    test.expectEq(battleSession().awaitingPlayer(), true,
                  F("full refusal returns to choice"));
    test.expectEq(dialogMenu.peek(), true, F("draw_full page shows"));
    test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                  F("draw_full queues its full-stack page"));
    BattleFlow::update(MENU_EDGE_A); // acknowledge the refusal page
    test.expectEq(dialogMenu.peek(), false, F("draw_full page acked"));
    test.expectEq(battleSession().state().round, static_cast<uint8_t>(1),
                  F("draw_full ack spends no turn"));
    BattleFlow::update(MENU_EDGE_B); // leave GATHER instead of repeatedly retrying the full stack
    finishByLoop();

    for (uint8_t i = 0; i < 2; ++i) {
        beginEligibleWild(hitRng);
        const_cast<battle::BattleState &>(battleSession().state()).gatherable = 0;
        BattleFlow::update(0);
        test.expectEq(dialogMenu.dialogCount, 1, F("plain encounter"));
        test.expectEq(dialogMenu.pageIndex[0], BattlePanels::Wild + 9, F("plain name"));
        test.expectEq(battleSession().state().round, 1, F("entry takes no turn"));
        test.expectEq(getFlagById(gameState, flag_lesson), false, F("lesson deferred"));
        finishByLoop();
    }

    // --- Trainer battles never dispatch battle text (even unseen) -------
    battle::applyPlayerPreset(player, BattlePresets::opening);
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    clearFlagById(gameState, flag_lesson);
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().setRng({hitRng});
    battleSession().beginTrainer(0);
    BattleFlow::update(0);
    test.expectEq(dialogMenu.peek(), false, F("trainer entry queues no text"));
    finishByLoop();
    test.expectEq(gameState.state, GameState_t::WORLD, F("trainer battle exits"));
    test.expectEq(dialogMenu.peek(), false, F("trainer battle leaks no pages"));
}
