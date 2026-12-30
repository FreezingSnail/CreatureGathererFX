#pragma once
// SS-3 permanent production-profile (no TEST/FX_READ_COUNTER) proof for the
// authored A5 Market shop 0 rows and face script on the real packed cart:
// actual Shops::count/rows and cached directory, shop 0 opened from (131,97) via the authored
// face record, seven-row list/scrolling, mixed consumable/lure purchases,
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
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0;
    memset(saveState.flags, 0, sizeof(saveState.flags));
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
    static const uint8_t expectedRows[28] PROGMEM = {
        0, 0, 0, 5, 0, 0, 1, 10, 0, 0, 2, 20, 0, 1, 2, 5,
        0, 1, 5, 5, 0, 1, 8, 5, 0, 1, 11, 5,
    };
    bool ok = true;
    freshBoot();

    // Actual packed A5 shop descriptor (non-TEST build reads Shops::rows).
    ok &= readByte(Shops::count) == 7;
    uint8_t packedRows[28] = {};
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
          worldOverlayRows.bag.view.itemCount == 7 &&
          worldOverlayRows.bag.view.cursor == 0 &&
          worldOverlayRows.bag.view.windowStart == 0 &&
          worldOverlayRows.bag.rowKind[0] ==
              static_cast<uint8_t>(item::ItemKind::Consumable) &&
          worldOverlayRows.bag.rowId[0] == 0 &&
          worldOverlayRows.bag.rowPrice[0] == 5 &&
          worldOverlayRows.bag.rowKind[3] ==
              static_cast<uint8_t>(item::ItemKind::Lure) &&
          worldOverlayRows.bag.rowId[3] == 2 &&
          worldOverlayRows.bag.rowPrice[3] == 5;
    test.expectEq(ok, true, F("shop 0 opens via face script with seven rows"));

    // The production overlay draw path renders the shop page.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    drawShopMenu();
    test.expectEq(regionLit(0, 0, 128, 64), true, F("shop 0 page draws"));

    // Buy the first consumable row (Heal16 item 0, price 5).
    ok = buttonFrame(A_BUTTON) && player.coins == 45 &&
         item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0) == 1 &&
         shopMenuWorldOpen();
    test.expectEq(ok, true, F("shop 0 consumable purchase"));

    // Fresh purchase, held input and moving the cursor must each have a
    // distinct effect. Compare the exact bottom-page status raster.
    auto statusMatches = [](uint8_t panel) {
        const uint24_t label = bagTabs + uint24_t(panel) * 1024 + 7 * 128;
        drawShopMenu();
        for (uint8_t x = 0; x < 95; ++x)
            if (Arduboy2Base::sBuffer[7 * 128 + x] != readByte(label + x)) return false;
        return true;
    };
    ok = statusMatches(74) && worldFrame(A_BUTTON, 0) &&
         player.coins == 45 && player.inventory.consumables[0] == 1;
    test.expectEq(ok, true, F("purchase shown once on held A"));

    // Scroll from 7 rows to the bottom window (rows 3..6 visible).
    for (uint8_t i = 0; i < 6; ++i) buttonFrame(DOWN_BUTTON);
    ok = worldOverlayRows.bag.view.cursor == 6 &&
         worldOverlayRows.bag.view.windowStart == 3 &&
         worldOverlayRows.bag.rowId[3] == 2 &&
         worldOverlayRows.bag.rowKind[6] ==
             static_cast<uint8_t>(item::ItemKind::Lure) &&
         worldOverlayRows.bag.rowId[6] == 11 &&
         worldOverlayRows.bag.rowPrice[6] == 5;
    test.expectEq(ok, true, F("shop 0 seven rows scroll"));

    // Buy bottom row (top-tier earth lure id 11, price 5).
    ok = buttonFrame(A_BUTTON) && player.coins == 40 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 11) == 1;
    test.expectEq(ok, true, F("shop 0 lure purchase"));

    // Insufficient coins refuse without wallet/bag changes.
    player.coins = 0;
    ok = buttonFrame(A_BUTTON) && statusMatches(135) && player.coins == 0 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 11) == 1 &&
         shopMenuWorldOpen();
    test.expectEq(ok, true, F("shop 0 insufficient refused"));

    // Full stack refuses without wallet/stack changes.
    player.coins = 255;
    player.inventory.lures[11] = item::COUNT_MAX;
    ok = buttonFrame(A_BUTTON) && statusMatches(136) && player.coins == 255 &&
         item::inventoryCount(player.inventory, item::ItemKind::Lure, 11) ==
             item::COUNT_MAX;
    test.expectEq(ok, true, F("shop 0 full stack refused"));

    player.inventory.lures[11] = 0;
    player.coins = 5;
    ok = buttonFrame(A_BUTTON) && statusMatches(134) && player.coins == 0 &&
         player.inventory.lures[11] == 1 && worldFrame(A_BUTTON, 0) &&
         player.inventory.lures[11] == 1;
    test.expectEq(ok, true, F("exact wallet grants once"));
    // Fresh B exits to the quiet approach tile, never opening the root menu.

    ok = buttonFrame(B_BUTTON) && !shopMenuWorldOpen() &&
         !collectionMenuWorldOpen() && gameState.state == GameState_t::WORLD &&
         gameState.playerLocation == at(SHOP_X, SHOP_Y);
    test.expectEq(ok, true, F("fresh B exits shop 0"));

    // Explicit SAVE captures coins/bag; reload restores them with shop closed.
    ok = runSave();
    SaveFile snap = {};
    ok &= saveFileLoad(snap);
    ok &= snap.coins == 0 && snap.consumables[0] == 1 && snap.lures[11] == 1;
    test.expectEq(ok, true, F("shop 0 save snapshot"));
    player = Player();
    item::inventoryClear(player.inventory);
    memset(saveState.flags, 0, sizeof(saveState.flags));
    gameState.playerLocation = 0;
    gameState.state = GameState_t::WORLD;
    ok = SaveController::load();
    ok &= player.coins == 0 &&
          item::inventoryCount(player.inventory, item::ItemKind::Consumable, 0) == 1 &&
          item::inventoryCount(player.inventory, item::ItemKind::Lure, 11) == 1 &&
          WorldEngine::location() == at(SHOP_X, SHOP_Y) && !shopMenuWorldOpen();
    test.expectEq(ok, true, F("shop 0 reload persistence"));
}

} // namespace market_shop_detail
