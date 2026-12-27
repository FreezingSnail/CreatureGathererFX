#pragma once

#include "beta_area_fixture.hpp"
#include "fxtest.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/lib/ReadData.hpp"
#include "src/save/SaveFile.hpp"
#include "src/vm/opcodes.hpp"

namespace arena_fx_test_detail {
using namespace beta_area_fx_test_detail;

// Real packed local face record on chunk 1 (player at 12,4 facing up to
// 12,3): tag 2, x 12, y 3, body length 3, [Arena=26, bout 0, End].
const uint8_t kArenaSlot[] = {
    2, 12, 3, 3,
    static_cast<uint8_t>(EventOpcode::Arena), 0,
    static_cast<uint8_t>(EventOpcode::End),
    0,
};

bool anyPixel() {
    for (uint16_t i = 0; i < 1024; ++i)
        if (Arduboy2Base::sBuffer[i] != 0) return true;
    return false;
}

void cleanFrame(FxTest &test, const __FlashStringHelper *label) {
    const bool updateOk = FxReadCounter::markUpdate();
    const bool renderOk = FxReadCounter::renderExact(0);
    test.expectEq(updateOk && renderOk, true, label);
}

void prepareWorld() {
    gameState.playerLocation = To1D(12, 4);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
}

void triggerArena() {
    WorldEngine::setInteractionScriptForTest(kArenaSlot, sizeof(kArenaSlot));
    pressA();
}

bool sameRecord(const StoreRecord &a, const StoreRecord &b) {
    return a.id == b.id && a.exp == b.exp && a.attackMask == b.attackMask &&
           a.hpEncoded == b.hpEncoded && a.reserved[0] == b.reserved[0] &&
           a.reserved[1] == b.reserved[1] && a.reserved[2] == b.reserved[2];
}

// Keep the 64-byte SaveFile off the test frame: this suite runs near the
// 2160 B static-RAM budget, so a large test frame would overflow the stack.
__attribute__((noinline)) bool savedState(uint8_t &flags, uint8_t &coins,
                                          uint16_t &location) {
    SaveFile saved = {};
    if (!saveFileLoad(saved)) return false;
    flags = saved.flags[0];
    coins = saved.coins;
    location = saved.playerLocation;
    return true;
}

void test_arena(FxTest &test) {
    freshGame();
    pressT(test); // dismiss start cue
    prepareWorld();
    const uint16_t startLocation = gameState.playerLocation;

    // Empty party refusal: world-owned page, no movement/mode/save change.
    triggerArena();
    test.expectEq(arena::shipping::worldOverlayOpen(), true, F("empty page"));
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD), F("empty world"));
    test.expectEq(gameState.playerLocation, startLocation,
                  F("empty loc"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("empty reads"));
    cleanFrame(test, F("empty upd"));
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    FxReadCounter::resetFrame();
    arena::shipping::worldOverlayDraw();
    test.expectEq(anyPixel(), true, F("refuse px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("refuse draw reads"));
    cleanFrame(test, F("refuse draw upd"));
    FxReadCounter::resetFrame();
    worldFrame(0, B_BUTTON);
    test.expectEq(arena::shipping::worldOverlayOpen(), false,
                  F("refuse dismiss"));
    test.expectEq(gameState.playerLocation, startLocation,
                  F("refuse dismiss loc"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("refuse dismiss reads"));
    cleanFrame(test, F("refuse dismiss upd"));

    // One live level-8 species-0 member and its stable store record; species
    // 0 evolves at level 8, so any arena XP/evolution would change the record.
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
    StoreRecord record = {};
    record.id = 0;
    record.exp = levelExpThreshold(8);
    record.attackMask = readCreatureMask(0);
    uint8_t recordSlot = 255;
    storeAdd(record, recordSlot);
    player.party[0].load(record);
    player.creatureHPs[0] = player.party[0].hp;
    storeAssign(0, recordSlot, player.creatureHPs[0]);

    // All-KO party refuses with the same no-change page.
    player.creatureHPs[0] = 0;
    prepareWorld();
    FxReadCounter::resetFrame();
    triggerArena();
    test.expectEq(arena::shipping::worldOverlayOpen(), true, F("ko page"));
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD), F("ko world"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("ko reads"));
    FxReadCounter::resetFrame();
    worldFrame(0, A_BUTTON);
    test.expectEq(arena::shipping::worldOverlayOpen(), false,
                  F("ko dismiss"));
    test.expectEq(gameState.playerLocation, startLocation, F("ko loc"));
    player.creatureHPs[0] = player.party[0].hp;

    // Baseline save for the no-save proof and final snapshot check.
    player.coins = 250;
    test.expectEq(runSave(), true, F("base save"));
    uint8_t baselineFlags = 0;
    uint8_t baselineCoins = 0;
    uint16_t savedLocation = 0;
    test.expectEq(savedState(baselineFlags, baselineCoins, savedLocation),
                  true, F("base load"));
    StoreRecord recordBefore = {};
    storeRead(recordSlot, recordBefore);

    // Entry -> pre-battle: one slot-read transition, raster-only page, zero
    // steady reads, fresh B returns to world unchanged.
    prepareWorld();
    FxReadCounter::resetFrame();
    triggerArena();
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::ARENA), F("entry arena"));
    test.expectEq(arena::shipping::worldOverlayOpen(), false,
                  F("entry prebattle"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("entry reads"));
    cleanFrame(test, F("entry upd"));
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    FxReadCounter::resetFrame();
    arena::shipping::draw();
    test.expectEq(anyPixel(), true, F("prebattle px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("prebattle px reads"));
    cleanFrame(test, F("prebattle px upd"));
    FxReadCounter::resetFrame();
    arena::shipping::update(0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("prebattle steady reads"));
    cleanFrame(test, F("prebattle steady upd"));
    FxReadCounter::resetFrame();
    arena::shipping::update(MENU_EDGE_B);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD), F("pre-B world"));
    test.expectEq(gameState.playerLocation, startLocation, F("pre-B loc"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("pre-B reads"));
    cleanFrame(test, F("pre-B upd"));

    // Entry -> start battle: actual party + fixture bout 0 trainer.
    prepareWorld();
    FxReadCounter::resetFrame();
    triggerArena();
    FxReadCounter::resetFrame();
    arena::shipping::update(MENU_EDGE_A);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::BATTLE), F("start battle"));
    test.expectEq(arena::shipping::battleActive(), true, F("start active"));
    test.expectEq(battleSession().state().trainer, static_cast<uint8_t>(1),
                  F("start trainer"));
    test.expectEq(battleSession().state().trainerId, static_cast<uint8_t>(0),
                  F("start row"));
    test.expectEq(battleSession().state().partyCount[0],
                  static_cast<uint8_t>(1), F("start party"));
    test.expectEq(battleSession().state().active[0].id,
                  static_cast<uint8_t>(0), F("start species"));
    test.expectEq(battleSession().state().gather.drawItem,
                  static_cast<uint8_t>(255), F("start no gather"));
    test.expectEq(FxReadCounter::count() > 4, true, F("start reads"));
    cleanFrame(test, F("start upd"));

    // First Win: sets flag, clamps coins at 255, metadata-free outcome page,
    // no XP/evolution, no save.
    FxReadCounter::resetFrame();
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::ARENA), F("win arena"));
    test.expectEq(gameState.getFlag(0, 0x20), true, F("win flag"));
    test.expectEq(player.coins, static_cast<uint8_t>(255), F("win clamp"));
    test.expectEq(arena::shipping::battleActive(), false, F("win inactive"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("win reads"));
    cleanFrame(test, F("win upd"));
    memset(Arduboy2Base::sBuffer, 0, sizeof(Arduboy2Base::sBuffer));
    FxReadCounter::resetFrame();
    arena::shipping::draw();
    test.expectEq(anyPixel(), true, F("outcome px"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("outcome px reads"));
    cleanFrame(test, F("outcome px upd"));
    StoreRecord recordAfterWin = {};
    storeRead(recordSlot, recordAfterWin);
    test.expectEq(sameRecord(recordBefore, recordAfterWin), true,
                  F("win no xp"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(0),
                  F("win species"));
    test.expectEq(player.party[0].level, static_cast<uint8_t>(8),
                  F("win level"));
    uint8_t savedFlags = 0;
    uint8_t savedCoins = 0;
    uint16_t savedAt = 0;
    test.expectEq(savedState(savedFlags, savedCoins, savedAt), true,
                  F("win saved load"));
    test.expectEq(savedFlags, baselineFlags, F("win saved flags"));
    test.expectEq(savedCoins, baselineCoins, F("win saved coins"));

    // Outcome A returns world with map transition read only; next frame has
    // no queued world result.
    FxReadCounter::resetFrame();
    arena::shipping::update(MENU_EDGE_A);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD),
                  F("out A world"));
    test.expectEq(gameState.playerLocation, startLocation, F("out A loc"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("out A reads"));
    cleanFrame(test, F("out A upd"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("win no dispatch"));

    // Rematch pays 0, keeps flag; explicit save persists flag + coins only.
    player.coins = 80;
    prepareWorld();
    FxReadCounter::resetFrame();
    triggerArena();
    FxReadCounter::resetFrame();
    arena::shipping::update(MENU_EDGE_A);
    test.expectEq(battleSession().isActive(), true, F("rematch active"));
    test.expectEq(player.coins, static_cast<uint8_t>(80),
                  F("rematch no pay"));
    FxReadCounter::resetFrame();
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.expectEq(player.coins, static_cast<uint8_t>(80),
                  F("repeat no pay"));
    test.expectEq(gameState.getFlag(0, 0x20), true, F("repeat flag"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("repeat reads"));
    cleanFrame(test, F("repeat upd"));
    FxReadCounter::resetFrame();
    arena::shipping::update(MENU_EDGE_B);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD),
                  F("repeat B world"));
    test.expectEq(gameState.playerLocation, startLocation,
                  F("repeat B loc"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("repeat B reads"));
    test.expectEq(savedState(savedFlags, savedCoins, savedAt), true,
                  F("repeat saved load"));
    test.expectEq(savedFlags, baselineFlags, F("repeat saved flags"));
    test.expectEq(savedCoins, baselineCoins, F("repeat saved coins"));
    test.expectEq(runSave(), true, F("post save"));
    test.expectEq(savedState(savedFlags, savedCoins, savedAt), true,
                  F("post saved load"));
    test.expectEq(savedCoins, static_cast<uint8_t>(80),
                  F("post coins"));
    test.expectEq((savedFlags & 0x20) != 0, true, F("post flag"));
    test.expectEq(savedAt, startLocation, F("post loc"));
    StoreRecord recordAfterSave = {};
    storeRead(recordSlot, recordAfterSave);
    test.expectEq(sameRecord(recordBefore, recordAfterSave), true,
                  F("post record"));

    // Defeat returns world immediately, pays nothing and dispatches the
    // existing scripted defeat once (heal + recovery say).
    player.coins = 40;
    prepareWorld();
    player.creatureHPs[0] = 1;
    FxReadCounter::resetFrame();
    triggerArena();
    FxReadCounter::resetFrame();
    arena::shipping::update(MENU_EDGE_A);
    test.expectEq(arena::shipping::battleActive(), true,
                  F("defeat battle"));
    FxReadCounter::resetFrame();
    arena::shipping::finishBattle(battle::Outcome::Lose);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::WORLD),
                  F("defeat world"));
    test.expectEq(player.coins, static_cast<uint8_t>(40),
                  F("defeat coins"));
    test.expectEq(gameState.getFlag(0, 0x20), true,
                  F("defeat keeps flag"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("defeat exit reads"));
    cleanFrame(test, F("defeat exit upd"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(player.creatureHPs[0], player.party[0].hp,
                  F("defeat heal"));
    test.expectEq(dialogMenu.peek(), true, F("defeat say"));
    cleanFrame(test, F("defeat dispatch upd"));
    FxReadCounter::resetFrame();
    worldFrame(0, A_BUTTON);
    test.expectEq(dialogMenu.peek(), false, F("defeat dismiss"));
    FxReadCounter::resetFrame();
    worldFrame(0, 0);
    test.expectEq(dialogMenu.peek(), false, F("defeat once"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("defeat steady reads"));

    // GS-3: an arena win must never learn or evolve an eligible party member.
    // Species 31 at exp 999 (level 9) with a spirit-less 4-bit mask 30 would
    // cross level 10 and cap-4 learn spirit (-> 29) if any growth ran.
    StoreRecord growth = {};
    growth.id = 31;
    growth.exp = static_cast<uint16_t>(levelExpThreshold(10) - 1);
    growth.attackMask = 30;
    storeWrite(recordSlot, growth);
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
    player.party[0].load(growth);
    player.creatureHPs[0] = player.party[0].hp;
    storeAssign(0, recordSlot, player.creatureHPs[0]);
    const StoreRecord growthBefore = growth;
    player.coins = 0;
    gameState.clearFlag(0, 0x20);
    prepareWorld();
    triggerArena();
    arena::shipping::update(MENU_EDGE_A);
    test.expectEq(static_cast<uint8_t>(gameState.state),
                  static_cast<uint8_t>(GameState_t::BATTLE),
                  F("growth arena battle"));
    arena::shipping::finishBattle(battle::Outcome::Win);
    test.expectEq(player.coins, static_cast<uint8_t>(20),
                  F("growth arena pays"));
    StoreRecord growthAfter = {};
    storeRead(recordSlot, growthAfter);
    test.expectEq(sameRecord(growthBefore, growthAfter), true,
                  F("arena no growth record"));
    test.expectEq(player.party[0].attackMask, static_cast<uint8_t>(30),
                  F("arena no learn live"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(31),
                  F("arena no evolve live"));
    arena::shipping::update(MENU_EDGE_B);
}

} // namespace arena_fx_test_detail
