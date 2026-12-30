#pragma once
// Device proof for the fixed first-beta boss (CreatureGathererFX-jp8.11.13).
//
// The host suite (tst/duel_session_integration_test.hpp) owns the full duel
// timing/round/gather/item/exp/evolution matrix. This sketch keeps only the
// device proof the boss bead requires while restoring comfortable flash margin:
// Trail Captain trio, the authored boss persona/rate, Win records the flag via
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

#include "duel_test_pair.hpp"
#include "flag_operand.hpp"
#include "fxtest.hpp"
#include "src/save/SaveFile.hpp"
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

namespace duel_boss_test_detail {

// The Trail Captain row, addressed through generated
// symbols rather than a literal packed row.
uint8_t bossId() {
    return static_cast<uint8_t>((opponent_seed_92 - opponent_seeds) / 9);
}

void beginTrainerAtTrail(uint8_t id) {
    player.basic();
    clearFlagById(gameState, flag_beta_complete);
    gameState.playerLocation = static_cast<uint16_t>((74 << 8) | 44);
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginTrainer(id);
}

// Exercise packed teams through the same menu input and reveal as a captain.
void checkAuthoredTrainer(FxTest &test, uint24_t seed, uint8_t species,
                          uint8_t level, uint8_t members) {
    beginTrainerAtTrail(static_cast<uint8_t>((seed - opponent_seeds) / 9));
    const auto &state = battleSession().state();
    test.expectEq(state.partyCount[1], members, F("trainer team size"));
    test.expectEq(state.active[1].id, species, F("trainer lead"));
    test.expectEq(state.active[1].level, level, F("trainer level"));
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(0);
    const bool concealed = !battleSession().isResultDwell() && !state.damage[1] &&
        !state.damage[0] && state.reveal[0] == duel::NO_TYPE && state.reveal[1] == duel::NO_TYPE;
    BattleFlow::update(0);
    test.expectEq(concealed && battleSession().isResultDwell() &&
                  battleSession().result().kind == battle::ResultKind::Attack &&
                  state.damage[1] > 0, true, F("trainer attack revealed"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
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

bool dismissTrailEnding() {
    for (uint8_t remaining = 3; remaining; --remaining) {
        if (dialogMenu.dialogCount != remaining) return false;
        pressAFrame();
    }
    return !dialogMenu.peek();
}

// True when the queued script dialog's packed text starts with prefix
// (the beta_area sketch's reader, trimmed): asserts authored words,
// never a literal text index.
bool dialogTextHasPrefix(const char *prefix) {
    if (!dialogMenu.peek()) return false;
    const uint16_t index = dialogMenu.pageIndex[0];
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

void rigWin() {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
    state.active[0].attackMask = static_cast<uint8_t>(
        1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
    state.active[0].hp = state.active[0].maxHp = 100;
    state.active[1].hp = 1;
    for (uint8_t i = 1; i < state.partyCount[1]; ++i)
        state.bench[1][i - 1].hp = 1;
}

void rigLose() {
    battle::BattleState &state =
        const_cast<battle::BattleState &>(battleSession().state());
    state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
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

    checkAuthoredTrainer(test, opponent_seed_24, 81, 5, 2); // fitter-ada dense row 24
    checkAuthoredTrainer(test, opponent_seed_57, 63, 24, 3); // oracle-fay dense row 57

    beginTrainerAtTrail(id);
    battle::BattleState &boss =
        const_cast<battle::BattleState &>(battleSession().state());
    test.expectEq(boss.trainer, 1, F("boss is a trainer"));
    test.expectEq(boss.partyCount[1], 3, F("boss trio"));
    test.expectEq(boss.active[1].id, 10, F("Ember"));
    test.expectEq(boss.active[1].level, 4, F("Ember lv"));
    test.expectEq(boss.active[1].speed == 6 && boss.bench[1][0].speed == 3 &&
                  boss.bench[1][1].speed == 9, true, F("Trail species speeds"));
    test.expectEq(boss.bench[1][0].id, 9, F("Bell"));
    test.expectEq(boss.bench[1][0].level, 6, F("Bell lv"));
    test.expectEq(boss.bench[1][1].id, 1, F("SquableSnail"));
    test.expectEq(boss.bench[1][1].level, 8, F("SquableSnail lv"));
    test.expectEq(static_cast<uint8_t>(battleSession().duelPersona()), 1,
                  F("boss authored persona"));
    test.expectEq(battleSession().duelReadRate(), 25,
                  F("boss authored read rate"));
    test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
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
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
        if (gameState.state == GameState_t::BATTLE) {
            // Even a switch-KO and immediate return use resident records.
            if (!FxReadCounter::markUpdate() || FxReadCounter::count())
                cleanFrames = false;
            if (getFlagById(gameState, flag_beta_complete)) earlyFlag = true;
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
    test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
                  F("win waits for dispatch"));
    arduboy.currentButtonState = A_BUTTON;
    arduboy.previousButtonState = A_BUTTON;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
    test.expectEq(getFlagById(gameState, flag_beta_complete), 1,
                  F("win records completion"));
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((74 << 8) | 44), F("boss win stays put"));
    test.expectEq(dialogTextHasPrefix("Trail cleared"), 1,
                  F("boss win ending immediately"));
    test.expectEq(dismissTrailEnding(), true, F("three ending pages"));
    worldFrame();
    test.expectEq(dialogMenu.peek(), 0, F("ending fires once"));

    // Row 1 is an ordinary trainer. Row 0 awards the Fishing Rod.
    {
        const uint8_t lureBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 0);
        const uint8_t healBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0);
        beginTrainerAtTrail(1);
        rigWin();
        for (uint16_t frame = 0;
             frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
            BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
        }
        test.expectEq(gameState.state, GameState_t::WORLD,
                      F("unrelated trainer win exits"));
        worldFrame();
        test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
                      F("unrelated win sets no completion"));
        test.expectEq(dialogMenu.peek(), 1, F("ordinary win shows collector reply"));
        const uint8_t remaining = dialogMenu.dialogCount;
        worldFrame();
        test.expectEq(dialogMenu.dialogCount, remaining, F("win response queued once"));
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Lure, 0),
                      lureBefore, F("unrelated win grants no material"));
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Consumable, 0),
                      healBefore, F("unrelated win grants no item"));
    }

    // Lose on the same row: completion stays clear and the row is retryable.
    beginTrainerAtTrail(id);
    saveState.lastHealer = (10U << 8) | 18U;
    rigLose();
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD, F("loss returns to world"));
    test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
                  F("loss never records completion"));
    // Packet .11 defeat: the terminal frame queues the captured result;
    // the next world frame dispatches the scripted defeat exactly once
    // (occupied-party heal, recovery say, warp to the last healer).
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((74 << 8) | 44),
                  F("defeat waits for the world frame"));
    worldFrame();
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((10 << 8) | 18), F("defeat warps to healer"));
    test.expectEq(player.creatureHPs[0], player.party[0].hp,
                  F("defeat heals the occupied party"));
    test.expectEq(dialogMenu.peek(), 1, F("defeat say"));
    test.expectEq(dialogTextHasPrefix("Party recovered"), 1, F("defeat text"));
    pressAFrame(); // fresh A dismisses the recovery dialog
    test.expectEq(dialogMenu.peek(), 0, F("defeat dismissed"));
    worldFrame();
    test.expectEq(dialogMenu.peek(), 0, F("defeat fires once"));
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((10 << 8) | 18), F("defeat holds healer"));

    // With both leads on one HP, a faster foe cancels the player reply.
    beginTrainerAtTrail(id);
    {
        battle::BattleState &state =
            const_cast<battle::BattleState &>(battleSession().state());
        state.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
        state.active[0].attackMask = static_cast<uint8_t>(
            1u << duel::foldType(static_cast<uint8_t>(Type::SPIRIT)));
        state.active[0].hp = 1;
        state.partyCount[0] = 1;
        state.active[1].hp = 1;
        state.first = 1;
        state.bench[1][0].hp = state.bench[1][1].hp = 0;
    }
    BattleFlow::update(0);
    BattleFlow::update(MENU_EDGE_A);
    BattleFlow::update(0);
    BattleFlow::update(0);
    test.expectEq(battleSession().isResultDwell() && battleSession().state().damage[0] == 1 &&
                  battleSession().state().damage[1] == 0 && battleSession().state().active[1].hp == 1,
                  true, F("fast lethal hit cancels reply"));
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        BattleFlow::update(battleSession().awaitingPlayer() ? MENU_EDGE_A : 0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD, F("fast foe returns to world"));
    test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
                  F("fast foe never records completion"));
    worldFrame();
    test.expectEq(gameState.playerLocation,
                  static_cast<uint16_t>((10 << 8) | 18), F("fast foe warps to healer"));
    test.expectEq(dialogTextHasPrefix("Party recovered"), 1, F("fast foe defeat text"));
    pressAFrame();
    test.expectEq(dialogMenu.peek(), 0, F("fast foe defeat dismissed"));

    // Play out the full fight with the level-nine Trail checkpoint trio.
    player.basic();
    for (uint8_t i = 0; i < 3; ++i) {
        player.party[i].loadSpecies(1 + 3 * i, 9);
        player.creatureHPs[i] = player.party[i].hp;
    }
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginTrainer(id);
    {
        const battle::BattleState &full = battleSession().state();
        test.expectEq(full.first == 0 && full.active[0].speed == 9 &&
                      full.active[1].speed == 6, true, F("Snail leads Ember before input"));
        test.expectEq(full.active[1].hp, full.active[1].maxHp,
                      F("full-HP boss enters full"));
        test.expectEq(full.active[0].hp, full.active[0].maxHp,
                      F("full-HP starter enters full"));
        test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
                      F("full-HP entry sets no completion"));
    }
    BattleFlow::update(0); // choice entry owns the pick row
    for (uint16_t frame = 0;
         frame < 16384 && gameState.state == GameState_t::BATTLE; ++frame) {
        if (battleSession().awaitingPlayer()) {
            const auto &state = battleSession().state();
            // Water against Ember and Bell, Plant against the rival snail.
            // Choice retains the previous move. A second RIGHT would select Swap.
            if (state.active[0].id == 1 && state.active[1].id == 1 &&
                state.reveal[0] != static_cast<uint8_t>(duel::DType::Plant))
                BattleFlow::update(RIGHT_BUTTON);
            BattleFlow::update(MENU_EDGE_A);
        } else BattleFlow::update(0);
    }
    test.expectEq(gameState.state, GameState_t::WORLD,
                  F("full-HP fight terminates"));
    test.expectEq(getFlagById(gameState, flag_beta_complete), 0,
                  F("full-HP win waits for dispatch"));
    worldFrame();
    test.expectEq(getFlagById(gameState, flag_beta_complete), 1,
                  F("full-HP win completes the area"));
    test.expectEq(dialogTextHasPrefix("Trail cleared"), 1,
                  F("full-HP ending immediately"));
    test.expectEq(dismissTrailEnding(), true, F("full-HP ending dismissed"));

    // Gatherable KO (P05): a Win against a gatherable foe is an ordinary
    // wild win now -- the packet .13 missed dispatch is retired for
    // unguided battles. The wild_win body grants XP only, no lure, no
    // creature, and queues no say; position stays put.
    {
        player.basic();
        const uint8_t lureBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Lure, 0);
        const uint8_t healBefore =
            item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0);
        gameState.playerLocation = static_cast<uint16_t>((76 << 8) | 78);
        enterBattle();
        gameState.state = GameState_t::BATTLE;
        battleSession().beginWild(9, 3, true, 2);
        battle::BattleState &koState =
            const_cast<battle::BattleState &>(battleSession().state());
        koState.active[0].duelTypes = duelPairFromAuthored(static_cast<Type>(static_cast<uint8_t>(Type::FIRE)));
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
                      healBefore, F("no item before the wild_win dispatch"));
        worldFrame();
        test.expectEq(item::inventoryCount(player.inventory,
                                           item::ItemKind::Consumable, 0),
                      healBefore,
                      F("gatherable KO grants no item (XP only)"));
        test.expectEq(gameState.playerLocation,
                      static_cast<uint16_t>((76 << 8) | 78), F("gatherable KO stays"));
        while (dialogMenu.peek()) {
            test.expectEq(dialogMenu.pageIndex[0] >> 15, 1, F("only XP reports after KO"));
            dialogMenu.popMenu();
        }
    }

    // P12 relocation: the P04 ordinary-hit device leg (species 9 pair:
    // zero roll grants one lure, battle continues, escape retains it)
    // stood here and was relocated out -- this sketch sat 12 B under the
    // flash limit at the P11 cut, so the P12 shipping growth (+138 B)
    // pushed it over. The same real-cart oracles now stand stronger in
    // test_duel_ui's duelDeviceDrawResults (grant count, named footer,
    // draw_hit pages acked to choice) and test_mode_state's hit+KO leg
    // (grant retained through the reply); escape retention stays
    // host-proven in tst/duel_session_integration_test.hpp.

    // P08 relocation: the P04 journal-pressure device block stood here and
    // was relocated out (this sketch exceeded the flashable image once the
    // battle-text reader linked through BattleFlow). Its oracles stay
    // proven by the host suite's journal-pressure gather
    // (tst/duel_session_integration_test.hpp: the hit grants into the bag
    // and writes no store record at the pending cap, and the battle still
    // ends cleanly) against the same real store code; the real-cart draw
    // pair and grant-on-device remain proven by the hit block above.
}
