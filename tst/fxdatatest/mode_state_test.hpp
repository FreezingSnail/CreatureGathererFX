#pragma once

#include <string.h>

#include "fxtest.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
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

extern uint16_t flag_caught;

inline void testBattleText(FxTest &test);

inline void test_mode_state(FxTest &test)
{
    test.expectEq(sizeof(WorldTransient), 193, F("world payload size"));
    test.expectEq(sizeof(ModeState), sizeof(WorldTransient), F("AVR mode union size"));
    test.expectEq(alignof(WorldTransient), 1, F("world payload alignment"));
    test.expectEq(sizeof(battle::Combatant), 6, F("AVR duel combatant size"));
    test.expectEq(sizeof(battle::BattleState), 46, F("AVR duel battle state size"));
#ifdef CGFX_BATTLE_COMPACT_RESULT
    // Sizes track the ActionResult.hpp contracts (8 compact / 29 resident
    // after P04 added gatherAttempt); the stale 7/28 expectations failed
    // this suite in the default profile before P08.
    test.expectEq(sizeof(battle::ActionResult), 8, F("compact action result size"));
    test.expectEq(sizeof(battle::BattleSession), 142, F("compact battle session size"));
#else
    test.expectEq(sizeof(battle::ActionResult), 29, F("AVR action result size"));
#endif

    gameState.playerLocation = 0x0A0B;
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
    test.expectEq(gameState.playerLocation, 0x0A0B, F("persistent location retained"));
    test.expectEq(Chunk::chunkOfLocation(gameState.playerLocation),
                  Chunk::chunkOfLocation(0x0A0B), F("persistent chunk retained"));
    test.expectEq(player.party[0].id, 13, F("party retained"));
    test.expectEq(player.creatureHPs[0], 81, F("player HP retained"));
    for (uint8_t i = 0; i < sizeof(player.inventory); ++i) {
        test.expectEq(reinterpret_cast<const uint8_t *>(&player.inventory)[i], 0x5A,
                      F("inventory retained"));
    }
    test.expectEq(WorldEngine::location(), 0x0A0B, F("world resynced from location"));

    worldState().activateScript();
    for (uint8_t i = 0; i < sizeof(worldState().script); ++i) {
        test.expectEq(worldState().script[i], 0, F("script slot cleared"));
    }
    for (uint8_t i = 0; i < sizeof(worldState().propertyWindow); ++i) {
        test.expectEq(worldState().propertyWindow[i], 0, F("property window cleared"));
    }
    // exitBattle() value-initialises the world, so the battle round trip is a
    // world re-entry: the chunk-change transition loads the authored zone for
    // the player's chunk. Read the packed zone independently and prove the
    // cache holds exactly that payload after the transition.
    const uint16_t chunk = Chunk::chunkOfLocation(0x0A0B);
    uint8_t zone[Encounter::ZONE_BYTES] = {};
    bool zoneFound = false;
    for (uint8_t index = 0; index < Encounter::ZONE_COUNT; ++index) {
        FX::readDataBytes(EncounterFXData::zoneDefs +
                              static_cast<uint24_t>(index) * Encounter::ZONE_BYTES,
                          zone, sizeof(zone));
        if ((static_cast<uint16_t>(zone[0]) |
             (static_cast<uint16_t>(zone[1]) << 8)) == chunk) {
            zoneFound = true;
            break;
        }
    }
    test.expectEq(zoneFound, true, F("authored zone for the player chunk"));
    uint8_t packedTable[Encounter::TABLE_BYTES];
    FX::readDataBytes(EncounterFXData::tables +
                          static_cast<uint24_t>(zone[2]) * Encounter::TABLE_BYTES,
                      packedTable, sizeof(packedTable));
    for (uint8_t i = 0; i < Encounter::TABLE_BYTES; ++i) {
        test.expectEq(worldState().zoneTableCache[i], packedTable[i],
                      F("cache holds the packed base table"));
    }
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_VALID_OFFSET], 1,
                  F("zone cache valid after world re-entry"));
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_CHUNK_LOW_OFFSET], zone[0],
                  F("cache chunk low matches the packed zone"));
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_TABLE_COUNT_OFFSET], zone[3],
                  F("cache table count matches the packed zone"));
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_TYPE_MASK_OFFSET], zone[4],
                  F("cache type mask matches the packed zone"));
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_LEVEL_OFFSET], zone[9],
                  F("cache level offset matches the packed zone"));
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_NIBBLES_OFFSET],
                  static_cast<uint8_t>((zone[5] & 0x0F) | ((zone[6] & 0x0F) << 4)),
                  F("cache lure nibbles match the packed zone"));
    test.expectEq(worldState().zoneTableCache[Encounter::CACHE_NIBBLES_OFFSET + 1],
                  static_cast<uint8_t>((zone[7] & 0x0F) | ((zone[8] & 0x0F) << 4)),
                  F("cache lure nibbles match the packed zone"));

    // Authored coverage ends at the area bounds: crossing into a chunk with no
    // authored zone still invalidates the cache (Encounter::load failure).
    WorldEngine::setPos(worldState(), 0, 0);
    for (uint8_t i = 0; i < sizeof(worldState().zoneTableCache); ++i) {
        test.expectEq(worldState().zoneTableCache[i], 0, F("zoneless chunk clears the cache"));
    }

    testBattleText(test);
}

namespace battle_text_test_detail {

uint8_t hitRng(uint8_t) { return 0; }
uint8_t missRng(uint8_t bound) { return bound == 0 ? 0 : static_cast<uint8_t>(bound - 1); }

void beginEligibleWild(uint8_t (*rng)(uint8_t)) {
    battle::applyPlayerPreset(player, BattlePresets::opening);
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    gameState.clearFlag(flag_caught);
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
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame)
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
}

// One-member player rigged to faint to the foe's committed reply.
void rigFaintToReply() {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].types =
        DualType(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
    state.active[0].attackMask = static_cast<uint8_t>(
        1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
    state.active[0].hp = 1;
    state.partyCount[0] = 1;
}

} // namespace battle_text_test_detail

// Packet P08 (FB-1/5/10): battle text scripts at entry and after a committed
// draw. The shipped stub bodies execute as authored: battle_open queues its
// two instruction pages while the lesson flag is clear, draw_hit/draw_full
// are stop-only, draw_miss queues its retry page. Custom RAM bodies below
// prove the subset/rejection matrix the cart cannot carry without a regen;
// P12 owns the final teaching texts.
inline void testBattleText(FxTest &test) {
    using namespace battle_text_test_detail;

    // --- Entry text, freeze, held-A, ack, state intact (FB-1/5) ----------
    beginEligibleWild(hitRng);
    {
        const battle::BattleState &state = battleSession().state();
        const uint8_t heroHp = state.active[0].hp;
        const uint8_t foeHp = state.active[1].hp;
        FxReadCounter::resetFrame();
        BattleFlow::update(0); // entry dispatch transition
        test.expectEq(FxReadCounter::markUpdate(), true,
                      F("entry dispatch reads are transition reads"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                      F("battle_open queues two pages"));
        test.expectEq(modeState.battle.ui.menu.initialized(), false,
                      F("no choice menu behind entry pages"));
        // Frozen frames: no edge pops nothing, no timer or round advances,
        // steady frames read nothing.
        for (uint8_t i = 0; i < 3; ++i) {
            FxReadCounter::resetFrame();
            BattleFlow::update(0);
            test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                          F("frozen battle frame reads nothing"));
        }
        BattleFlow::update(MENU_EDGE_B);
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                      F("B cannot skip battle pages"));
        test.expectEq(battleSession().awaitingPlayer(), true,
                      F("entry pages keep the fresh choice pending"));
        BattleFlow::update(MENU_EDGE_A); // fresh A pops exactly one page
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                      F("one fresh A pops one battle page"));
        test.expectEq(battleSession().isResultDwell(), false,
                      F("page pop selects no action"));
        BattleFlow::update(0); // held A (no edge) pops nothing more
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                      F("held A cannot advance battle pages"));
        BattleFlow::update(MENU_EDGE_A);
        test.expectEq(dialogMenu.peek(), false, F("last battle page acked"));
        test.expectEq(state.round, static_cast<uint8_t>(1),
                      F("entry text spends no turn"));
        test.expectEq(state.active[0].hp, heroHp, F("entry keeps hero HP"));
        test.expectEq(state.active[1].hp, foeHp, F("entry keeps foe HP"));
        BattleFlow::update(0); // menu builds on the frame after the ack
        test.expectEq(modeState.battle.ui.menu.initialized(), true,
                      F("choice menu builds after ack"));
    }

    // --- Duplicate delivery is harmless (same pages, same state) ----------
    {
        ScriptVm vm;
        const uint8_t heroHp = battleSession().state().active[0].hp;
        const uint8_t foeHp = battleSession().state().active[1].hp;
        test.expectEq(vm.runBattleSlot(scripts, 6), static_cast<uint8_t>(2),
                      F("battle slot dispatch queues"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(2),
                      F("duplicate dispatch 1 queues"));
        dialogMenu.clear();
        test.expectEq(vm.runBattleSlot(scripts, 6), static_cast<uint8_t>(2),
                      F("battle slot redispatch queues"));
        dialogMenu.clear();
        test.expectEq(battleSession().state().active[0].hp, heroHp,
                      F("duplicate keeps hero HP"));
        test.expectEq(battleSession().state().active[1].hp, foeHp,
                      F("duplicate keeps foe HP"));
        test.expectEq(battleSession().state().round, static_cast<uint8_t>(1),
                      F("duplicate keeps the round"));
        test.expectEq(gameState.getFlag(flag_caught), false,
                      F("duplicate sets no lesson flag"));
        // The battle_open lesson guard through the reader itself.
        test.expectEq(vm.runBattleSlot(scripts, 8), static_cast<uint8_t>(1),
                      F("draw_miss slot dispatch"));
        dialogMenu.clear();
        gameState.setFlag(flag_caught);
        test.expectEq(vm.runBattleSlot(scripts, 6), static_cast<uint8_t>(0),
                      F("taught lesson battle_open queues none"));
        gameState.clearFlag(flag_caught);
    }

    // --- Custom RAM bodies: subset executes, everything else rejects -----
    {
        ScriptVm vm;
        const uint8_t say = static_cast<uint8_t>(EventOpcode::Say);
        const uint8_t setF = static_cast<uint8_t>(EventOpcode::SetFlag);
        const uint8_t stop = static_cast<uint8_t>(EventOpcode::Stop);
        const uint8_t end = static_cast<uint8_t>(EventOpcode::End);
        // Valid text-only body: say {text0}, set flag 2, stop.
        const uint8_t valid[] = {say, 1, 0, 0, setF, 2, stop, end};
        gameState.clearFlag(2);
        dialogMenu.clear();
        test.expectEq(vm.runBattleBody(valid, sizeof(valid)),
                      static_cast<uint8_t>(1), F("valid battle body queues"));
        test.expectEq(dialogMenu.dialogCount, static_cast<uint8_t>(1),
                      F("valid battle body page"));
        test.expectEq(gameState.getFlag(2), true, F("lesson flag set"));
        dialogMenu.clear();
        // Duplicate RAM delivery: same result, flag already set.
        test.expectEq(vm.runBattleBody(valid, sizeof(valid)),
                      static_cast<uint8_t>(1), F("duplicate RAM body queues"));
        dialogMenu.clear();
        gameState.clearFlag(2);

        // Every rejected op behind a valid say: no partial enqueue and no
        // flag write before it (validate-first), however it is reached.
        const uint8_t warp = static_cast<uint8_t>(EventOpcode::Warp);
        const uint8_t heal = static_cast<uint8_t>(EventOpcode::Heal);
        const uint8_t picker = static_cast<uint8_t>(EventOpcode::Picker);
        const uint8_t train = static_cast<uint8_t>(EventOpcode::Train);
        const uint8_t clearLure = static_cast<uint8_t>(EventOpcode::ClearLure);
        const uint8_t plant = static_cast<uint8_t>(EventOpcode::Plant);
        const uint8_t harvest = static_cast<uint8_t>(EventOpcode::Harvest);
        const uint8_t heals = static_cast<uint8_t>(EventOpcode::Heals);
        const uint8_t xp = static_cast<uint8_t>(EventOpcode::Xp);
        const uint8_t rejected[] = {warp, heal, picker, train, clearLure,
                                    plant, harvest, heals, xp};
        for (uint8_t i = 0; i < sizeof(rejected); ++i) {
            // [set flag2][say {0}][op, operand padding][end]
            uint8_t body[16] = {setF, 2, say, 1, 0, 0, rejected[i],
                                0,    0,   0,   0, end};
            dialogMenu.clear();
            test.expectEq(vm.runBattleBody(body, sizeof(body)),
                          static_cast<uint8_t>(0), F("battle op rejected"));
            test.expectEq(dialogMenu.peek(), false,
                          F("rejected battle body enqueues nothing"));
            test.expectEq(gameState.getFlag(2), false,
                          F("rejected battle body writes no flag"));
        }
        // Illegal guards reject the whole body too.
        const uint8_t ifTrainer = static_cast<uint8_t>(EventOpcode::IfTrainer);
        const uint8_t ifStage = static_cast<uint8_t>(EventOpcode::IfStage);
        const uint8_t ifOk = static_cast<uint8_t>(EventOpcode::IfOk);
        const uint8_t ifFlag = static_cast<uint8_t>(EventOpcode::IfFlag);
        const uint8_t guardBodies[][8] = {
            {ifTrainer, 0, 4, say, 1, 0, 0, end},
            {ifStage, 0, 0, 5, say, 1, 0, 0},
            {ifOk, 4, say, 1, 0, 0, end, 0},
            {ifFlag, 0, 3, ifFlag, 0, 4, say, 1},
            {ifFlag, 0, 1, end, 0, 0, 0, 0},
        };
        for (uint8_t i = 0; i < sizeof(guardBodies) / sizeof(guardBodies[0]);
             ++i) {
            dialogMenu.clear();
            test.expectEq(vm.runBattleBody(guardBodies[i], 8),
                          static_cast<uint8_t>(0), F("battle guard rejected"));
            test.expectEq(dialogMenu.peek(), false,
                          F("rejected guard queues nothing"));
        }
        // False flag guard skips its say; the following say still queues.
        const uint8_t guarded[] = {ifFlag, 3, 4, say, 1, 0, 1,
                                   say,    1, 0, 2, end};
        dialogMenu.clear();
        test.expectEq(vm.runBattleBody(guarded, sizeof(guarded)),
                      static_cast<uint8_t>(1), F("false guard skips one say"));
        test.expectEq(static_cast<uint16_t>(dialogMenu.head().textAddress),
                      static_cast<uint16_t>(2), F("unguarded say queues"));
        dialogMenu.clear();
    }
    finishByLoop();
    test.expectEq(gameState.state, GameState_t::WORLD, F("entry battle exits"));
    test.expectEq(dialogMenu.peek(), false, F("no pages leak from entry battle"));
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

    // --- Hit followed by KO: grant retained, stub executes, no leak ------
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
        bool showed = false;
        for (uint16_t frame = 0; frame < 600; ++frame) {
            BattleFlow::update(0);
            if (dialogMenu.peek()) {
                showed = true;
                break;
            }
            if (gameState.state != GameState_t::BATTLE) break;
        }
        test.expectEq(showed, true, F("draw_miss page shows"));
        test.expectEq(gameState.state, GameState_t::BATTLE,
                      F("terminal waits for draw text"));
        BattleFlow::update(0);
        BattleFlow::update(MENU_EDGE_B);
        test.expectEq(gameState.state, GameState_t::BATTLE,
                      F("held/no-edge keeps terminal frozen"));
        test.expectEq(dialogMenu.peek(), true, F("draw_miss page held"));
        BattleFlow::update(MENU_EDGE_A); // acknowledge the only page
        test.expectEq(gameState.state, GameState_t::BATTLE,
                      F("ack frame does not finish the battle"));
        BattleFlow::update(0);
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("terminal returns after ack"));
        test.expectEq(dialogMenu.peek(), false, F("miss+KO leaks no pages"));
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      lureBefore, F("miss+KO grants nothing"));
    }

    // --- Full stack: draw_full stub executes, no turn spent --------------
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
    test.expectEq(dialogMenu.peek(), false, F("draw_full stub queues none"));
    finishByLoop();

    // --- Trainer battles never dispatch battle text ----------------------
    battle::applyPlayerPreset(player, BattlePresets::opening);
    item::inventoryClear(player.inventory);
    item::setBattleInventory(&player.inventory);
    gameState.clearFlag(flag_caught);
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
