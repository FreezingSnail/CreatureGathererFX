#pragma once

#include "beta_area_fixture.hpp"
#include "src/engine/world/World.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/save/SaveController.hpp"
#include "src/vm/ScriptVM.hpp"
#include "src/vm/opcodes.hpp"

namespace shop_fx_test_detail {
using namespace beta_area_fx_test_detail;

// Real packed local face record on chunk 1 (player at 12,4 facing up to
// 12,3): tag 2, x 12, y 3, body length 3, [Shop=25, shop 0, End].
const uint8_t kShopSlot[128] = {
    2, 12, 3, 3,
    static_cast<uint8_t>(EventOpcode::Shop), 0,
    static_cast<uint8_t>(EventOpcode::End),
    0,
};

bool regionLit(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    for (uint8_t y = y0; y < y1; ++y)
        for (uint8_t x = x0; x < x1; ++x)
            if (Arduboy2Base::sBuffer[(y >> 3) * 128 + x] != 0) return true;
    return false;
}

void prepareWorld() {
    gameState.playerLocation = To1D(12, 4);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    seedWindow();
    face(Direction::UP);
}

void triggerShop() {
    WorldEngine::setInteractionScriptForTest(kShopSlot);
    pressA();
}

void buttonFrame(uint8_t edge) { worldFrame(0, edge); }

uint8_t bagCount(item::ItemKind kind, uint8_t id) {
    return item::inventoryCount(player.inventory, kind, id);
}

void test_shop(FxTest &test) {
    freshGame();
    pressT(test); // dismiss start cue
    prepareWorld();
    player.coins = 50;
    FxReadCounter::resetFrame();
    triggerShop();
    test.expectEq(shopMenuWorldOpen(), true, F("shop opens"));
    test.expectEq(collectionMenuWorldOpen(), false, F("shop no root menu"));
    test.expectEq(player.coins, static_cast<uint8_t>(50), F("entry no buy"));
    test.expectEq(worldOverlayRows.bag.view.itemCount, static_cast<uint8_t>(5),
                  F("shop five rows"));
    test.expectEq(worldOverlayRows.bag.rowId[0], static_cast<uint8_t>(0),
                  F("row0 tonic id"));
    test.expectEq(worldOverlayRows.bag.rowPrice[0], static_cast<uint8_t>(10),
                  F("row0 price"));
    test.expectEq(worldOverlayRows.bag.rowKind[1],
                  static_cast<uint8_t>(item::ItemKind::Lure),
                  F("row1 lure kind"));
    test.expectEq(worldOverlayRows.bag.rowPrice[1], static_cast<uint8_t>(20),
                  F("row1 price"));
    // The interaction now checks worldTreasure before reading the shop script.
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(13),
                  F("shop open reads exact"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("shop open update zero"));
    test.expectEq(FxReadCounter::renderExact(0), true, F("shop open render zero"));

    // Shop page render draws names/price/balance with zero metadata reads.
    memset(Arduboy2Base::sBuffer, 0, 1024);
    FxReadCounter::resetFrame();
    drawShopMenu();
    test.expectEq(regionLit(0, 0, 128, 64), true, F("shop page pixels"));
    test.expectEq(regionLit(12, 8, 128, 16), true, F("shop selected row cell"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("shop draw zero reads"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("shop draw update zero"));
    test.expectEq(FxReadCounter::renderExact(0), true, F("shop draw render zero"));

    // Frozen shop: held direction moves nothing and reads no metadata.
    const uint16_t location = WorldEngine::location();
    FxReadCounter::resetFrame();
    worldFrame(RIGHT_BUTTON, 0);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("shop frozen zero reads"));
    test.expectEq(WorldEngine::location(), location, F("shop frozen no walk"));
    test.expectEq(shopMenuWorldOpen(), true, F("shop stays open"));

    // Fresh A buys one tonic for 10 coins with zero metadata reads.
    FxReadCounter::resetFrame();
    buttonFrame(A_BUTTON);
    test.expectEq(player.coins, static_cast<uint8_t>(40), F("tonic price deducted"));
    test.expectEq(bagCount(item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(1), F("tonic added once"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("shop buy zero reads"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("shop buy update zero"));
    test.expectEq(FxReadCounter::renderExact(0), true, F("shop buy render zero"));

    // Insufficient coins refuses with no state change.
    player.coins = 9;
    FxReadCounter::resetFrame();
    buttonFrame(A_BUTTON);
    test.expectEq(player.coins, static_cast<uint8_t>(9), F("refuse keeps coins"));
    test.expectEq(bagCount(item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(1), F("refuse keeps stack"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("refuse zero reads"));

    // Full stack at 99 refuses with no state change.
    player.coins = 255;
    player.inventory.consumables[0] = 99;
    FxReadCounter::resetFrame();
    buttonFrame(A_BUTTON);
    test.expectEq(player.coins, static_cast<uint8_t>(255),
                  F("full keeps coins"));
    test.expectEq(bagCount(item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(99), F("full keeps stack"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("full zero reads"));

    // Navigation: in-window move reads zero; fourth down scrolls and
    // refreshes four visible shop rows. Name labels need no lookup.
    player.coins = 50;
    player.inventory.consumables[0] = 0;
    FxReadCounter::resetFrame();
    buttonFrame(DOWN_BUTTON);
    buttonFrame(DOWN_BUTTON);
    buttonFrame(DOWN_BUTTON);
    test.expectEq(worldOverlayRows.bag.view.cursor, static_cast<uint8_t>(3),
                  F("cursor third move"));
    test.expectEq(worldOverlayRows.bag.view.windowStart,
                  static_cast<uint8_t>(0), F("window first page"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("in-window move zero reads"));
    FxReadCounter::resetFrame();
    buttonFrame(DOWN_BUTTON);
    test.expectEq(worldOverlayRows.bag.view.cursor, static_cast<uint8_t>(4),
                  F("cursor fourth move"));
    test.expectEq(worldOverlayRows.bag.view.windowStart,
                  static_cast<uint8_t>(1), F("window scrolls"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(4),
                  F("scroll reads exact"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("scroll update zero"));
    test.expectEq(FxReadCounter::renderExact(0), true, F("scroll render zero"));
    test.expectEq(worldOverlayRows.bag.rowId[3], static_cast<uint8_t>(7),
                  F("scrolled bottom crystal"));
    test.expectEq(worldOverlayRows.bag.rowPrice[3], static_cast<uint8_t>(5),
                  F("scrolled bottom price"));

    // Buy scrolled row, then fresh B exits without opening root menu.
    FxReadCounter::resetFrame();
    buttonFrame(A_BUTTON);
    test.expectEq(player.coins, static_cast<uint8_t>(45),
                  F("scrolled row buys"));
    test.expectEq(bagCount(item::ItemKind::Consumable, 7),
                  static_cast<uint8_t>(1), F("crystal added"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("scrolled buy zero reads"));
    FxReadCounter::resetFrame();
    buttonFrame(B_BUTTON);
    test.expectEq(shopMenuWorldOpen(), false, F("fresh B exits shop"));
    test.expectEq(collectionMenuWorldOpen(), false, F("B no root menu"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("B exit zero reads"));

    // Save round-trip through the real checkpoint/load path.
    player.inventory.consumables[0] = 2;
    test.expectEq(beta_area_fx_test_detail::runSave(), true,
                  F("shop save completes"));
    player = Player();
    item::inventoryClear(player.inventory);
    test.expectEq(SaveController::load(), true, F("shop save loads"));
    test.expectEq(player.coins, static_cast<uint8_t>(45), F("coins reload"));
    test.expectEq(bagCount(item::ItemKind::Consumable, 0),
                  static_cast<uint8_t>(2), F("tonic reload"));
    test.expectEq(bagCount(item::ItemKind::Consumable, 7),
                  static_cast<uint8_t>(1), F("crystal reload"));
}

} // namespace shop_fx_test_detail
