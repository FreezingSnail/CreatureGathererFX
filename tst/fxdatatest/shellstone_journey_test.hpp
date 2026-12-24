#pragma once
// Open Bay journey using production movement, packed map and flash saves.
// Enter real battles, then feed the outcomes back to the world engine.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "journey_check.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/engine/draw.h"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/TileProps.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/lib/ReadData.hpp"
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

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_shellstone_complete;

extern uint16_t flag_signal_bell;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;
extern uint16_t flag_fossil_complete;
extern uint16_t flag_reliquary_complete;

namespace shellstone_journey_detail {

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}
constexpr uint8_t LURE_ITEM = 4;
constexpr uint16_t HIT_SEED = 2;
constexpr uint16_t MISS_SEED = 1;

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

// Real tile steps through collision/facing/walk masks, one draw per tile to
// populate the production property window. Returns false on a blocked step or
// on a manual step that starts a battle; callers inspect state/location.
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

bool walkTrail() {
    rngSeed(MISS_SEED);
    return walk(Direction::LEFT, 4) && walk(Direction::DOWN, 2) &&
           walk(Direction::LEFT, 10) && walk(Direction::UP, 1) &&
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
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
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

void wireBytes(const SaveFile &snap, uint8_t *wire) {
    saveFileEncode(snap, 0, wire, 64);
}

#include "journey_routes.hpp"

inline uint8_t setup_through_bay_reboot(FxTest &test) {
    bool ok = true;

    // --- clean boot, start cue, guide gift --------------------------------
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
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && !player.party[1].occupied() &&
          !player.party[2].occupied() && dialogMenu.peek() &&
          !getFlagById(gameState, flag_gift) &&
          !getFlagById(gameState, flag_started) &&
          !getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete);
    JOURNEY_CHECK(ok); // clean boot empty
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // start cue closed

    ok = walk(Direction::RIGHT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(81, 76);
    JOURNEY_CHECK(ok); // walk to guide
    face(Direction::DOWN);
    ok = pressA() && dialogMenu.peek();
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1 &&
          getFlagById(gameState, flag_gift);
    pressA();
    pressA();
    JOURNEY_CHECK(ok); // guide gift
    pressA();
    JOURNEY_CHECK(dialogMenu.peek()); // gift page2
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // gift closed

    // --- box starter acquired on foot -------------------------------------
    ok = walk(Direction::LEFT, 3) && walk(Direction::UP, 2);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(78, 74);
    JOURNEY_CHECK(ok); // walk to box
    face(Direction::UP);
    ok = pressA() && LureZone::pickerOpen() && !player.party[0].occupied() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    JOURNEY_CHECK(ok); // starter picker
    menuEdge(A_BUTTON); // preview
    ok = LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    JOURNEY_CHECK(ok); // starter preview free
    menuEdge(A_BUTTON); // confirm
    ok = LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    JOURNEY_CHECK(ok); // starter confirm free
    menuEdge(A_BUTTON); // commit
    ok = !LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 0 &&
         getFlagById(gameState, flag_started) && player.party[0].occupied() &&
         static_cast<uint8_t>(player.party[0].id) == 0 &&
         player.party[0].level == 3 &&
         player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek() &&
         occupiedRecords() == 1;
    JOURNEY_CHECK(ok); // starter installed
    pressA();
    ok = dialogMenu.peek();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // chosen pages closed

    // Walk through the grass with a fixed sequence of missed rolls.
    ok = walkTrail();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(44, 74) &&
          !getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // Trail to captain
    ok = walk(Direction::LEFT, 3) && pressA() && dialogMenu.peek() &&
         gameState.playerLocation == at(41, 74);
    pressA();
    ok &= !dialogMenu.peek() && walk(Direction::RIGHT, 3);
    JOURNEY_CHECK(ok); // bridge locked before win
    face(Direction::UP);
    ok = greetTrainer<pressA>() &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 92 &&
         battleSession().state().active[1].id == 10 &&
         battleSession().state().active[1].level == 4;
    JOURNEY_CHECK(ok); // trainer24 entry
    const uint8_t records24 = occupiedRecords();
    StoreRecord exp24Before = {};
    storeRead(storePartySlot(0), exp24Before);
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 92, 8});
    worldFrame(0, 0);
    StoreRecord exp24After = {};
    storeRead(storePartySlot(0), exp24After);
    ok = getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_gift) &&
         getFlagById(gameState, flag_started) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(44, 74) && dialogMenu.peek() &&
         occupiedRecords() == records24 &&
         exp24After.exp == exp24Before.exp && exp24After.id == exp24Before.id;
    JOURNEY_CHECK(ok); // trainer24 win sets beta only
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // ending closed
    face(Direction::UP);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(44, 74) && dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // boss24 repeat safe
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // boss24 reminder closed

    // --- explicit SAVE on A1 shore, v7 offsets + reboot/reload -------------
    const uint8_t townHP = static_cast<uint8_t>(player.party[0].hp - 2);
    player.creatureHPs[0] = townHP;
    player.coins = 17;
    ok = menuSave();
    SaveFile &town = saveState;
    uint8_t townWire[64] = {};
    ok &= saveFileLoad(town);
    wireBytes(town, townWire);
    ok &= townWire[0] == 44 && townWire[1] == 74 &&
          townWire[2] == 0x0B && townWire[8] == 0 &&
          townWire[9] == 0 && townWire[10] != 255 &&
          townWire[13] == townHP && townWire[16] == 1 &&
          townWire[63] == 17;
    JOURNEY_CHECK(ok); // town save v7 offsets
    ok = rebootLoad();
    StoreRecord townStarter = {};
    ok &= WorldEngine::location() == at(44, 74) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          !getFlagById(gameState, flag_shellstone_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.party[0].level == 3 && player.creatureHPs[0] == townHP &&
          player.coins == 17 &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !LureStation::active() &&
          storeRead(storePartySlot(0), townStarter) && townStarter.id == 0;
    JOURNEY_CHECK(ok); // town reboot restores v7

    // The bridge requires a new press after the Trail victory.
    ok = walk(Direction::LEFT, 3) && gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // board reachable
    worldFrame(A_BUTTON, 0); // held A is not a fresh edge
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(41, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // board ignores held A
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // gated crossing quiet
    pressA();
    JOURNEY_CHECK(gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(38, 74) &&
                  !dialogMenu.peek()); // arrival has no trigger

    // --- Bay clue sign, site 1 offer/reservation/ready ----------------------
    rngSeed(HIT_SEED);
    ok = walk(Direction::LEFT, 3) && walk(Direction::DOWN, 2) &&
         walk(Direction::LEFT, 3) && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(32, 76) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // Bay safe approach
    face(Direction::UP);
    ok &= pressA() && dialogMenu.peek();
    JOURNEY_CHECK(ok); // clue sign
    pressA();
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek());
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, LURE_ITEM, 1);

    ok = walk(Direction::LEFT, 2) &&
         gameState.playerLocation == at(30, 76);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active() &&
          item::inventorySpendableCount(player.inventory,
                                        item::ItemKind::Lure, LURE_ITEM) == 1;
    JOURNEY_CHECK(ok); // site1 offer picker
    menuEdge(A_BUTTON); // select item 4 and reserve at site 1
    ok = !LureZone::pickerOpen() && LureStation::active() &&
         LureStation::activeSite() == 1 &&
         LureStation::activeLure() == LURE_ITEM &&
         LureStation::activeSteps() == 0 &&
         LureStation::boxFrameForSite(1) == 5 &&
         LureStation::boxFrameForSite(0) == 4 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              LURE_ITEM) == 1 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM) == 0 &&
         item::heldLure() == LURE_ITEM;
    JOURNEY_CHECK(ok); // site1 reservation
    ok = true;
    for (uint8_t i = 0; i < 6; ++i) {
        ok &= walk(Direction::RIGHT, 1) && walk(Direction::LEFT, 1);
        if (i == 2) {
            JOURNEY_CHECK(LureStation::activeSteps() == 6 &&
                          LureStation::boxFrameForSite(1) == 6 &&
                          LureStation::boxFrameForSite(0) == 4); // 6 steps shows tracks only
        }
    }
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(30, 76) &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4;
    JOURNEY_CHECK(ok); // site1 ready in 12 steps
    face(Direction::UP);
    ok = pressA();
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal) &&
          s0 == 6 && s1 == 40 && s2 == 17 &&
          n0 != 0 && n1 != 0 && n2 != 0 &&
          LureStation::activeSite() == 1 &&
          LureStation::activeSteps() == 12;
    JOURNEY_CHECK(ok); // site1 offers [6,40,17]
    menuEdge(B_BUTTON); // close reveal, keep the active visit
    JOURNEY_CHECK(!LureStation::openOverlay() && LureStation::active()); // site1 visit kept

    // --- safe bank + tidal pool wild battle, defeat recovery --------------
    rngSeed(HIT_SEED);
    ok = walk(Direction::RIGHT, 6) && walk(Direction::DOWN, 2);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 78) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // safe bank to tidal pool
    const uint8_t recordsBeforeLoss = occupiedRecords();
    StoreRecord beforeLoss = {};
    storeRead(storePartySlot(0), beforeLoss);
    walk(Direction::DOWN, 1); // first wild tile after the safe bank
    const battle::BattleState &wild = battleSession().state();
    ok = gameState.state == GameState_t::BATTLE &&
         gameState.playerLocation == at(36, 79) && battleSession().isActive() &&
         !wild.trainer && wild.gatherable && wild.active[1].level >= 4 &&
         wild.active[1].level <= 6 &&
         (wild.active[1].id == 40 || wild.active[1].id == 6 ||
          wild.active[1].id == 42 || wild.active[1].id == 3 ||
          wild.active[1].id == 44 || wild.active[1].id == 41 ||
          wild.active[1].id == 9 || wild.active[1].id == 43);
    JOURNEY_CHECK(ok); // tidal pool wild battle
    const uint8_t foeId = wild.active[1].id;
    const uint8_t foeLevel = wild.active[1].level;
    player.creatureHPs[0] = 1;
    const uint8_t recoverHP = player.party[0].hp;
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, foeId, foeLevel});
    worldFrame(0, 0);
    StoreRecord afterLoss = {};
    storeRead(storePartySlot(0), afterLoss);
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
         player.creatureHPs[0] == recoverHP &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_gift) &&
         getFlagById(gameState, flag_started) &&
         player.coins == 17 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              LURE_ITEM) == 1 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM) == 0 &&
         LureStation::activeSite() == 1 &&
         LureStation::activeSteps() == 12 &&
         LureStation::boxFrameForSite(1) == 7 &&
         occupiedRecords() == recordsBeforeLoss &&
         afterLoss.exp == beforeLoss.exp && afterLoss.id == beforeLoss.id;
    JOURNEY_CHECK(ok); // defeat recovery beta start no reward
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(78, 76)); // defeat say closed

    // Return from defeat via the same trail and unlocked crossing.
    ok = walk(Direction::UP, 2) && walkTrail() && walk(Direction::LEFT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // re-cross board
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // second crossing quiet
    rngSeed(MISS_SEED);
    ok = walk(Direction::LEFT, 2) && walk(Direction::DOWN, 5);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 79) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // Bay grass to captain 25
    // Locked hint: facing the captain before the Signal Bell rings shows
    // the lighthouse hint and starts no battle (biug.9 regression leg).
    face(Direction::DOWN);
    ok = pressA();
    JOURNEY_CHECK(ok); // locked hint press stays world
    JOURNEY_CHECK(gameState.state == GameState_t::WORLD); // locked hint world state
    JOURNEY_CHECK(dialogMenu.dialogCount == 2); // locked hint queued
    JOURNEY_CHECK(dialogMenu.peek()); // locked hint before bell
    ok = !getFlagById(gameState, flag_shellstone_complete) &&
         !getFlagById(gameState, flag_signal_bell);
    JOURNEY_CHECK(ok); // locked hint flags unset
    pressA();
    JOURNEY_CHECK(dialogMenu.peek()); // locked hint page2
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // locked hint closed
    JOURNEY_CHECK(completeObjective(Direction::DOWN, flag_signal_bell, BELL_WALK)); // Signal bell
    face(Direction::DOWN);
    ok = greetTrainer<pressA>() &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 88 &&
         battleSession().state().active[1].id == 43 &&
         battleSession().state().active[1].level == 8;
    JOURNEY_CHECK(ok); // trainer25 entry
    // Original-fight loss: defeat recovery returns home and commits
    // nothing; walking back and facing the captain retries the same fight.
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 88, 10});
    worldFrame(0, 0);
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
         !getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // trainer25 loss commits nothing
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // trainer25 loss say closed
    ok = walk(Direction::UP, 2) && walkTrail() && walk(Direction::LEFT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // trainer25 loss return board
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer25 loss return crossing
    rngSeed(MISS_SEED);
    ok = walk(Direction::LEFT, 2) && walk(Direction::DOWN, 5);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 79) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer25 loss return captain
    face(Direction::DOWN);
    ok = greetTrainer<pressA>() &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 88 &&
         battleSession().state().active[1].id == 43 &&
         battleSession().state().active[1].level == 8;
    JOURNEY_CHECK(ok); // trainer25 retry entry
    const uint8_t records25 = occupiedRecords();
    StoreRecord exp25Before = {};
    storeRead(storePartySlot(0), exp25Before);
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 88, 10});
    worldFrame(0, 0);
    StoreRecord exp25After = {};
    storeRead(storePartySlot(0), exp25After);
    ok = getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(36, 79) && dialogMenu.peek() &&
         occupiedRecords() == records25 &&
         exp25After.exp == exp25Before.exp && exp25After.id == exp25Before.id &&
         player.coins == 17;
    JOURNEY_CHECK(ok); // trainer25 win sets shellstone only
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // bay cleared closed
    face(Direction::DOWN);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(36, 79) && dialogMenu.peek() &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         occupiedRecords() == records25;
    JOURNEY_CHECK(ok); // boss25 repeat cleared safe
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // clear line closed

    // --- explicit SAVE on Bay shore, full v7 state + reboot/reload ---------
    const uint8_t bayHP = static_cast<uint8_t>(player.party[0].hp - 4);
    player.creatureHPs[0] = bayHP;
    player.coins = 42;
    ok = menuSave();
    SaveFile &bay = saveState;
    uint8_t bayWire[64] = {};
    ok &= saveFileLoad(bay);
    wireBytes(bay, bayWire);
    ok &= bayWire[0] == 36 && bayWire[1] == 79 &&
          bayWire[2] == 0x1B && bayWire[4] == 0x10 && bayWire[8] == 0x25 &&
          bayWire[9] == 12 && bayWire[10] != 255 &&
          bayWire[13] == bayHP &&
          bayWire[27 + LURE_ITEM] == 1 &&
          bayWire[63] == 42;
    JOURNEY_CHECK(ok); // Bay save v7 offsets
    ok = rebootLoad();
    StoreRecord bayStarter = {};
    ok &= WorldEngine::location() == at(36, 79) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.creatureHPs[0] == bayHP && player.coins == 42 &&
          LureStation::active() && LureStation::activeSite() == 1 &&
          LureStation::activeLure() == LURE_ITEM &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == LURE_ITEM &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               LURE_ITEM) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        LURE_ITEM) == 0 &&
          storeRead(storePartySlot(0), bayStarter) && bayStarter.id == 0;
    JOURNEY_CHECK(ok); // Bay reboot restores v7
    return bayHP;
}

inline void test_shellstone_journey(FxTest &test) {
    bool ok = true;
    const uint8_t bayHP = setup_through_bay_reboot(test);
    (void)ok;
    player.creatureHPs[0] = bayHP; // undo defeat-recovery heal for Bay tail checks
    // Inspect the actual packed ground on both approaches to the Bay.
    auto packedWord = [](uint8_t x, uint8_t y) -> uint16_t {
        const uint32_t offset =
            (static_cast<uint32_t>(y) * 256u + x) * 2u;
        return ReadFXu16(raw_map_data + static_cast<uint24_t>(offset));
    };
    auto packedWalkable = [&](uint8_t x, uint8_t y) -> bool {
        return TileProps::hasTileProp(packedWord(x, y), TileProps::PROP_WALKABLE);
    };
    auto packedSafeWalkable = [&](uint8_t x, uint8_t y) -> bool {
        const uint16_t word = packedWord(x, y);
        return TileProps::hasTileProp(word, TileProps::PROP_WALKABLE) &&
               !TileProps::hasTileProp(word, TileProps::PROP_ENCOUNTER);
    };
    JOURNEY_CHECK(packedSafeWalkable(41, 74) && !packedWalkable(40, 74) &&
                  packedSafeWalkable(39, 74)); // no walking over bridge
    JOURNEY_CHECK(packedSafeWalkable(68, 76) &&
                  TileProps::hasTileProp(packedWord(67, 76), TileProps::PROP_ENCOUNTER) &&
                  packedSafeWalkable(36, 78) &&
                  TileProps::hasTileProp(packedWord(36, 79), TileProps::PROP_ENCOUNTER)); // Trail and Bay grass edges
    bool frontierOk = packedSafeWalkable(28, 37) && packedSafeWalkable(28, 34) &&
                      packedSafeWalkable(28, 35) && packedSafeWalkable(28, 38);
    for (uint8_t x = 16; x < 40; ++x)
        frontierOk &= !packedWalkable(x, 36);
    JOURNEY_CHECK(frontierOk); // Huskfield crossing sealed

    ok = walk(Direction::UP, 5) && walk(Direction::RIGHT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(39, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // return tile reached
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(42, 74) && !dialogMenu.peek();
    ok &= getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          LureStation::activeSite() == 1 &&
          LureStation::activeSteps() == 12 &&
          LureStation::boxFrameForSite(1) == 7 &&
          player.creatureHPs[0] == bayHP && player.coins == 42 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               LURE_ITEM) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        LURE_ITEM) == 0 &&
          item::heldLure() == LURE_ITEM;
    JOURNEY_CHECK(ok); // ungated return preserves state

    gameState.playerLocation = at(79, 76);
    JOURNEY_CHECK(menuSave() && rebootLoad() && gameState.playerLocation == at(79, 76));

    test.report(F("test_shellstone_journey"));
}

} // namespace shellstone_journey_detail
