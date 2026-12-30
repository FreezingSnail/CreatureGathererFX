#pragma once
#include "src/engine/menu/CollectionMenu.hpp"
// W4-R permanent production-profile (no TEST/FX_READ_COUNTER) journey proof
// for A4 Dewcap Grove on the Open Bay packed cart: clean boot and ordinary
// A1/A2/A3 gate progress, locked Market ferry and High Woods exit, River Forks
// entry gated by flag_huskfield_complete, local rest house/sign/station 3,
// mandatory reed-patch wild battle with production GATHER, Ranger Fern,
// captain 27 victory once and cleared repeat, explicit SAVE/reload on the far
// side, defeat recovery to Starter Town, west pier recovery and
// ungated return with earlier flags and held lure intact.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "journey_check.hpp"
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
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
// Reuse the live checkpoint buffer to keep device test stack usage bounded.
extern SaveFile saveState;
#include "src/vm/ScriptVM.hpp"
#include "trainer_greeting.hpp"
#include "journey_dialog.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;

extern uint16_t flag_signal_bell;
extern uint16_t flag_heartseed;
extern uint16_t flag_market_complete;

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
    mv(Direction::LEFT, 4),
    mv(Direction::UP, 1), mv(Direction::LEFT, 12), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 1), mv(Direction::LEFT, 4),
    mv(Direction::UP, 1)};
const uint8_t R_ORCHARD[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 1), mv(Direction::LEFT, 2),
    mv(Direction::UP, 10), mv(Direction::LEFT, 3), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1), mv(Direction::UP, 6), mv(Direction::LEFT, 2),
    mv(Direction::UP, 15), mv(Direction::UP, 4)};
const uint8_t R_BAY_BOSS_IN[] PROGMEM = {
    mv(Direction::DOWN, 15), mv(Direction::DOWN, 5), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 7), mv(Direction::RIGHT, 4), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 8), mv(Direction::LEFT, 3),
    mv(Direction::DOWN, 5), mv(Direction::RIGHT, 3), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 2)};
const uint8_t R_BAY_BOSS_OUT[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 2), mv(Direction::LEFT, 3),
    mv(Direction::UP, 6), mv(Direction::RIGHT, 1), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 1), mv(Direction::UP, 2), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 7), mv(Direction::LEFT, 3), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1), mv(Direction::UP, 6), mv(Direction::LEFT, 2),
    mv(Direction::UP, 15), mv(Direction::UP, 4)};
const uint8_t R_HUSK_FORKS[] PROGMEM = {
    mv(Direction::RIGHT, 8), mv(Direction::UP, 3), mv(Direction::RIGHT, 8),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 1), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 6), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 5), mv(Direction::DOWN, 3),
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1)};
const uint8_t R_FORKS_BOSS26[] PROGMEM = {
    mv(Direction::UP, 1), mv(Direction::LEFT, 1), mv(Direction::UP, 3),
    mv(Direction::LEFT, 5), mv(Direction::DOWN, 4), mv(Direction::LEFT, 5),
    mv(Direction::UP, 4), mv(Direction::LEFT, 6), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 4), mv(Direction::LEFT, 8),
    mv(Direction::UP, 4), mv(Direction::LEFT, 2), mv(Direction::UP, 1),
    mv(Direction::LEFT, 2)};
const uint8_t R_BOSS26_FORKS[] PROGMEM = {
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 2),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5), mv(Direction::UP, 5),
    mv(Direction::RIGHT, 7), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 6), mv(Direction::UP, 4),
    mv(Direction::RIGHT, 4), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 3)};
const uint8_t R_ENTRY_REST[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 3), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 1), mv(Direction::UP, 2), mv(Direction::RIGHT, 2),
    mv(Direction::UP, 3)};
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
    mv(Direction::DOWN, 2), mv(Direction::LEFT, 5), mv(Direction::UP, 3),
    mv(Direction::LEFT, 6), mv(Direction::DOWN, 4), mv(Direction::LEFT, 6),
    mv(Direction::UP, 2), mv(Direction::LEFT, 11), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 1), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 1), mv(Direction::LEFT, 2), mv(Direction::DOWN, 1),
    mv(Direction::LEFT, 4), mv(Direction::UP, 2), mv(Direction::LEFT, 3),
    mv(Direction::UP, 1), mv(Direction::LEFT, 2)};
const uint8_t R_BOSS_WOODS[] PROGMEM = {
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 7), mv(Direction::UP, 1),
    mv(Direction::RIGHT, 3), mv(Direction::UP, 1), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 2), mv(Direction::RIGHT, 9), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 6),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 3),
    mv(Direction::RIGHT, 5), mv(Direction::UP, 2), mv(Direction::RIGHT, 2)};
const uint8_t R_MARKET_WILD[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 2), mv(Direction::LEFT, 5),
    mv(Direction::UP, 3), mv(Direction::LEFT, 6), mv(Direction::DOWN, 2)};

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
        rngSeed(MISS_SEED);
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
    menuEdge(DOWN_BUTTON); // Party, Bag, Compendium, Save
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON); // Confirm the checkpoint.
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
    memset(saveState.flags, 0, sizeof(saveState.flags));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    item::setHeldLure(LureStation::LURE_NONE);
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    if (!SaveController::load()) return false;
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    item::setBattleInventory(&player.inventory);
    return true;
}

bool enterClub(uint8_t lobbyX);
bool leaveClub(uint8_t lobbyX, uint8_t doorX, uint8_t returnY);

bool enterTrainer(FxTest &test, uint8_t id, uint8_t species, uint8_t level,
                  const __FlashStringHelper *label) {
    const uint8_t x = id == 92 ? 20 : id == 88 ? 36 : id == 38 ? 52 :
                      id == 15 ? 68 : 0;
    const bool entered = !x || enterClub(x);
    const bool ok = entered && greetTrainer<pressA>() &&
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

#include "journey_routes.hpp"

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
          !getFlagById(gameState, flag_gift) &&
          !getFlagById(gameState, flag_started) &&
          !getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // boot
    pressA();

    ok = walk(Direction::RIGHT, 3) && gameState.playerLocation == at(81, 76);
    face(Direction::DOWN);
    ok &= pressA() && dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1 &&
          getFlagById(gameState, flag_gift);
    JOURNEY_CHECK(ok && dismissJourneyPages<pressA>(3)); // gift and escort directions

    for (uint8_t frame = 0; frame < 35; ++frame) {
        drawMapFast(worldState());
        worldFrame(0, 0);
    }
    ok = gameState.playerLocation == at(83,76) && walk(Direction::UP,3);
    face(Direction::UP);
    ok &= walk(Direction::UP, 1) && gameState.playerLocation == at(35,98);
    JOURNEY_CHECK(ok); // enter the partner house
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !player.party[0].occupied();
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    menuEdge(A_BUTTON);
    JOURNEY_CHECK(collectionMenuWorldPage() == CollectionPage::Joined && pressA() && dialogMenu.peek());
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

    face(Direction::DOWN);
    ok = walk(Direction::DOWN, 1) && gameState.playerLocation == at(83,73);
    ok &= walk(Direction::DOWN,3) && walk(Direction::LEFT,15);
    JOURNEY_CHECK(ok && gameState.playerLocation == at(68,76)); // ordinary meadow station



    // --- A1 Trail captain 24 takes flag_beta_complete ----------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TRAIL)) && gameState.playerLocation == at(44, 74);
    face(Direction::UP);
    ok &= enterTrainer(test, 92, 10, 4, F("t24"));
    winTrainer(92, 8);
    ok &= getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          gameState.playerLocation == at(191, 19) && dialogMenu.peek();
    ok &= dismissJourneyPages<pressA>(3) && leaveClub(20, 44, 74);
    JOURNEY_CHECK(ok); // t24 win

    // The cape pier serves Market City only after its captain.
    ok = followJourney(MARKET_LOCK) && gameState.playerLocation == at(83, 80) &&
         !getFlagById(gameState, flag_market_complete) && pressA() &&
         gameState.playerLocation == at(83, 80) && dialogMenu.peek() &&
         pressA() && !dialogMenu.peek() && followJourney(BACK_TO_BAY) &&
         gameState.playerLocation == at(38, 74);
    JOURNEY_CHECK(ok); // Market locked

    // --- A2 Bay captain 25 takes flag_shellstone_complete ------------------
    ok = walkRoute(ROUTE(R_ORCHARD)) && gameState.playerLocation == at(28, 37);
    ok &= pressA() && gameState.playerLocation == at(28, 37) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_shellstone_complete);
    pressA();
    rngSeed(MISS_SEED);
    ok &= walkRoute(ROUTE(R_BAY_BOSS_IN)) &&
          gameState.playerLocation == at(36, 81);
    JOURNEY_CHECK(completeObjective(36, flag_signal_bell, BELL_WALK)); // Signal bell
    face(Direction::DOWN);
    ok &= enterTrainer(test, 88, 43, 8, F("t25"));
    winTrainer(88, 13);
    ok &= getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          gameState.playerLocation == at(191, 35) && dialogMenu.peek();
    pressA();
    ok &= leaveClub(36, 36, 81);
    ok &= walkRoute(ROUTE(R_BAY_BOSS_OUT)) &&
          gameState.playerLocation == at(28, 37) &&
          pressA() && gameState.playerLocation == at(28, 34) &&
          !dialogMenu.peek();
    JOURNEY_CHECK(ok); // A2->A3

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
          gameState.playerLocation == at(32, 26);
    face(Direction::LEFT);
    ok &= enterTrainer(test, 38, 9, 10, F("t26"));
    winTrainer(38, 15);
    ok &= getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_dewcap_complete) &&
          gameState.playerLocation == at(191, 51) && dialogMenu.peek();
    pressA();
    ok &= leaveClub(52, 32, 26);
    JOURNEY_CHECK(ok); // t26 win
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BOSS26_FORKS)) &&
         gameState.playerLocation == at(62, 30) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(65, 30) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_huskfield_complete);
    JOURNEY_CHECK(ok); // forks>>

    // --- Dewcap rest house and clue sign ------------------------------------
    ok = walkRoute(ROUTE(R_ENTRY_REST)) &&
         gameState.playerLocation == at(71, 27);
    ok &= followJourney(DEWCAP_CLUB) && restAtClub(68) &&
          followJourney(DEWCAP_CLUB_BACK);
    ok &= walk(Direction::DOWN, 1) && gameState.playerLocation == at(71, 28);
    face(Direction::RIGHT);
    ok &= pressA() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // rest+clue sign
    pressA();
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, ITEM2, 1);

    // --- mandatory reeds: wild battle + production GATHER (retained) -------
    ok = walk(Direction::DOWN, 4) && gameState.playerLocation == at(71, 32);
    rngSeed(HIT_SEED);
    walk(Direction::DOWN, 1);
    const battle::BattleState &wild = battleSession().state();
    const uint8_t foeSpecies = wild.active[1].id;
    ok &= gameState.state == GameState_t::BATTLE &&
          gameState.playerLocation == at(71, 33) &&
          battleSession().isActive() && !wild.trainer &&
          wild.gatherable &&
          wild.active[1].level >= 8 && wild.active[1].level <= 10 &&
          (foeSpecies == 6 || foeSpecies == 9 || foeSpecies == 35 ||
           foeSpecies == 36 || foeSpecies == 37 || foeSpecies == 38 ||
           foeSpecies == 60 || foeSpecies == 61 || foeSpecies == 77) &&
          wild.gather.drawItem != 255 &&
          (wild.gather.drawChance == 50 || wild.gather.drawChance == 75);
    JOURNEY_CHECK(ok); // reeds
    const uint8_t drew = wild.gather.drawItem;
    const uint8_t hadDrew =
        item::inventoryCount(player.inventory, item::ItemKind::Lure, drew);
    rngSeed(HIT_SEED);
    const bool gatherOk = battleSession().submitIntent({MenuIntentKind::Gather, 0}) &&
          battleSession().state().drawn == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, drew) ==
              static_cast<uint8_t>(hadDrew + 1);
    JOURNEY_CHECK(gatherOk); // gather
    exitBattle();
    gameState.state = GameState_t::WORLD;

    // --- immediate station 3 offers and cancellation -----------------------
    rngSeed(MISS_SEED);
    ok = walk(Direction::UP, 2) && walkRoute(ROUTE(R_REED_TO_STATION)) &&
         followJourney(DEWCAP_BOX_PATH) &&
         gameState.playerLocation == at(95, 30);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
    menuEdge(A_BUTTON);
    ok &= !LureZone::pickerOpen() && LureStation::active() &&
          LureStation::activeSite() == 3 &&
          LureStation::activeLure() == ITEM2 &&
          LureStation::boxFrameForSite(3) == 4 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == ITEM2 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                drew) == static_cast<uint8_t>(hadDrew + 1);
    JOURNEY_CHECK(ok); // selection opens Reveal immediately
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal) &&
          s0 == 77 && s1 == 37 && s2 == 75 &&
          n0 != 0 && n1 != 0 && n2 != 0 && LureStation::active() &&
          gameState.playerLocation == at(95, 30);
    menuEdge(B_BUTTON);
    ok &= !LureStation::openOverlay() && !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               ITEM2) >= 1;
    JOURNEY_CHECK(ok); // cancellation returns the held lure

    // --- Ranger Fern at (80,27) starts trainer 32 --------------------------
    rngSeed(MISS_SEED);
    ok = followJourney(DEWCAP_BOX_BACK) && walkRoute(ROUTE(R_STATION_RANGER)) &&
         gameState.playerLocation == at(80, 28);
    face(Direction::UP);
    ok &= enterTrainer(test, 65, 6, 9, F("Ranger Fern"));
    winTrainer(65, 9);
    ok &= dialogMenu.dialogCount == 2 && pressA() && dialogMenu.dialogCount == 1 && pressA();
    ok &= gameState.playerLocation == at(80, 28) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // fern return
    face(Direction::UP);
    // Defeated revisit replays the two greeting pages then stops
    // (Lowering B); no battle restarts.
    JOURNEY_CHECK(pressA() && dialogMenu.dialogCount == 2 &&
                  pressA() && dialogMenu.dialogCount == 1 &&
                  pressA() && !dialogMenu.peek()); // reply only, no rematch

    // --- High Woods exit (110,28) locked before captain 27 -----------------
    ok = walkRoute(ROUTE(R_RANGER_WOODS)) &&
         gameState.playerLocation == at(110, 28);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(110, 28) && dialogMenu.peek() &&
          !getFlagById(gameState, flag_dewcap_complete);
    JOURNEY_CHECK(ok); // woods<>
    pressA();
    ok = walkRoute(ROUTE(R_WOODS_BOSS)) &&
         gameState.playerLocation == at(69, 30);
    JOURNEY_CHECK(completeObjective(68, flag_heartseed, HEARTSEED_WALK)); // Heartseed
    face(Direction::LEFT);
    ok &= enterTrainer(test, 15, 35, 12, F("t27"));
    winTrainer(15, 17);
    ok &= getFlagById(gameState, flag_dewcap_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          gameState.playerLocation == at(191, 67) && dialogMenu.peek();
    pressA();
    face(Direction::UP);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(191, 67) && dialogMenu.peek() &&
          getFlagById(gameState, flag_dewcap_complete);
    pressA();
    ok &= leaveClub(68, 69, 30);
    ok &= !dialogMenu.peek() && gameState.state == GameState_t::WORLD;
    JOURNEY_CHECK(ok); // t27 win+rep

    // --- explicit SAVE on the far side, then reload ------------------------
    const uint8_t savedHP = static_cast<uint8_t>(player.party[0].hp - 7);
    player.creatureHPs[0] = savedHP;
    player.coins = 37;
    ok = menuSave();
    JOURNEY_CHECK(ok); // save
    SaveFile &snap = saveState;
    uint8_t wire[86] = {};
    ok = saveFileLoad(snap);
    saveFileEncode(snap, 0, wire, offsetof(SaveFile, progress));
    ok &= wire[0] == 69 && wire[1] == 30 &&
          (wire[2] & 0x7B) == 0x7B && wire[4] == 0x30 && wire[24] == 0 &&
          wire[25] == 1 && wire[32] != 255 && wire[35] == savedHP &&
          wire[85] == 37;
    JOURNEY_CHECK(ok); // save v15
    ok = rebootLoad();
    StoreRecord reloaded = {};
    ok &= WorldEngine::location() == at(69, 30) &&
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
          item::heldLure() == LureStation::LURE_NONE &&
          !LureStation::active() &&
          static_cast<uint8_t>(LureStation::phase(3)) ==
              static_cast<uint8_t>(LureStation::Phase::Empty) &&
          LureStation::boxFrameForSite(3) == 4 &&
          LureStation::boxFrameForSite(0) == 4 &&
          storeRead(storePartySlot(0), reloaded) && reloaded.id == 0;
    JOURNEY_CHECK(ok); // reload ignores deployment identity and steps

    // --- unlocked High Woods exit and Market return ------------------------
    ok = walkRoute(ROUTE(R_BOSS_WOODS)) &&
         gameState.playerLocation == at(110, 28) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(113, 28) && !dialogMenu.peek();
    ok &= walk(Direction::LEFT, 1) && gameState.playerLocation == at(112, 28) &&
          pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(109, 28) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // woods>>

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
          gameState.playerLocation == at(66, 10) && dialogMenu.peek() &&
          player.creatureHPs[0] == player.party[0].hp &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_dewcap_complete) &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, drew) ==
              static_cast<uint8_t>(hadDrew + 1) &&
          !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE;
    JOURNEY_CHECK(ok); // defeat
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // recover closed
    JOURNEY_CHECK(walk(Direction::RIGHT, 1) && walk(Direction::DOWN, 1) &&
                  !dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(69, 30));
    // The independent revisit route starts in Starter Town.
    gameState.playerLocation = STARTER_HOME;
    WorldEngine::syncFromLocation(worldState());

    // West pier to Shellstone, then back through the Orchard and Forks.
    ok = followJourney(GROVE_REVISIT) && gameState.playerLocation == at(64, 30) &&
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
    JOURNEY_CHECK(ok); // return intact

    test.report(F("test_dewcap_journey"));
}

#undef ROUTE

} // namespace dewcap_journey_detail
