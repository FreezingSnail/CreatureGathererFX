#pragma once

#include "test.hpp"
#include "src/WorldInteractionFake.hpp"
#include "../src/GameState.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/world/FieldSource.hpp"
#include "../src/engine/world/LureStation.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/flags/flag_bit_array.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/player/Player.hpp"
#include "../src/save/Compaction.hpp"
#include "../src/save/FlashBackend.hpp"
#include "../src/save/SaveController.hpp"
#include "../src/save/SaveFile.hpp"
#include "../src/vm/ScriptVM.hpp"
#include <string.h>

namespace shop_test_detail {

void resetAll() {
    flashFakeReset();
    storeFresh();
    player = Player();
    item::inventoryClear(player.inventory);
    item::keyItemsClear(player.keyItems);
    FieldSource::reset();
    LureStation::reset();
    LureZone::closePicker();
    LureZone::clear();
    shopMenuReset();
    dialogMenu.clear();
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    gameState = GameState();
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = static_cast<uint16_t>((7U << 8) | 64U);
    for (uint8_t i = 0; i < 6 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    worldInteractionFake::reset();
}

void faceShop() {
    WorldEngine::init(worldState());
    worldState().motion.directionAndFlags =
        static_cast<uint8_t>(Direction::RIGHT);
}

void shopRequest(uint8_t shopId) {
    worldInteractionFake::requestKind =
        static_cast<uint8_t>(EventRequestKind::Shop);
    worldInteractionFake::requestA = shopId;
}

void freshFrame() {
    worldInteractionFake::pressedA = true;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pressedA = false;
}

void buttonFrame(uint8_t edges) {
    worldInteractionFake::pickerButtons = edges;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = 0;
}

void saveController() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t i = 0; i < 512 && saveInProgress(); ++i)
        SaveController::advance();
}

uint8_t bagCount(item::ItemKind kind, uint8_t id) {
    return item::inventoryCount(player.inventory, kind, id);
}

} // namespace shop_test_detail

inline void ShopSuite(TestRunner &runner) {
    using namespace shop_test_detail;
    TestSuite suite("Shop runtime and thin menu");
    Test test("SS-2 shop consumer");

    // Open via World Shop request: entry frame consumes the fresh A, reads
    // the fixture count + scan rows + four visible rows/names (17 logical
    // lookups; host fake bypasses the script-slot read), and does not buy.
    resetAll();
    faceShop();
    shopRequest(0);
    player.coins = 50;
    FxReadCounter::resetFrame();
    freshFrame();
    test.assert(shopMenuWorldOpen(), true, "shop request opens the list");
    test.assert(collectionMenuWorldOpen(), false,
                "shop does not open the root menu");
    test.assert(player.coins, static_cast<uint8_t>(50),
                "entry frame never buys");
    test.assert(worldOverlayRows.bag.view.itemCount, static_cast<uint8_t>(5),
                "shop 0 caches its five rows");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(11),
                "open reads shop rows but resolves labels without FX reads");
    test.assert(FxReadCounter::markUpdate(), true,
                "open transition leaves zero steady reads");
    test.assert(FxReadCounter::renderExact(0), true,
                "open frame declares no render reads");
    test.assert(worldOverlayRows.bag.rowKind[0],
                static_cast<uint8_t>(item::ItemKind::Consumable),
                "row 0 is consumable");
    test.assert(worldOverlayRows.bag.rowId[0], static_cast<uint8_t>(0),
                "row 0 is tonic");
    test.assert(worldOverlayRows.bag.rowPrice[0], static_cast<uint8_t>(10),
                "row 0 price");
    test.assert(worldOverlayRows.bag.rowKind[1],
                static_cast<uint8_t>(item::ItemKind::Lure),
                "row 1 is lure");
    test.assert(worldOverlayRows.bag.rowId[1], static_cast<uint8_t>(0),
                "row 1 is first lure id");
    test.assert(worldOverlayRows.bag.rowPrice[1], static_cast<uint8_t>(20),
                "row 1 price");
    test.assert(worldOverlayRows.bag.rowPrice[2], static_cast<uint8_t>(250),
                "row 2 price");
    test.assert(worldOverlayRows.bag.rowPrice[3], static_cast<uint8_t>(25),
                "row 3 price");
    test.assert(worldOverlayRows.bag.rowName[0][0] != 0, true,
                "row 0 name cached");
    test.assert(worldOverlayRows.bag.rowName[1][0] != 0, true,
                "lure row caches its fixed label");
    test.assert(worldOverlayRows.bag.rowName[1][1], static_cast<uint24_t>(0),
                "lure row has no second name part");

    // The open frame must not also buy from the fresh A edge: next frame
    // with no edge stays put and reads no metadata (draw is not called).
    FxReadCounter::resetFrame();
    WorldEngine::runMap(worldState());
    test.assert(player.coins, static_cast<uint8_t>(50), "steady frame no buy");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "steady frame zero FX reads");

    // Fresh B cannot open the root menu over the shop; it exits the shop.
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_B);
    test.assert(shopMenuWorldOpen(), false, "fresh B exits the shop");
    test.assert(collectionMenuWorldOpen(), false,
                "fresh B does not open the root menu");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "exit frame zero FX reads");

    // Reopen and buy one tonic atomically for 10 coins.
    faceShop();
    shopRequest(0);
    freshFrame();
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_A);
    test.assert(shopMenuWorldOpen(), true, "buy keeps the shop open");
    test.assert(player.coins, static_cast<uint8_t>(40), "price deducted");
    test.assert(bagCount(item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "one tonic added");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "buy uses cached row with zero FX reads");
    test.assert(FxReadCounter::markUpdate(), true, "buy transition zero reads");
    test.assert(FxReadCounter::renderExact(0), true,
                "buy frame declares no render reads");

    // Affordability refusal: coins < price leaves coins and bag unchanged.
    player.coins = 9;
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_A);
    test.assert(player.coins, static_cast<uint8_t>(9),
                "unaffordable purchase keeps coins");
    test.assert(bagCount(item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(1), "unaffordable purchase adds nothing");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "refusal performs zero FX reads");

    // Full-stack refusal at 99 leaves both wallet and stack unchanged.
    player.coins = 255;
    player.inventory.consumables[0] = 99;
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_A);
    test.assert(player.coins, static_cast<uint8_t>(255),
                "full-stack refusal keeps coins");
    test.assert(bagCount(item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(99), "full-stack refusal keeps stack");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "full-stack refusal reads no metadata");

    // Navigation: in-window moves read nothing; scrolling refreshes four rows.
    player.coins = 50;
    player.inventory.consumables[0] = 0;
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_DOWN);
    buttonFrame(INVENTORY_MENU_DOWN);
    buttonFrame(INVENTORY_MENU_DOWN);
    test.assert(worldOverlayRows.bag.view.cursor, static_cast<uint8_t>(3),
                "cursor reaches last first-page row");
    test.assert(worldOverlayRows.bag.view.windowStart,
                static_cast<uint8_t>(0), "window stays on first page");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "in-window move reads no metadata");
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_DOWN);
    test.assert(worldOverlayRows.bag.view.cursor, static_cast<uint8_t>(4),
                "cursor advances to fifth row");
    test.assert(worldOverlayRows.bag.view.windowStart,
                static_cast<uint8_t>(1), "window scrolls by one");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(4),
                "scroll reads shifted shop rows without name lookups");
    test.assert(FxReadCounter::markUpdate(), true,
                "scroll transition leaves zero steady reads");
    test.assert(FxReadCounter::renderExact(0), true,
                "scroll frame declares no render reads");
    test.assert(worldOverlayRows.bag.rowId[3], static_cast<uint8_t>(7),
                "scrolled bottom row is crystal");
    test.assert(worldOverlayRows.bag.rowPrice[3], static_cast<uint8_t>(5),
                "scrolled bottom row price");

    // Buy the scrolled fifth row (crystal, 5 coins).
    FxReadCounter::resetFrame();
    buttonFrame(INVENTORY_MENU_A);
    test.assert(player.coins, static_cast<uint8_t>(45),
                "scrolled selection buys its own row");
    test.assert(bagCount(item::ItemKind::Consumable, 7),
                static_cast<uint8_t>(1), "crystal added once");
    test.assert(bagCount(item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(0), "row 0 still empty");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "scrolled buy reads no metadata");

    // Exit and verify save round-trip of wallet + bag through SaveController.
    buttonFrame(INVENTORY_MENU_B);
    test.assert(shopMenuWorldOpen(), false, "shop exits after purchase");
    player.inventory.consumables[0] = 2;
    saveController();
    player = Player();
    item::inventoryClear(player.inventory);
    test.assert(SaveController::load(), true, "shop save loads");
    test.assert(player.walletCoins(), static_cast<uint8_t>(45),
                "wallet round-trips through snapshot load");
    test.assert(bagCount(item::ItemKind::Consumable, 0),
                static_cast<uint8_t>(2), "tonic round-trips");
    test.assert(bagCount(item::ItemKind::Consumable, 7),
                static_cast<uint8_t>(1), "crystal round-trips");

    // Wallet helper clamps at the one-byte cap and refuses overspend.
    Player wallet;
    wallet.walletSet(240);
    wallet.walletGrant(30);
    test.assert(wallet.walletCoins(), static_cast<uint8_t>(255),
                "wallet grant clamps to 255");
    test.assert(wallet.walletSpend(255), true, "wallet spend exact balance");
    test.assert(wallet.walletCoins(), static_cast<uint8_t>(0),
                "wallet spend reaches zero");
    test.assert(wallet.walletSpend(1), false, "wallet refuses overspend");
    test.assert(wallet.walletCoins(), static_cast<uint8_t>(0),
                "refused wallet spend leaves zero");

    // Shop 1 fixture row is isolated by shop id (price 1 for elixir).
    resetAll();
    faceShop();
    shopRequest(1);
    player.coins = 1;
    freshFrame();
    test.assert(shopMenuWorldOpen(), true, "shop 1 opens");
    test.assert(worldOverlayRows.bag.view.itemCount, static_cast<uint8_t>(1),
                "shop 1 has one row");
    test.assert(worldOverlayRows.bag.rowId[0], static_cast<uint8_t>(2),
                "shop 1 row is elixir");
    test.assert(worldOverlayRows.bag.rowPrice[0], static_cast<uint8_t>(1),
                "shop 1 price");
    buttonFrame(INVENTORY_MENU_A);
    test.assert(player.coins, static_cast<uint8_t>(0), "shop 1 buy deducts");
    test.assert(bagCount(item::ItemKind::Consumable, 2),
                static_cast<uint8_t>(1), "elixir added");
    buttonFrame(INVENTORY_MENU_B);
    shopMenuReset();

    suite.addTest(test);
    runner.addTestSuite(suite);
}
