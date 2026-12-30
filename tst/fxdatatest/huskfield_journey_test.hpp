#pragma once
// W3-R permanent production-profile (no TEST/FX_READ_COUNTER) journey proof
// for A3 Huskfield Village on the Open Bay packed cart: clean boot and
// ordinary A1/A2 gate progress, Orchard Hills route to the (28,37) arrow,
// locked then unlocked entry, local rest and rest house, clue sign,
// station 2 placement/readiness/offers, practice room and Farmhand Pip,
// locked River Forks crossing, step-triggered wild-patch battle with the
// packed GATHER pair, defeat recovery to Starter Town, captain 26 victory once
// and repeat interaction, explicit SAVE/reload on the far side, unlocked River
// Forks with ungated return and intact earlier A1/A2 flags and journey.
#include "src/engine/menu/CollectionMenu.hpp"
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

extern uint16_t flag_signal_bell;

namespace huskfield_journey_detail {

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}
constexpr uint8_t ITEM11 = 11;
constexpr uint8_t ITEM8 = 8;
constexpr uint16_t MISS_SEED = 1;
constexpr uint16_t HIT_SEED = 2;

constexpr uint8_t mv(Direction d, uint8_t n) {
    return static_cast<uint8_t>((static_cast<uint8_t>(d) << 4) | (n & 0x0F));
}

// Safe ground and short wild crossings; max run 15 tiles (one nibble).
const uint8_t R_ORCHARD[] PROGMEM = {
    mv(Direction::LEFT, 4), mv(Direction::UP, 8), mv(Direction::LEFT, 1),
    mv(Direction::UP, 2), mv(Direction::LEFT, 7), mv(Direction::UP, 3),
    mv(Direction::LEFT, 4), mv(Direction::UP, 7), mv(Direction::LEFT, 1),
    mv(Direction::UP, 2), mv(Direction::RIGHT, 6),
    mv(Direction::UP, 9), mv(Direction::RIGHT, 1), mv(Direction::UP, 6)};
const uint8_t R_ORCHARD_RETURN[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::DOWN, 11), mv(Direction::LEFT, 1),
    mv(Direction::DOWN, 2), mv(Direction::LEFT, 5), mv(Direction::DOWN, 3),
    mv(Direction::RIGHT, 1), mv(Direction::DOWN, 5),
    mv(Direction::RIGHT, 8), mv(Direction::DOWN, 3), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 3), mv(Direction::DOWN, 10),
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 3)};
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
const uint8_t R_ENTRY_REST[] PROGMEM = {
    mv(Direction::RIGHT, 7), mv(Direction::UP, 2), mv(Direction::LEFT, 1),
    mv(Direction::UP, 1), mv(Direction::LEFT, 4), mv(Direction::UP, 1),
    mv(Direction::LEFT, 1), mv(Direction::UP, 1), mv(Direction::LEFT, 1),
    mv(Direction::UP, 1), mv(Direction::LEFT, 6), mv(Direction::UP, 1)};
const uint8_t R_REST_DOOR[] PROGMEM = {
    mv(Direction::LEFT, 3), mv(Direction::UP, 1)};
const uint8_t R_DOOR_SIGN[] PROGMEM = {
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 2),
    mv(Direction::RIGHT, 1)};
const uint8_t R_SIGN_STATION[] PROGMEM = {
    mv(Direction::LEFT, 1), mv(Direction::UP, 2)};
const uint8_t R_STATION_ROOM[] PROGMEM = {
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 6),
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1), mv(Direction::DOWN, 1),
    mv(Direction::RIGHT, 4)};
const uint8_t R_ROOM_PIP[] PROGMEM = {
    mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1)};
const uint8_t R_PIP_RIVER[] PROGMEM = {
    mv(Direction::RIGHT, 10), mv(Direction::UP, 4), mv(Direction::RIGHT, 1),
    mv(Direction::UP, 1), mv(Direction::RIGHT, 6), mv(Direction::DOWN, 4),
    mv(Direction::RIGHT, 5), mv(Direction::UP, 4), mv(Direction::RIGHT, 5),
    mv(Direction::DOWN, 4)};
const uint8_t R_RIVER_WILD[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 4), mv(Direction::LEFT, 4),
    mv(Direction::DOWN, 4), mv(Direction::LEFT, 6), mv(Direction::UP, 3),
    mv(Direction::LEFT, 1), mv(Direction::UP, 1), mv(Direction::LEFT, 7)};
const uint8_t R_TOWN_BRIDGE[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::DOWN, 1), mv(Direction::LEFT, 4),
    mv(Direction::UP, 1), mv(Direction::LEFT, 8), mv(Direction::UP, 1),
    mv(Direction::LEFT, 12), mv(Direction::DOWN, 1), mv(Direction::LEFT, 4),
    mv(Direction::UP, 1), mv(Direction::LEFT, 5), mv(Direction::UP, 1),
    mv(Direction::LEFT, 2)};
const uint8_t R_ENTRY_BOSS[] PROGMEM = {
    mv(Direction::RIGHT, 3), mv(Direction::UP, 4), mv(Direction::LEFT, 2),
    mv(Direction::UP, 4), mv(Direction::RIGHT, 3)};
const uint8_t R_BOSS_RIVER[] PROGMEM = {
    mv(Direction::RIGHT, 2), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 2),
    mv(Direction::DOWN, 4), mv(Direction::RIGHT, 5), mv(Direction::UP, 5),
    mv(Direction::RIGHT, 7), mv(Direction::DOWN, 1), mv(Direction::RIGHT, 1),
    mv(Direction::DOWN, 3), mv(Direction::RIGHT, 6), mv(Direction::UP, 4),
    mv(Direction::RIGHT, 4), mv(Direction::DOWN, 4), mv(Direction::RIGHT, 2)};
const uint8_t R_RIVER_HOME[] PROGMEM = {
    mv(Direction::LEFT, 2), mv(Direction::UP, 4), mv(Direction::LEFT, 4),
    mv(Direction::DOWN, 4), mv(Direction::LEFT, 6), mv(Direction::UP, 3),
    mv(Direction::LEFT, 1), mv(Direction::UP, 1), mv(Direction::LEFT, 7),
    mv(Direction::DOWN, 5), mv(Direction::LEFT, 10), mv(Direction::DOWN, 3),
    mv(Direction::LEFT, 3), mv(Direction::DOWN, 1)};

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

// Real tile steps through collision/facing/walk masks with one draw per tile
// to populate the production property window.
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

bool walkTrail() {
    rngSeed(MISS_SEED);
    return walk(Direction::LEFT, 4) && walk(Direction::UP, 1) &&
           walk(Direction::LEFT, 12) && walk(Direction::DOWN, 1) &&
           walk(Direction::LEFT, 4) && walk(Direction::UP, 1) &&
           walk(Direction::LEFT, 4) && walk(Direction::UP, 1);
}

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
    return true;
}

#include "journey_routes.hpp"

// Keep the snapshot buffer off the stack during long dungeon walks.
__attribute__((noinline)) bool checkHuskfieldSave(uint8_t savedHP) {
    SaveFile &snap = saveState;
    uint8_t wire[86] = {};
    bool ok = saveFileLoad(snap);
    saveFileEncode(snap, 0, wire, offsetof(SaveFile, progress));
    ok &= wire[0] == 32 && wire[1] == 26 && wire[2] == 0x3B && wire[4] == 0x10 &&
          wire[24] == 0 && wire[25] == 1 && wire[32] != 255 &&
          wire[35] == savedHP &&
          wire[49 + ITEM11] == 1 && wire[49 + ITEM8] == 1 && wire[85] == 37;
    return ok;
}


inline void test_huskfield_journey(FxTest &test) {
    bool ok = true;

    // --- clean boot, start cue and ordinary A1 opening ----------------------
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
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // boot
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // start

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
    JOURNEY_CHECK(ok); // starter
    pressA();
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // started

    face(Direction::DOWN);
    ok = walk(Direction::DOWN, 1) && gameState.playerLocation == at(83,73);
    ok &= walk(Direction::DOWN,3) && walk(Direction::LEFT,15);
    JOURNEY_CHECK(ok && gameState.playerLocation == at(68,76)); // ordinary meadow station

    // --- Trail captain 24, gated Shellstone crossing ------------------------
    ok = walkTrail() && walk(Direction::LEFT, 3) && pressA() &&
         dialogMenu.peek() && gameState.playerLocation == at(41, 74);
    pressA();
    ok &= !dialogMenu.peek() && walk(Direction::RIGHT, 3) &&
          gameState.playerLocation == at(44, 74) &&
          !getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // bridge
    face(Direction::UP);
    ok = enterClub(20) && greetTrainer<pressA>() &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 92 &&
         battleSession().state().active[1].id == 10 &&
         battleSession().state().active[1].level == 4;
    JOURNEY_CHECK(ok); // t24
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 92, 8});
    worldFrame(0, 0);
    ok = getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_shellstone_complete) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 19) && dialogMenu.peek();
    JOURNEY_CHECK(ok && dismissJourneyPages<pressA>(3)); // t24 win
    face(Direction::UP);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 19) && dialogMenu.peek();
    JOURNEY_CHECK(ok); // t24 rep
    pressA();

    ok = leaveClub(20, 44, 74) && walk(Direction::LEFT, 3) &&
         gameState.playerLocation == at(41, 74);
    worldFrame(A_BUTTON, 0);
    ok &= gameState.playerLocation == at(41, 74);
    ok &= pressA() && gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // board

    // --- Orchard Hills approach; locked A3 arrow at (28,37) -----------------
    ok = walkRoute(ROUTE(R_ORCHARD)) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(28, 37) && !dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_shellstone_complete);
    JOURNEY_CHECK(ok); // orchard
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(28, 37) && dialogMenu.peek();
    pressA();
    JOURNEY_CHECK(ok && !dialogMenu.peek()); // arrow<>

    // --- Bay captain 25, unlocked entry ------------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BAY_BOSS_IN)) &&
         gameState.playerLocation == at(36, 81) &&
         gameState.state == GameState_t::WORLD;
    JOURNEY_CHECK(ok); // Bay captain approach
    JOURNEY_CHECK(completeObjective(36, flag_signal_bell, BELL_WALK));
    ok = greetTrainer<pressA>() &&
          battleSession().state().trainer &&
          battleSession().state().trainerId == 88 &&
          battleSession().state().active[1].id == 43 &&
          battleSession().state().active[1].level == 8;
    JOURNEY_CHECK(ok); // t25
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 88, 13});
    worldFrame(0, 0);
    ok = getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_huskfield_complete) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 35) && dialogMenu.peek();
    JOURNEY_CHECK(ok); // t25 win
    pressA();
    face(Direction::UP);
    ok = pressA() && dialogMenu.peek() && pressA() && !dialogMenu.peek() &&
         leaveClub(36, 36, 81) && walkRoute(ROUTE(R_BAY_BOSS_OUT)) &&
         gameState.playerLocation == at(28, 37);
    pressA();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(28, 34) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete);
    JOURNEY_CHECK(ok); // arrow>>

    // --- local rest and rest house interior ---------------------------------
    ok = walkRoute(ROUTE(R_ENTRY_REST)) &&
         gameState.playerLocation == at(22, 27);
    ok &= followJourney(HUSKFIELD_CLUB) && restAtClub(52) &&
          followJourney(HUSKFIELD_CLUB_BACK);
    JOURNEY_CHECK(ok); // club rest
    ok = walkRoute(ROUTE(R_REST_DOOR)) &&
         gameState.playerLocation == at(19, 26);
    face(Direction::UP);
    ok &= pressA() && gameState.playerLocation == at(99, 98) &&
          !dialogMenu.peek() &&
          walk(Direction::LEFT, 2) && gameState.playerLocation == at(97, 98);
    player.creatureHPs[0] = 1;
    face(Direction::UP);
    ok &= pressA() && player.creatureHPs[0] == player.party[0].hp &&
          dialogMenu.peek();
    pressA();
    ok &= !dialogMenu.peek() && walk(Direction::RIGHT, 2) &&
          walk(Direction::DOWN, 1) && gameState.playerLocation == at(19, 26) &&
          !dialogMenu.peek();
    JOURNEY_CHECK(ok); // house

    // --- clue sign and immediate box offers -------------------------------
    ok = walkRoute(ROUTE(R_DOOR_SIGN)) &&
         gameState.playerLocation == at(21, 29);
    face(Direction::UP);
    ok &= pressA() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // clue sign
    pressA();
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, ITEM11, 1);

    ok = walkRoute(ROUTE(R_SIGN_STATION)) &&
         followJourney(HUSKFIELD_BOX_PATH) &&
         gameState.playerLocation == at(48, 30);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
    menuEdge(A_BUTTON); // select the compatible lure
    ok &= !LureZone::pickerOpen() && LureStation::active() &&
          LureStation::activeSite() == 2 &&
          LureStation::activeLure() == ITEM11 &&
          LureStation::boxFrameForSite(2) == 4 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM11) == 0 &&
          item::heldLure() == ITEM11;
    ok &= static_cast<uint8_t>(LureStation::page()) ==
          static_cast<uint8_t>(LureStation::Page::Reveal);
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= s0 == 33 && s1 == 39 && s2 == 26 && n0 && n1 && n2 &&
          gameState.playerLocation == at(48, 30);
    JOURNEY_CHECK(ok); // immediate offers, no walking wait
    menuEdge(B_BUTTON);
    ok &= !LureStation::openOverlay() && !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               ITEM11) == 1;
    JOURNEY_CHECK(ok); // B returns the lure

    // --- practice room, Practice gear, Coach Moss; Farmhand Pip -------------
    ok = followJourney(HUSKFIELD_BOX_BACK) && walkRoute(ROUTE(R_STATION_ROOM)) &&
         gameState.playerLocation == at(33, 30);
    face(Direction::UP);
    ok &= pressA() && gameState.playerLocation == at(115, 98) &&
          !dialogMenu.peek() && walk(Direction::RIGHT, 3) &&
          gameState.playerLocation == at(118, 98);
    face(Direction::UP);
    ok &= pressA() && dialogMenu.peek();
    pressA();
    ok &= !dialogMenu.peek() && walk(Direction::LEFT, 2) &&
          gameState.playerLocation == at(116, 98);
    face(Direction::UP);
    ok &= greetTrainer<pressA>() &&
          battleSession().state().trainer &&
          battleSession().state().trainerId == 7 &&
          battleSession().state().active[1].id == 14 &&
          battleSession().state().active[1].level == 8;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    ok &= gameState.playerLocation == at(116, 98) &&
          walk(Direction::LEFT, 1) && walk(Direction::DOWN, 1) &&
          gameState.playerLocation == at(33, 30) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // room

    ok = walkRoute(ROUTE(R_ROOM_PIP)) &&
         gameState.playerLocation == at(34, 31);
    face(Direction::UP);
    ok &= greetTrainer<pressA>() &&
          battleSession().state().trainer &&
          battleSession().state().trainerId == 22 &&
          battleSession().state().active[1].id == 12 &&
          battleSession().state().active[1].level == 7;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    ok &= gameState.playerLocation == at(34, 31) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_huskfield_complete) == 0;
    JOURNEY_CHECK(ok); // pip

    // --- locked River Forks crossing at (62,30) -----------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_PIP_RIVER)) &&
         gameState.playerLocation == at(61, 30) &&
         gameState.state == GameState_t::WORLD &&
         walk(Direction::RIGHT, 1) &&
         gameState.playerLocation == at(62, 30);
    pressA();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(62, 30) && dialogMenu.peek() &&
          getFlagById(gameState, flag_huskfield_complete) == 0;
    pressA();
    ok &= !dialogMenu.peek() && walk(Direction::LEFT, 1) &&
          gameState.playerLocation == at(61, 30);
    JOURNEY_CHECK(ok); // forks<>

    // --- wild-patch battle + GATHER, defeat recovery to Starter Town --------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_RIVER_WILD)) &&
         gameState.playerLocation == at(41, 26) &&
         gameState.state == GameState_t::WORLD;
    rngSeed(HIT_SEED);
    walk(Direction::UP, 1);
    const battle::BattleState &wild = battleSession().state();
    ok &= gameState.state == GameState_t::BATTLE &&
          gameState.playerLocation == at(41, 25) &&
          battleSession().isActive() && !wild.trainer && wild.gatherable &&
          wild.active[1].id == 64 && wild.active[1].level == 6 &&
          wild.gather.drawItem == ITEM8 && wild.gather.drawChance == 50;
    JOURNEY_CHECK(ok); // wild
    // Real GATHER transaction from the packed item-11 draw pair on the
    // deterministic hit seed, then queue defeat from the same encounter.
    rngSeed(HIT_SEED);
    ok = battleSession().submitIntent({MenuIntentKind::Gather, 0}) &&
         battleSession().state().drawn == 1;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    player.creatureHPs[0] = 1;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 64, 6});
    worldFrame(0, 0);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(97, 98) && dialogMenu.peek() &&
          player.creatureHPs[0] == player.party[0].hp &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete) &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM8) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 1 &&
          !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM11) == 1;
    JOURNEY_CHECK(ok); // defeat
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // closed
    JOURNEY_CHECK(walk(Direction::RIGHT, 2) && walk(Direction::DOWN, 1) &&
                  !dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(19, 26));
    // The independent revisit route starts in Starter Town.
    gameState.playerLocation = STARTER_HOME;
    WorldEngine::syncFromLocation(worldState());

    // --- intact A1/A2 journey back to Huskfield ------------------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_TOWN_BRIDGE)) &&
         gameState.playerLocation == at(41, 74) &&
         gameState.state == GameState_t::WORLD;
    pressA();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(38, 74) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          !getFlagById(gameState, flag_huskfield_complete);
    ok &= walkRoute(ROUTE(R_ORCHARD)) &&
          gameState.playerLocation == at(28, 37);
    pressA();
    ok &= gameState.playerLocation == at(28, 34) && !dialogMenu.peek() &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM8) == 1;
    JOURNEY_CHECK(ok); // return

    // --- captain 26 at (32,26): win once, repeat face -----------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_ENTRY_BOSS)) &&
         gameState.playerLocation == at(32, 26) &&
         gameState.state == GameState_t::WORLD && !dialogMenu.peek();
    StoreRecord beforeWin = {};
    storeRead(storePartySlot(0), beforeWin);
    ok &= enterClub(52) && greetTrainer<pressA>() &&
          battleSession().state().trainer &&
          battleSession().state().trainerId == 38 &&
          battleSession().state().active[1].id == 9 &&
          battleSession().state().active[1].level == 10;
    JOURNEY_CHECK(ok); // t26
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 38, 15});
    worldFrame(0, 0);
    StoreRecord afterWin = {};
    storeRead(storePartySlot(0), afterWin);
    ok = getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 51) && dialogMenu.peek() &&
         occupiedRecords() == 1 &&
         afterWin.id == beforeWin.id && afterWin.exp == beforeWin.exp;
    JOURNEY_CHECK(ok); // t26 win
    pressA();
    face(Direction::UP);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 51) && dialogMenu.peek() &&
         getFlagById(gameState, flag_huskfield_complete);
    JOURNEY_CHECK(ok); // t26 rep
    pressA();

    // --- explicit SAVE + reload on the far side -----------------------------
    const uint8_t savedHP = static_cast<uint8_t>(player.party[0].hp - 7);
    player.creatureHPs[0] = savedHP;
    player.coins = 37;
    ok = leaveClub(52, 32, 26) && menuSave();
    JOURNEY_CHECK(ok); // save
    ok = checkHuskfieldSave(savedHP);
    JOURNEY_CHECK(ok); // save v15
    ok = rebootLoad();
    StoreRecord reloaded = {};
    ok &= WorldEngine::location() == at(32, 26) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.party[0].level == 3 && player.creatureHPs[0] == savedHP &&
          player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        ITEM11) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM8) == 1 &&
          item::heldLure() == LureStation::LURE_NONE &&
          !LureStation::active() &&
          static_cast<uint8_t>(LureStation::phase(2)) ==
              static_cast<uint8_t>(LureStation::Phase::Empty) &&
          LureStation::boxFrameForSite(2) == 4 &&
          LureStation::boxFrameForSite(0) == 4 &&
          storeRead(storePartySlot(0), reloaded) && reloaded.id == 0;
    JOURNEY_CHECK(ok); // reload

    // --- unlocked River Forks crossing and ungated return -------------------
    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_BOSS_RIVER)) &&
         gameState.playerLocation == at(61, 30) &&
         gameState.state == GameState_t::WORLD &&
         walk(Direction::RIGHT, 1) &&
         gameState.playerLocation == at(62, 30);
    pressA();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(65, 30) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_huskfield_complete);
    JOURNEY_CHECK(ok); // forks>>
    ok = walk(Direction::LEFT, 1) && gameState.playerLocation == at(64, 30) &&
         pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(61, 30) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // forks back

    rngSeed(MISS_SEED);
    ok = walkRoute(ROUTE(R_RIVER_HOME)) &&
         gameState.playerLocation == at(28, 35) &&
         gameState.state == GameState_t::WORLD;
    pressA();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(28, 38) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_huskfield_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_beta_complete) &&
          player.creatureHPs[0] == savedHP && player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM8) == 1 &&
          !LureStation::active() && item::heldLure() == LureStation::LURE_NONE;
    JOURNEY_CHECK(ok); // arrow back
    ok = walkRoute(ROUTE(R_ORCHARD_RETURN)) &&
         gameState.playerLocation == at(39, 74) &&
         gameState.state == GameState_t::WORLD && !dialogMenu.peek();
    pressA();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(42, 74) && !dialogMenu.peek() &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          getFlagById(gameState, flag_huskfield_complete) &&
          player.creatureHPs[0] == savedHP && player.coins == 37 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM11) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, ITEM8) == 1;
    JOURNEY_CHECK(ok); // trip intact

    test.report(F("test_huskfield_journey"));
}

#undef ROUTE

} // namespace huskfield_journey_detail
