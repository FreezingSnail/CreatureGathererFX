#pragma once
// W2-P permanent production-profile (no FX_READ_COUNTER/TEST) proof for the
// Shellstone Bay plot and lure station, on the actual packed cart. Verifies
// packed reward/station rows, both crossings, per-plot growth/refusal/retry,
// per-site box drawing, busy elsewhere, cancellation, single-spend recruit,
// exact save/reload (v3 offsets, HP/progress/coins), trainer 25 and the
// appended Huskfield/Dewcap/Market/Crystal/Fossil site, plot and trainer rows.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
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
#include "src/plants/PlantGamestate.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"
#include "src/vm/ScriptVM.hpp"

extern uint16_t flag_beta_complete;
extern uint16_t flag_gift;
extern uint16_t flag_started;
extern uint16_t flag_shellstone_complete;
extern uint16_t flag_huskfield_complete;
extern uint16_t flag_dewcap_complete;
extern uint16_t flag_market_complete;
extern uint16_t flag_crystal_complete;

namespace two_area_prod_detail {

constexpr uint8_t TOWN_PLOT_X = 14;
constexpr uint8_t TOWN_PLOT_Y = 2;
constexpr uint8_t TOWN_BOX_X = 9;
constexpr uint8_t TOWN_BOX_Y = 2;
constexpr uint8_t BAY_PLOT_X = 28;
constexpr uint8_t BAY_PLOT_Y = 12;
constexpr uint8_t BAY_BOX_X = 27;
constexpr uint8_t BAY_BOX_Y = 10;
constexpr uint8_t BAY_BOSS_X = 44;
constexpr uint8_t BAY_BOSS_Y = 16;
constexpr uint8_t PLOT0_ITEM = 1;
constexpr uint8_t PLOT1_ITEM = 4;
constexpr uint8_t PLOT2_ITEM = 10;
constexpr uint8_t PLOT3_ITEM = 2;
constexpr uint8_t PLOT4_ITEM = 7;
constexpr uint8_t SITE_BAY = 1;
constexpr uint8_t HUSK_BOX_X = 52;
constexpr uint8_t HUSK_BOX_Y = 10;
constexpr uint8_t SITE_HUSK = 2;
constexpr uint8_t DEWCAP_BOX_X = 57;
constexpr uint8_t DEWCAP_BOX_Y = 21;
constexpr uint8_t SITE_DEWCAP = 3;
constexpr uint8_t MARKET_BOX_X = 40;
constexpr uint8_t MARKET_BOX_Y = 24;
constexpr uint8_t SITE_MARKET = 4;
constexpr uint8_t CRYSTAL_BOX_X = 40;
constexpr uint8_t CRYSTAL_BOX_Y = 33;
constexpr uint8_t PLOT5_ITEM = 11;
constexpr uint8_t SITE_CRYSTAL = 5;
constexpr uint8_t FOSSIL_BOX_X = 53;
constexpr uint8_t FOSSIL_BOX_Y = 38;
constexpr uint8_t PLOT6_ITEM = 5;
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
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    LureZone::clear();
    LureZone::closePicker();
    LureStation::reset();
    item::setHeldLure(LureStation::LURE_NONE);
    gameState.playerLocation = static_cast<uint16_t>((4U << 8) | 12U);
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

void grow(uint16_t windows) {
    for (uint16_t tick = 0; tick < PlantGameState::GROWTH_STEPS * windows; ++tick)
        plants.tick();
}

void test_two_area_prod(FxTest &test) {
    // --- actual packed rows (W2..W7 shipping) -------------------------------
    uint8_t bytes[7] = {};
    bool ok = true;
    FX::readDataBytes(Rewards::plotItem, bytes, 7);
    ok &= bytes[0] == PLOT0_ITEM && bytes[1] == PLOT1_ITEM &&
          bytes[2] == PLOT2_ITEM && bytes[3] == PLOT3_ITEM &&
          bytes[4] == PLOT4_ITEM && bytes[5] == PLOT5_ITEM &&
          bytes[6] == PLOT6_ITEM;
    FX::readDataBytes(Rewards::plotCount, bytes, 7);
    ok &= bytes[0] == 1 && bytes[1] == 1 && bytes[2] == 1 && bytes[3] == 1 &&
          bytes[4] == 1 && bytes[5] == 1 && bytes[6] == 1;

    ok = readByte(Stations::count) == 7;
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

    // Site 1 water group (lure type 1) is [6,3,14]; town water group [6,3,9];
    // shipping site 2 carries all four Huskfield table-derived triples:
    // spirit [9,12,3], water [12,14,3], wind [14,9,3], earth [14,12,9];
    // shipping site 3 carries all four Dewcap table-derived triples:
    // spirit [9,12,6], water [6,9,0], wind [13,9,6], earth [12,9,13];
    // shipping site 4 carries all four Market table-derived triples:
    // spirit [13,9,10], water [9,10,11], wind [13,11,9], earth [10,13,24];
    // shipping site 5 carries all four Crystal table-derived triples:
    // spirit [9,14,10], water [14,10,15], wind [9,10,15], earth [15,14,9];
    // shipping site 6 carries all four Fossil table-derived triples:
    // spirit [9,15,14], water [14,3,15], wind [3,9,15], earth [14,9,3].
    FX::readDataBytes(Stations::groupSpecies + 15, bytes, 3);
    ok &= bytes[0] == 6 && bytes[1] == 3 && bytes[2] == 14;
    FX::readDataBytes(Stations::groupSpecies + 3, bytes, 3);
    ok &= bytes[0] == 6 && bytes[1] == 3 && bytes[2] == 9;
    FX::readDataBytes(Stations::groupSpecies + 24, bytes, 3);
    ok &= bytes[0] == 9 && bytes[1] == 12 && bytes[2] == 3;
    FX::readDataBytes(Stations::groupSpecies + 27, bytes, 3);
    ok &= bytes[0] == 12 && bytes[1] == 14 && bytes[2] == 3;
    FX::readDataBytes(Stations::groupSpecies + 30, bytes, 3);
    ok &= bytes[0] == 14 && bytes[1] == 9 && bytes[2] == 3;
    FX::readDataBytes(Stations::groupSpecies + 33, bytes, 3);
    ok &= bytes[0] == 14 && bytes[1] == 12 && bytes[2] == 9;
    FX::readDataBytes(Stations::groupSpecies + 36, bytes, 3);
    ok &= bytes[0] == 9 && bytes[1] == 12 && bytes[2] == 6;
    FX::readDataBytes(Stations::groupSpecies + 39, bytes, 3);
    ok &= bytes[0] == 6 && bytes[1] == 9 && bytes[2] == 0;
    FX::readDataBytes(Stations::groupSpecies + 42, bytes, 3);
    ok &= bytes[0] == 13 && bytes[1] == 9 && bytes[2] == 6;
    FX::readDataBytes(Stations::groupSpecies + 45, bytes, 3);
    ok &= bytes[0] == 12 && bytes[1] == 9 && bytes[2] == 13;
    {
        static const uint8_t expectedOffers[36] PROGMEM = {
            13, 9, 10, 9, 10, 11, 13, 11, 9, 10, 13, 24,
            9, 14, 10, 14, 10, 15, 9, 10, 15, 15, 14, 9,
            9, 15, 14, 14, 3, 15, 3, 9, 15, 14, 9, 3
        };
        uint8_t offers[36] = {};
        FX::readDataBytes(Stations::groupSpecies + 48, offers,
                          sizeof(offers));
        for (uint8_t i = 0; i < sizeof(offers); ++i)
            ok &= offers[i] == pgm_read_byte(expectedOffers + i);
    }
    test.expectEq(ok, true, F("packed A6/A7 rows"));

    // --- fresh boot, plot 0 (town) -> item 1 -------------------------------
    freshBoot();
    test.expectEq(item::inventoryNonZeroCount(player.inventory),
                  static_cast<uint8_t>(0), F("fresh bag"));
    setFlagById(gameState, flag_gift);
    setFlagById(gameState, flag_started);
    placeAt(TOWN_PLOT_X, TOWN_PLOT_Y + 1, Direction::UP);
    ok = pressA();
    ok &= plants.plantStages.getStage(0) == 1;
    ok &= plants.plantStages.getStage(1) == 0;
    test.expectEq(ok, true, F("town plant"));
    pressA(); // dismiss Growing
    grow(2);
    ok = plants.plantStages.getStage(0) == 3 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, PLOT0_ITEM) == 0;
    placeAt(TOWN_PLOT_X, TOWN_PLOT_Y + 1, Direction::UP);
    pressA(); // harvest plot 0
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure, PLOT0_ITEM) == 1;
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure, PLOT1_ITEM) == 0;
    ok &= plants.plantStages.getStage(0) == 1;
    test.expectEq(ok, true, F("plot0 grow harvest item1"));
    pressA(); // dismiss Lure picked

    // --- fresh-A board inert before beta victory, gated crossing ------------
    placeAt(20, 10, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((10U << 8) | 20U) &&
         !dialogMenu.peek();
    test.expectEq(ok, true, F("board inert pre-victory"));
    setFlagById(gameState, flag_beta_complete);
    placeAt(20, 10, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((10U << 8) | 24U);
    pressA(); // arrival has no trigger
    ok &= WorldEngine::location() == static_cast<uint16_t>((10U << 8) | 24U) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("gated crossing quiet arrival"));

    // --- Bay plot 1: plant, growth clock, refusal/retry, item 4 -------------
    placeAt(BAY_PLOT_X, BAY_PLOT_Y + 1, Direction::UP);
    pressA(); // plant plot 1
    ok = plants.plantStages.getStage(1) == 1 &&
         plants.plantStages.getStage(0) == 1;
    test.expectEq(ok, true, F("Bay plant plot1"));
    pressA(); // dismiss Growing
    grow(2); // clock advances both planted plots
    ok = plants.plantStages.getStage(1) == 3 &&
         plants.plantStages.getStage(0) == 3;
    test.expectEq(ok, true, F("plant clock grows both plots"));

    // Full item 4 stack refuses plot 1 and holds maturity; plot 0 stays mature.
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, PLOT1_ITEM,
                       item::COUNT_MAX);
    placeAt(BAY_PLOT_X, BAY_PLOT_Y + 1, Direction::UP);
    pressA();
    ok = plants.plantStages.getStage(1) == 3 &&
         plants.plantStages.getStage(0) == 3 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, PLOT1_ITEM) ==
             item::COUNT_MAX &&
         dialogMenu.peek();
    test.expectEq(ok, true, F("plot1 full-bag refusal holds"));
    pressA(); // dismiss Bag full

    // Retry with room: harvest adds item 4, resets only plot 1.
    player.inventory.lures[PLOT1_ITEM] = static_cast<uint8_t>(item::COUNT_MAX - 1);
    placeAt(BAY_PLOT_X, BAY_PLOT_Y + 1, Direction::UP);
    pressA();
    ok = item::inventoryCount(player.inventory, item::ItemKind::Lure, PLOT1_ITEM) ==
             item::COUNT_MAX &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, PLOT0_ITEM) == 1 &&
         plants.plantStages.getStage(1) == 1 &&
         plants.plantStages.getStage(0) == 3;
    test.expectEq(ok, true, F("plot1 retry harvest item4 only"));
    pressA(); // dismiss Lure picked

    // --- per-plot / per-site shared-prop coordinate drawing -----------------
    uint8_t stageBytes[8] = {};
    stageBytes[0] = static_cast<uint8_t>((2U << 0) | (3U << 2));
    plants.plantStages.restore(stageBytes);
    ok = drawPocketCell(BAY_PLOT_X + 3, BAY_PLOT_Y + 2, 3);
    ok &= drawPocketCell(TOWN_PLOT_X + 3, TOWN_PLOT_Y + 2, 2);
    test.expectEq(ok, true, F("per-plot coordinate draw"));

    // --- station site 1: cancellation, reservation, per-site box draw -------
    item::inventoryClear(player.inventory);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       PLOT1_ITEM, 1);
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA();
    ok = LureZone::pickerOpen() && !LureStation::active();
    test.expectEq(ok, true, F("Bay station picker"));
    worldFrame(0, B_BUTTON); // cancel placement
    ok = !LureZone::pickerOpen() && !LureStation::active() &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       PLOT1_ITEM) == 1;
    test.expectEq(ok, true, F("station cancel frees lure"));

    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA(); // open picker
    worldFrame(0, A_BUTTON); // select item 4 and place at site 1
    ok = LureStation::active() && LureStation::activeSite() == SITE_BAY &&
         LureStation::activeLure() == PLOT1_ITEM &&
         LureStation::activeSteps() == 0 &&
         LureStation::boxFrameForSite(1) == 5 &&
         LureStation::boxFrameForSite(0) == 4 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              PLOT1_ITEM) == 1 &&
         item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                       PLOT1_ITEM) == 0 &&
         item::heldLure() == PLOT1_ITEM;
    test.expectEq(ok, true, F("Bay site1 placement reservation"));
    ok = drawPocketCell(BAY_BOX_X + 3, BAY_BOX_Y + 2, 5);
    ok &= drawPocketCell(TOWN_BOX_X + 3, TOWN_BOX_Y + 2, 4);
    test.expectEq(ok, true, F("active site draws only own box"));

    for (uint8_t i = 0; i < 6; ++i) LureStation::onManualStep();
    ok = static_cast<uint8_t>(LureStation::phase(1)) ==
             static_cast<uint8_t>(LureStation::Phase::Tracks) &&
         LureStation::boxFrameForSite(1) == 6 &&
         LureStation::boxFrameForSite(0) == 4;
    for (uint8_t i = 0; i < 6; ++i) LureStation::onManualStep();
    ok &= static_cast<uint8_t>(LureStation::phase(1)) ==
              static_cast<uint8_t>(LureStation::Phase::Ready) &&
          LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4 &&
          LureStation::activeSteps() == 12;
    test.expectEq(ok, true, F("site thresholds and boxes"));
    ok = drawPocketCell(BAY_BOX_X + 3, BAY_BOX_Y + 2, 7);
    ok &= drawPocketCell(TOWN_BOX_X + 3, TOWN_BOX_Y + 2, 4);
    test.expectEq(ok, true, F("ready site box draw"));

    // Busy elsewhere: town box script shows busy message, no picker/overlay.
    placeAt(TOWN_BOX_X, TOWN_BOX_Y + 1, Direction::UP);
    pressA();
    ok = dialogMenu.peek() && !LureZone::pickerOpen() &&
         LureStation::activeSite() == SITE_BAY &&
         LureStation::activeSteps() == 12;
    test.expectEq(ok, true, F("town box busy keeps site1"));
    pressA(); // dismiss busy message
    LureStation::open(0);
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Busy) &&
         LureStation::activeSite() == SITE_BAY;
    LureStation::input(LureZone::PICKER_BTN_B);
    ok &= !LureStation::openOverlay() &&
          LureStation::activeSite() == SITE_BAY;
    test.expectEq(ok, true, F("direct busy view retains site1"));

    // Ready offers from the packed row: water group [6,3,14] with names.
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA();
    uint8_t s0 = 0, s1 = 0, s2 = 0;
    uint24_t n0 = 0, n1 = 0, n2 = 0;
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Reveal) &&
         s0 == 6 && s1 == 3 && s2 == 14 &&
         n0 != 0 && n1 != 0 && n2 != 0;
    test.expectEq(ok, true, F("ready offers from packed row"));
    worldFrame(0, B_BUTTON); // close ready view, keep active

    // --- exact save/reload (v3 offsets, HP, stage, progress, coins) ---------
    uint8_t stages[8] = {};
    stages[0] = 0x07; // plot 0 mature 3, plot 1 planted 1
    plants.plantStages.restore(stages);
    plants.ticker = 5;
    player.basic();
    player.creatureHPs[0] = static_cast<uint8_t>(player.party[0].hp - 2);
    const uint8_t savedHP = player.creatureHPs[0];
    const uint8_t savedLead = player.party[0].id;
    SaveController::seedParty();
    player.coins = 42;
    const uint16_t savedLoc = static_cast<uint16_t>((11U << 8) | 30U);
    gameState.playerLocation = savedLoc;
    ok = runSave();
    test.expectEq(ok, true, F("Bay manual save"));

    SaveFile snap = {};
    ok = saveFileLoad(snap);
    ok &= snap.playerLocation == savedLoc;
    ok &= snap.stationIdentity == static_cast<uint8_t>((1U << 5) | (PLOT1_ITEM + 1));
    ok &= snap.stationProgress == 12;
    ok &= snap.coins == 42;
    ok &= snap.plantStages[0] == 0x07;
    ok &= snap.plantTicker == 5;
    uint8_t wire[SAVE_SNAPSHOT_BYTES] = {};
    saveFileEncode(snap, 0, wire, SAVE_SNAPSHOT_BYTES);
    ok &= wire[8] == snap.stationIdentity && wire[9] == 12 && wire[63] == 42;
    test.expectEq(ok, true, F("saved v3 exact site/progress/coins"));

    // Simulated reboot: clear RAM state, reload the packed checkpoint.
    LureStation::reset();
    LureStation::close();
    player = Player();
    plants = PlantGameState{};
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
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
    ok &= LureStation::activeSite() == SITE_BAY &&
          LureStation::activeLure() == PLOT1_ITEM &&
          LureStation::activeSteps() == 12;
    ok &= LureStation::boxFrameForSite(1) == 7 &&
          LureStation::boxFrameForSite(0) == 4;
    ok &= item::heldLure() == PLOT1_ITEM &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               PLOT1_ITEM) == 1 &&
          item::inventorySpendableCount(player.inventory, item::ItemKind::Lure,
                                        PLOT1_ITEM) == 0;
    ok &= plants.plantStages.getStage(0) == 3 &&
          plants.plantStages.getStage(1) == 1 && plants.ticker == 5;
    ok &= player.creatureHPs[0] == savedHP &&
          player.party[0].id == savedLead && player.coins == 42;
    test.expectEq(ok, true, F("reboot restores exact site/HP/progress"));

    // After reload: site 1 ready offers reopen; site 0 still busy elsewhere.
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA();
    LureZone::boxOfferName(0, s0, n0);
    LureZone::boxOfferName(1, s1, n1);
    LureZone::boxOfferName(2, s2, n2);
    ok = static_cast<uint8_t>(LureStation::page()) ==
             static_cast<uint8_t>(LureStation::Page::Reveal) &&
         s0 == 6 && s1 == 3 && s2 == 14 &&
         n0 != 0 && n1 != 0 && n2 != 0;
    test.expectEq(ok, true, F("reload reopens site1 offers"));
    worldFrame(0, B_BUTTON);

    // --- travel both ways preserves one active reservation ------------------
    placeAt(24, 11, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((9U << 8) | 20U);
    ok &= LureStation::activeSite() == SITE_BAY &&
          LureStation::activeSteps() == 12 &&
          item::heldLure() == PLOT1_ITEM &&
          plants.plantStages.getStage(0) == 3 &&
          plants.plantStages.getStage(1) == 1;
    test.expectEq(ok, true, F("ungated return preserves visit/plots"));
    placeAt(20, 10, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((10U << 8) | 24U) &&
         LureStation::activeSite() == SITE_BAY;
    test.expectEq(ok, true, F("forward crossing preserves visit"));

    // --- single-spend station recruit from the packed offer row -------------
    const uint8_t recordsBefore = occupiedRecords();
    const uint8_t species6Before = recordsOfSpecies(6);
    placeAt(BAY_BOX_X, BAY_BOX_Y + 1, Direction::UP);
    pressA(); // Reveal
    worldFrame(0, A_BUTTON); // skip -> Choice
    ok = static_cast<uint8_t>(LureStation::page()) ==
         static_cast<uint8_t>(LureStation::Page::Choice);
    worldFrame(0, A_BUTTON); // Choice -> Confirm
    ok &= static_cast<uint8_t>(LureStation::page()) ==
          static_cast<uint8_t>(LureStation::Page::Confirm);
    worldFrame(0, A_BUTTON); // commit choice (join cue)
    ok &= !LureStation::active();
    ok &= item::heldLure() == static_cast<uint8_t>(LureStation::LURE_NONE);
    ok &= item::inventoryCount(player.inventory, item::ItemKind::Lure,
                               PLOT1_ITEM) == 0;
    ok &= occupiedRecords() == static_cast<uint8_t>(recordsBefore + 1);
    ok &= recordsOfSpecies(6) == static_cast<uint8_t>(species6Before + 1);
    test.expectEq(ok, true, F("site1 recruit spends one packed offer"));
    worldFrame(0, A_BUTTON); // dismiss joining cue; dispatch chosen
    ok = !LureStation::active() && !LureStation::openOverlay() &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure,
                              PLOT1_ITEM) == 0 &&
         occupiedRecords() == static_cast<uint8_t>(recordsBefore + 1);
    test.expectEq(ok, true, F("join cue dispatch stores once"));
    pressA(); // dismiss authored chosen page

    // --- trainer 25 row (BiggestSquid species 8 level 10) victory flag ------
    placeAt(BAY_BOSS_X - 1, BAY_BOSS_Y, Direction::RIGHT);
    pressA();
    ok = gameState.state == GameState_t::BATTLE &&
         battleSession().state().active[1].id == 8 &&
         battleSession().state().active[1].level == 10;
    test.expectEq(ok, true, F("Bay boss starts trainer 25"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 25, 0});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) &&
         !getFlagById(gameState, flag_huskfield_complete) && dialogMenu.peek();
    test.expectEq(ok, true, F("trainer25 win flag preserves beta"));
    pressA(); // dismiss Bay cleared
    placeAt(BAY_BOSS_X - 1, BAY_BOSS_Y, Direction::RIGHT);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_beta_complete);
    test.expectEq(ok, true, F("repeat-safe boss face"));
    pressA(); // dismiss cleared page

    // --- trainer 26 row (ScatterCrab species 4 level 12) victory flag --------
    placeAt(63, 10, Direction::RIGHT);
    pressA();
    ok = gameState.state == GameState_t::BATTLE &&
         battleSession().state().active[1].id == 4 &&
         battleSession().state().active[1].level == 12;
    test.expectEq(ok, true, F("Huskfield boss starts trainer 26"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 26, 0});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) && dialogMenu.peek();
    test.expectEq(ok, true, F("trainer26 win sets huskfield flag"));
    pressA(); // dismiss Village cleared
    placeAt(63, 10, Direction::RIGHT);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_huskfield_complete);
    test.expectEq(ok, true, F("repeat-safe Huskfield boss face"));
    pressA(); // dismiss cleared page

    // --- trainer 27 row (dragon species 29 level 14) victory flag -----------
    ok = !getFlagById(gameState, flag_dewcap_complete);
    placeAt(53, 26, Direction::LEFT);
    pressA();
    ok &= gameState.state == GameState_t::BATTLE &&
          battleSession().state().active[1].id == 29 &&
          battleSession().state().active[1].level == 14;
    test.expectEq(ok, true, F("Dewcap boss starts trainer 27"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 27, 0});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) && dialogMenu.peek();
    test.expectEq(ok, true, F("trainer27 win sets dewcap flag"));
    pressA(); // dismiss Grove cleared
    placeAt(53, 26, Direction::LEFT);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_dewcap_complete);
    test.expectEq(ok, true, F("repeat-safe Dewcap boss face"));
    pressA(); // dismiss cleared page

    // --- W5-A A4<->A5 gated crossing and ungated return ---------------------
    clearFlagById(gameState, flag_dewcap_complete);
    placeAt(48, 26, Direction::LEFT);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((26U << 8) | 48U) &&
         !dialogMenu.peek();
    test.expectEq(ok, true, F("A4->A5 stays gated pre-flag"));
    setFlagById(gameState, flag_dewcap_complete);
    placeAt(48, 26, Direction::LEFT);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((26U << 8) | 46U);
    pressA(); // arrival has no trigger
    ok &= WorldEngine::location() == static_cast<uint16_t>((26U << 8) | 46U) &&
          !dialogMenu.peek();
    test.expectEq(ok, true, F("A4->A5 gated crossing quiet arrival"));
    placeAt(47, 27, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((26U << 8) | 49U) &&
         !dialogMenu.peek();
    test.expectEq(ok, true, F("A5->A4 ungated return quiet arrival"));

    // --- trainer 28 shipping row (zap species 24 level 16) victory flag -----
    ok = !getFlagById(gameState, flag_market_complete);
    placeAt(29, 26, Direction::RIGHT);
    pressA();
    ok &= gameState.state == GameState_t::BATTLE &&
          battleSession().state().active[1].id == 24 &&
          battleSession().state().active[1].level == 16;
    test.expectEq(ok, true, F("Market boss starts trainer 28"));
    exitBattle();
    gameState.state = GameState_t::WORLD;
    WorldEngine::queueBattleResult({GLOBAL_TRAINER_WIN, 28, 0});
    WorldEngine::runMap(worldState());
    ok = getFlagById(gameState, flag_market_complete) &&
         getFlagById(gameState, flag_dewcap_complete) &&
         getFlagById(gameState, flag_huskfield_complete) &&
         getFlagById(gameState, flag_shellstone_complete) &&
         getFlagById(gameState, flag_beta_complete) && dialogMenu.peek();
    test.expectEq(ok, true, F("trainer28 win sets market flag"));
    pressA(); // dismiss Market cleared
    placeAt(29, 26, Direction::RIGHT);
    pressA();
    ok = gameState.state == GameState_t::WORLD && dialogMenu.peek() &&
         getFlagById(gameState, flag_market_complete) &&
         getFlagById(gameState, flag_dewcap_complete);
    test.expectEq(ok, true, F("repeat-safe Market boss face"));
    pressA(); // dismiss Market cleared
    ok = !dialogMenu.peek() && gameState.state == GameState_t::WORLD &&
         getFlagById(gameState, flag_market_complete);
    test.expectEq(ok, true, F("Market cleared page dismisses safely"));

    // --- W6-A: A5/A6 gated crossing, quiet arrival and ungated return ------
    clearFlagById(gameState, flag_market_complete);
    placeAt(36, 31, Direction::DOWN);
    pressA();
    ok = WorldEngine::location() == static_cast<uint16_t>((31U << 8) | 36U);
    setFlagById(gameState, flag_market_complete);
    placeAt(36, 31, Direction::DOWN);
    pressA();
    ok &= WorldEngine::location() == static_cast<uint16_t>((33U << 8) | 36U);
    placeAt(37, 32, Direction::DOWN);
    pressA();
    ok &= WorldEngine::location() == static_cast<uint16_t>((30U << 8) | 36U);
    test.expectEq(ok, true, F("A5/A6 gated crossing and return"));
    test.report(F("test_two_area_prod"));
}

} // namespace two_area_prod_detail
