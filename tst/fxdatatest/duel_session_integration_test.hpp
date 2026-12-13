#pragma once
// Device proof for the fixed first-beta boss (CreatureGathererFX-jp8.11.13).
//
// The host suite (tst/duel_session_integration_test.hpp) owns the full duel
// timing/round/gather/item/exp/evolution matrix. This sketch keeps only the
// device proof the boss bead requires while restoring comfortable flash margin:
// one-member ardu, the authored boss persona/rate, Win records the flag via
// the trainer_win dispatch (packet .16), Lose never records it, and steady
// frames perform no FX metadata reads.

#if !defined(CGFX_DUEL_BATTLE) || !defined(CGFX_BATTLE_COMPACT_RESULT) || \
    !defined(CGFX_BATTLE_NO_FACTS)
#error "duel_session_integration_test requires the duel compact profile: CGFX_DUEL_BATTLE, CGFX_BATTLE_COMPACT_RESULT, CGFX_BATTLE_NO_FACTS"
#endif

// The suite's metadata-read assertions are meaningless as no-ops. Require the
// counter so a future build that drops FX_READ_COUNTER fails loudly.
#ifndef FX_READ_COUNTER
#error "duel_session_integration_test requires FX_READ_COUNTER so metadata-read assertions cannot pass as no-ops"
#endif

#include "fxtest.hpp"
#include "src/fxdata.h"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/game/Gamestate.hpp"
#include "src/engine/world/World.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"
#include "src/item/Inventory.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include <string.h>

// Generated flag id (defined once by World.cpp's flags mirror include).
extern uint16_t flag_beta_complete;
extern uint16_t flag_caught;

namespace duel_boss_test_detail {

// The appended one-member ardu opponent row, addressed through generated
// symbols rather than a literal packed row.
uint8_t bossId() {
    return static_cast<uint8_t>((opponent_seed_24 - opponent_seeds) / 9);
}

void beginBoss(uint8_t id) {
    player.basic();
    gameState.clearFlag(flag_beta_complete);
    gameState.playerLocation = static_cast<uint16_t>((9 << 8) | 20);
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginTrainer(id);
}

void worldFrame() {
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
}

void pressAFrame() {
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = 0;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
}

// True when the queued script dialog's packed text starts with prefix
// (the beta_area sketch's reader, trimmed): asserts authored words,
// never a literal text index.
bool dialogTextHasPrefix(const char *prefix) {
    if (!dialogMenu.peek()) return false;
    const uint16_t index = static_cast<uint16_t>(dialogMenu.head().textAddress);
    uint8_t bytes[2];
    FX::readDataBytes(raw_map_text, bytes, 2);
    const uint16_t count = static_cast<uint16_t>(bytes[0]) |
                           (static_cast<uint16_t>(bytes[1]) << 8);
    if (index >= count) return false;
    FX::readDataBytes(raw_map_text + 2 + static_cast<uint24_t>(2) * index,
                      bytes, 2);
    const uint16_t offset = static_cast<uint16_t>(bytes[0]) |
                            (static_cast<uint16_t>(bytes[1]) << 8);
    const uint24_t lengthAddress =
        raw_map_text + 2 + static_cast<uint24_t>(2) * count + offset;
    FX::readDataBytes(lengthAddress, bytes, 2);
    const uint16_t length = static_cast<uint16_t>(bytes[0]) |
                            (static_cast<uint16_t>(bytes[1]) << 8);
    const uint8_t want = static_cast<uint8_t>(strlen(prefix));
    if (length < want) return false;
    uint8_t buf[18];
    FX::readDataBytes(lengthAddress + 2, buf, want);
    return memcmp(buf, prefix, want) == 0;
}

// P04: every bounded draw returns 0, so AI picks take option 0 and the
// gather roll(100) = 0 hits any authored chance.
uint8_t zeroRng(uint8_t bound) { (void)bound; return 0; }

uint8_t occupiedSlots() {
    uint8_t count = 0;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        StoreRecord record;
        if (storeRead(i, record) && record.id != 255) ++count;
    }
    return count;
}

void freshStore() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
    storeFresh();
}

void rigWin() {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].types =
        DualType(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
    state.active[0].attackMask = static_cast<uint8_t>(
        1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
    state.active[0].hp = state.active[0].maxHp = 100;
    state.active[1].hp = 1;
}

void rigLose() {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].types =
        DualType(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
    state.active[0].attackMask = static_cast<uint8_t>(
        1u << duel::foldType(static_cast<uint8_t>(Type::FIRE)));
    state.active[0].hp = state.active[0].maxHp = 1;
    state.active[1].hp = state.active[1].maxHp = 100;
    // One live member makes the first faint terminal, with no bench promotion.
    state.partyCount[0] = 1;
}

} // namespace duel_boss_test_detail

inline void test_duel_session(FxTest &test) {
    using namespace duel_boss_test_detail;
    const uint8_t id = bossId();

    beginBoss(id);
    battle::BattleState &boss =
        const_cast<battle::BattleState &>(battleSession().state());
    test.expectEq(boss.trainer, 1, F("boss is a trainer"));
    test.expectEq(boss.partyCount[1], 1, F("boss party is one member"));
    test.expectEq(boss.active[1].id, 31, F("boss is ardu"));
    test.expectEq(boss.active[1].level, 8, F("boss is level 8"));
    test.expectEq(static_cast<uint8_t>(battleSession().duelPersona()), 1,
                  F("boss authored persona"));
    test.expectEq(battleSession().duelReadRate(), 25,
                  F("boss authored read rate"));
    test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                  F("entry does not set completion"));

    rigWin();
    FxReadCounter::resetFrame();
    BattleFlow::update(0); // choice entry owns the pick row
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("choice entry reads nothing"));
    FxReadCounter::resetFrame();
    BattleFlow::update(MENU_EDGE_A); // commit the single attack cell
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("commit reads nothing"));

    bool earlyFlag = false;
    bool cleanFrames = true;
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        FxReadCounter::resetFrame();
        BattleFlow::update(0);
        if (gameState.state == GameState_t::BATTLE) {
            if (FxReadCounter::count() != 0) cleanFrames = false;
            if (gameState.getFlag(flag_beta_complete)) earlyFlag = true;
        }
    }
    test.expectEq(cleanFrames, 1, F("steady fight frames read nothing"));
    test.expectEq(earlyFlag, 0, F("flag waits for terminal feedback"));
    test.expectEq(gameState.state, GameState_t::WORLD, F("win returns to world"));
    // Packet .16 (WEAKENED FIXTURE above: foe at 1 HP): the win only
    // queues trainer_win. The flag is still clear until the next world
    // frame dispatches it — with no further A interaction — and that
    // same dispatch queues the ending say. A held A across the dispatch
    // frame neither dismisses the ending nor acts as an interaction.
    test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                  F("win waits for dispatch"));
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
    test.expectEq(gameState.getFlag(flag_beta_complete), 1,
                  F("win records completion"));
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((9 << 8) | 20), F("boss win stays put"));
    test.expectEq(dialogTextHasPrefix("You won the area"), 1,
                  F("boss win ending immediately"));
    pressAFrame(); // fresh A dismisses the ending dialog
    test.expectEq(dialogMenu.peek(), 0, F("ending dismissed once"));
    worldFrame();
    test.expectEq(dialogMenu.peek(), 0, F("ending fires once"));

    // Unrelated trainer (row 0): a Win queues trainer_win with identity
    // 0, the authored `if trainer 24` guards skip both effects, and no
    // ordinary loot is granted. Completion stays clear, no dialog.
    {
        const uint8_t lureBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 0);
        const uint8_t healBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0);
        beginBoss(0);
        rigWin();
        for (uint16_t frame = 0;
             frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
        }
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("unrelated trainer win exits"));
        worldFrame();
        test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                      F("unrelated win sets no completion"));
        test.expectEq(dialogMenu.peek(), 0, F("unrelated win is quiet"));
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Lure, 0),
                      lureBefore, F("unrelated win grants no material"));
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Consumable, 0),
                      healBefore, F("unrelated win grants no heal"));
    }

    // Lose on the same row: completion stays clear and the row is retryable.
    beginBoss(id);
    rigLose();
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD, F("loss returns to world"));
    test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                  F("loss never records completion"));
    // Packet .11 defeat: the terminal frame queues the captured result;
    // the next world frame dispatches the scripted defeat exactly once
    // (occupied-party heal, recovery say, warp to the authored start).
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((9 << 8) | 20),
                  F("defeat waits for the world frame"));
    worldFrame();
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((4 << 8) | 12), F("defeat warps to start"));
    test.expectEq(player.creatureHPs[0], player.party[0].hp,
                  F("defeat heals the occupied party"));
    test.expectEq(dialogMenu.peek(), 1, F("defeat say"));
    test.expectEq(dialogTextHasPrefix("Party recovered"), 1, F("defeat text"));
    pressAFrame(); // fresh A dismisses the recovery dialog
    test.expectEq(dialogMenu.peek(), 0, F("defeat dismissed"));
    worldFrame();
    test.expectEq(dialogMenu.peek(), 0, F("defeat fires once"));
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((4 << 8) | 12), F("defeat holds start"));

    // Draw on the same row: simultaneous KO takes the same scripted defeat
    // path, never completion.
    beginBoss(id);
    {
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[0].types =
            DualType(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
        state.active[0].attackMask = static_cast<uint8_t>(
            1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
        state.active[0].hp = 1;
        state.partyCount[0] = 1;
        state.active[1].hp = 1;
    }
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD, F("draw returns to world"));
    test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                  F("draw never records completion"));
    worldFrame();
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((4 << 8) | 12), F("draw warps to start"));
    test.expectEq(dialogTextHasPrefix("Party recovered"), 1, F("draw defeat text"));
    pressAFrame();
    test.expectEq(dialogMenu.peek(), 0, F("draw defeat dismissed"));

    // FULL-HP demonstration (separate from every weakened fixture above):
    // the authored starter party at normal HP against the boss at full
    // HP, with no combatant state mutated. Only menu edges are driven
    // (choice entry, then A on the single attack cell each round) on the
    // default test RNG. The win must complete the area with the ending
    // dispatched on the next world frame, no extra A.
    beginBoss(id);
    {
        const battle::BattleState &full = battleSession().state();
        test.expectEq(full.active[1].hp, full.active[1].maxHp,
                      F("full-HP boss enters full"));
        test.expectEq(full.active[0].hp, full.active[0].maxHp,
                      F("full-HP starter enters full"));
        test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                      F("full-HP entry sets no completion"));
    }
    BattleFlow::update(0); // choice entry owns the pick row
    for (uint16_t frame = 0;
         frame < 16384 && gameState.state == GameState_t::BATTLE; ++frame) {
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD,
                  F("full-HP fight terminates"));
    test.expectEq(gameState.getFlag(flag_beta_complete), 0,
                  F("full-HP win waits for dispatch"));
    worldFrame();
    test.expectEq(gameState.getFlag(flag_beta_complete), 1,
                  F("full-HP win completes the area"));
    test.expectEq(dialogTextHasPrefix("You won the area"), 1,
                  F("full-HP ending immediately"));
    pressAFrame();
    test.expectEq(dialogMenu.peek(), 0, F("full-HP ending dismissed"));

    // Gatherable KO (P05): a Win against a gatherable foe is an ordinary
    // wild win now -- the packet .13 missed dispatch is retired for
    // unguided battles. The wild_win body grants heals+xp, no lure, no
    // creature, and queues no say; position stays put.
    {
        player.basic();
        const uint8_t lureBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 0);
        const uint8_t healBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0);
        gameState.playerLocation = static_cast<uint16_t>((4 << 8) | 12);
        enterBattle();
        gameState.state = GameState_t::BATTLE;
        battleSession().beginWild(9, 3, true, 2);
        battle::BattleState &koState =
            const_cast<battle::BattleState &>(battleSession().state());
        koState.active[0].types =
            DualType(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
        koState.active[0].attackMask = static_cast<uint8_t>(
            1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
        koState.active[0].hp = koState.active[0].maxHp = 100;
        koState.active[1].hp = 1;
        BattleFlow::update(0);
        BattleFlow::update(MENU_EDGE_A);
        for (uint16_t frame = 0;
             frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
        }
        test.expectEq(gameState.state, GameState_t::WORLD, F("gatherable KO exits"));
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 0),
                      lureBefore, F("gatherable KO grants no material"));
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Consumable, 0),
                      healBefore, F("no heal before the wild_win dispatch"));
        worldFrame();
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Consumable, 0),
                      static_cast<uint8_t>(healBefore + 1),
                      F("gatherable KO heals via wild_win (P05)"));
        test.expectEq(gameState.playerLocation,
                      static_cast<uint16_t>((4 << 8) | 12), F("gatherable KO stays"));
        test.expectEq(dialogMenu.peek(), 0,
                      F("gatherable KO queues no draw_miss say (P05)"));
    }

    // P04 ordinary hit on the real cart: species 9's packed pair (item 2,
    // 75%) with a zero roll grants exactly one lure at acceptance, stores
    // no creature, sets no caught flag, and the battle continues until the
    // player escapes with the lure retained.
    {
        freshStore();
        gameState.clearFlag(flag_caught);
        player.basic();
        const uint8_t lure2Before =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 2);
        gameState.playerLocation = static_cast<uint16_t>((4 << 8) | 12);
        enterBattle();
        gameState.state = GameState_t::BATTLE;
        battleSession().setRng({zeroRng});
        battleSession().beginWild(9, 3, true, 2);
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[0].hp = state.active[0].maxHp = 100;
        BattleFlow::update(0);
        BattleFlow::update(MENU_EDGE_B);
        BattleFlow::update(MENU_EDGE_A);
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      static_cast<uint8_t>(lure2Before + 1),
                      F("hit grants one lure at acceptance"));
        test.expectEq(occupiedSlots(), 0, F("hit stores no creature"));
        for (uint16_t frame = 0;
             frame < 4096 && !battleSession().awaitingPlayer(); ++frame) {
            BattleFlow::update(0);
        }
        test.expectEq(battleSession().awaitingPlayer(), 1,
                      F("battle continues after the hit"));
        test.expectEq(static_cast<uint8_t>(battleSession().result().gatherAttempt),
                      static_cast<uint8_t>(battle::GatherAttempt::Hit),
                      F("device hit attempt"));
        test.expectEq(battleSession().submitIntent({MenuIntentKind::Escape, 0}), 1,
                      F("wild escape submits"));
        for (uint16_t frame = 0;
             frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(0);
        }
        test.expectEq(gameState.state, GameState_t::WORLD, F("escape exits"));
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      static_cast<uint8_t>(lure2Before + 1),
                      F("lure retained on escape"));
        test.expectEq(occupiedSlots(), 0, F("escape stores nothing"));
        worldFrame();
        test.expectEq(gameState.getFlag(flag_caught), 0,
                      F("ordinary gather never sets caught"));
        for (uint8_t i = 0; i < 8 && dialogMenu.peek(); ++i) pressAFrame();
        test.expectEq(dialogMenu.peek(), 0, F("escape dispatch drained"));
    }

    // P04 journal-pressure seam (device): with the journal at its pending
    // cap (where a store write would be refused), an ordinary gather hit
    // still grants its lure and attempts no store write at all.
    {
        freshStore();
        player.basic();
        StoreRecord probe = {};
        probe.id = 9;
        probe.exp = levelExpThreshold(3);
        probe.attackMask = 2;
        uint8_t slot = 255;
        while (storeAdd(probe, slot)) {}
        const uint8_t occupiedBefore = occupiedSlots();
        const uint8_t lure2Before =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 2);
        gameState.playerLocation = static_cast<uint16_t>((4 << 8) | 12);
        enterBattle();
        gameState.state = GameState_t::BATTLE;
        battleSession().setRng({zeroRng});
        battleSession().beginWild(9, 3, true, 2);
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[0].hp = state.active[0].maxHp = 100;
        BattleFlow::update(0);           // choice entry -> pick row
        BattleFlow::update(MENU_EDGE_B); // wild action page (GATHER first)
        BattleFlow::update(MENU_EDGE_A); // submit GATHER
        test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 2),
                      static_cast<uint8_t>(lure2Before + 1),
                      F("journal-pressure hit grants its lure"));
        test.expectEq(occupiedSlots(), occupiedBefore,
                      F("journal-pressure hit adds no record"));
        for (uint16_t frame = 0;
             frame < 4096 && !battleSession().awaitingPlayer(); ++frame) {
            BattleFlow::update(0);
        }
        test.expectEq(battleSession().submitIntent({MenuIntentKind::Escape, 0}), 1,
                      F("wild escape submits"));
        for (uint16_t frame = 0;
             frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(0);
        }
        test.expectEq(gameState.state, GameState_t::WORLD, F("journal-pressure gather exits"));
        test.expectEq(occupiedSlots(), occupiedBefore,
                      F("journal pressure adds no record"));
        worldFrame();
        for (uint8_t i = 0; i < 8 && dialogMenu.peek(); ++i) pressAFrame();
        test.expectEq(dialogMenu.peek(), 0, F("escape dispatch drained"));
        test.expectEq(occupiedSlots(), occupiedBefore,
                      F("dispatch adds no record"));
    }
}
