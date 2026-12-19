#pragma once
// W4-R permanent production-profile (no TEST/FX_READ_COUNTER) journey proof
// for A4 Dewcap Grove on the Open Bay packed cart: clean boot and ordinary
// A1/A2/A3 gate progress, locked Grove ferry and High Woods exit, River Forks
// entry gated by flag_huskfield_complete, local rest house/plot 3/station 3,
// mandatory reed-patch wild battle with production GATHER, Ranger Fern,
// captain 27 victory once and cleared repeat, explicit SAVE/reload on the far
// side, defeat recovery to Starter Town, unlocked Grove ferry arrival and
// ungated return with earlier flags and held lure intact.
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
#include "src/vm/ScriptVM.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_coast;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;

namespace dewcap_journey_detail {

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}
constexpr uint8_t ITEM2 = 2;
constexpr uint16_t MISS_SEED = 1;
constexpr uint16_t HIT_SEED = 2;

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
const uint8_t R_ORCHARD[] PROGMEM = {
    mv(Direction::LEFT, 4), mv(Direction::UP, 8), mv(Direction::LEFT, 1),
    mv(Direction::UP, 2), mv(Direction::LEFT, 7), mv(Direction::UP, 3),
    mv(Direction::LEFT, 4), mv(Direction::UP, 9), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 9), mv(Direction::RIGHT, 1), mv(Direction::UP, 6)};
const uint8_t R_BAY_BOSS_IN[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 12), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 2), mv(Direction::LEFT, 4), mv(Direction::DOWN, 8),
    mv(Direction::RIGHT, 8), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 3), mv(Direction::DOWN, 10),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 5)};
const uint8_t R_BAY_BOSS_OUT[] PROGMEM = {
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
const uint8_t R_ENTRY_REST[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 5), mv(Direction::UP, 3),
    mv(Direction::RIGHT, 1), mv(Direction::UP, 3)};
const uint8_t R_REED_TO_STATION[] PROGMEM = {
    mv(Direction::RIGHT, 2), mv(Direction::UP, 5)};
const uint8_t R_STATION_RANGER[] PROGMEM = {
    mv(Direction::DOWN, 5), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 4), mv(Direction::UP, 1), mv(Direction::RIGHT, 2),
    mv(Direction::UP, 4)};
const uint8_t R_RANGER_WOODS[] PROGMEM = {
    mv(Direction::RIGHT, 3), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 10),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 2)};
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
const uint8_t R_MARKET_WILD[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 2), mv(Direction::LEFT, 5),
    mv(Direction::UP, 3), mv(Direction::LEFT, 6), mv(Direction::DOWN, 2)};
const uint8_t R_GROVE_RETURN[] PROGMEM = {
    mv(Direction::DOWN, 5), mv(Direction::LEFT, 4), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 1), mv(Direction::LEFT, 3),
    mv(Direction::UP, 3), mv(Direction::LEFT, 1)};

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

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

uint8_t occupiedRecords() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id != 255) ++count;
    }
    return count;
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
    item::setBattleInventory(&player.inventory);
    return true;
}

bool enterTrainer(FxTest &test, uint8_t id, uint8_t species, uint8_t level,
                  const __FlashStringHelper *label) {
    pressA();
    const bool ok = gameState.state == GameState_t::BATTLE &&
                    battleSession().isActive() &&
                    battleSession().state().trainer &&
                    battleSession().state().trainerId == id &&
                    battleSession().state().active[1].id == species &&
                    battleSession().state().active[1].level == level;
    test.expectEq(ok, true, label);
    return ok;
}

void winTrainer(uint8_t id, uint8_t level) {
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, id, level});
    worldFrame(0, 0);
}

inline void test_dewcap_journey(FxTest &test) {
    bool ok = true;

    // --- clean boot, guide gift and starter --------------------------------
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
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(78, 76) &&
          getFlagById(gameState, flag_coast) &&
          !getFlagById(gameState, flag_gift) &&
          !getFlagById(gameState, flag_started) &&
          !getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && dialogMenu.peek();
    test.expectEq(ok, true, F("boot"));
    pressA();

    ok = walk(Direction::RIGHT, 3) && gameState.playerLocation == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1 &&
          getFlagById(gameState, flag_gift);
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("gift"));

    ok = walk(Direction::LEFT, 3) && walk(Direction::UP, 2) &&
         gameState.playerLocation == at(78, 74);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !player.party[0].occupied();
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          getFlagById(gameState, flag_started) && player.party[0].occupied() &&
          static_cast<uint8_t>(player.party[0].id) == 0 &&
          player.party[0].level == 3 && dialogMenu.peek() &&
          occupiedRecords() == 1;
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("starter"));

    // --- A1 Trail captain 24 takes flag_beta_complete ----------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TRAIL)) && gameState.playerLocation == at(44, 74);
    face(Direction::UP);
    ok &= enterTrainer(test, 24, 31, 8, F("t24"));
    winTrainer(24, 8);
    ok &= getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          gameState.playerLocation == at(44, 74) && dialogMenu.peek();
    pressA();
    test.expectEq(ok, true, F("t24 win"));

    // --- locked Grove ferry destination at the Starter Town deck -----------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TOWN_DOOR)) && gameState.playerLocation == at(83, 80);
    ok &= pressA() && gameState.playerLocation == at(163, 98) && !dialogMenu.peek();
    ok &= walk(Direction::LEFT, 1) && walk(Direction::UP, 2) &&
          gameState.playerLocation == at(162, 96);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(162, 96) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_dewcap_complete);
    test.expectEq(ok, true, F("ferry<>"));
    pressA();
    ok = walk(Direction::RIGHT, 1) && walk(Direction::DOWN, 3) &&
         gameState.playerLocation == at(163, 99) &&
         pressA() && gameState.playerLocation == at(82, 79) &&
         !dialogMenu.peek();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_TOWN_BOARD)) &&
          gameState.playerLocation == at(41, 74) &&
          pressA() && gameState.playerLocation == at(38, 74) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("board"));

    // --- A2 Bay captain 25 takes flag_shellstone_complete ------------------
    ok = walkRoute(ROUTE(R_ORCHARD)) && gameState.playerLocation == at(28, 37);
    ok &= pressA() && gameState.playerLocation == at(28, 37) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_shellstone_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BAY_BOSS_IN)) &&
          walk(Direction::DOWN, 1) && gameState.playerLocation == at(36, 79);
    face(Direction::DOWN);
    ok &= enterTrainer(test, 25, 8, 10, F("t25"));
    winTrainer(25, 10);
    ok &= getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          gameState.playerLocation == at(36, 79) && dialogMenu.peek();
    pressA();
    ok &= walkRoute(ROUTE(R_BAY_BOSS_OUT)) &&
          gameState.playerLocation == at(28, 37) &&
          pressA() && gameState.playerLocation == at(28, 34) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("A2->A3"));

    // --- locked River Forks crossing (62,30), A3 captain 26, then entry ----
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_HUSK_FORKS)) &&
         gameState.playerLocation == at(62, 30);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(62, 30) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_huskfield_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_FORKS_BOSS26)) &&
          gameState.playerLocation == at(33, 26);
    face(Direction::LEFT);
    ok &= enterTrainer(test, 26, 4, 12, F("t26"));
    winTrainer(26, 12);
    ok &= getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          gameState.playerLocation == at(33, 26) && dialogMenu.peek();
    pressA();
    test.expectEq(ok, true, F("t26 win"));
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BOSS26_FORKS)) &&
         gameState.playerLocation == at(62, 30) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(65, 30) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_huskfield_complete);
    test.expectEq(ok, true, F("forks>>"));

    // --- Dewcap rest house and plot 3 -> item 2 -----------------------------
    ok = walkRoute(ROUTE(R_ENTRY_REST)) &&
         gameState.playerLocation == at(71, 27);
    player.creatureHPs[0] = 1;
    face(Direction::RIGHT);
    ok &= pressA() && gameState.playerLocation == at(71, 27) &&
          player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek();
    pressA();
    ok &= walk(Direction::DOWN, 1) && gameState.playerLocation == at(71, 28);
    face(Direction::RIGHT);
    ok &= pressA() && plants.plantStages.getStage(3) == 1 && dialogMenu.peek();
    pressA();
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    face(Direction::RIGHT);
    ok &= plants.plantStages.getStage(3) == 3 &&
          pressA() && plants.plantStages.getStage(3) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM2) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM2) == 1 &&
          dialogMenu.peek();
    test.expectEq(ok, true, F("rest+plot"));
    pressA();

    // --- mandatory reeds: wild battle + production GATHER (retained) -------
    ok = walk(Direction::DOWN, 2) && gameState.playerLocation == at(71, 30);
    rngSeed(HIT_SEED);
    walk(Direction::DOWN, 1);
    const battle::BattleState &wild = battleSession().state();
    const uint8_t foeSpecies = wild.active[1].id;
    ok &= gameState.state == GameState_t::BATTLE &&
          gameState.playerLocation == at(71, 31) &&
          battleSession().isActive() && !wild.trainer &&
          wild.gatherable &&
          wild.active[1].level >= 8 && wild.active[1].level <= 10 &&
          (foeSpecies == 0 || foeSpecies == 6 || foeSpecies == 9 ||
           foeSpecies == 12 || foeSpecies == 13 || foeSpecies == 19 ||
           foeSpecies == 20 || foeSpecies == 29 || foeSpecies == 35 ||
           foeSpecies == 36 || foeSpecies == 37 || foeSpecies == 38 ||
           foeSpecies == 60 || foeSpecies == 61) &&
          wild.gather.drawItem != 255 &&
          (wild.gather.drawChance == 50 || wild.gather.drawChance == 75);
    test.expectEq(ok, true, F("reeds"));
    const uint8_t drew = wild.gather.drawItem;
    const uint8_t hadDrew =
        item::inventoryCount(player.inventory, item::ItemKind::Lure, drew);
    rngSeed(HIT_SEED);
    const bool gatherOk = battleSession().submitIntent({MenuIntentKind::Gather, 0}) &&
          battleSession().state().drawn == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, drew) ==
              static_cast<uint8_t>(hadDrew + 1);
    test.expectEq(gatherOk, true, F("gather"));
    exitBattle();
    gameState.state = GameState_t::WORLD;

    // --- station 3 placement/readiness/offers and retained lure -----------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_REED_TO_STATION)) &&
         gameState.playerLocation == at(73, 26);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() && LureStation::active() &&
          LureStation::activeSite() == 3 &&
          LureStation::activeLure() == ITEM2 &&
          LureStation::activeSteps() == 0 &&
          LureStation::boxFrameForSite(3) == 5 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == ITEM2 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                drew) == static_cast<uint8_t>(hadDrew + 1);
    test.expectEq(ok, true, F("site3 place"));
    for (uint8_t i = 0; i < 2; ++i) {
        ok &= walk(Direction::DOWN, 3) && walk(Direction::UP, 3);
    }
    face(Direction::UP);
    ok &= gameState.playerLocation == at(73, 26) &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(3)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(3) == 7 &&
          LureStation::boxFrameForSite(0) == 4;
    ok &= pressA();
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal) &&
          s0 == 9 && s1 == 37 && s2 == 38 &&
          n0 != 0 && n1 != 0 && n2 != 0 && LureStation::active();
    menuEdge(B_BUTTON);
    ok &= !LureStation::openOverlay() && LureStation::active() &&
          LureStation::activeSteps() == 12;
    test.expectEq(ok, true, F("site3 ready"));

    // --- Ranger Fern at (80,27) starts trainer 32 --------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_STATION_RANGER)) &&
         gameState.playerLocation == at(80, 28);
    face(Direction::UP);
    ok &= enterTrainer(test, 32, 6, 9, F("Ranger Fern"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
    ok &= gameState.playerLocation == at(80, 28) && !dialogMenu.peek();
    test.expectEq(ok, true, F("fern return"));

    // --- High Woods exit (110,28) locked before captain 27 -----------------
    ok = walkRoute(ROUTE(R_RANGER_WOODS)) &&
         gameState.playerLocation == at(110, 28);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(110, 28) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_dewcap_complete);
    test.expectEq(ok, true, F("woods<>"));
    pressA();
    ok = walkRoute(ROUTE(R_WOODS_BOSS)) &&
         gameState.playerLocation == at(69, 30);
    face(Direction::LEFT);
    ok &= enterTrainer(test, 27, 29, 14, F("t27"));
    winTrainer(27, 14);
    ok &= getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          gameState.playerLocation == at(69, 30) && dialogMenu.peek();
    pressA();
    face(Direction::LEFT);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(69, 30) && dialogMenu.peek() &&
          getFlagById(gameState, flag_dewcap_complete);
    pressA();
    ok &= !dialogMenu.peek() && gameState.state == GameState_t::WORLD;
    test.expectEq(ok, true, F("t27 win+rep"));

    // --- explicit SAVE on the far side, then reload ------------------------
    const uint8_t savedHP = static_cast<uint8_t>(player.party[0].hp - 7);
    player.creatureHPs[0] = savedHP;
    player.coins = 37;
    const uint8_t savedTicker = plants.ticker;
    const uint8_t savedStage = plants.plantStages.getStage(3);
    ok = menuSave();
    test.expectEq(ok, true, F("save"));
    SaveFile snap = {};
    uint8_t wire[SAVE_SNAPSHOT_BYTES] = {};
    ok = saveFileLoad(snap);
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    ok &= wire[0] == 69 && wire[1] == 30 &&
          (wire[2] & 0xF7) == 0xF7 && wire[8] == 0x63 &&
          wire[9] == 12 && wire[10] != 255 && wire[13] == savedHP &&
          wire[26] == savedTicker && wire[63] == 37;
    test.expectEq(ok, true, F("save v3"));
    ok = rebootLoad();
    StoreRecord reloaded = {};
    ok &= WorldEngine::location() == at(69, 30) &&
          getFlagById(gameState, flag_coast) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.party[0].level == 3 && player.creatureHPs[0] == savedHP &&
          player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, drew) ==
              static_cast<uint8_t>(hadDrew + 1) &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM2) >= 1 &&
          item::heldLure() == ITEM2 &&
          LureStation::activeSite() == 3 && LureStation::activeLure() == ITEM2 &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(3)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(3) == 7 &&
          LureStation::boxFrameForSite(0) == 4 &&
          plants.plantStages.getStage(3) == savedStage &&
          plants.ticker == savedTicker &&
          storeRead(storePartySlot(0), reloaded) && reloaded.id == 0;
    test.expectEq(ok, true, F("reload"));

    // --- unlocked High Woods exit and Market return ------------------------
    ok = walkRoute(ROUTE(R_BOSS_WOODS)) &&
         gameState.playerLocation == at(110, 28) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(113, 28) && !dialogMenu.peek();
    ok &= walk(Direction::LEFT, 1) && gameState.playerLocation == at(112, 28) &&
          pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(109, 28) && !dialogMenu.peek();
    test.expectEq(ok, true, F("woods>>"));

    // --- defeat recovery to Starter Town with rewards retained -------------
    ok = walkRoute(ROUTE(R_MARKET_WILD)) &&
         gameState.playerLocation == at(97, 29);
    rngSeed(HIT_SEED);
    walk(Direction::DOWN, 1);
    const uint8_t foeId = battleSession().state().active[1].id;
    const uint8_t foeLevel = battleSession().state().active[1].level;
    ok &= gameState.state == GameState_t::BATTLE &&
          gameState.playerLocation == at(97, 30) &&
          !battleSession().state().trainer &&
          battleSession().state().gatherable;
    player.creatureHPs[0] = 1;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, foeId, foeLevel});
    worldFrame(0, 0);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
          player.creatureHPs[0] == player.party[0].hp &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, drew) ==
              static_cast<uint8_t>(hadDrew + 1) &&
          LureStation::activeSite() == 3 &&
          LureStation::activeSteps() == 12 &&
          LureStation::boxFrameForSite(3) == 7;
    test.expectEq(ok, true, F("defeat"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("recover closed"));

    // --- Grove ferry unlocks after victory, arrival exits, ungated return --
    ok = walk(Direction::RIGHT, 5) && walk(Direction::DOWN, 4) &&
         gameState.playerLocation == at(83, 80) &&
         pressA() && gameState.playerLocation == at(163, 98) &&
         !dialogMenu.peek();
    ok &= walk(Direction::LEFT, 1) && walk(Direction::UP, 2) &&
          gameState.playerLocation == at(162, 96) &&
          pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(73, 26) && !dialogMenu.peek();
    test.expectEq(ok, true, F("ferry>>"));
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_GROVE_RETURN)) &&
         gameState.playerLocation == at(64, 30) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(61, 30) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_gift) &&
         getFlagById(gameState, flag_started) &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, drew) ==
             static_cast<uint8_t>(hadDrew + 1);
    test.expectEq(ok, true, F("return intact"));

    test.report(F("test_dewcap_journey"));
}

#undef ROUTE

} // namespace dewcap_journey_detail
