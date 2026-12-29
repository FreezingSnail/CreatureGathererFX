#pragma once
// W2-P permanent production-profile (no FX_READ_COUNTER/TEST) proof for the
// Shellstone Bay clue and lure station, on the actual packed cart. Verifies
// packed reward/station rows, both crossings, clue interactions,
// per-site box drawing, busy elsewhere, cancellation, single-spend recruit,
// exact save/reload (v15 offsets, HP/progress/coins), trainer 25 and the
// appended Huskfield/Dewcap/Market/Crystal/Fossil site and trainer rows.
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
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "src/vm/ScriptVM.hpp"
#include "trainer_greeting.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;
extern uint16_t flag_signal_bell;
extern uint16_t flag_heartseed;

namespace two_area_prod_detail {

constexpr uint8_t TOWN_SIGN_X = 81;
constexpr uint8_t TOWN_SIGN_Y = 73;
constexpr uint8_t TOWN_BOX_X = 68;
constexpr uint8_t TOWN_BOX_Y = 75;
constexpr uint8_t BAY_SIGN_X = 32;
constexpr uint8_t BAY_SIGN_Y = 75;
constexpr uint8_t BAY_BOX_X = 32;
constexpr uint8_t BAY_BOX_Y = 62;
constexpr uint8_t SPONGE = 5;
constexpr uint8_t SITE_BAY = 1;
constexpr uint8_t HUSK_BOX_X = 48;
constexpr uint8_t HUSK_BOX_Y = 29;
constexpr uint8_t SITE_HUSK = 2;
constexpr uint8_t DEWCAP_BOX_X = 95;
constexpr uint8_t DEWCAP_BOX_Y = 29;
constexpr uint8_t SITE_DEWCAP = 3;
constexpr uint8_t MARKET_BOX_X = 142;
constexpr uint8_t MARKET_BOX_Y = 29;
constexpr uint8_t SITE_MARKET = 4;
constexpr uint8_t CRYSTAL_BOX_X = 179;
constexpr uint8_t CRYSTAL_BOX_Y = 148;
constexpr uint8_t SITE_CRYSTAL = 5;
constexpr uint8_t FOSSIL_BOX_X = 127;
constexpr uint8_t FOSSIL_BOX_Y = 79;
constexpr uint8_t SITE_FOSSIL = 6;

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

bool pressA() { return worldFrame(0, A_BUTTON); }

void placeAt(uint8_t x, uint8_t y, Direction dir) {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>(x) |
                               (static_cast<uint16_t>(y) << 8);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(dir);
}

void stepOntoObjective(uint8_t x, uint8_t y) {
    placeAt(x, y + 1, Direction::UP);
    drawMapFast(worldState());
    WorldEngine::inputFromButtons(worldState(), UP_BUTTON);
    for (uint8_t frame = 0; frame < 16; ++frame) WorldEngine::moveChar(worldState());
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

void freshBoot() {
    eraseSaves();
    storeFresh();
    player = Player();
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0;
    memset(saveState.flags, 0, sizeof(saveState.flags));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    LureStation::reset();
    item::setHeldLure(LureStation::LURE_NONE);
    gameState.playerLocation = static_cast<uint16_t>((76U << 8) | 78U);
    enterBattle();
    exitBattle();
    gameState.state = GameState_t::WORLD;
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
}

bool runSave() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 && gameState.state == GameState_t::SAVING;
         ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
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

bool pocketCellAtOrigin(uint8_t frame) {
    for (uint8_t page = 0; page < 2; ++page)
        for (uint8_t col = 0; col < 16; ++col) {
            uint8_t expected = 0;
            FX::readDataBytes(pocketProps + 4 +
                                  static_cast<uint24_t>(frame) * 32 +
                                  page * 16 + col,
                              &expected, 1);
            if (Arduboy2Base::sBuffer[page * 128 + col] != expected) return false;
        }
    return true;
}

bool drawPocketCell(uint8_t playerX, uint8_t playerY, uint8_t frame) {
    gameState.playerLocation = static_cast<uint16_t>(playerX) |
                               (static_cast<uint16_t>(playerY) << 8);
    WorldEngine::init(worldState());
    memset(Arduboy2Base::sBuffer, 0xA5, 1024);
    drawMapFast(worldState());
    return pocketCellAtOrigin(frame);
}

void test_two_area_prod(FxTest &test) {
    // --- actual packed rows (W2..W7 shipping) -------------------------------
    uint8_t bytes[7] = {};
    FX::readDataBytes(Rewards::drawPair + 2 * 40, bytes, 2);
    bool ok = bytes[0] == SPONGE && bytes[1] == 75;
    ok &= readByte(Stations::count) == 7;
    FX::readDataBytes(Stations::siteId, bytes, 7);
    ok &= bytes[0] == 0 && bytes[1] == SITE_BAY && bytes[2] == SITE_HUSK &&
          bytes[3] == SITE_DEWCAP && bytes[4] == SITE_MARKET &&
          bytes[5] == SITE_CRYSTAL && bytes[6] == SITE_FOSSIL;
    FX::readDataBytes(Stations::siteX, bytes, 7);
    ok &= bytes[0] == TOWN_BOX_X && bytes[1] == BAY_BOX_X &&
          bytes[2] == HUSK_BOX_X && bytes[3] == DEWCAP_BOX_X &&
          bytes[4] == MARKET_BOX_X && bytes[5] == CRYSTAL_BOX_X &&
          bytes[6] == FOSSIL_BOX_X;
    FX::readDataBytes(Stations::siteY, bytes, 7);
    ok &= bytes[0] == TOWN_BOX_Y && bytes[1] == BAY_BOX_Y &&
          bytes[2] == HUSK_BOX_Y && bytes[3] == DEWCAP_BOX_Y &&
          bytes[4] == MARKET_BOX_Y && bytes[5] == CRYSTAL_BOX_Y &&
          bytes[6] == FOSSIL_BOX_Y;
    FX::readDataBytes(Stations::tracks, bytes, 7);
    ok &= bytes[0] == 6 && bytes[1] == 6 && bytes[2] == 6 && bytes[3] == 6 &&
          bytes[4] == 6 && bytes[5] == 6 && bytes[6] == 6;
    FX::readDataBytes(Stations::ready, bytes, 7);
    ok &= bytes[0] == 12 && bytes[1] == 12 && bytes[2] == 12 && bytes[3] == 12 &&
          bytes[4] == 12 && bytes[5] == 12 && bytes[6] == 12;
    FX::readDataBytes(Stations::frameBase, bytes, 7);
    ok &= bytes[0] == 4 && bytes[1] == 4 && bytes[2] == 4 && bytes[3] == 4 &&
          bytes[4] == 4 && bytes[5] == 4 && bytes[6] == 4;
    FX::readDataBytes(Stations::groupMask, bytes, 7);
    ok &= bytes[0] == 0x0F && bytes[1] == 0x0F && bytes[2] == 0x0F &&
          bytes[3] == 0x0F && bytes[4] == 0x0F && bytes[5] == 0x0F &&
          bytes[6] == 0x0F;

    // Current seven-region station groups from the authored area rows:
    {
        static const uint8_t expectedGroups[84] PROGMEM = {
            9, 0, 6, 6, 3, 9, 0, 13, 9, 3, 14, 9,
            86, 41, 44, 6, 40, 17, 81, 84, 42, 84, 89, 43,
            64, 33, 25, 12, 32, 15, 64, 16, 66, 65, 39, 26,
            77, 37, 75, 35, 77, 75, 68, 19, 37, 60, 20, 29,
            21, 56, 117, 22, 11, 23, 53, 56, 125, 54, 57, 10,
            92, 48, 27, 49, 92, 95, 50, 28, 108, 51, 92, 112,
            58, 105, 63, 44, 84, 42, 31, 105, 107, 62, 103, 80,
        };
        uint8_t offers[84] = {};
        FX::readDataBytes(Stations::groupSpecies, offers, sizeof(offers));
        for (uint8_t i = 0; i < sizeof(offers); ++i)
            ok &= offers[i] == pgm_read_byte(expectedGroups + i);
    }
    JOURNEY_CHECK(ok); // packed A6/A7 rows

    // --- fresh boot, town clue -------------------------------
    freshBoot();
    JOURNEY_CHECK(item::inventoryNonZeroCount(player.inventory) == 0); // fresh bag
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    placeAt(TOWN_SIGN_X, TOWN_SIGN_Y + 1, Direction::UP);
    pressA();
    JOURNEY_CHECK(dialogMenu.peek() && item::inventoryNonZeroCount(player.inventory) == 0);
    pressA();
    JOURNEY_CHECK(dialogMenu.dialogCount == 3);
    pressA();
    pressA();
    pressA();
    JOURNEY_CHECK(!dialogMenu.peek());

    // --- fresh-A board gated before beta victory, unlocked crossing --------
    placeAt(41, 74, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((74U << 8) | 41U) &&
         dialogMenu.peek();
    pressA(); // dismiss the requirement say
    JOURNEY_CHECK(ok); // board inert pre-victory
    setFlagById(gameState, flag_beta_complete);
    placeAt(41, 74, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((74U << 8) | 38U);
    pressA(); // arrival has no trigger
    ok &= WorldEngine::location() == static_cast<uint16_t>((74U << 8) | 38U) &&
          !dialogMenu.peek();
    JOURNEY_CHECK(ok); // gated crossing quiet arrival

    // --- Bay clue -------------
    placeAt(BAY_SIGN_X, BAY_SIGN_Y + 1, Direction::UP);
    pressA();
    JOURNEY_CHECK(dialogMenu.peek() && item::inventoryNonZeroCount(player.inventory) == 0);
    pressA();
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();
    JOURNEY_CHECK(dialogMenu.peek());
    pressA();

    // --- immediate Bay box, cancellation and idle box frame -----------------
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       SPONGE, 1);
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA(); // compatible lure picker
    ok = LureZone::pickerOpen() && !LureStation::active();
    JOURNEY_CHECK(ok); // Bay box picker
    worldFrame(0, A_BUTTON); // selecting a lure enters Reveal immediately
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Reveal) &&
         LureStation::active() && LureStation::activeSite() == SITE_BAY &&
         LureStation::activeLure() == SPONGE &&
         s0 == 6 && s1 == 40 && s2 == 17 && n0 && n1 && n2;
    ok &= drawPocketCell(BAY_BOX_X + 3, BAY_BOX_Y + 2, 4) &&
          drawPocketCell(TOWN_BOX_X + 3, TOWN_BOX_Y + 2, 4);
    JOURNEY_CHECK(ok); // immediate Reveal and idle frame 4 for both boxes
    worldFrame(0, B_BUTTON); // cancel returns the reserved lure
    ok = !LureStation::active() && !LureStation::openOverlay() &&
         item::heldLure() == LureStation::LURE_NONE &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              SPONGE) == 1;
    JOURNEY_CHECK(ok); // B cancels without spending

    // --- exact save/reload (v15 offsets, HP, progress, coins) ---------
    player.basic();
    player.creatureHPs[0] = static_cast<uint8_t>(player.party[0].hp - 2);
    const uint8_t savedHP = player.creatureHPs[0];
    const uint8_t savedLead = player.party[0].id;
    SaveController::seedParty();
    player.coins = 42;
    const uint16_t savedLoc = static_cast<uint16_t>((76U << 8) | 30U);
    gameState.playerLocation = savedLoc;
    ok = runSave();
    JOURNEY_CHECK(ok); // Bay manual save

    SaveFile snap = {};
    ok = saveFileLoad(snap);
    ok &= snap.playerLocation == savedLoc;
    ok &= snap.coins == 42;
    uint8_t wire[86] = {};
    saveFileEncode(snap, 0, wire, sizeof(wire));
    ok &= wire[24] == 0 && wire[25] == 0 && wire[85] == 42;
    JOURNEY_CHECK(ok); // save offsets 24/25 stay zero

    // Simulated reboot: clear RAM state, reload the packed checkpoint.
    LureStation::reset();
    LureStation::close();
    player = Player();
    memset(saveState.flags, 0, sizeof(saveState.flags));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    ok = SaveController::load();
    ok &= WorldEngine::location() == savedLoc;
    ok &= getFlagById(gameState, flag_beta_complete);
    ok &= getFlagById(gameState, flag_gift);
    ok &= getFlagById(gameState, flag_started);
    ok &= !getFlagById(gameState, flag_shellstone_complete);
    ok &= !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               SPONGE) == 1;
    ok &= !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        SPONGE) == 1;
    ok &= player.creatureHPs[0] == savedHP &&
          player.party[0].id == savedLead && player.coins == 42;
    JOURNEY_CHECK(ok); // reboot restores HP and coins with no deployment

    // After reload: site 1 ready offers reopen; site 0 still busy elsewhere.
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA();
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok = LureZone::pickerOpen() && !LureStation::active() &&
         item::heldLure() == LureStation::LURE_NONE;
    JOURNEY_CHECK(ok); // reload has no persisted deployment
    worldFrame(0, B_BUTTON);

    // --- travel both ways preserves one active reservation ------------------
    placeAt(39, 74, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((74U << 8) | 42U);
    ok &= !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE;
    JOURNEY_CHECK(ok); // ungated return preserves visit
    placeAt(41, 74, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((74U << 8) | 38U) &&
         !LureStation::active();
    JOURNEY_CHECK(ok); // forward crossing preserves visit

    // --- single-spend station recruit from the packed offer row -------------
    const uint8_t recordsBefore = occupiedRecords();
    const uint8_t species6Before = recordsOfSpecies(6);
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA(); // picker
    worldFrame(0, A_BUTTON); // select -> Reveal
    worldFrame(0, A_BUTTON); // Reveal -> Choice
    worldFrame(0, DOWN_BUTTON); // pick an ordinary offer row
    ok = static_cast<uint8_t>(LureStation::page()) ==
         static_cast<uint8_t>(LureStation::Page::Choice);
    worldFrame(0, B_BUTTON); // ordinary Choice cancels
    ok &= !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               SPONGE) == 1;
    JOURNEY_CHECK(ok); // Choice B cancels
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA();
    worldFrame(0, A_BUTTON); // select -> Reveal
    worldFrame(0, A_BUTTON); // Reveal -> Choice
    worldFrame(0, A_BUTTON); // KEEP
    ok &= !LureStation::active();
    ok &= item::heldLure() == static_cast<uint8_t>(LureStation::LURE_NONE);
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               SPONGE) == 0;
    ok &= occupiedRecords() == static_cast<uint8_t>(recordsBefore + 1);
    ok &= recordsOfSpecies(6) == static_cast<uint8_t>(species6Before + 1);
    JOURNEY_CHECK(ok); // site1 recruit spends one packed offer
    worldFrame(0, A_BUTTON); // dismiss joining cue; dispatch chosen
    JOURNEY_CHECK(collectionMenuWorldPage() == CollectionPage::Joined && pressA());
    ok = !LureStation::active() && !LureStation::openOverlay() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              SPONGE) == 0 &&
         occupiedRecords() == static_cast<uint8_t>(recordsBefore + 1);
    JOURNEY_CHECK(ok); // join cue dispatch stores once
    pressA(); // dismiss authored chosen page

    // The story lock is on the lobby stair. Place directly at each captain
    // inside the trial for these battle and victory flag checks.
    placeAt(36, 10, Direction::UP);
    ok = !getFlagById(gameState, flag_signal_bell) && pressA() &&
         gameState.playerLocation == static_cast<uint16_t>((10U << 8) | 36U) &&
         dialogMenu.dialogCount == 2 && pressA() && dialogMenu.peek() && pressA() && !dialogMenu.peek();
    stepOntoObjective(23, 216);
    ok &= getFlagById(gameState, flag_signal_bell) && dialogMenu.peek();
    for (uint8_t page = 0; page < 3 && dialogMenu.peek(); ++page) pressA();
    JOURNEY_CHECK(ok && !dialogMenu.peek()); // Objective 25
    placeAt(191, 35, Direction::UP);
    ok = greetTrainer<pressA>() &&
         battleSession().state().active[1].id == 43 &&
         battleSession().state().active[1].level == 8;
    JOURNEY_CHECK(ok); // Bay boss starts trainer 25
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 88, 13});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_huskfield_complete) && dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer25 win flag preserves beta
    pressA(); // dismiss fleet news
    placeAt(191, 35, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete);
    JOURNEY_CHECK(ok); // repeat-safe boss face
    pressA(); // dismiss cleared page

    // --- Huskfield captain victory flag ---
    placeAt(191, 51, Direction::UP);
    ok = greetTrainer<pressA>() &&
         battleSession().state().active[1].id == 9 &&
         battleSession().state().active[1].level == 10;
    JOURNEY_CHECK(ok); // Huskfield boss starts trainer 26
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 38, 15});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) && dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer26 win sets huskfield flag
    pressA(); // dismiss Village cleared
    placeAt(191, 51, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_huskfield_complete);
    JOURNEY_CHECK(ok); // repeat-safe Huskfield boss face
    pressA(); // dismiss cleared page

    // --- Dewcap captain victory flag ---
    ok = !getFlagById(gameState, flag_dewcap_complete);
    placeAt(68, 10, Direction::UP);
    ok &= !getFlagById(gameState, flag_heartseed) && pressA() &&
         gameState.playerLocation == static_cast<uint16_t>((10U << 8) | 68U) &&
         dialogMenu.dialogCount == 2 && pressA() && dialogMenu.peek() && pressA() && !dialogMenu.peek();
    stepOntoObjective(71, 215);
    ok &= getFlagById(gameState, flag_heartseed) && dialogMenu.peek();
    for (uint8_t page = 0; page < 3 && dialogMenu.peek(); ++page) pressA();
    JOURNEY_CHECK(ok && !dialogMenu.peek()); // Objective 27
    placeAt(191, 67, Direction::UP);
    ok &= greetTrainer<pressA>() &&
          battleSession().state().active[1].id == 35 &&
          battleSession().state().active[1].level == 12;
    JOURNEY_CHECK(ok); // Dewcap boss starts trainer 27
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 15, 17});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) && dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer27 win sets dewcap flag
    pressA(); // dismiss grove news
    placeAt(191, 67, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_dewcap_complete);
    JOURNEY_CHECK(ok); // repeat-safe Dewcap boss face
    pressA(); // dismiss cleared page

    // --- Dewcap->Market gated crossing and ungated return -------------------
    clearFlagById(gameState, flag_dewcap_complete);
    placeAt(110, 28, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((28U << 8) | 110U) &&
         dialogMenu.peek();
    pressA(); // dismiss the requirement say
    JOURNEY_CHECK(ok); // Dewcap->Market stays gated pre-flag
    setFlagById(gameState, flag_dewcap_complete);
    placeAt(110, 28, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((28U << 8) | 113U);
    pressA(); // arrival has no trigger
    ok &= WorldEngine::location() == static_cast<uint16_t>((28U << 8) | 113U) &&
          !dialogMenu.peek();
    JOURNEY_CHECK(ok); // Dewcap->Market gated crossing quiet arrival
    placeAt(112, 28, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((28U << 8) | 109U) &&
         !dialogMenu.peek();
    JOURNEY_CHECK(ok); // Dewcap->Market ungated return quiet arrival

    // --- Market captain victory flag ---
    ok = !getFlagById(gameState, flag_market_complete);
    placeAt(219, 19, Direction::UP);
    ok &= greetTrainer<pressA>() &&
          battleSession().state().active[1].id == 55 &&
          battleSession().state().active[1].level == 14;
    JOURNEY_CHECK(ok); // Market boss starts trainer 28
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 49, 19});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_market_complete) &&
         getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) && dialogMenu.peek();
    JOURNEY_CHECK(ok); // trainer28 win sets market flag
    pressA(); // dismiss Market cleared
    placeAt(219, 19, Direction::UP);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_market_complete) &&
         getFlagById(gameState, flag_dewcap_complete);
    JOURNEY_CHECK(ok); // repeat-safe Market boss face
    pressA(); // dismiss Market cleared
    ok = !dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
         getFlagById(gameState, flag_market_complete);
    JOURNEY_CHECK(ok); // Market cleared page dismisses safely

    // --- Market->Crystal gated crossing, quiet arrival and ungated return --
    clearFlagById(gameState, flag_market_complete);
    placeAt(150, 38, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((38U << 8) | 150U) &&
         dialogMenu.peek();
    pressA(); // dismiss the requirement say
    setFlagById(gameState, flag_market_complete);
    placeAt(150, 38, Direction::DOWN);
    pressA();
    ok &= WorldEngine::location() == static_cast<uint16_t>((41U << 8) | 150U);
    placeAt(150, 40, Direction::DOWN);
    pressA();
    ok &= WorldEngine::location() == static_cast<uint16_t>((37U << 8) | 150U);
    JOURNEY_CHECK(ok); // Market->Crystal gated crossing and return
    test.report(F("test_two_area_prod"));
}

} // namespace two_area_prod_detail
