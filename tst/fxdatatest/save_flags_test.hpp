#pragma once

#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/globals.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/fxdata.h"
#include "src/vm/ScriptVM.hpp"

extern uint16_t flag_fossil_complete;
extern uint16_t flag_heartseed;
extern uint16_t flag_gift;
extern uint16_t flag_witness_stamp;
extern uint16_t flag_lesson;

inline void saveFlagsRunSave()
{
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
}

inline StoreRecord saveFlagsRecord(uint8_t id, uint16_t exp,
                                   uint8_t hpEncoded, uint8_t mask)
{
    StoreRecord record = {};
    record.id = id;
    record.exp = exp;
    record.hpEncoded = hpEncoded;
    record.attackMask = mask;
    return record;
}

inline void saveFlagsBattleFrame(uint8_t edge)
{
    arduboy.currentButtonState = edge;
    arduboy.previousButtonState = 0;
    BattleFlow::update(edge);
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
}

inline void saveFlagsDrainBattle()
{
    for (uint16_t i = 0;
         i < 4096 && gameState.state == GameState_t::BATTLE &&
         !battleSession().awaitingPlayer();
         ++i)
        saveFlagsBattleFrame(0);
}

// B -> COLLECTION -> row 4 (stable slot 4) -> party slot 1, then consume.
inline void saveFlagsSwapNewRecord()
{
    const item::Inventory &inv = LureZone::inventory();
    collectionMenuOpenStorage();
    for (uint8_t i = 0; i < 4; ++i)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, inv);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, inv);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, inv);
    collectionMenuWorldApplyChoice(player);
    for (uint8_t i = 0; i < 4 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, false, inv);
}

inline void test_save_flags(FxTest &test)
{
    FX::eraseSaveBlock(32);
    FX::waitWhileBusy();
    FX::eraseSaveBlock(48);
    FX::waitWhileBusy();
    storeFresh();
    uint8_t flagsAndNeighbor[sizeof(FLAG_BIT_ARRAY) + 1] = {0x5a};
    flagsAndNeighbor[sizeof(FLAG_BIT_ARRAY)] = 0xc7;
    uint8_t *originalFlags = gameState.flags;
    gameState.flags = flagsAndNeighbor;
    Arduboy2Base::sBuffer[0] = 0xa5;
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }

    SaveFile snapshot = {};
    test.expectEq(saveFileLoad(snapshot), true, F("snapshot commits with framebuffer byte set"));
    test.expectEq(snapshot.flags[0], 0x5a, F("generated flag byte is captured"));
    for (uint8_t i = sizeof(FLAG_BIT_ARRAY); i < sizeof(snapshot.flags); ++i)
        test.expectEq(snapshot.flags[i], 0, F("unused save flag bytes stay zero"));
    test.expectEq(Arduboy2Base::sBuffer[0], 0xa5, F("save preserves framebuffer byte zero"));

    flagsAndNeighbor[0] = 0;
    Arduboy2Base::sBuffer[0] = 0x3c;
    test.expectEq(SaveController::load(), true, F("shipping save loads"));
    test.expectEq(flagsAndNeighbor[0], 0x5a, F("generated flag byte is restored"));
    test.expectEq(flagsAndNeighbor[sizeof(FLAG_BIT_ARRAY)], 0xc7, F("neighbor byte is unchanged by restore"));
    test.expectEq(Arduboy2Base::sBuffer[0], 0x3c, F("load preserves framebuffer byte zero"));
    gameState.flags = originalFlags;

    FLAG_BIT_ARRAY[0] = 0x69;
    setFlagById(gameState, flag_witness_stamp);
    Arduboy2Base::sBuffer[0] = 0xa5;
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    test.expectEq(saveFileLoad(snapshot), true, F("generated flag pointer snapshot commits"));
    test.expectEq(snapshot.flags[0], 0x69, F("generated flag pointer is captured"));
    for (uint8_t i = sizeof(FLAG_BIT_ARRAY); i < sizeof(snapshot.flags); ++i)
        test.expectEq(snapshot.flags[i], 0, F("generated pointer leaves padding zero"));
    test.expectEq(Arduboy2Base::sBuffer[0], 0xa5, F("generated flag save preserves framebuffer"));

    clearFlagById(gameState, flag_witness_stamp);
    FLAG_BIT_ARRAY[0] = 0;
    Arduboy2Base::sBuffer[0] = 0x3c;
    test.expectEq(SaveController::load(), true, F("generated flag pointer save loads"));
    test.expectEq(getFlagById(gameState, flag_witness_stamp), true, F("island award survives reload"));
    test.expectEq(FLAG_BIT_ARRAY[0], 0x69, F("real generated flag byte round-trips"));
    test.expectEq(Arduboy2Base::sBuffer[0], 0x3c, F("generated flag load preserves framebuffer"));

    // Packet .15 lesson checkpoint matrix on the real save flash: an older
    // boxed species-9 record (slot 3) and the new species-9 record (slot 4)
    // coexist; selecting the new record by stable slot and swapping it in
    // must keep exact HP both ways, take a battle action as lead, lose the
    // unsaved completion on the earlier checkpoint, and persist after a
    // manual SAVE + reload.
    FX::eraseSaveBlock(32);
    FX::waitWhileBusy();
    FX::eraseSaveBlock(48);
    FX::waitWhileBusy();
    storeFresh();
    gameState.flags = FLAG_BIT_ARRAY;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState.state = GameState_t::WORLD;
    player = Player();
    StoreRecord r0 = saveFlagsRecord(9, 100, 8, 0x02);   // party lead, 7 HP
    StoreRecord r1 = saveFlagsRecord(6, 27, 0, 0x02);
    StoreRecord r2 = saveFlagsRecord(4, 27, 0, 0x02);
    StoreRecord rOlder = saveFlagsRecord(9, 200, 4, 0x04); // 3 HP, slot 3
    uint8_t s0 = 255, s1 = 255, s2 = 255, s3 = 255;
    test.expectEq(storeAdd(r0, s0), true, F("lead added"));
    test.expectEq(storeAdd(r1, s1), true, F("second added"));
    test.expectEq(storeAdd(r2, s2), true, F("third added"));
    test.expectEq(storeAdd(rOlder, s3), true, F("older duplicate added"));
    player.party[0].load(r0);
    player.party[1].load(r1);
    player.party[2].load(r2);
    player.creatureHPs[0] = 7;
    player.creatureHPs[1] = player.party[1].hp;
    player.creatureHPs[2] = player.party[2].hp;
    storeAssign(0, s0, 7);
    storeAssign(1, s1, player.party[1].hp);
    storeAssign(2, s2, player.party[2].hp);
    clearFlagById(gameState, flag_gift);
    saveFlagsRunSave(); // earlier checkpoint E

    StoreRecord rNew = saveFlagsRecord(9, 300, 18, 0x08); // 17 HP, slot 4
    uint8_t s4 = 255;
    test.expectEq(storeAdd(rNew, s4), true, F("new record added"));
    test.expectEq(s4, 4, F("new record owns slot 4"));
    setFlagById(gameState, flag_gift);
    player.creatureHPs[0] = 5; // exact outgoing live HP at swap time
    saveFlagsSwapNewRecord();
    test.expectEq(storePartySlot(0), 4, F("new slot assigned, not duplicate"));
    test.expectEq(player.party[0].level, levelFromExp(300),
                  F("new instance level"));
    test.expectEq(player.party[0].attackMask, 0x08, F("new instance moves"));
    test.expectEq(player.creatureHPs[0], 17, F("incoming exact HP"));
    StoreRecord read = {};
    test.expectEq(storeRead(s0, read), true, F("outgoing readable"));
    test.expectEq(storeInstanceHP(read), 5, F("outgoing exact HP mirrored"));
    test.expectEq(storeRead(s3, read), true, F("older duplicate readable"));
    test.expectEq(storeInstanceHP(read), 3, F("older duplicate HP intact"));
    test.expectEq(read.exp, 200, F("older duplicate exp intact"));

    // Take a combat action with the new creature as lead, then escape.
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginWild(9, 3, false, 0);
    test.expectEq(battleSession().state().active[0].id, 9, F("new lead id"));
    test.expectEq(battleSession().state().active[0].level,
                  levelFromExp(300), F("new lead level"));
    const uint8_t foeMax = battleSession().state().active[1].maxHp;
    for (uint8_t round = 0; round < 3; ++round) {
        saveFlagsBattleFrame(0);
        saveFlagsBattleFrame(MENU_EDGE_A);
        saveFlagsDrainBattle();
        if (battleSession().state().active[1].hp < foeMax) break;
        if (gameState.state != GameState_t::BATTLE) break;
    }
    test.expectEq(battleSession().state().active[1].hp < foeMax, true,
                  F("new creature dealt damage"));
    saveFlagsBattleFrame(0);
    saveFlagsBattleFrame(MENU_EDGE_B);
    saveFlagsBattleFrame(MENU_NAV_DOWN);
    saveFlagsBattleFrame(MENU_EDGE_A);
    for (uint16_t i = 0; i < 4096 && gameState.state == GameState_t::BATTLE; ++i)
        saveFlagsBattleFrame(0);
    test.expectEq(gameState.state, GameState_t::WORLD, F("escape returns"));

    // Unsaved completion lost on the earlier checkpoint.
    test.expectEq(SaveController::load(), true, F("earlier reload"));
    test.expectEq(getFlagById(gameState, flag_gift), 0, F("earlier loses lesson"));
    test.expectEq(storePartySlot(0), s0, F("earlier restores party slot"));
    test.expectEq(player.creatureHPs[0], 7, F("earlier restores HP"));
    test.expectEq(storeRead(4, read) && read.id == 9, false,
                  F("unsaved new record gone"));
    test.expectEq(storeRead(s3, read), true, F("duplicate survives earlier"));

    // Redo the swap, fight again, then manual SAVE publishes it.
    test.expectEq(storeAdd(rNew, s4), true, F("new record re-added"));
    setFlagById(gameState, flag_gift);
    player.creatureHPs[0] = 5;
    saveFlagsSwapNewRecord();
    test.expectEq(storePartySlot(0), 4, F("redo assigns new slot"));
    test.expectEq(player.creatureHPs[0], 17, F("redo incoming HP"));
    enterBattle();
    gameState.state = GameState_t::BATTLE;
    battleSession().beginWild(9, 3, false, 0);
    const uint8_t foeMax2 = battleSession().state().active[1].maxHp;
    for (uint8_t round = 0; round < 3; ++round) {
        saveFlagsBattleFrame(0);
        saveFlagsBattleFrame(MENU_EDGE_A);
        saveFlagsDrainBattle();
        if (battleSession().state().active[1].hp < foeMax2) break;
        if (gameState.state != GameState_t::BATTLE) break;
    }
    test.expectEq(battleSession().state().active[1].hp < foeMax2, true,
                  F("redo new creature dealt damage"));
    saveFlagsBattleFrame(0);
    saveFlagsBattleFrame(MENU_EDGE_B);
    saveFlagsBattleFrame(MENU_NAV_DOWN);
    saveFlagsBattleFrame(MENU_EDGE_A);
    for (uint16_t i = 0; i < 4096 && gameState.state == GameState_t::BATTLE; ++i)
        saveFlagsBattleFrame(0);
    const uint8_t savedHP = player.creatureHPs[0];
    setFlagById(gameState, flag_fossil_complete);
    setFlagById(gameState, flag_heartseed);
    worldProgress().defeated[15] = 1;
    worldProgress().opened[3] = 8;
    saveFlagsRunSave();

    clearFlagById(gameState, flag_gift);
    player.creatureHPs[0] = 1;
    player.party[0].id = 255;
    storeAssign(0, s0, 7);
    clearFlagById(gameState, flag_fossil_complete);
    clearFlagById(gameState, flag_heartseed);
    worldProgress() = {};
    test.expectEq(SaveController::load(), true, F("saved reload"));
    test.expectEq(getFlagById(gameState, flag_fossil_complete), 1, F("bridge open"));
    test.expectEq(getFlagById(gameState, flag_heartseed), 1, F("heartseed"));
    test.expectEq(worldProgress().defeated[15], 1, F("collector 120"));
    test.expectEq(worldProgress().opened[3], 8, F("chest 27"));
    test.expectEq(getFlagById(gameState, flag_gift), 1, F("saved keeps lesson"));
    test.expectEq(storePartySlot(0), 4, F("saved keeps new slot"));
    test.expectEq(player.party[0].id, 9, F("saved restores species"));
    test.expectEq(player.party[0].level, levelFromExp(300),
                  F("saved restores instance level"));
    test.expectEq(player.party[0].attackMask, 0x08,
                  F("saved restores instance moves"));
    test.expectEq(player.creatureHPs[0], savedHP,
                  F("saved restores exact post-battle HP"));
    test.expectEq(storeRead(s0, read), true, F("saved outgoing readable"));
    test.expectEq(storeInstanceHP(read), 5,
                  F("saved outgoing exact HP"));
    test.expectEq(storeRead(s3, read), true, F("saved duplicate readable"));
    test.expectEq(storeInstanceHP(read), 3, F("saved duplicate HP intact"));

    // Packet P12: the battle_open lesson flag persists through SAVE +
    // reload, so the first lesson never repeats after a reload. The flag
    // rides the same saved flag byte proven above; the reader check is
    // the no-page outcome on the reloaded state.
    setFlagById(gameState, flag_lesson);
    saveFlagsRunSave();
    clearFlagById(gameState, flag_lesson);
    test.expectEq(SaveController::load(), true, F("lesson reload"));
    test.expectEq(getFlagById(gameState, flag_lesson), 1,
                  F("saved keeps battle lesson"));
    {
        ScriptVm vm;
        dialogMenu.clear();
        test.expectEq(vm.runBattleSlot(scripts, 6), static_cast<uint8_t>(0),
                      F("reloaded lesson queues no pages"));
        dialogMenu.clear();
    }
}
