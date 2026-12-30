#pragma once
// Shared device-suite fixture for the first-beta ordinary loop (n2rv.2).
//
// The route (test_beta_area.ino) and the independent refusal/replay cases
// (test_beta_area_refusals.ino) both boot the shipping ordinary fresh game on
// the packed cart and drive the real world loop. Only fixtures live here: the
// authored pocket's seeded property window, the real WorldEngine input/step
// seam, the battle framing, the save erase and the ordinary fresh boot. No
// assertions and no behavior change.
//
// Both sketches run in the Makefile's duel profile, so the shared profile gate
// below fails the compile instead of silently building a different game.

#if !defined(CGFX_DUEL_BATTLE) || !defined(CGFX_BATTLE_COMPACT_RESULT) || \
    !defined(CGFX_BATTLE_NO_FACTS)
#error "beta-area suites require the duel compact profile: CGFX_DUEL_BATTLE, CGFX_BATTLE_COMPACT_RESULT, CGFX_BATTLE_NO_FACTS"
#endif

#include <string.h>

#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/GameState.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/ModeState.hpp"
#include "src/engine/battle/BattleFlow.hpp"
#include "src/engine/battle/BattlePresets.hpp"
#include "src/engine/battle/BattleSession.hpp"
#include "src/engine/world/Encounter.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/StepEvent.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/TilePropertyWindow.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "journey_dialog.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;

namespace beta_area_fx_test_detail {

constexpr uint8_t START_X = 78;
constexpr uint8_t START_Y = 76;
constexpr uint8_t CLUE_X = 81;
constexpr uint8_t CLUE_Y = 73;
constexpr uint8_t BOX_X = 35;
constexpr uint8_t BOX_Y = 97;
constexpr uint8_t REST_X = 18;
constexpr uint8_t REST_Y = 9;
constexpr uint8_t BOSS_X = 191;
constexpr uint8_t BOSS_Y = 18;
constexpr uint8_t LURE_ITEM = 2;   // Bell from the guide
constexpr uint8_t LURE_ZONE = 4;   // LureZone::lureId(0, 1)
constexpr uint8_t NEED_LEVEL3 = 9;
constexpr uint8_t HERO_MAX = 39;
constexpr uint8_t GATHER_COST = 7;
constexpr uint16_t LEVEL8 = 512;

uint8_t forcedGate = 0;
uint8_t gateHits = 0;
uint8_t tableSlot = 0;

uint8_t encounterRng(uint8_t lower, uint8_t upper) {
    (void)lower;
    if (upper == 99) {
        ++gateHits;
        return (forcedGate != 0 && gateHits == forcedGate) ? 0 : 99;
    }
    return tableSlot <= upper ? tableSlot : 0;
}

void setButtons(uint8_t current, uint8_t previous) {
    arduboy.currentButtonState = current;
    arduboy.previousButtonState = previous;
}

// Seed the authored pocket's walkability and faced-tile props. The packed map
// walk itself is proven by test_world_player; these suites keep their flash
// budget for the loop, the real packed zone/creature data and the FX save flash.
void seedWindow() {
    const int16_t x = static_cast<uint8_t>(gameState.playerLocation);
    const int16_t y = static_cast<uint8_t>(gameState.playerLocation >> 8);
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col)
            cells[row][col] = TileProps::packTile(
                1, TileProps::PROP_WALKABLE | TileProps::PROP_ENCOUNTER);
    if (x == BOX_X && y == BOX_Y + 1)
        cells[1][3] = TileProps::packTile(9, TileProps::PROP_SPARE);
    if ((x == CLUE_X && y == CLUE_Y + 1) || (x == 32 && y == 76))
        cells[1][3] = TileProps::packTile(776, 0);
    TilePropertyWindow window(worldState().propertyWindow);
    window.begin(x - 3, y - 2);
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row)
        window.writeRow(row, cells[row]);
}

bool worldFrame(uint8_t held, uint8_t edge) {
    setButtons(static_cast<uint8_t>(held | edge), held);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    return gameState.state == GameState_t::WORLD;
}

uint8_t directionButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

// Movement uses the real WorldEngine input/step seam. Arduboy2::pressed()
// samples the hardware pins, which a headless capture cannot drive, so the
// suites feed the same buttons through inputFromButtons; moveChar/onStep are
// the shipping commit path (including the encounter roll).
bool walk(Direction direction, uint8_t tiles) {
    for (uint8_t tile = 0; tile < tiles; ++tile) {
        if (gameState.state != GameState_t::WORLD) return false;
        seedWindow();
        const uint16_t start = gameState.playerLocation;
        const uint8_t button = directionButton(direction);
        for (uint8_t frame = 0; frame < 16; ++frame) {
            WorldEngine::inputFromButtons(worldState(), button);
            WorldEngine::moveChar(worldState());
            if (gameState.state != GameState_t::WORLD) return false;
            seedWindow();
        }
        if (gameState.playerLocation == start) return false;
    }
    return true;
}

void face(Direction direction) {
    WorldEngine::inputFromButtons(worldState(), 0); // stop any held motion
    worldState().motion.directionAndFlags = static_cast<uint8_t>(
        (worldState().motion.directionAndFlags & ~0x03) |
        static_cast<uint8_t>(direction));
    seedWindow();
}

bool pressA() {
    FxReadCounter::resetFrame();
    setButtons(A_BUTTON, 0);
    WorldEngine::runMap(worldState());
    setButtons(0, 0);
    if (gameState.state == GameState_t::WORLD) seedWindow();
    return gameState.state == GameState_t::WORLD;
}

void menuEdge(uint8_t button) { worldFrame(0, button); }

// Sketch-budget helpers (packet .13): one shared expect/string for the
// repeated walk/press assertions instead of a fresh literal per site.
void walkT(FxTest &test, Direction direction, uint8_t tiles) {
    test.expectEq(walk(direction, tiles), true, F("walk"));
}
void pressT(FxTest &test) { test.expectEq(pressA(), true, F("world")); }

bool battleFrame(uint8_t edge) {
    setButtons(edge, 0);
    BattleFlow::update(edge);
    if (!edge && dialogMenu.peek()) {
        while (dialogMenu.peek()) BattleFlow::update(MENU_EDGE_A);
        BattleFlow::update(0);
    }
    setButtons(0, 0);
    return gameState.state == GameState_t::BATTLE;
}

void drainBattle() {
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::BATTLE; ++frame) {
        if (battleSession().awaitingPlayer()) return;
        battleFrame(0);
    }
}

void attackRound() {
    battleFrame(0);
    battleFrame(MENU_EDGE_A);
    drainBattle();
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

bool runSave() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 && gameState.state == GameState_t::SAVING;
         ++frame) {
        SaveController::advance();
        // The shipping loop runs one advance per 20 ms frame; a tight test loop
        // must wait out each erase/program before the next step inspects flash.
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

void freshGame() {
    eraseSaves();
    storeFresh();
    player = Player();
    gameState.playerLocation = 0;
    memset(gameState.flags, 0, sizeof(saveState.flags));
    gameState.state = GameState_t::WORLD;
    menu.clear();
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    forcedGate = 0;
    gateHits = 0;
    tableSlot = 0;
    StepEventTest::setEncounterRng(encounterRng);

    // The suites erase both save sectors, so this is the ordinary no-save boot.
    const bool restored = false;
    gameState.playerLocation =
        static_cast<uint16_t>((START_Y << 8) | START_X);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    if (!restored) {
        // P11: ordinary fresh boot starts alone with zero records and an
        // empty bag; the guide gift and box starter are the only sources.
        item::setBattleInventory(&player.inventory);
        SaveController::seedEmptyParty();
        // Packet .9/P11: mirror the shipping ordinary fresh branch — fire
        // the start global once after seeding (cue asserted at boot).
        WorldEngine::fireStart();
    }
    // The first walk seeds the authored property window before its first step.
}

} // namespace beta_area_fx_test_detail
