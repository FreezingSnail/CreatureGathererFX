#pragma once
// Open Bay journey using production movement, packed map and flash saves.
// Enter real battles, then feed the outcomes back to the world engine.
#include "src/engine/menu/CollectionMenu.hpp"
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
constexpr uint8_t LURE_ITEM = 5;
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

void wireBytes(const SaveFile &snap, uint8_t *wire) {
    saveFileEncode(snap, 0, wire, offsetof(SaveFile, progress));
}

#include "journey_routes.hpp"

// From the bridge, go around the west side of the club facade.
bool walkToBayClub() {
    rngSeed(MISS_SEED);
    return walk(Direction::LEFT, 7) && walk(Direction::DOWN, 5) &&
           walk(Direction::RIGHT, 3) && walk(Direction::DOWN, 2) &&
           walk(Direction::RIGHT, 2);
}

inline void freshStarter(FxTest &test, uint8_t choice) {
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
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1 &&
          getFlagById(gameState, flag_gift);
    pressA();
    pressA();
    JOURNEY_CHECK(ok); // guide gift
    pressA();
    JOURNEY_CHECK(dialogMenu.peek()); // gift page2
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // gift closed

    // --- box starter acquired on foot -------------------------------------
    for (uint8_t frame = 0; frame < 35; ++frame) {
        drawMapFast(worldState());
        worldFrame(0, 0);
    }
    ok = gameState.playerLocation == at(83,76) && walk(Direction::UP,3);
    face(Direction::UP);
    ok &= walk(Direction::UP,1) && gameState.playerLocation == at(35,98);
    JOURNEY_CHECK(ok); // enter the partner house
    face(Direction::UP);
    ok = pressA() && LureZone::pickerOpen() && !player.party[0].occupied() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1;
    JOURNEY_CHECK(ok); // starter picker
    menuEdge(A_BUTTON); // preview
    ok = LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1;
    JOURNEY_CHECK(ok); // starter preview free
    for (uint8_t row = 0; row < choice; ++row) menuEdge(DOWN_BUTTON);
    menuEdge(A_BUTTON); // confirm
    ok = LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 1;
    JOURNEY_CHECK(ok); // starter confirm free
    menuEdge(A_BUTTON); // commit
    JOURNEY_CHECK(collectionMenuWorldPage() == CollectionPage::Joined);
    worldFrame(A_BUTTON, 0);
    JOURNEY_CHECK(collectionMenuWorldPage() == CollectionPage::Joined && occupiedRecords() == 1);
    JOURNEY_CHECK(pressA() && dialogMenu.peek());
    ok = !LureZone::pickerOpen() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 2) == 0 &&
         getFlagById(gameState, flag_started) && player.party[0].occupied() &&
         static_cast<uint8_t>(player.party[0].id) == choice * 3 &&
         player.party[0].level == 3 &&
         player.creatureHPs[0] == player.party[0].hp && dialogMenu.peek() &&
         occupiedRecords() == 1;
    JOURNEY_CHECK(ok); // starter installed
    pressA();
    ok = dialogMenu.peek();
    pressA();
    ok &= !dialogMenu.peek();
    JOURNEY_CHECK(ok); // chosen pages closed

    face(Direction::DOWN);
    JOURNEY_CHECK(walk(Direction::DOWN,1) && gameState.playerLocation == at(83,73));
}

inline uint8_t setup_through_bay_reboot(FxTest &test) {
    freshStarter(test, 0);
    bool ok = true;
    ok &= walk(Direction::DOWN,3) && walk(Direction::LEFT,15);
    JOURNEY_CHECK(ok && gameState.playerLocation == at(68,76)); // ordinary meadow station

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
    ok = enterClub(20) && greetTrainer<pressA>() &&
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
         gameState.playerLocation == at(191, 19) && dialogMenu.peek() &&
         occupiedRecords() == records24 &&
         exp24After.exp == exp24Before.exp && exp24After.id == exp24Before.id;
    JOURNEY_CHECK(ok); // trainer24 win sets beta only
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // ending closed
    face(Direction::UP);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 19) && dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // boss24 repeat safe
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // boss24 reminder closed
    JOURNEY_CHECK(leaveClub(20, 44, 74));

    // --- explicit SAVE on A1 shore, v15 offsets + reboot/reload -------------
    const uint8_t townHP = static_cast<uint8_t>(player.party[0].hp - 2);
    player.creatureHPs[0] = townHP;
    player.coins = 17;
    ok = menuSave();
    SaveFile &town = saveState;
    uint8_t townWire[86] = {};
    ok &= saveFileLoad(town);
    wireBytes(town, townWire);
    ok &= townWire[0] == 44 && townWire[1] == 74 &&
          townWire[2] == 0x0B && townWire[24] == 0 &&
          townWire[25] == 1 && townWire[32] != 255 &&
          townWire[35] == townHP && townWire[38] == 1 &&
          townWire[85] == 17;
    JOURNEY_CHECK(ok); // town save v15 offsets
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
    JOURNEY_CHECK(ok); // town reboot restores v15

    // After victory the bridge works with directional input alone.
    ok = walk(Direction::LEFT, 3) && gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // board reachable
    worldFrame(A_BUTTON, 0); // held A is not a fresh edge
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(41, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // board ignores held A
    ok = walk(Direction::LEFT, 3) && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // cross without A
    pressA();
    JOURNEY_CHECK(gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(38, 74) &&
                  !dialogMenu.peek()); // arrival has no trigger

    // --- Bay clue sign and immediate box session ----------------------------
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
         followJourney(SHELLSTONE_BOX_PATH) &&
         gameState.playerLocation == at(32, 63);
    face(Direction::UP);
    ok &= pressA() && LureZone::pickerOpen() && !LureStation::active() &&
          item::inventorySpendableCount(player.inventory,
                                        item::ItemKind::Lure, LURE_ITEM) == 1;
    JOURNEY_CHECK(ok); // site1 picker
    menuEdge(A_BUTTON); // selecting a compatible lure enters Reveal
    ok = !LureZone::pickerOpen() && LureStation::active() &&
         LureStation::activeSite() == 1 &&
         LureStation::activeLure() == LURE_ITEM &&
         LureStation::boxFrameForSite(1) == 4 &&
         LureStation::boxFrameForSite(0) == 4 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              LURE_ITEM) == 1 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       LURE_ITEM) == 0 &&
         item::heldLure() == LURE_ITEM;
    ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Reveal);
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok &= s0 == 6 && s1 == 40 && s2 == 17 &&
          n0 != 0 && n1 != 0 && n2 != 0 &&
          gameState.playerLocation == at(32, 63);
    JOURNEY_CHECK(ok); // immediate site1 offers [6,40,17]
    menuEdge(B_BUTTON); // cancel the transient session
    ok = !LureStation::openOverlay() && !LureStation::active() &&
         item::heldLure() == LureStation::LURE_NONE &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              LURE_ITEM) == 1;
    JOURNEY_CHECK(ok); // cancellation returns lure; no walking timer

    // --- safe bank + tidal pool wild battle, defeat recovery --------------
    ok = followJourney(BAY_FLATS);
    rngSeed(HIT_SEED);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(29, 80) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // safe bank to tidal pool
    const uint8_t recordsBeforeLoss = occupiedRecords();
    StoreRecord beforeLoss = {};
    storeRead(storePartySlot(0), beforeLoss);
    walk(Direction::LEFT, 1); // wild tile just west of the safe bank
    const battle::BattleState &wild = battleSession().state();
    ok = gameState.state == GameState_t::BATTLE &&
         gameState.playerLocation == at(28, 80) && battleSession().isActive() &&
         !wild.trainer && wild.gatherable && wild.active[1].level >= 4 &&
         wild.active[1].level <= 6 &&
         (wild.active[1].id == 40 || wild.active[1].id == 86 ||
          wild.active[1].id == 42 || wild.active[1].id == 3 ||
          wild.active[1].id == 44 || wild.active[1].id == 41 ||
          wild.active[1].id == 89 || wild.active[1].id == 43);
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
                                       LURE_ITEM) == 1 &&
         !LureStation::active() &&
         item::heldLure() == LureStation::LURE_NONE &&
         occupiedRecords() == recordsBeforeLoss &&
         afterLoss.exp == beforeLoss.exp && afterLoss.id == beforeLoss.id;
    JOURNEY_CHECK(ok); // defeat recovery beta start no reward
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
                  gameState.playerLocation == at(78, 76)); // defeat say closed

    // Return from defeat via the same trail and unlocked crossing.
    ok = walk(Direction::LEFT, 10) && walkTrail() && walk(Direction::LEFT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // re-cross board
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // second crossing quiet
    ok = walkToBayClub();
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(36, 81) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // Bay grass to captain 25
    // Locked hint: facing the trial stairs before the Signal Bell rings shows
    // the lighthouse hint and starts no battle (biug.9 regression leg).
    ok = enterLobby(36) && pressA() && gameState.playerLocation == at(36, 10);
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
    JOURNEY_CHECK(completeObjective(36, flag_signal_bell, BELL_WALK)); // Signal bell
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
    WorldEngine::queueBattleResult({GLOBAL_DEFEAT, 88, 8});
    worldFrame(0, 0);
    ok = gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(78, 76) && dialogMenu.peek() &&
         !getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // trainer25 loss commits nothing
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // trainer25 loss say closed
    ok = walk(Direction::LEFT, 10) && walkTrail() && walk(Direction::LEFT, 3);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(41, 74);
    JOURNEY_CHECK(ok); // trainer25 loss return board
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(38, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer25 loss return crossing
    ok = walkToBayClub();
    ok &= gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(36, 81) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer25 loss return captain
    ok = enterClub(36) && greetTrainer<pressA>() &&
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
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 88, 13});
    worldFrame(0, 0);
    StoreRecord exp25After = {};
    storeRead(storePartySlot(0), exp25After);
    ok = getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 35) && dialogMenu.peek() &&
         occupiedRecords() == records25 &&
         exp25After.exp == exp25Before.exp && exp25After.id == exp25Before.id &&
         player.coins == 17;
    JOURNEY_CHECK(ok); // trainer25 win sets shellstone only
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // bay cleared closed
    face(Direction::UP);
    ok = pressA() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(191, 35) && dialogMenu.peek() &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         occupiedRecords() == records25;
    JOURNEY_CHECK(ok); // boss25 repeat cleared safe
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek()); // clear line closed
    JOURNEY_CHECK(leaveClub(36, 36, 81));

    // --- explicit SAVE on Bay shore, full v15 state + reboot/reload ---------
    const uint8_t bayHP = static_cast<uint8_t>(player.party[0].hp - 4);
    player.creatureHPs[0] = bayHP;
    player.coins = 42;
    ok = menuSave();
    SaveFile &bay = saveState;
    uint8_t bayWire[86] = {};
    ok &= saveFileLoad(bay);
    wireBytes(bay, bayWire);
    ok &= bayWire[0] == 36 && bayWire[1] == 81 &&
          bayWire[2] == 0x1B && bayWire[4] == 0x10 && bayWire[24] == 0 &&
          bayWire[25] == 1 && bayWire[32] != 255 &&
          bayWire[35] == bayHP &&
          bayWire[49 + LURE_ITEM] == 1 &&
          bayWire[85] == 42;
    JOURNEY_CHECK(ok); // Bay save v15 offsets
    ok = rebootLoad();
    StoreRecord bayStarter = {};
    ok &= WorldEngine::location() == at(36, 81) &&
          getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_gift) &&
          getFlagById(gameState, flag_started) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          player.party[0].occupied() && player.party[0].id == 0 &&
          player.creatureHPs[0] == bayHP && player.coins == 42 &&
          !LureStation::active() &&
          static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Empty) &&
          LureStation::boxFrameForSite(1) == 4 &&
          LureStation::boxFrameForSite(0) == 4 &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               LURE_ITEM) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        LURE_ITEM) == 1 &&
          storeRead(storePartySlot(0), bayStarter) && bayStarter.id == 0;
    JOURNEY_CHECK(ok); // reload restores inventory with no active visit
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
                  packedSafeWalkable(39, 74)); // raw bridge is closed until resolved
    JOURNEY_CHECK(packedSafeWalkable(68, 76) &&
                  TileProps::hasTileProp(packedWord(67, 76), TileProps::PROP_ENCOUNTER) &&
                  packedSafeWalkable(29, 80) &&
                  TileProps::hasTileProp(packedWord(28, 80), TileProps::PROP_ENCOUNTER)); // Trail and Bay grass edges
    bool frontierOk = packedSafeWalkable(28, 37) && packedSafeWalkable(28, 34) &&
                      packedSafeWalkable(28, 35) && packedSafeWalkable(28, 38);
    for (uint8_t x = 16; x < 40; ++x)
        frontierOk &= !packedWalkable(x, 36);
    JOURNEY_CHECK(frontierOk); // Huskfield crossing sealed in raw data

    rngSeed(MISS_SEED);
    ok = walk(Direction::LEFT, 2) && walk(Direction::UP, 2) &&
         walk(Direction::LEFT, 3) && walk(Direction::UP, 5) &&
         walk(Direction::RIGHT, 8);
    ok &= gameState.state == GameState_t::WORLD &&
          gameState.playerLocation == at(39, 74) && !dialogMenu.peek();
    JOURNEY_CHECK(ok); // return tile reached
    ok = walk(Direction::RIGHT, 3) && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(42, 74) && !dialogMenu.peek();
    ok &= getFlagById(gameState, flag_beta_complete) &&
          getFlagById(gameState, flag_shellstone_complete) &&
          !LureStation::active() &&
          player.creatureHPs[0] == bayHP && player.coins == 42 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               LURE_ITEM) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        LURE_ITEM) == 1 &&
          item::heldLure() == LureStation::LURE_NONE;
    JOURNEY_CHECK(ok); // ungated return has no held lure

    gameState.playerLocation = at(79, 76);
    JOURNEY_CHECK(menuSave() && rebootLoad() && gameState.playerLocation == at(79, 76));

    // Walk both house-to-lookout paths, then reverse the walk and leave
    // through the southeast door. Start each leg on the exterior approach.
    for (uint8_t house = 0; house < 2; ++house) {
        const uint8_t door = house ? 27 : 63;
        const uint8_t arrival = house ? 27 : 11;
        gameState.playerLocation = at(door, 73);
        WorldEngine::init(worldState());
        drawMapFast(worldState());
        face(Direction::UP);
        ok = walk(Direction::UP, 1) && gameState.playerLocation == at(arrival, 177);
        ok &= walk(Direction::RIGHT, 8) && walk(Direction::UP, 3);
        face(Direction::UP);
        ok &= pressA() && dialogMenu.peek();
        while (dialogMenu.peek()) pressA();
        ok &= walk(Direction::DOWN, 3);
        face(Direction::DOWN);
        const uint8_t before = player.inventory.lures[0];
        ok &= pressA() && dialogMenu.peek();
        while (dialogMenu.peek()) pressA();
        if (house) {
            ok &= player.inventory.lures[0] == before + 1 && menuSave() && rebootLoad();
            face(Direction::DOWN);
            ok &= pressA() && dialogMenu.peek();
            while (dialogMenu.peek()) pressA();
            ok &= player.inventory.lures[0] == before + 1;
        }
        ok &= walk(Direction::LEFT, 8) && walk(Direction::RIGHT, 2) && walk(Direction::DOWN, 1);
        face(Direction::DOWN);
        ok &= walk(Direction::DOWN, 1) && gameState.playerLocation == at(door, 73);
        JOURNEY_CHECK(ok);
    }
    test.report(F("test_shellstone_journey"));
}

} // namespace shellstone_journey_detail
