#pragma once

#include "shellstone_journey_test.hpp"
#include "two_area_stack_test.hpp"

namespace club_trials_device {
using namespace shellstone_journey_detail;

bool enterTrial(uint8_t x) {
    face(Direction::UP);
    return pressA() && gameState.playerLocation == trialLanding(x) &&
           dismissJourneyPages<pressA>(2);
}

__attribute__((noinline)) bool trail() {
    // Each call holds the direction for one tile. An idle frame on the
    // landing must not dispatch a second transition.
    WorldEngine::setPos(worldState(), 44, 74);
    if (!walk(Direction::UP, 1) || gameState.playerLocation != at(20, 10) ||
        !worldFrame(0, 0) || gameState.playerLocation != at(20, 10)) return false;
    clearFlagById(gameState, flag_beta_complete);
    clearFlagById(gameState, flag_started);
    if (walk(Direction::UP, 1) || gameState.playerLocation != at(20, 10) ||
        !dialogMenu.peek() || !pressA() || dialogMenu.peek()) return false;
    player.basic();
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    if (!walk(Direction::UP, 1) || gameState.playerLocation != at(191, 24) ||
        !dismissJourneyPages<pressA>(2) ||
        !walk(Direction::DOWN, 1) || gameState.playerLocation != at(20, 10) ||
        !walk(Direction::LEFT, 1) || !walk(Direction::DOWN, 1) ||
        gameState.playerLocation != at(44, 74)) return false;
    setFlagById(gameState, flag_beta_complete);
    if (!walk(Direction::UP, 1) || !walk(Direction::UP, 1) ||
        gameState.playerLocation != at(191, 19) || dialogMenu.peek()) return false;
    clearFlagById(gameState, flag_beta_complete);
    WorldEngine::setPos(worldState(), 44, 74);
    if (!walk(Direction::UP, 1) || !walk(Direction::UP, 1) ||
        gameState.playerLocation != at(191, 24) ||
        !dismissJourneyPages<pressA>(2) || !walk(Direction::RIGHT, 1) ||
        !walk(Direction::UP, 3) || !walk(Direction::RIGHT, 2) ||
        gameState.playerLocation != at(194, 21)) return false;
    face(Direction::RIGHT);
    if (!greetTrainer<pressA>() || battleSession().state().trainerId != 97 ||
        progressBit(97)) return false;

    // As in the journey suites, supply only the battle outcome. The real
    // world dispatch must record the win and leave the captain unbeaten.
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 97, 3});
    if (!worldFrame(0, 0) || !dismissJourneyPages<pressA>(2) ||
        !progressBit(97) || getFlagById(gameState, flag_beta_complete))
        return false;

    // The still-locked gate sends us back to the tile we stepped from.
    if (!walk(Direction::LEFT, 3) || walk(Direction::UP, 1) ||
        gameState.playerLocation != at(191, 21) || !dialogMenu.peek() || !pressA())
        return false;
    if (!walk(Direction::LEFT, 4) || gameState.playerLocation != at(187, 21) ||
        !dialogMenu.peek() || !pressA() || !walk(Direction::RIGHT, 4) ||
        !walk(Direction::UP, 2) || gameState.playerLocation != at(191, 19)) return false;
    face(Direction::UP);
    return greetTrainer<pressA>() && battleSession().state().trainerId == 92;
}

// From immediately south of the sun door, check the cached collision and
// every byte of the visible tile against the actual 16x16 packed sprite.
bool sunDoor(bool open) {
    if (gameState.playerLocation != at(219, 42)) return false;
    drawMapFast(worldState());
    const uint8_t cell = TilePropertyWindow(worldState().propertyWindow).cell(219, 41);
    if (cell == TilePropertyWindow::MISSING || bool(cell & TileProps::PROP_WALKABLE) != open)
        return false;
    const uint24_t art = tiles + (open ? 252 - 1 : 363 - 1) * 32;
    for (uint8_t i = 0; i < 32; ++i) {
        if (Arduboy2Base::sBuffer[(2 + i / 16) * 128 + 48 + i % 16] != readByte(art + i))
            return false;
    }
    return true;
}

__attribute__((noinline)) bool crystal() {
    if (!enterTrial(100) || !walk(Direction::UP, 2) || !sunDoor(true) ||
        !walk(Direction::UP, 1) || !walk(Direction::DOWN, 2)) return false;
    // Pressure warps on arrival, with no A press. Return via the same ring.
    if (!walk(Direction::LEFT, 1) || gameState.playerLocation != at(213, 42) ||
        !worldFrame(0, 0) || !walk(Direction::RIGHT, 2)) return false;
    face(Direction::UP);
    if (!pressA() || !dialogMenu.peek() || !pressA() ||
        !walk(Direction::LEFT, 2) || gameState.playerLocation != at(218, 43) ||
        !worldFrame(0, 0) || !walk(Direction::RIGHT, 1) || !walk(Direction::UP, 1))
        return false;
    return sunDoor(false) && !walk(Direction::UP, 1) && gameState.playerLocation == at(219, 42);
}

__attribute__((noinline)) bool bayDoors() {
    WorldEngine::setPos(worldState(), 36, 81);
    clearFlagById(gameState, flag_signal_bell);
    if (!walk(Direction::UP, 1) || gameState.playerLocation != at(36, 10) ||
        walk(Direction::UP, 1) || gameState.playerLocation != at(36, 10) ||
        !dismissJourneyPages<pressA>(2)) return false;
    setFlagById(gameState, flag_signal_bell);
    return walk(Direction::UP, 1) && gameState.playerLocation == at(191, 40) &&
           dismissJourneyPages<pressA>(2) &&
           walk(Direction::DOWN, 1) && gameState.playerLocation == at(36, 10) &&
           exitLobby() && gameState.playerLocation == at(36, 81);
}

inline void run(FxTest &test) {
    using namespace two_area_stack_detail;
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::setPos(worldState(), 20, 10);
    const uint16_t base = reinterpret_cast<uint16_t>(&__bss_end);
    const uint16_t top = paintStack();
    const bool walked = trail();
    if (gameState.state == GameState_t::BATTLE) exitBattle();
    gameState.state = GameState_t::WORLD;
    dialogMenu.clear();
    const bool bay = bayDoors();
    WorldEngine::setPos(worldState(), 100, 10);
    const bool switched = crystal();
    const uint16_t headroom = lowWater(base, top) - base;
    JOURNEY_CHECK(walked);
    JOURNEY_CHECK(bay);
    JOURNEY_CHECK(switched);
    Serial.print(F("club headroom="));
    Serial.println(headroom);
    JOURNEY_CHECK(headroom >= MIN_HEADROOM);
}
} // namespace club_trials_device
