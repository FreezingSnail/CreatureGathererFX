#pragma once
// Open Bay journey using production movement, packed map and flash saves.
// Enter real battles, then feed the outcomes back to the world engine.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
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
    menuEdge(B_BUTTON); // open root menu
    menuEdge(DOWN_BUTTON);
    menuEdge(DOWN_BUTTON); // BAG -> COLLECTION -> SAVE
    menuEdge(A_BUTTON);    // closes menu and starts WORLD checkpoint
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

void wireBytes(const SaveFile &snap, uint8_t *wire) {
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
}

inline void test_shellstone_journey(FxTest &test) {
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
          getFlagById(gameState, flag_coast) &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          !player.party[0].occupied() && !player.party[1].occupied() &&
          !player.party[2].occupied() && dialogMenu.peek() &&
          !getFlagById(gameState, flag_gift) &&
          !getFlagById(gameState, flag_started) &&
          !getFlagById(gameState, flag_beta_complete) &&
          !getFlagById(gameState, flag_shellstone_complete);
    test.expectEq(ok, true, F("clean boot empty"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("start cue closed"));

    ok = walk(Direction::RIGHT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(81, 76);
    test.expectEq(ok, true, F("walk to guide"));
    face(Direction::DOWN);
    ok = pressA() && dialogMenu.peek();
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1 &&
          getFlagById(gameState, flag_gift);
    test.expectEq(ok, true, F("guide gift"));
    pressA();
    test.expectEq(dialogMenu.peek(), true, F("gift page2"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("gift closed"));

    // --- box starter acquired on foot -------------------------------------
    ok = walk(Direction::LEFT, 3) && walk(Direction::UP, 2);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(78, 74);
    test.expectEq(ok, true, F("walk to box"));
    face(Direction::UP);
    ok = pressA() && LureZone::pickerOpen() && !player.party[0].occupied() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    test.expectEq(ok, true, F("starter picker"));
    menuEdge(A_BUTTON); // preview
    ok = LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    test.expectEq(ok, true, F("starter preview free"));
    menuEdge(A_BUTTON); // confirm
    ok = LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 1;
    test.expectEq(ok, true, F("starter confirm free"));
    menuEdge(A_BUTTON); // commit
    ok = !LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 1) == 0 &&
         getFlagById(gameState, flag_started) && player.party[0].occupied() &&
         static_cast<uint8_t>(player.party[0].id) == 0 &&
         player.party[0].level == 3 &&
         player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek() &&
         occupiedRecords() == 1;
    test.expectEq(ok, true, F("starter installed"));
    pressA();
    ok = dialogMenu.peek();
    pressA();
    ok &= !dialogMenu.peek();
    test.expectEq(ok, true, F("chosen pages closed"));

    // Walk through the grass with a fixed sequence of missed rolls.
    ok = walkTrail();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(44, 74) &&
          !getFlagById(gameState, flag_beta_complete);
    test.expectEq(ok, true, F("Trail to captain"));
    ok = walk(Direction::LEFT, 3) && pressA() && dialogMenu.peek() &&
         gameState.playerLocation == at(41, 74);
    pressA();
    ok &= !dialogMenu.peek() && walk(Direction::RIGHT, 3);
    test.expectEq(ok, true, F("bridge locked before win"));
    face(Direction::UP);
    pressA(); // enters trainer battle (state leaves WORLD)
    ok = gameState.state == GameState_t::BATTLE &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 24 &&
         battleSession().state().active[1].id == 31 &&
         battleSession().state().active[1].level == 8;
    test.expectEq(ok, true, F("trainer24 entry"));
    const uint8_t records24 = occupiedRecords();
    StoreRecord exp24Before = {};
    storeRead(storePartySlot(0), exp24Before);
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 24, 8});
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
    test.expectEq(ok, true, F("trainer24 win sets beta only"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("ending closed"));
    face(Direction::UP);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(44, 74) && dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete);
    test.expectEq(ok, true, F("boss24 repeat safe"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("boss24 reminder closed"));

    // --- explicit SAVE on A1 shore, v3 offsets + reboot/reload -------------
    const uint8_t townHP = static_cast<uint8_t>(player.party[0].hp - 2);
    player.creatureHPs[0] = townHP;
    player.coins = 17;
    ok = menuSave();
    SaveFile town = {};
    uint8_t townWire[SAVE_SNAPSHOT_BYTES] = {};
    ok &= saveFileLoad(town);
    wireBytes(town, townWire);
    ok &= townWire[0] == 44 && townWire[1] == 74 &&
          townWire[2] == 0x17 && townWire[8] == 0 &&
          townWire[9] == 0 && townWire[10] != 255 &&
          townWire[13] == townHP && townWire[16] == 0 &&
          townWire[26] == plants.ticker && townWire[26] != 0 &&
          townWire[63] == 17;
    test.expectEq(ok, true, F("town save v3 offsets"));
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
          !LureStation::active() && plants.plantStages.getStage(0) == 0 &&
          plants.plantStages.getStage(1) == 0 &&
          storeRead(storePartySlot(0), townStarter) && townStarter.id == 0;
    test.expectEq(ok, true, F("town reboot restores v3"));

    // The bridge requires a new press after the Trail victory.
    ok = walk(Direction::LEFT, 3) && gameState.playerLocation == at(41, 74);
    test.expectEq(ok, true, F("board reachable"));
    worldFrame(A_BUTTON, 0); // held A is not a fresh edge
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(41, 74) && !dialogMenu.peek();
    test.expectEq(ok, true, F("board ignores held A"));
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    test.expectEq(ok, true, F("gated crossing quiet"));
    pressA();
    test.expectEq(gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(38, 74) &&
                  !dialogMenu.peek(), true, F("arrival has no trigger"));

    // --- Bay safe walk, plot 1 -> item 4, site 1 offer/reservation/ready ---
    rngSeed(HIT_SEED);
    ok = walk(Direction::LEFT, 3) && walk(Direction::DOWN, 2) &&
         walk(Direction::LEFT, 3) && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(32, 76) && !dialogMenu.peek();
    test.expectEq(ok, true, F("Bay safe approach"));
    face(Direction::UP);
    ok &= pressA() && plants.plantStages.getStage(1) == 1 &&
          plants.plantStages.getStage(0) == 0 && dialogMenu.peek();
    test.expectEq(ok, true, F("Bay plant plot1"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("growing dismissed"));
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * 2; ++tick)
        plants.tick();
    test.expectEq(plants.plantStages.getStage(1) == 3, true,
                  F("Bay plot mature"));
    face(Direction::UP);
    ok = pressA() && plants.plantStages.getStage(1) == 1 &&
         plants.plantStages.getStage(0) == 0 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              LURE_ITEM) == 1 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM) == 1 &&
         dialogMenu.peek();
    test.expectEq(ok, true, F("Bay harvest item4"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("lure picked closed"));

    ok = walk(Direction::LEFT, 2) &&
         gameState.playerLocation == at(30, 76);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active() &&
          item::inventorySpendableCount(player.inventory,
                                        item::ItemKind::Lure, LURE_ITEM) == 1;
    test.expectEq(ok, true, F("site1 offer picker"));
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
    test.expectEq(ok, true, F("site1 reservation"));
    ok = true;
    for (uint8_t i = 0; i < 6; ++i) {
        ok &= walk(Direction::RIGHT, 1) && walk(Direction::LEFT, 1);
        if (i == 2) {
            test.expectEq(LureStation::activeSteps() == 6 &&
                          LureStation::boxFrameForSite(1) == 6 &&
                          LureStation::boxFrameForSite(0) == 4,
                          true, F("6 steps shows tracks only"));
        }
    }
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(30, 76) &&
          LureStation::activeSteps() == 12 &&
          static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4;
    test.expectEq(ok, true, F("site1 ready in 12 steps"));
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
    test.expectEq(ok, true, F("site1 offers [6,40,17]"));
    menuEdge(B_BUTTON); // close reveal, keep the active visit
    test.expectEq(!LureStation::openOverlay() && LureStation::active(), true,
                  F("site1 visit kept"));

    // --- safe bank + tidal pool wild battle, defeat recovery --------------
    rngSeed(HIT_SEED);
    ok = walk(Direction::RIGHT, 6) && walk(Direction::DOWN, 2);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 78) && !dialogMenu.peek();
    test.expectEq(ok, true, F("safe bank to tidal pool"));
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
    test.expectEq(ok, true, F("tidal pool wild battle"));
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
    test.expectEq(ok, true, F("defeat recovery beta start no reward"));
    pressA();
    test.expectEq(!dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(78, 76), true,
                  F("defeat say closed"));

    // Return from defeat via the same trail and unlocked crossing.
    ok = walk(Direction::UP, 2) && walkTrail() && walk(Direction::LEFT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(41, 74);
    test.expectEq(ok, true, F("re-cross board"));
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    test.expectEq(ok, true, F("second crossing quiet"));
    rngSeed(MISS_SEED);
    ok = walk(Direction::LEFT, 2) && walk(Direction::DOWN, 5);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 79) && !dialogMenu.peek();
    test.expectEq(ok, true, F("Bay grass to captain 25"));
    face(Direction::DOWN);
    pressA(); // enters trainer battle (state leaves WORLD)
    ok = gameState.state == GameState_t::BATTLE &&
         battleSession().isActive() && battleSession().state().trainer &&
         battleSession().state().trainerId == 25 &&
         battleSession().state().active[1].id == 8 &&
         battleSession().state().active[1].level == 10;
    test.expectEq(ok, true, F("trainer25 entry"));
    const uint8_t records25 = occupiedRecords();
    StoreRecord exp25Before = {};
    storeRead(storePartySlot(0), exp25Before);
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 25, 10});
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
    test.expectEq(ok, true, F("trainer25 win sets shellstone only"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("bay cleared closed"));
    face(Direction::DOWN);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(36, 79) && dialogMenu.peek() &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         occupiedRecords() == records25;
    test.expectEq(ok, true, F("boss25 repeat cleared safe"));
    pressA();
    test.expectEq(!dialogMenu.peek(), true, F("clear line closed"));

    // --- explicit SAVE on Bay shore, full v3 state + reboot/reload ---------
    const uint8_t bayHP = static_cast<uint8_t>(player.party[0].hp - 4);
    player.creatureHPs[0] = bayHP;
    player.coins = 42;
    // The walk back from town after defeat crosses a growth tick.
    test.expectEq(plants.plantStages.getStage(1), 2, F("return advances crop"));
    const uint8_t savedTicker = plants.ticker;
    ok = menuSave();
    SaveFile bay = {};
    uint8_t bayWire[SAVE_SNAPSHOT_BYTES] = {};
    ok &= saveFileLoad(bay);
    wireBytes(bay, bayWire);
    ok &= bayWire[0] == 36 && bayWire[1] == 79 &&
          bayWire[2] == 0x37 && bayWire[8] == 0x25 &&
          bayWire[9] == 12 && bayWire[10] != 255 &&
          bayWire[13] == bayHP && bayWire[16] == 0x08 &&
          bayWire[26] == savedTicker && bayWire[27 + LURE_ITEM] == 1 &&
          bayWire[63] == 42;
    test.expectEq(ok, true, F("Bay save v3 offsets"));
    ok = rebootLoad();
    StoreRecord bayStarter = {};
    ok &= WorldEngine::location() == at(36, 79) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.creatureHPs[0] == bayHP && player.coins == 42 &&
          plants.plantStages.getStage(0) == 0 &&
          plants.plantStages.getStage(1) == 2 &&
          plants.ticker == savedTicker &&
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
    test.expectEq(ok, true, F("Bay reboot restores v3"));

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
    test.expectEq(packedSafeWalkable(41, 74) && !packedWalkable(40, 74) &&
                  packedSafeWalkable(39, 74), true, F("no walking over bridge"));
    test.expectEq(packedSafeWalkable(68, 76) &&
                  TileProps::hasTileProp(packedWord(67, 76), TileProps::PROP_ENCOUNTER) &&
                  packedSafeWalkable(36, 78) &&
                  TileProps::hasTileProp(packedWord(36, 79), TileProps::PROP_ENCOUNTER),
                  true, F("Trail and Bay grass edges"));
    bool frontierOk = packedSafeWalkable(28, 37) && packedSafeWalkable(28, 34) &&
                      packedSafeWalkable(28, 35) && packedSafeWalkable(28, 38);
    for (uint8_t x = 16; x < 40; ++x)
        frontierOk &= !packedWalkable(x, 36);
    test.expectEq(frontierOk, true, F("Huskfield crossing sealed"));

    ok = walk(Direction::UP, 5) && walk(Direction::RIGHT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(39, 74) && !dialogMenu.peek();
    test.expectEq(ok, true, F("return tile reached"));
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(42, 74) && !dialogMenu.peek();
    ok &= getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          LureStation::activeSite() == 1 &&
          LureStation::activeSteps() == 12 &&
          LureStation::boxFrameForSite(1) == 7 &&
          plants.plantStages.getStage(1) != 0 &&
          player.creatureHPs[0] == bayHP && player.coins == 42 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               LURE_ITEM) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        LURE_ITEM) == 0 &&
          item::heldLure() == LURE_ITEM;
    test.expectEq(ok, true, F("ungated return preserves state"));

    // Commit a v3 checkpoint with the pre-coast marker and old coordinates.
    gameState.playerLocation = at(12, 4);
    clearFlagById(gameState, flag_coast);
    ok = menuSave() && rebootLoad() && gameState.playerLocation == at(78, 76) &&
         getFlagById(gameState, flag_coast) && getFlagById(gameState, flag_gift) &&
         getFlagById(gameState, flag_started) &&
         getFlagById(gameState, flag_beta_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         player.party[0].occupied() && player.party[0].id == 0 &&
         player.creatureHPs[0] == bayHP && player.coins == 42 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, LURE_ITEM) == 1 &&
         item::heldLure() == LURE_ITEM;
    test.expectEq(ok, true, F("pre-coast save moves to town"));
    ok = walk(Direction::RIGHT, 1) && menuSave() && rebootLoad() &&
         gameState.playerLocation == at(79, 76) && getFlagById(gameState, flag_coast);
    test.expectEq(ok, true, F("next checkpoint keeps tile"));

    test.report(F("test_shellstone_journey"));
}

} // namespace shellstone_journey_detail
