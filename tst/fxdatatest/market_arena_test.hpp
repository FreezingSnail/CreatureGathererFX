#pragma once
// AR-3 permanent production-profile (no TEST/FX_READ_COUNTER) proof for the
// authored A5 Market arena rows and face script on the real packed cart:
// packed ArenaBouts::count/rows, authored (147,97) face script from the safe
// (147,98) approach, sequential first-unbeaten bouts, first-win flag bits
// 12/13/14 and 20/30/60 coin rewards (clamped), repeat fallback pays 0,
// overworld return location, explicit SAVE/reload, existing defeat dispatch
// to A1 start, and empty/all-KO refusal. AR-2's fixture suite covers the
// remaining runtime/UI/read-counter matrix.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/GameState.hpp"
#include "src/common.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/player/Player.hpp"
#include "src/plants/PlantGamestate.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"

namespace market_arena_detail {

constexpr uint8_t ARENA_X = 147;
constexpr uint8_t ARENA_Y = 98;

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}

uint8_t readByte(uint24_t address) {
    uint8_t value = 0;
    FX::readDataBytes(address, &value, 1);
    return value;
}

void setButtons(uint8_t current, uint8_t previous) {
    arduboy.currentButtonState = current;
    arduboy.previousButtonState = previous;
}

bool worldFrame(uint8_t held, uint8_t edge) {
    setButtons(static_cast<uint8_t>(held | edge), held);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    return gameState.state == GameState_t::WORLD;
}

bool pressA() { return worldFrame(0, A_BUTTON); }
bool buttonFrame(uint8_t edge) { return worldFrame(0, edge); }

void placeAt(uint8_t x, uint8_t y, Direction dir) {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = at(x, y);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(dir);
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

void freshBoot() {
    eraseSaves();
    player = Player();
    item::inventoryClear(player.inventory);
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
}

bool runSave() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 && gameState.state == GameState_t::SAVING;
         ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

bool anyPixel() {
    for (uint16_t i = 0; i < 1024; ++i)
        if (Arduboy2Base::sBuffer[i] != 0) return true;
    return false;
}

void test_market_arena(FxTest &test) {
    static const uint8_t expectedRows[12] PROGMEM = {
        26, 20, 1, 16, 27, 30, 1, 32, 28, 60, 1, 64,
    };
    bool ok = true;
    freshBoot();

    // Actual packed A5 arena descriptor (non-TEST build reads ArenaBouts).
    ok &= readByte(ArenaBouts::count) == 3;
    uint8_t packedRows[12] = {};
    FX::readDataBytes(ArenaBouts::rows, packedRows, sizeof(packedRows));
    for (uint8_t i = 0; i < sizeof(packedRows); ++i)
        ok &= packedRows[i] == pgm_read_byte(expectedRows + i);
    test.expectEq(ok, true, F("packed A5 arena rows"));

    // Empty party refusal via the authored face script; overlay never moves.
    pressA();
    ok = arena::shipping::worldOverlayOpen() &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(ARENA_X, ARENA_Y) &&
         gameState.flags[0] == 0 && gameState.flags[1] == 0 &&
         player.coins == 0;
    test.expectEq(ok, true, F("empty party arena refusal"));
    buttonFrame(B_BUTTON);
    ok = !arena::shipping::worldOverlayOpen() &&
         gameState.playerLocation == at(ARENA_X, ARENA_Y);
    test.expectEq(ok, true, F("empty refusal dismiss"));

    // All-KO party refuses through the same authored face script.
    player = Player();
    player.basic();
    SaveController::seedParty();
    player.creatureHPs[0] = 0;
    player.creatureHPs[1] = 0;
    player.creatureHPs[2] = 0;
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
    pressA();
    ok = arena::shipping::worldOverlayOpen() &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(ARENA_X, ARENA_Y);
    test.expectEq(ok, true, F("all-KO arena refusal"));
    buttonFrame(B_BUTTON);
    ok = !arena::shipping::worldOverlayOpen() &&
         gameState.playerLocation == at(ARENA_X, ARENA_Y);
    test.expectEq(ok, true, F("all-KO refusal dismiss"));
    player.basic();

    // Bout 0: first-unbeaten selection, pre-battle page, trainer 26, reward 20
    // clamped at 255, flag byte 1 mask 0x10.
    player.coins = 250;
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::ARENA &&
         !arena::shipping::worldOverlayOpen() &&
         !arena::shipping::battleActive() &&
         gameState.playerLocation == at(ARENA_X, ARENA_Y);
    test.expectEq(ok, true, F("arena bout 0 pre-battle"));
    memset(Arduboy2Base::sBuffer, 0, 1024);
    arena::shipping::draw();
    test.expectEq(anyPixel(), true, F("arena pre-battle page draws"));
    arena::shipping::update(MENU_EDGE_A);
    ok = gameState.state == GameState_t::BATTLE &&
         arena::shipping::battleActive() &&
         battleSession().state().trainer == 1 &&
         battleSession().state().trainerId == 26 &&
         battleSession().state().partyCount[0] > 0 &&
         battleSession().state().active[0].id == player.party[0].id;
    test.expectEq(ok, true, F("arena bout 0 starts trainer 26"));
    arena::shipping::finishBattle(battle::Outcome::Win);
    ok = gameState.state == GameState_t::ARENA &&
         !arena::shipping::battleActive() &&
         gameState.flags[0] == 0 && gameState.flags[1] == 0x10 &&
         player.coins == 255;
    test.expectEq(ok, true, F("arena bout 0 win clamp 20"));
    arena::shipping::update(MENU_EDGE_A);
    test.expectEq(gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(ARENA_X, ARENA_Y), true,
                  F("arena bout 0 returns world"));

    // Bout 1: guard skips bout 0, trainer 27, reward 30, flag mask 0x20.
    player.coins = 5;
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::ARENA &&
         !arena::shipping::worldOverlayOpen();
    arena::shipping::update(MENU_EDGE_A);
    ok &= gameState.state == GameState_t::BATTLE &&
          battleSession().state().trainerId == 27;
    arena::shipping::finishBattle(battle::Outcome::Win);
    ok &= gameState.flags[0] == 0 && gameState.flags[1] == 0x30 &&
          player.coins == 35;
    test.expectEq(ok, true, F("arena bout 1 pays 30 flag 13"));
    arena::shipping::update(MENU_EDGE_A);

    // Bout 2: trainer 28, reward 60, flag mask 0x40.
    player.coins = 10;
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::ARENA;
    arena::shipping::update(MENU_EDGE_A);
    ok &= gameState.state == GameState_t::BATTLE &&
          battleSession().state().trainerId == 28;
    arena::shipping::finishBattle(battle::Outcome::Win);
    ok &= gameState.flags[0] == 0 && gameState.flags[1] == 0x70 &&
          player.coins == 70;
    test.expectEq(ok, true, F("arena bout 2 pays 60 flag 14"));
    arena::shipping::update(MENU_EDGE_B);
    test.expectEq(gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(ARENA_X, ARENA_Y), true,
                  F("arena bout 2 returns world"));

    // All flags set: final fallback selects bout 2 rematch and pays 0.
    player.coins = 70;
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::ARENA;
    arena::shipping::update(MENU_EDGE_A);
    ok &= battleSession().state().trainerId == 28;
    arena::shipping::finishBattle(battle::Outcome::Win);
    ok &= gameState.flags[1] == 0x70 && player.coins == 70;
    test.expectEq(ok, true, F("arena rematch fallback pays 0"));
    arena::shipping::update(MENU_EDGE_A);

    // Explicit SAVE at overworld preserves flags byte 1 and coins; reload
    // restores them at the arena approach with reserved bits still clear.
    ok = runSave();
    SaveFile snap = {};
    ok &= saveFileLoad(snap);
    ok &= snap.coins == 70 && snap.flags[0] == 0 && snap.flags[1] == 0x70;
    test.expectEq(ok, true, F("arena save snapshot"));
    player = Player();
    item::inventoryClear(player.inventory);
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    ok = SaveController::load();
    ok &= player.coins == 70 && gameState.flags[0] == 0 &&
          gameState.flags[1] == 0x70 &&
          (gameState.flags[1] & 0x0E) == 0 &&
          WorldEngine::location() == at(ARENA_X, ARENA_Y) &&
          !arena::shipping::worldOverlayOpen();
    test.expectEq(ok, true, F("arena reload flags and coins"));

    // Defeat keeps the overworld return location until the existing defeat
    // dispatch heals/says and warps to A1 start (12,4), paying no coins.
    placeAt(ARENA_X, ARENA_Y, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::ARENA && player.coins == 70;
    arena::shipping::update(MENU_EDGE_A);
    ok &= gameState.state == GameState_t::BATTLE &&
          battleSession().state().trainerId == 28;
    arena::shipping::finishBattle(battle::Outcome::Lose);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(ARENA_X, ARENA_Y) &&
          player.coins == 70 && gameState.flags[1] == 0x70;
    test.expectEq(ok, true, F("arena defeat keeps return location"));
    worldFrame(0, 0);
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
         player.coins == 70 && gameState.flags[1] == 0x70 &&
         player.creatureHPs[0] == player.party[0].hp;
    test.expectEq(ok, true, F("arena defeat dispatch to Open Bay start"));
    worldFrame(0, A_BUTTON);
    test.expectEq(dialogMenu.peek(), false, F("arena defeat say dismissed"));
}

} // namespace market_arena_detail
