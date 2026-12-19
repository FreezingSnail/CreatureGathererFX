#pragma once
// SS-3 permanent production-profile (no TEST/FX_READ_COUNTER) proof for the
// authored A5 Market shop 0 rows and face script on the real packed cart:
// actual Shops::count/rows reads, shop 0 opened from (131,97) via the authored
// face record, eight-row list/scrolling, mixed consumable/lure purchases,
// insufficient-coin and full-stack refusals, fresh-B exit, and explicit
// save/reload persistence. The transition-read contract for the shared shop
// UI remains covered by test_shop under FX_READ_COUNTER; no runtime changes.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/GameState.hpp"
#include "src/engine/draw.h"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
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

namespace market_shop_detail {

constexpr uint8_t SHOP_X = 131;
constexpr uint8_t SHOP_Y = 98;
constexpr uint8_t DOOR_X = 131;
constexpr uint8_t DOOR_Y = 97;

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}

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
bool buttonFrame(uint8_t edge) { return worldFrame(0, edge); }

void placeAt(uint8_t x, uint8_t y, Direction dir) {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = at(x, y);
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
    player = Player();
    item::inventoryClear(player.inventory);
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
    placeAt(SHOP_X, SHOP_Y, Direction::UP);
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

bool regionLit(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    for (uint8_t y = y0; y < y1; ++y)
        for (uint8_t x = x0; x < x1; ++x)
            if (Arduboy2Base::sBuffer[(y >> 3) * 128 + x] != 0) return true;
    return false;
}

void test_market_shop(FxTest &test) {
    static const uint8_t expectedRows[32] PROGMEM = {
        0, 0, 0, 10, 0, 0, 1, 20, 0, 0, 2, 35, 0, 1, 0, 10,
        0, 1, 1, 25, 0, 1, 2, 50, 0, 1, 6, 10, 0, 1, 7, 25,
    };
    bool ok = true;
    freshBoot();

    // Actual packed A5 shop descriptor (non-TEST build reads Shops::rows).
    ok &= readByte(Shops::count) == 8;
    uint8_t packedRows[32] = {};
    FX::readDataBytes(Shops::rows, packedRows, sizeof(packedRows));
    for (uint8_t i = 0; i < sizeof(packedRows); ++i)
        ok &= packedRows[i] == pgm_read_byte(expectedRows + i);
    test.expectEq(ok, true, F("packed A5 shop rows"));

    // The authored face record only triggers when facing the door target.
    placeAt(SHOP_X, SHOP_Y, Direction::DOWN);
    pressA();
    test.expectEq(shopMenuWorldOpen(), false, F("shop face requires facing door"));
    placeAt(SHOP_X, SHOP_Y, Direction::UP);
    player.coins = 50;
    ok = pressA();
    ok &= gameState.state == GameState_t::WORLD && shopMenuWorldOpen() &&
          !collectionMenuWorldOpen() &&
          worldOverlayRows.bag.view.itemCount == 8 &&
          worldOverlayRows.bag.view.cursor == 0 &&
          worldOverlayRows.bag.view.windowStart == 0 &&
          worldOverlayRows.bag.rowKind[0] ==
              static_cast<uint8_t>(item::ItemKind::Consumable) &&
          worldOverlayRows.bag.rowId[0] == 0 &&
          worldOverlayRows.bag.rowPrice[0] == 10 &&
          worldOverlayRows.bag.rowKind[3] ==
              static_cast<uint8_t>(item::ItemKind::Lure) &&
          worldOverlayRows.bag.rowId[3] == 0 &&
          worldOverlayRows.bag.rowPrice[3] == 10;
    test.expectEq(ok, true, F("shop 0 opens via face script with eight rows"));

    // The production overlay draw path renders the shop page.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    drawShopMenu();
    test.expectEq(regionLit(0, 0, 128, 64), true, F("shop 0 page draws"));

    // Buy the first consumable row (Heal16 item 0, price 10).
    ok = buttonFrame(A_BUTTON) && player.coins == 40 &&
         item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0) == 1 &&
         shopMenuWorldOpen();
    test.expectEq(ok, true, F("shop 0 consumable purchase"));

    // Scroll from 8 rows to the bottom window (rows 4..7 visible).
    for (uint8_t i = 0; i < 7; ++i) buttonFrame(DOWN_BUTTON);
    ok = worldOverlayRows.bag.view.cursor == 7 &&
         worldOverlayRows.bag.view.windowStart == 4 &&
         worldOverlayRows.bag.rowId[0] == 1 &&
         worldOverlayRows.bag.rowKind[3] ==
             static_cast<uint8_t>(item::ItemKind::Lure) &&
         worldOverlayRows.bag.rowId[3] == 7 &&
         worldOverlayRows.bag.rowPrice[3] == 25;
    test.expectEq(ok, true, F("shop 0 eight rows scroll"));

    // Buy bottom row (wind fine lure id 7, price 25).
    ok = buttonFrame(A_BUTTON) && player.coins == 15 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 7) == 1;
    test.expectEq(ok, true, F("shop 0 lure purchase"));

    // Insufficient coins refuse without wallet/bag changes.
    player.coins = 24;
    ok = buttonFrame(A_BUTTON) && player.coins == 24 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 7) == 1 &&
         shopMenuWorldOpen();
    test.expectEq(ok, true, F("shop 0 insufficient refused"));

    // Full stack refuses without wallet/stack changes.
    player.coins = 255;
    player.inventory.lures[7] = item::COUNT_MAX;
    ok = buttonFrame(A_BUTTON) && player.coins == 255 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 7) ==
             item::COUNT_MAX;
    test.expectEq(ok, true, F("shop 0 full stack refused"));

    // Fresh B exits to the quiet approach tile, never opening the root menu.
    player.coins = 15;
    player.inventory.lures[7] = 1;
    ok = buttonFrame(B_BUTTON) && !shopMenuWorldOpen() &&
         !collectionMenuWorldOpen() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(SHOP_X, SHOP_Y);
    test.expectEq(ok, true, F("fresh B exits shop 0"));

    // Explicit SAVE captures coins/bag; reload restores them with shop closed.
    ok = runSave();
    SaveFile snap = {};
    ok &= saveFileLoad(snap);
    ok &= snap.coins == 15 && snap.consumables[0] == 1 && snap.lures[7] == 1;
    test.expectEq(ok, true, F("shop 0 save snapshot"));
    player = Player();
    item::inventoryClear(player.inventory);
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    ok = SaveController::load();
    ok &= player.coins == 15 &&
          item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 7) == 1 &&
          WorldEngine::location() == at(SHOP_X, SHOP_Y) && !shopMenuWorldOpen();
    test.expectEq(ok, true, F("shop 0 reload persistence"));
}

} // namespace market_shop_detail
