#pragma once
// GS-2 near-limit flash note: assertion labels below are kept short so this
// suite holds a device-flash margin (>=400 B free) after firmware growth; all
// cases and assertions match the jp8.11.10/jp8.11.12/P05 device proofs.
// jp8.11.10 device proof: an ordinary wild Win grows every living occupied
// party instance's persistent store experience by the scaled award,
// once, and bounded level growth follows the existing level model. Wired by the
// dedicated sketch tst/fxdatatest/test_win_exp.ino so the near-limit
// test_battle_duel suite keeps its headroom. Reuses the duel session fixtures.

#include <string.h>

#include "fxtest.hpp"
#include "flag_operand.hpp"
extern uint16_t flag_fossil_complete;
#include "duel_session_fixture.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/world/World.hpp"
#include "src/lib/ReadData.hpp"
#include "src/save/Compaction.hpp"

namespace win_exp_test_detail {
using namespace duel_session_fixture;

// Install a real three-member beta party as stable store instances (slots 0..2)
// and mirror them into the live Player. `exps` pins each member's stored
// cumulative experience; `missing` pins the HP missing from its derived maximum
// (>= maximum = KO). Level/stats follow the stored exp through the existing model.
__attribute__((noinline)) void seedPartyInstances(const uint16_t (&exps)[PARTY_SIZE],
                        const uint8_t (&missing)[PARTY_SIZE]) {
    storeFresh(); // empty collection, cold journal
    item::inventoryClear(player.inventory);
    battle::applyPlayerPreset(player, BattlePresets::beta);
    item::setBattleInventory(&player.inventory);
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) {
        player.party[i].level = levelFromExp(exps[i]);
        player.party[i].setStats(getCreatureFromStore(player.party[i].id));
        const uint8_t maxHp = player.party[i].hp;
        const uint8_t curHp = missing[i] >= maxHp ? 0 : static_cast<uint8_t>(maxHp - missing[i]);
        player.creatureHPs[i] = curHp;
        StoreRecord record = {};
        record.id = player.party[i].id;
        record.exp = exps[i];
        record.attackMask = static_cast<uint8_t>(player.party[i].attackMask & 0x1F);
        record.hpEncoded = curHp >= maxHp ? 0 : static_cast<uint8_t>(curHp + 1);
        storeWrite(i, record);
        storeAssign(i, i, curHp);
    }
}

// A wild session at a known foe level, ready for a one-hit Win (1-HP Fire foe;
// the Fire kit picks Spirit so the foe is KO'd on the reveal). The living hero
// starts at its derived maximum so the later checkpoint stays inside the model.
__attribute__((noinline)) void beginWildWinSession(uint8_t foeLevel, bool gatherable) {
    menu.clear();
    dialogMenu.clear();
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    rngDraws = 0;
    battleSession().setRng({scriptedRng});
    battleSession().beginWild(0, foeLevel, gatherable, gatherable ? 1 : 0);
    BattleFlow::update(0);
    while (dialogMenu.peek()) BattleFlow::update(MENU_EDGE_A);
    configureMatchup(FireAuthored, SpiritAuthored, FireAuthored, FireAuthored,
                     player.party[0].hp, 1);
}

__attribute__((noinline)) void wildWinToWorld() {
    BattleFlow::update(0);              // choice entry -> pick row
    BattleFlow::update(MENU_EDGE_A);    // commit the single attack cell
    for (uint16_t f = 0; f < 4096 && gameState.state != GameState_t::WORLD; ++f)
        BattleFlow::update(0);
    // Packet .12: the terminal only queued the wild_win result. One
    // world frame dispatches the authored body (xp from the copied foe facts)
    // before any input; growth is asserted after
    // this frame, exactly as the shipping loop runs them.
    if (gameState.state == GameState_t::WORLD)
        WorldEngine::runMap(worldState());
}

__attribute__((noinline)) uint16_t storedExp(uint8_t slot) {
    StoreRecord record;
    storeRead(slot, record);
    return record.exp;
}

const uint8_t kFull[PARTY_SIZE] = {0, 0, 0};

// jp8.11.10: an ordinary wild Win grows every living occupied member's stored
// exp by the scaled award once; levels follow the exact thresholds, a
// full level-up reaches its new derived maximum, a damaged one keeps its missing
// HP, a KO member gets nothing, and exp saturates at the level-24 cap.
__attribute__((noinline)) void duelDeviceWildWinExp(FxTest &test) {
    const uint16_t start = levelExpThreshold(3);

    // The one-level limit applies even to an oversized award.
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    seedPartyInstances(exps, kFull);
    beginWildWinSession(4, false); // gain = 37
    wildWinToWorld();
    test.expectEq(storedExp(0), static_cast<uint16_t>(start + 37),
                  F("scaled gain"));
    // Ordinary wild wins award XP only; they never add items or lures.
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                  static_cast<uint8_t>(0), F("win grants no lure"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(0), F("no ordinary win item"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 1),
                  static_cast<uint8_t>(0), F("no ordinary win item 2"));
    test.expectEq(dialogMenu.dialogCount, 3, F("three level-only gains are queued"));
    test.expectEq(dialogMenu.visibleCount(), 3, F("three gains fit one panel"));
    test.expectEq(player.party[1].level, static_cast<uint8_t>(4),
                  F("one level"));
    for (uint8_t i = 0; i < 3; ++i) {
        test.expectEq(dialogMenu.pageIndex[i], 0x8000u | (uint16_t(i) << 13) | 37,
                      F("grouped report identifies slot and gain"));
    }
    dialogMenu.drawPopMenu();
    dialogMenu.popMenu();
    test.expectEq(dialogMenu.peek(), false, F("one press clears grouped level gains"));
    for (uint8_t i = 0; i < 8; ++i) wildWinToWorld();
    test.expectEq(dialogMenu.peek(), false, F("no duplicate report"));
    test.expectEq(storedExp(1), static_cast<uint16_t>(start + 37),
                  F("no re-award later"));

    // Below / at / over the next threshold, with full and damaged HP growth.
    const uint16_t bounds[PARTY_SIZE] = {45, 46, 110};
    const uint8_t missing[PARTY_SIZE] = {0, 0, 5};
    seedPartyInstances(bounds, missing);
    beginWildWinSession(1, false); // +18
    wildWinToWorld();
    test.expectEq(dialogMenu.pageIndex[0], 0x8000u | 18, F("progress without level"));
    test.expectEq(storedExp(0), static_cast<uint16_t>(63),
                  F("below thresh exp"));
    test.expectEq(player.party[1].level, static_cast<uint8_t>(4),
                  F("threshold level +1"));
    test.expectEq(player.creatureHPs[1], player.party[1].hp,
                  F("lvl-up full HP"));
    test.expectEq(storedExp(2), static_cast<uint16_t>(128),
                  F("over thresh exp"));
    test.expectEq(player.creatureHPs[2],
                  static_cast<uint8_t>(player.party[2].hp - 5),
                  F("damaged lvl-up HP"));

    // Bounded growth at the level-24 cap; a KO member is untouched.
    const uint16_t cap = levelExpThreshold(LEVEL_COUNT - 1);
    const uint16_t nearCap[PARTY_SIZE] = {static_cast<uint16_t>(cap - 1), cap, start};
    const uint8_t ko[PARTY_SIZE] = {0, 0, 255};
    seedPartyInstances(nearCap, ko);
    setFlagById(gameState, flag_fossil_complete);
    beginWildWinSession(24, false);
    wildWinToWorld();
    test.expectEq(dialogMenu.dialogCount, 2, F("KO gets no report"));
    test.expectEq(dialogMenu.pageIndex[0] & 0xe7ffu, 0x8001u, F("only one XP fit"));
    test.expectEq(dialogMenu.pageIndex[1], 0xb000u, F("cap evolution with zero XP"));
    test.expectEq(storedExp(0), cap, F("exp caps at lvl-24"));
    test.expectEq(player.party[0].level, static_cast<uint8_t>(LEVEL_COUNT - 1),
                  F("lvl caps at 24"));
    test.expectEq(storedExp(2), start, F("KO gets no exp"));
    test.expectEq(player.creatureHPs[2], static_cast<uint8_t>(0),
                  F("KO never revived"));
}

// jp8.11.12: crossing the authored level-8 edge on the real growth terminal
// rewrites each stable instance to its explicit target exactly once, preserving
// exp and moves; the evolved target (no further edge) never evolves again, a KO
// member is skipped, and the evolved species survives a real checkpoint/reboot.
__attribute__((noinline)) void duelDeviceWildWinEvolution(FxTest &test) {
    const uint16_t before = static_cast<uint16_t>(levelExpThreshold(8) - 1); // level 7
    const uint16_t exps[PARTY_SIZE] = {before, before, before};
    const uint8_t missing[PARTY_SIZE] = {0, 5, 255}; // member 2 KO
    seedPartyInstances(exps, missing);
    beginWildWinSession(3, false); // gain 33 crosses the level-8 edge
    wildWinToWorld();

    test.expectEq(dialogMenu.pageIndex[0], 0x9000u | 33, F("first evolves"));
    test.expectEq(dialogMenu.pageIndex[1], 0xb000u | 33, F("second evolves"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(1), F("0 evolves to 1"));
    test.expectEq(player.party[1].id, static_cast<uint8_t>(4), F("3 evolves to 4"));
    StoreRecord evolved = {};
    storeRead(0, evolved);
    test.expectEq(evolved.id, static_cast<uint8_t>(1), F("slot holds target"));
    test.expectEq(storedExp(0), static_cast<uint16_t>(before + 33),
                  F("exp kept on evolve"));
    test.expectEq(player.party[1].attackMask, static_cast<uint8_t>(12),
                  F("evolved kit"));
    test.expectEq(player.creatureHPs[1],
                  static_cast<uint8_t>(player.party[1].hp - 5),
                  F("missing HP kept"));
    test.expectEq(player.party[2].id, static_cast<uint8_t>(6),
                  F("KO does not evolve"));
    test.expectEq(player.creatureHPs[2], static_cast<uint8_t>(0),
                  F("KO never revived"));

    // Once: a later win grows exp but never re-evolves a target species.
    const uint16_t afterFirst = storedExp(0);
    beginWildWinSession(3, false); // +16 at a five-level gap
    wildWinToWorld();
    test.expectEq(player.party[0].id, static_cast<uint8_t>(1),
                  F("no re-evolve target"));
    test.expectEq(storedExp(0), static_cast<uint16_t>(afterFirst + 16),
                  F("exp still grows"));

    // Persistence: an explicit v3 checkpoint then reboot keeps the evolved species.
    SaveFile save = {};
    memset(save.partySlots, 255, 3);
    saveBegin();
    SaveStep step = SaveStep::Idle;
    for (uint16_t s = 0; s < 256 && saveInProgress(); ++s) {
        step = saveStepAdvance(save);
        FX::waitWhileBusy();
    }
    test.expectEq(static_cast<uint32_t>(step), static_cast<uint32_t>(SaveStep::Done),
                  F("evolve save completes"));
    SaveFile reboot = {};
    memset(reboot.partySlots, 255, 3);
    test.expectEq(storeBoot(reboot), true, F("evolve save reboots"));
    StoreRecord restored = {};
    storeRead(0, restored);
    test.expectEq(restored.id, static_cast<uint8_t>(1),
                  F("evolved id survives"));
    test.expectEq(restored.exp, static_cast<uint16_t>(afterFirst + 16),
                  F("exact exp survives"));
}

// P05: repeated plain wins grant XP only and no lure at any
// bag count (full stack included); only growth reports queue.
__attribute__((noinline)) void duelDeviceWildWinNoLureRepeat(FxTest &test) {
    const uint16_t start = levelExpThreshold(3);
    const uint16_t exps[PARTY_SIZE] = {start, start, start};
    seedPartyInstances(exps, kFull);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, 8,
                       item::COUNT_MAX);

    beginWildWinSession(4, false);
    wildWinToWorld();
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                  static_cast<uint8_t>(item::COUNT_MAX),
                  F("full bag: no lure"));
    test.expectEq(item::inventoryCount(player.inventory,
                                       item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(0),
                  F("plain win grants no item"));
    test.expectEq(storedExp(0), static_cast<uint16_t>(start + 37),
                  F("xp still grants"));
    test.expectEq(dialogMenu.dialogCount, 3, F("three level-only gains are queued"));

    item::inventoryTake(player.inventory, item::ItemKind::Lure, 8, 1);
    beginWildWinSession(4, false);
    wildWinToWorld();
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                  static_cast<uint8_t>(item::COUNT_MAX - 1),
                  F("below cap no lure"));
    test.expectEq(dialogMenu.dialogCount, 3, F("repeat gains queue all three slots"));

    item::inventoryTake(player.inventory, item::ItemKind::Lure, 8, 1);
    beginWildWinSession(4, false);
    wildWinToWorld();
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure, 8),
                  static_cast<uint8_t>(item::COUNT_MAX - 2),
                  F("repeat grants no lure"));

    const uint16_t ordinary[PARTY_SIZE] = {125,125,125};
    seedPartyInstances(ordinary, kFull);
    beginWildWinSession(1, false);
    wildWinToWorld();
    test.expectEq(dialogMenu.visibleCount(), 3, F("three progress rows together"));
    dialogMenu.drawPopMenu();
    dialogMenu.popMenu();
    test.expectEq(dialogMenu.peek(), false, F("one press for routine XP"));
}

// P01 relocation: duelDeviceBoxedEvolution (boxed storeEvolve device proof)
// was relocated out of this suite because the test_win_exp sketch exceeded
// the flashable image after P01 party changes (it sat within bytes of the
// limit at baseline). The same storeEvolve oracles remain host-proven by
// BoxedEvolutionTest (tst/save_test.hpp) and the duel evolution cases.

} // namespace win_exp_test_detail

inline void test_win_exp(FxTest &test) {
    win_exp_test_detail::duelDeviceWildWinExp(test);
    win_exp_test_detail::duelDeviceWildWinEvolution(test);
    win_exp_test_detail::duelDeviceWildWinNoLureRepeat(test);
}
