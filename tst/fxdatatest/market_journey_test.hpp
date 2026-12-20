#pragma once
// W5-R permanent production-profile (no TEST/FX_READ_COUNTER) journey proof
// for A5 Market City on the Open Bay packed cart: clean boot and ordinary
// A1/A2/A3/A4 gate progress, locked High Woods exit and unlocked Market entry,
// ungated return/entry, mandatory wild-patch battle + production GATHER, local
// rest, plot 4 item 7, station 4 placement/reveal/choice/confirm recruit,
// shop and arena interiors with return mats, Courier Gale trainer 34, locked
// Moss Hollow gate, captain 28 victory once + cleared repeat, explicit SAVE
// and reload on the far side, unlocked Moss gate/ungated return, defeat
// recovery to Starter Town (78,76) and intact earlier flags.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "journey_check.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/engine/draw.h"
#include "src/engine/menu/MenuIntent.hpp"
#include "src/engine/menu/MenuV2.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/arena/ArenaShipping.hpp"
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
extern uint16_t flag_market_complete;

extern uint16_t flag_signal_bell;
extern uint16_t flag_heartseed;

namespace market_journey_detail {

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}
constexpr uint8_t ITEM5 = 5;
constexpr uint8_t ITEM7 = 7;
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
const uint8_t R_BAY_NEAR[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 5)};
const uint8_t R_BAY_OUT[] PROGMEM = {
    mv(Direction::UP, 3), mv(Direction::LEFT, 1), mv(Direction::UP, 2),
    mv(Direction::LEFT, 1), mv(Direction::UP, 8), mv(Direction::LEFT, 1),
    mv(Direction::UP, 2), mv(Direction::LEFT, 7), mv(Direction::UP, 3),
    mv(Direction::LEFT, 4), mv(Direction::UP, 9), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 9), mv(Direction::RIGHT, 1), mv(Direction::UP, 6)};
const uint8_t R_HUSK_BOSS[] PROGMEM = {
    mv(Direction::RIGHT, 7), mv(Direction::UP, 4), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 3), mv(Direction::LEFT, 2), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1)};
const uint8_t R_RIVER[] PROGMEM = {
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
const uint8_t R_AFTER_WILD[] PROGMEM = {
    mv(Direction::RIGHT, 5), mv(Direction::UP, 1), mv(Direction::RIGHT, 4),
    mv(Direction::DOWN, 2), mv(Direction::RIGHT, 3)};
const uint8_t R_TO_SHOP[] PROGMEM = {
    mv(Direction::LEFT, 3), mv(Direction::UP, 2), mv(Direction::LEFT, 2)};
const uint8_t R_TO_COURIER[] PROGMEM = {
    mv(Direction::DOWN, 5), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 2)};
const uint8_t R_TO_MOSS[] PROGMEM = {
    mv(Direction::UP, 3), mv(Direction::RIGHT, 6), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 2), mv(Direction::UP, 3), mv(Direction::RIGHT, 11),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 4), mv(Direction::DOWN, 2), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 2), mv(Direction::LEFT, 1), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 1), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 3)};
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

uint8_t recordsOfSpecies(uint8_t id) {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id == id) ++count;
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
    return true;
}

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

#include "journey_routes.hpp"

inline void test_market_journey(FxTest &test) {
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
          !getFlagById(gameState, flag_market_complete) &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // boot
    pressA();

    ok = walk(Direction::RIGHT, 3) && gameState.playerLocation == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1 &&
          getFlagById(gameState, flag_gift);
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // gift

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
    JOURNEY_CHECK(ok); // starter

    // --- A1 captain 24 -> flag_beta_complete, board -> Bay ------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TRAIL)) && gameState.playerLocation == at(44, 74);
    face(Direction::UP);
    ok &= enterTrainer(24, 31, 8);
    winTrainer(24, 8);
    ok &= getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          !getFlagById(gameState, flag_market_complete) &&
          gameState.playerLocation == at(44, 74) && dialogMenu.peek();
    pressA();
    JOURNEY_CHECK(ok); // t24 win

    ok = walk(Direction::LEFT, 3) && gameState.playerLocation == at(41, 74) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // board

    // --- A2 captain 25 -> flag_shellstone_complete, arrow -> A3 -------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BAY_NEAR)) && gameState.playerLocation == at(36, 79);
    JOURNEY_CHECK(completeObjective(Direction::DOWN, flag_signal_bell, BELL_WALK)); // Signal bell
    face(Direction::DOWN);
    ok &= enterTrainer(25, 8, 10);
    winTrainer(25, 10);
    ok &= getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          !getFlagById(gameState, flag_market_complete) &&
          gameState.playerLocation == at(36, 79) && dialogMenu.peek();
    pressA();
    JOURNEY_CHECK(ok); // t25 win
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BAY_OUT)) &&
         gameState.playerLocation == at(28, 37) && pressA() &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(28, 34) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_shellstone_complete);
    JOURNEY_CHECK(ok); // Bay>>

    // --- A3 captain 26 -> flag_huskfield_complete, arrow -> A4 --------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_HUSK_BOSS)) &&
         gameState.playerLocation == at(33, 26);
    face(Direction::LEFT);
    ok &= enterTrainer(26, 4, 12);
    winTrainer(26, 12);
    ok &= getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          !getFlagById(gameState, flag_market_complete) &&
          gameState.playerLocation == at(33, 26) && dialogMenu.peek();
    pressA();
    JOURNEY_CHECK(ok); // t26 win
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_RIVER)) && gameState.playerLocation == at(62, 30) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(65, 30) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_huskfield_complete);
    JOURNEY_CHECK(ok); // forks>>

    // --- High Woods exit locked before captain 27, then captain 27 ----------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_DEW_WOODS)) &&
         gameState.playerLocation == at(110, 28);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(110, 28) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          !getFlagById(gameState, flag_market_complete);
    pressA();
    JOURNEY_CHECK(ok); // woods<>

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_WOODS_BOSS)) &&
         gameState.playerLocation == at(69, 30);
    JOURNEY_CHECK(completeObjective(Direction::LEFT, flag_heartseed, HEARTSEED_WALK)); // Heartseed
    face(Direction::LEFT);
    ok &= enterTrainer(27, 29, 14);
    winTrainer(27, 14);
    ok &= getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_market_complete) &&
          gameState.playerLocation == at(69, 30) && dialogMenu.peek();
    pressA();
    face(Direction::LEFT);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(69, 30) && dialogMenu.peek() &&
          getFlagById(gameState, flag_dewcap_complete);
    pressA();
    ok &= !dialogMenu.peek() && gameState.state == GameState_t::WORLD;
    JOURNEY_CHECK(ok); // t27 win+rep

    // --- unlocked Market entry and ungated return to A4 ---------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BOSS_WOODS)) &&
         gameState.playerLocation == at(110, 28) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(113, 28) && !dialogMenu.peek();
    ok &= walk(Direction::LEFT, 1) &&
          gameState.playerLocation == at(112, 28) &&
          pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(109, 28) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          !getFlagById(gameState, flag_market_complete);
    ok &= walk(Direction::RIGHT, 1) &&
          gameState.playerLocation == at(110, 28) && pressA() &&
          gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(113, 28) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // market gate

    // --- mandatory wild-patch crossing + production GATHER ------------------
    ok = walk(Direction::RIGHT, 2) && gameState.playerLocation == at(115, 28);
    rngSeed(HIT_SEED);
    walk(Direction::RIGHT, 1);
    const battle::BattleState &wild = battleSession().state();
    ok &= gameState.state == GameState_t::BATTLE &&
          gameState.playerLocation == at(116, 28) &&
          battleSession().isActive() && !wild.trainer && wild.gatherable &&
          wild.active[1].id == 24 && wild.active[1].level == 10 &&
          wild.gather.drawItem == ITEM5 && wild.gather.drawChance == 50;
    JOURNEY_CHECK(ok); // wild
    const uint8_t hadItem5 =
        item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM5);
    rngSeed(HIT_SEED);
    const bool gatherOk =
        battleSession().submitIntent({MenuIntentKind::Gather, 0}) &&
        battleSession().state().drawn == 1 &&
        item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM5) ==
            static_cast<uint8_t>(hadItem5 + 1);
    JOURNEY_CHECK(gatherOk); // gather
    exitBattle();
    gameState.state = GameState_t::WORLD;

    // --- local rest and plot 4 -> item 7 ------------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_AFTER_WILD)) &&
         gameState.playerLocation == at(128, 29);
    player.creatureHPs[0] = 1;
    face(Direction::DOWN);
    ok &= pressA() && gameState.playerLocation == at(128, 29) &&
          player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek();
    pressA();
    JOURNEY_CHECK(ok); // rest

    ok = walk(Direction::LEFT, 1) && gameState.playerLocation == at(127, 29);
    face(Direction::UP);
    ok &= pressA() && plants.plantStages.getStage(4) == 1 && dialogMenu.peek();
    pressA();
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    ok &= plants.plantStages.getStage(4) == 3 &&
          pressA() && plants.plantStages.getStage(4) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM7) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM7) == 1 &&
          dialogMenu.peek();
    JOURNEY_CHECK(ok); // plot4
    pressA();

    // --- station 4 placement, ready offers/choice and recruit ----------------
    ok = walk(Direction::RIGHT, 1) && gameState.playerLocation == at(128, 29);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
    menuEdge(DOWN_BUTTON); // rows [item5,item7]: select plot item 7
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() && LureStation::active() &&
          LureStation::activeSite() == 4 &&
          LureStation::activeLure() == ITEM7 &&
          LureStation::activeSteps() == 0 &&
          LureStation::boxFrameForSite(4) == 5 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == ITEM7 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM5) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM7) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM7) == 0;
    for (uint8_t i = 0; i < 2; ++i)
        ok &= walk(Direction::RIGHT, 3) && walk(Direction::LEFT, 3);
    face(Direction::UP);
    ok &= gameState.playerLocation == at(128, 29) &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(4)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(4) == 7 &&
          LureStation::boxFrameForSite(0) == 4;
    JOURNEY_CHECK(ok); // site4 ready
    ok = pressA();
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal) &&
          s0 == 53 && s1 == 54 && s2 == 13 &&
          n0 != 0 && n1 != 0 && n2 != 0;
    menuEdge(A_BUTTON); // Reveal -> Choice
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Choice) &&
          LureZone::boxOfferCursor() == 0;
    menuEdge(DOWN_BUTTON);
    ok &= LureZone::boxOfferCursor() == 1;
    menuEdge(A_BUTTON); // Choice -> Confirm
    ok &= static_cast<uint8_t>(LureStation::page()) ==
          static_cast<uint8_t>(LureStation::Page::Confirm);
    menuEdge(A_BUTTON); // commit cursor 1 -> species 54
    ok &= !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM7) == 0 &&
          occupiedRecords() == 2 && recordsOfSpecies(54) == 1;
    menuEdge(A_BUTTON); // dismiss joining cue; dispatch chosen say
    ok &= !LureStation::active() && !LureStation::openOverlay() &&
          occupiedRecords() == 2 && dialogMenu.peek();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // site4 choice

    // --- shop interior open/exit and return mat ------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TO_SHOP)) &&
         gameState.playerLocation == at(123, 27);
    face(Direction::UP);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(131, 98) && !dialogMenu.peek();
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(131, 98) &&
          shopMenuWorldOpen();
    JOURNEY_CHECK(ok); // shop open
    menuEdge(B_BUTTON);
    ok = !shopMenuWorldOpen() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(131, 98);
    ok &= walk(Direction::DOWN, 1) &&
          gameState.playerLocation == at(131, 99) && pressA() &&
          gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(123, 27) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // shop ret

    // --- arena interior pre-battle cancel and return mat ---------------------
    ok = walk(Direction::RIGHT, 7) &&
         gameState.playerLocation == at(130, 27);
    face(Direction::UP);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(147, 98) && !dialogMenu.peek();
    pressA();
    ok &= gameState.state == GameState_t::ARENA &&
          !arena::shipping::worldOverlayOpen() &&
          !arena::shipping::battleActive() &&
          gameState.playerLocation == at(147, 98);
    arena::shipping::update(MENU_EDGE_B);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(147, 98) &&
          !arena::shipping::battleActive();
    ok &= walk(Direction::DOWN, 1) &&
          gameState.playerLocation == at(147, 99) && pressA() &&
          gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(130, 27) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // arena

    // --- Courier Gale trainer 34 ---------------------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TO_COURIER)) &&
         gameState.playerLocation == at(131, 34);
    face(Direction::RIGHT);
    ok &= enterTrainer(34, 13, 11);
    exitBattle();
    gameState.state = GameState_t::WORLD;
    ok &= gameState.playerLocation == at(131, 34) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // Gale face

    // --- Moss Hollow gate (150,38) locked before captain 28 ------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TO_MOSS)) &&
         gameState.playerLocation == at(150, 38) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(150, 38) && dialogMenu.peek() &&
         !getFlagById(gameState, flag_market_complete);
    pressA();
    JOURNEY_CHECK(ok); // moss<>

    // --- captain 28 victory once, cleared repeat face ------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_MOSS_BOSS)) &&
         gameState.playerLocation == at(117, 30);
    face(Direction::RIGHT);
    ok &= enterTrainer(28, 24, 16);
    winTrainer(28, 16);
    ok &= getFlagById(gameState, flag_market_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          gameState.playerLocation == at(117, 30) && dialogMenu.peek();
    pressA();
    face(Direction::RIGHT);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(117, 30) && dialogMenu.peek() &&
          getFlagById(gameState, flag_market_complete) &&
          occupiedRecords() == 2;
    pressA();
    ok &= !dialogMenu.peek() && gameState.state == GameState_t::WORLD;
    JOURNEY_CHECK(ok); // t28 win+rep

    // --- explicit SAVE on the far side and reload ----------------------------
    const uint8_t savedHP = static_cast<uint8_t>(player.party[0].hp - 7);
    player.creatureHPs[0] = savedHP;
    player.coins = 37;
    const uint8_t savedTicker = plants.ticker;
    const uint8_t savedStage = plants.plantStages.getStage(4);
    const bool saved = menuSave();
    SaveFile snap = {};
    uint8_t wire[SAVE_SNAPSHOT_BYTES] = {};
    ok = saved && saveFileLoad(snap);
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    ok &= snap.playerLocation == at(117, 30) &&
          snap.flags[0] == 0xF7 && snap.flags[1] == 0x01 &&
          snap.coins == 37 && wire[0] == 117 && wire[1] == 30 &&
          wire[2] == 0xF7 && wire[3] == 0x01 && wire[4] == 0x30 && wire[8] == 0 &&
          wire[9] == 0 && wire[13] == savedHP &&
          wire[26] == savedTicker && wire[63] == 37;
    JOURNEY_CHECK(ok); // save v4
    ok = rebootLoad();
    StoreRecord reloaded = {};
    ok &= WorldEngine::location() == at(117, 30) &&
          getFlagById(gameState, flag_coast) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_market_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.party[0].level == 3 && player.creatureHPs[0] == savedHP &&
          player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM5) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM7) == 0 &&
          !LureStation::active() && item::heldLure() == LureStation::LURE_NONE &&
          occupiedRecords() == 2 && recordsOfSpecies(54) == 1 &&
          plants.plantStages.getStage(4) == savedStage &&
          plants.ticker == savedTicker &&
          storeRead(storePartySlot(0), reloaded) && reloaded.id == 0;
    JOURNEY_CHECK(ok); // reload

    // --- unlocked Moss gate arrival and ungated return -----------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BOSS_MOSS)) &&
         gameState.playerLocation == at(150, 38) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(150, 41) && !dialogMenu.peek();
    ok &= walk(Direction::UP, 1) &&
          gameState.playerLocation == at(150, 40) && pressA() &&
          gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(150, 37) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_market_complete);
    JOURNEY_CHECK(ok); // moss

    // --- defeat recovery to Starter Town (78,76) -----------------------------
    ok = walk(Direction::LEFT, 6) && walk(Direction::UP, 1) &&
         gameState.playerLocation == at(144, 36);
    rngSeed(HIT_SEED);
    walk(Direction::LEFT, 1);
    const battle::BattleState &recover = battleSession().state();
    const uint8_t foeId = recover.active[1].id;
    const uint8_t foeLevel = recover.active[1].level;
    ok &= gameState.state == GameState_t::BATTLE &&
          gameState.playerLocation == at(143, 36) &&
          battleSession().isActive() && !recover.trainer && recover.gatherable &&
          foeId == 24 && foeLevel == 10;
    player.creatureHPs[0] = 1;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, foeId, foeLevel});
    worldFrame(0, 0);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
          player.creatureHPs[0] == player.party[0].hp &&
          getFlagById(gameState, flag_coast) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_market_complete) &&
          player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM5) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM7) == 0 &&
          !LureStation::active() && item::heldLure() == LureStation::LURE_NONE &&
          occupiedRecords() == 2 && recordsOfSpecies(54) == 1;
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // defeat

    // --- Starter Town intact after recovery ----------------------------------
    ok = walk(Direction::RIGHT, 3) &&
         gameState.playerLocation == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          gameState.playerLocation == at(81, 76) &&
          getFlagById(gameState, flag_started);
    pressA();
    pressA();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // A1 intact

    test.report(F("test_market_journey"));
}

#undef ROUTE

} // namespace market_journey_detail
