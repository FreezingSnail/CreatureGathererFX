#pragma once
// W6-R permanent production-profile (no TEST/FX_READ_COUNTER) journey proof
// for A6 Crystal Cavern on the Open Bay packed cart: clean boot and ordinary
// A1-A5 gate progress, locked Crystal ferry pre-victory, locked Moss Hollow
// and Crystal Cliff Walk crossings, unlocked entry at (150,38)->(150,41),
// local rest, plot 5 item 11, station 5 placement/reveal, dry wild-patch
// battle and production GATHER, Cliff Walk tunnel, captain row 29 at
// (140,50) victory once and cleared repeat, explicit SAVE/reload on the far
// side, unlocked A6->A7 crossing with ungated return, ungated return to A5,
// defeat recovery to Starter Town (78,76), intact A1-A5 flags/guide and the
// Crystal ferry destination unlocking only after victory.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/engine/draw.h"
#include "src/engine/menu/MenuIntent.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/item/Inventory.hpp"
#include "src/lib/random.hpp"
#include "src/player/Player.hpp"
#include "src/plants/PlantGamestate.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_coast;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;

namespace crystal_journey_detail {

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           (static_cast<uint16_t>(static_cast<uint16_t>(y) << 8));
}
constexpr uint8_t ITEM11 = 11;
constexpr uint16_t MISS_SEED = 1;
constexpr uint16_t HIT_SEED = 2;
constexpr uint8_t STATION5 = 5;

constexpr uint8_t mv(Direction d, uint8_t n) {
    return static_cast<uint8_t>((static_cast<uint8_t>(d) << 4) | (n & 0x0F));
}

// Compact safe/wild travel routes derived from the packed collision map.
const uint8_t R_TRAIL[] PROGMEM = {
    mv(Direction::LEFT, 4), mv(Direction::DOWN, 2), mv(Direction::LEFT, 10),
    mv(Direction::UP, 1), mv(Direction::LEFT, 12), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 1), mv(Direction::LEFT, 4),
    mv(Direction::UP, 1)};
const uint8_t R_TOWN_DOOR[] PROGMEM = {
    mv(Direction::RIGHT, 4), mv(Direction::DOWN, 2), mv(Direction::RIGHT, 7),
    mv(Direction::UP, 1), mv(Direction::RIGHT, 11), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 8), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 6),
    mv(Direction::UP, 1), mv(Direction::RIGHT, 3), mv(Direction::DOWN, 4)};
const uint8_t R_TOWN_BOARD[] PROGMEM = {
    mv(Direction::UP, 3), mv(Direction::LEFT, 6), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 1), mv(Direction::LEFT, 8),
    mv(Direction::UP, 1), mv(Direction::LEFT, 12), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 1), mv(Direction::LEFT, 5),
    mv(Direction::UP, 1), mv(Direction::LEFT, 2)};
const uint8_t R_BAY_NEAR[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 5)};
const uint8_t R_BAY_OUT[] PROGMEM = {
    mv(Direction::UP, 3), mv(Direction::LEFT, 1), mv(Direction::UP, 2),
    mv(Direction::LEFT, 1), mv(Direction::UP, 8), mv(Direction::LEFT, 1),
    mv(Direction::UP, 2), mv(Direction::LEFT, 7), mv(Direction::UP, 3),
    mv(Direction::LEFT, 4), mv(Direction::UP, 9), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 9), mv(Direction::RIGHT, 1), mv(Direction::UP, 6)};
const uint8_t R_HUSK_FORKS[] PROGMEM = {
    mv(Direction::RIGHT, 8), mv(Direction::UP, 3), mv(Direction::RIGHT, 8),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 1), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 5), mv(Direction::DOWN, 3),
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1)};
const uint8_t R_FORKS_BOSS26[] PROGMEM = {
    mv(Direction::LEFT, 3), mv(Direction::UP, 4), mv(Direction::LEFT, 4),
    mv(Direction::DOWN, 4), mv(Direction::LEFT, 6), mv(Direction::UP, 3),
    mv(Direction::LEFT, 1), mv(Direction::UP, 1), mv(Direction::LEFT, 7),
    mv(Direction::DOWN, 5), mv(Direction::LEFT, 5), mv(Direction::UP, 4),
    mv(Direction::LEFT, 2), mv(Direction::UP, 1), mv(Direction::LEFT, 1)};
const uint8_t R_BOSS26_FORKS[] PROGMEM = {
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 2),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 8), mv(Direction::UP, 4),
    mv(Direction::RIGHT, 1), mv(Direction::UP, 1), mv(Direction::RIGHT, 6),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5), mv(Direction::UP, 4),
    mv(Direction::RIGHT, 5), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 1)};
const uint8_t R_DEW_WOODS[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 11), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 3), mv(Direction::UP, 1), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 3), mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 7), mv(Direction::UP, 1), mv(Direction::RIGHT, 2),
    mv(Direction::UP, 3), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 2), mv(Direction::RIGHT, 2)};
const uint8_t R_WOODS_BOSS[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 2), mv(Direction::LEFT, 5),
    mv(Direction::UP, 3), mv(Direction::LEFT, 6), mv(Direction::UP, 2),
    mv(Direction::LEFT, 6), mv(Direction::DOWN, 3), mv(Direction::LEFT, 2),
    mv(Direction::DOWN, 1), mv(Direction::LEFT, 7), mv(Direction::UP, 1),
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 3), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 1), mv(Direction::LEFT, 3), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 7), mv(Direction::UP, 3)};
const uint8_t R_BOSS_WOODS[] PROGMEM = {
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 8),
    mv(Direction::UP, 1), mv(Direction::RIGHT, 2), mv(Direction::UP, 4),
    mv(Direction::RIGHT, 3), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 10),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 2)};
const uint8_t R_A5_MOSS[] PROGMEM = {
    mv(Direction::RIGHT, 8), mv(Direction::UP, 1), mv(Direction::RIGHT, 4),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 12), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 5)};
const uint8_t R_MOSS_BOSS[] PROGMEM = {
    mv(Direction::UP, 3), mv(Direction::RIGHT, 1), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 2), mv(Direction::UP, 1), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 2), mv(Direction::RIGHT, 1), mv(Direction::UP, 2),
    mv(Direction::LEFT, 4), mv(Direction::UP, 1), mv(Direction::LEFT, 1),
    mv(Direction::UP, 1), mv(Direction::LEFT, 11), mv(Direction::DOWN, 3),
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 1), mv(Direction::LEFT, 12),
    mv(Direction::UP, 4), mv(Direction::LEFT, 4), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::DOWN, 2)};
const uint8_t R_BOSS_MOSS[] PROGMEM = {
    mv(Direction::UP, 2), mv(Direction::RIGHT, 4), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 4), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 12),
    mv(Direction::UP, 1), mv(Direction::RIGHT, 2), mv(Direction::UP, 3),
    mv(Direction::RIGHT, 11), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 4), mv(Direction::DOWN, 2),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 2), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 1), mv(Direction::LEFT, 2), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 3)};
const uint8_t R_C_ENTRY_REST[] PROGMEM = {
    mv(Direction::DOWN, 2), mv(Direction::RIGHT, 3)};
const uint8_t R_C_BOX_WILD[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::LEFT, 2)};
const uint8_t R_C_WILD_BOSS[] PROGMEM = {
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 5),
    mv(Direction::LEFT, 3), mv(Direction::UP, 3), mv(Direction::LEFT, 8),
    mv(Direction::DOWN, 1)};
const uint8_t R_C_BOSS_TUNNEL[] PROGMEM = {
    mv(Direction::UP, 1), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 5),
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 2)};
const uint8_t R_C_TUNNEL_CROSS[] PROGMEM = {
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 7), mv(Direction::DOWN, 4),
    mv(Direction::LEFT, 3), mv(Direction::DOWN, 5), mv(Direction::LEFT, 6),
    mv(Direction::DOWN, 8), mv(Direction::RIGHT, 2), mv(Direction::DOWN, 3),
    mv(Direction::LEFT, 9)};
const uint8_t R_C_CROSS_BOSS[] PROGMEM = {
    mv(Direction::RIGHT, 4), mv(Direction::UP, 1), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 7), mv(Direction::LEFT, 2), mv(Direction::UP, 5),
    mv(Direction::RIGHT, 4), mv(Direction::UP, 5), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 4), mv(Direction::LEFT, 6), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1), mv(Direction::UP, 8), mv(Direction::LEFT, 7),
    mv(Direction::DOWN, 1)};
const uint8_t R_C_GATE_OUT[] PROGMEM = {
    mv(Direction::RIGHT, 3), mv(Direction::UP, 1), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 7), mv(Direction::LEFT, 2), mv(Direction::UP, 5),
    mv(Direction::RIGHT, 4), mv(Direction::UP, 5), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 4), mv(Direction::LEFT, 6), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1), mv(Direction::UP, 15), mv(Direction::RIGHT, 3),
    mv(Direction::UP, 1), mv(Direction::RIGHT, 1), mv(Direction::UP, 1)};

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

void menuEdge(uint8_t button) { worldFrame(0, button); }
bool pressA() { return worldFrame(0, A_BUTTON); }

uint8_t directionButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

void face(Direction direction) {
    WorldEngine::inputFromButtons(worldState(), 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(
        (worldState().motion.directionAndFlags & ~0x03) |
        static_cast<uint8_t>(direction));
}

bool walk(Direction direction, uint8_t tiles) {
    for (uint8_t tile = 0; tile < tiles; ++tile) {
        if (gameState.state != GameState_t::WORLD) return false;
        drawMapFast(worldState());
        const uint16_t start = gameState.playerLocation;
        const uint8_t button = directionButton(direction);
        for (uint8_t frame = 0; frame < 16; ++frame) {
            WorldEngine::inputFromButtons(worldState(), button);
            WorldEngine::moveChar(worldState());
            if (gameState.state != GameState_t::WORLD) return false;
        }
        if (gameState.playerLocation == start) return false;
    }
    return true;
}

bool walkRoute(const uint8_t *route, uint8_t count) {
    for (uint8_t i = 0; i < count; ++i) {
        const uint8_t step = pgm_read_byte(route + i);
        if (!walk(static_cast<Direction>(step >> 4), step & 0x0F))
            return false;
    }
    return true;
}
#define ROUTE(a) a, static_cast<uint8_t>(sizeof(a))

bool enterTrainer(uint8_t id, uint8_t species, uint8_t level) {
    pressA();
    return gameState.state == GameState_t::BATTLE &&
           battleSession().isActive() &&
           battleSession().state().trainer &&
           battleSession().state().trainerId == id &&
           battleSession().state().active[1].id == species &&
           battleSession().state().active[1].level == level;
}

void winTrainer(uint8_t id, uint8_t level) {
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, id, level});
    worldFrame(0, 0);
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

bool menuSave() {
    menuEdge(B_BUTTON);
    menuEdge(DOWN_BUTTON);
    menuEdge(DOWN_BUTTON);
    menuEdge(A_BUTTON);
    if (gameState.state != GameState_t::SAVING) return false;
    for (uint16_t frame = 0;
         frame < 4096 && gameState.state == GameState_t::SAVING; ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

bool rebootLoad() {
    LureStation::reset();
    LureStation::close();
    player = Player();
    plants = PlantGameState{};
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    item::setHeldLure(LureStation::LURE_NONE);
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    if (!SaveController::load()) return false;
    SaveController::applyWorldStart(true);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    return true;
}

inline void test_crystal_journey(FxTest &test) {
    bool ok = true;

    // --- clean boot, ordinary A1 starter and captain 24 ---------------------
    eraseSaves();
    const bool restored = SaveController::load();
    ok = !restored;
    SaveController::applyWorldStart(restored);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
    WorldEngine::fireStart();
    ok &= WorldEngine::location() == at(78, 76) &&
          getFlagById(gameState, flag_coast) &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && dialogMenu.peek();
    test.expectEq(ok, true, F("boot"));
    pressA();

    ok = walk(Direction::RIGHT, 3) && WorldEngine::location() == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1 &&
          getFlagById(gameState, flag_gift);
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("gift"));

    ok = walk(Direction::LEFT, 3) && walk(Direction::UP, 2) &&
         WorldEngine::location() == at(78, 74);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !player.party[0].occupied();
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          getFlagById(gameState, flag_started) && player.party[0].occupied() &&
          static_cast<uint8_t>(player.party[0].id) == 0 &&
          player.party[0].level == 3 && dialogMenu.peek();
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("starter"));

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TRAIL)) && WorldEngine::location() == at(44, 74);
    face(Direction::UP);
    ok &= enterTrainer(24, 31, 8);
    winTrainer(24, 8);
    ok &= getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          WorldEngine::location() == at(44, 74) && dialogMenu.peek();
    pressA();
    test.expectEq(ok, true, F("t24"));

    // --- locked Crystal ferry at the Starter Town deck pre-victory ----------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TOWN_DOOR)) && WorldEngine::location() == at(83, 80);
    ok &= pressA() && WorldEngine::location() == at(163, 98) &&
          !dialogMenu.peek();
    ok &= walk(Direction::UP, 2) && walk(Direction::RIGHT, 1) &&
          WorldEngine::location() == at(164, 96);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(164, 96) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_crystal_complete);
    pressA();
    ok &= walk(Direction::LEFT, 1) && walk(Direction::DOWN, 3) &&
          WorldEngine::location() == at(163, 99) &&
          pressA() && WorldEngine::location() == at(82, 79) &&
          !dialogMenu.peek();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_TOWN_BOARD)) &&
          WorldEngine::location() == at(41, 74) &&
          pressA() && WorldEngine::location() == at(38, 74) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("ferry<>"));

    // --- A2 Bay captain 25, A3 Huskfield forks/captain 26 -------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BAY_NEAR)) &&
         WorldEngine::location() == at(36, 79);
    face(Direction::DOWN);
    ok &= enterTrainer(25, 8, 10);
    winTrainer(25, 10);
    ok &= getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          WorldEngine::location() == at(36, 79) && dialogMenu.peek();
    pressA();
    ok &= walkRoute(ROUTE(R_BAY_OUT)) &&
          WorldEngine::location() == at(28, 37) &&
          pressA() && WorldEngine::location() == at(28, 34);
    test.expectEq(ok, true, F("t25"));

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_HUSK_FORKS)) &&
         WorldEngine::location() == at(62, 30);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(62, 30) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_huskfield_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_FORKS_BOSS26)) &&
          WorldEngine::location() == at(33, 26);
    face(Direction::LEFT);
    ok &= enterTrainer(26, 4, 12);
    winTrainer(26, 12);
    ok &= getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          WorldEngine::location() == at(33, 26) && dialogMenu.peek();
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BOSS26_FORKS)) &&
          WorldEngine::location() == at(62, 30) &&
          pressA() && WorldEngine::location() == at(65, 30) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("t26"));

    // --- A4 Dewcap High Woods exit/captain 27, A5 Market entry --------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_DEW_WOODS)) &&
         WorldEngine::location() == at(110, 28);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(110, 28) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_dewcap_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_WOODS_BOSS)) &&
          WorldEngine::location() == at(69, 30);
    face(Direction::LEFT);
    ok &= enterTrainer(27, 29, 14);
    winTrainer(27, 14);
    ok &= getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_market_complete) &&
          WorldEngine::location() == at(69, 30) && dialogMenu.peek();
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BOSS_WOODS)) &&
          WorldEngine::location() == at(110, 28) &&
          pressA() && WorldEngine::location() == at(113, 28) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("t27"));

    // --- A5 Market: locked Moss gate, captain 28 once/repeat, unlocked entry
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_A5_MOSS)) &&
         WorldEngine::location() == at(150, 38);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(150, 38) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_market_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_MOSS_BOSS)) &&
          WorldEngine::location() == at(117, 30);
    face(Direction::RIGHT);
    ok &= enterTrainer(28, 24, 16);
    winTrainer(28, 16);
    ok &= getFlagById(gameState, flag_market_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_crystal_complete) &&
          WorldEngine::location() == at(117, 30) && dialogMenu.peek();
    pressA();
    face(Direction::RIGHT);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(117, 30) && dialogMenu.peek() &&
          getFlagById(gameState, flag_market_complete);
    pressA();
    ok &= !dialogMenu.peek();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BOSS_MOSS)) &&
          WorldEngine::location() == at(150, 38) &&
          pressA() && WorldEngine::location() == at(150, 41) &&
          !dialogMenu.peek() && getFlagById(gameState, flag_market_complete) &&
          !getFlagById(gameState, flag_crystal_complete);
    test.expectEq(ok, true, F("t28+entry"));

    // --- A6 local rest, plot 5 item 11 and station 5 placement/reveal ------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_C_ENTRY_REST)) &&
         WorldEngine::location() == at(153, 43);
    player.creatureHPs[0] = 1;
    face(Direction::UP);
    ok &= pressA() && WorldEngine::location() == at(153, 43) &&
          player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek();
    pressA();
    ok &= walk(Direction::LEFT, 1) &&
          WorldEngine::location() == at(152, 43);
    face(Direction::UP);
    ok &= pressA() && plants.plantStages.getStage(5) == 1 && dialogMenu.peek();
    pressA();
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    ok &= plants.plantStages.getStage(5) == 3 && pressA() &&
          plants.plantStages.getStage(5) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 1 &&
          dialogMenu.peek();
    pressA();
    ok &= walk(Direction::LEFT, 1) &&
          WorldEngine::location() == at(151, 43);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() && LureStation::active() &&
          LureStation::activeSite() == STATION5 &&
          LureStation::activeLure() == ITEM11 &&
          LureStation::activeSteps() == 0 &&
          LureStation::boxFrameForSite(STATION5) == 5 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == ITEM11 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM11) == 0;
    for (uint8_t i = 0; i < 6; ++i) {
        ok &= walk(Direction::RIGHT, 1) && walk(Direction::LEFT, 1);
        if (i == 2)
            ok &= LureStation::activeSteps() == 6 &&
                  LureStation::boxFrameForSite(STATION5) == 6 &&
                  LureStation::boxFrameForSite(0) == 4;
    }
    ok &= WorldEngine::location() == at(151, 43) &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(STATION5)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(STATION5) == 7 &&
          LureStation::boxFrameForSite(0) == 4;
    face(Direction::UP);
    ok &= pressA();
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal) &&
          s0 == 51 && s1 == 52 && s2 == 14 &&
          n0 != 0 && n1 != 0 && n2 != 0;
    menuEdge(B_BUTTON);
    ok &= !LureStation::openOverlay() && LureStation::active() &&
          LureStation::activeSteps() == 12;
    test.expectEq(ok, true, F("local"));

    // --- Crystal encounter ground: wild battle and production GATHER -------
    ok = walkRoute(ROUTE(R_C_BOX_WILD)) &&
         WorldEngine::location() == at(149, 46);
    rngSeed(HIT_SEED);
    walk(Direction::LEFT, 1);
    const battle::BattleState &wild = battleSession().state();
    ok &= gameState.state == GameState_t::BATTLE &&
          WorldEngine::location() == at(148, 46) &&
          battleSession().isActive() && !wild.trainer && wild.gatherable &&
          wild.active[1].id == 15 && wild.active[1].level == 12 &&
          wild.gather.drawItem == ITEM11 && wild.gather.drawChance == 50;
    rngSeed(HIT_SEED);
    ok &= battleSession().submitIntent({MenuIntentKind::Gather, 0}) &&
          battleSession().state().drawn == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 2;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    test.expectEq(ok, true, F("wild/gather"));

    // --- Cliff Walk tunnel and locked A6->A7 crossing at (137,80) -----------
    ok = walk(Direction::RIGHT, 1) &&
         WorldEngine::location() == at(149, 46);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_C_WILD_BOSS)) &&
          WorldEngine::location() == at(139, 50);
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_C_BOSS_TUNNEL)) &&
          WorldEngine::location() == at(146, 56);
    ok &= walkRoute(ROUTE(R_C_TUNNEL_CROSS)) &&
          WorldEngine::location() == at(137, 80);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(137, 80) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_crystal_complete);
    pressA();
    ok &= !dialogMenu.peek();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_C_CROSS_BOSS)) &&
          WorldEngine::location() == at(139, 50);
    test.expectEq(ok, true, F("tunnel/cross<>"));

    // --- captain 29 (140,50) row 29 victory once and cleared repeat --------
    face(Direction::RIGHT);
    ok = enterTrainer(29, 30, 18);
    winTrainer(29, 18);
    ok &= getFlagById(gameState, flag_crystal_complete) &&
          getFlagById(gameState, flag_market_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          WorldEngine::location() == at(139, 50) && dialogMenu.peek();
    pressA();
    face(Direction::RIGHT);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(139, 50) && dialogMenu.peek() &&
          getFlagById(gameState, flag_crystal_complete);
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("t29+rep"));

    // --- explicit SAVE on the far side and reload ---------------------------
    const uint8_t savedHP = static_cast<uint8_t>(player.party[0].hp - 7);
    player.creatureHPs[0] = savedHP;
    player.coins = 37;
    const uint8_t savedTicker = plants.ticker;
    const uint8_t savedStage = plants.plantStages.getStage(5);
    ok = menuSave();
    SaveFile snap = {};
    uint8_t wire[SAVE_SNAPSHOT_BYTES] = {};
    ok &= saveFileLoad(snap);
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    ok &= snap.playerLocation == at(139, 50) &&
          snap.flags[0] == 0xF7 && snap.flags[1] == 0x03 &&
          snap.coins == 37 && snap.stationIdentity == 0xAC &&
          snap.stationProgress == 12 && snap.plantTicker == savedTicker &&
          wire[0] == 139 && wire[1] == 50 &&
          wire[2] == 0xF7 && wire[3] == 0x03 &&
          wire[8] == 0xAC && wire[9] == 12 && wire[13] == savedHP &&
          wire[26] == savedTicker && wire[27 + ITEM11] == 2 &&
          wire[63] == 37;
    test.expectEq(ok, true, F("save"));
    ok = rebootLoad();
    ok &= WorldEngine::location() == at(139, 50) &&
          getFlagById(gameState, flag_coast) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_market_complete) &&
          getFlagById(gameState, flag_crystal_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.party[0].level == 3 && player.creatureHPs[0] == savedHP &&
          player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 2 &&
          item::heldLure() == ITEM11 &&
          LureStation::active() && LureStation::activeSite() == STATION5 &&
          LureStation::activeLure() == ITEM11 &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(STATION5)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(STATION5) == 7 &&
          LureStation::boxFrameForSite(0) == 4 &&
          plants.plantStages.getStage(5) == savedStage &&
          plants.ticker == savedTicker;
    test.expectEq(ok, true, F("load"));

    // --- unlocked crossing (137,80)->(134,80), ungated return (135,80) ------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_C_BOSS_TUNNEL)) &&
         WorldEngine::location() == at(146, 56) &&
         walkRoute(ROUTE(R_C_TUNNEL_CROSS)) &&
         WorldEngine::location() == at(137, 80) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         WorldEngine::location() == at(134, 80) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_crystal_complete);
    ok &= walk(Direction::RIGHT, 1) &&
          WorldEngine::location() == at(135, 80) &&
          pressA() && gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(138, 80) && !dialogMenu.peek();
    test.expectEq(ok, true, F("cross>>"));

    // --- ungated return to A5 and prior flags intact ------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_C_GATE_OUT)) &&
         WorldEngine::location() == at(150, 40) &&
         pressA() && WorldEngine::location() == at(150, 37) &&
         !dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_market_complete) &&
         getFlagById(gameState, flag_crystal_complete);
    test.expectEq(ok, true, F("return A5"));

    // --- defeat recovery to Starter Town (78,76) ----------------------------
    ok = walk(Direction::LEFT, 6) && walk(Direction::UP, 1) &&
         WorldEngine::location() == at(144, 36);
    rngSeed(HIT_SEED);
    walk(Direction::LEFT, 1);
    const battle::BattleState &recover = battleSession().state();
    const uint8_t foeId = recover.active[1].id;
    const uint8_t foeLevel = recover.active[1].level;
    ok &= gameState.state == GameState_t::BATTLE &&
          WorldEngine::location() == at(143, 36) &&
          battleSession().isActive() && !recover.trainer && recover.gatherable &&
          foeId == 24 && foeLevel == 10;
    player.creatureHPs[0] = 1;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, foeId, foeLevel});
    worldFrame(0, 0);
    ok &= gameState.state == GameState_t::WORLD &&
          WorldEngine::location() == at(78, 76) && dialogMenu.peek() &&
          player.creatureHPs[0] == player.party[0].hp &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_market_complete) &&
          getFlagById(gameState, flag_crystal_complete) &&
          player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 2 &&
          LureStation::activeSite() == STATION5 &&
          LureStation::activeSteps() == 12 &&
          LureStation::boxFrameForSite(STATION5) == 7;
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("defeat"));

    // --- A1 intact after recovery -------------------------------------------
    ok = walk(Direction::RIGHT, 3) &&
         WorldEngine::location() == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 0 &&
          WorldEngine::location() == at(81, 76) &&
          getFlagById(gameState, flag_started);
    pressA();
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("A1 intact"));

    // --- Crystal ferry unlocks only after victory ---------------------------
    ok = walk(Direction::RIGHT, 2) && walk(Direction::DOWN, 4) &&
         WorldEngine::location() == at(83, 80) &&
         pressA() && WorldEngine::location() == at(163, 98) &&
         !dialogMenu.peek() &&
         walk(Direction::UP, 2) && walk(Direction::RIGHT, 1) &&
         WorldEngine::location() == at(164, 96) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         WorldEngine::location() == at(143, 49) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_crystal_complete);
    test.expectEq(ok, true, F("ferry>>"));

    test.report(F("test_crystal_journey"));
}

#undef ROUTE

} // namespace crystal_journey_detail
