#pragma once

#include "test.hpp"
#include <cstring>
#include <Arduboy2.h>
#include "src/FXDataFake.hpp"
#include "src/WorldInteractionFake.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/globals.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/save/SaveFile.hpp"

// Defined in tst/main.cpp beside the other world input fakes.
namespace worldMovementFake {
void reset();
void requestButtons(uint8_t buttons);
uint16_t inputCalls();
}

void InventoryMenuTest(TestSuite &suite) {
    Test test(__func__);
    item::Inventory inv;
    item::inventoryClear(inv);
    InventoryMenu menu = {};
    item::setHeldLure(0xFF);

    // Packed IDs are stored in list order. Only the selection index is
    // relative to the current three-row window.
    FxReadCounter::resetFrame();
    inventoryMenuOpen(menu, inv);
    test.assert(menu.view.itemCount, uint8_t(0), "empty bag has no rows");
    test.assert(inventoryMenuSelect(menu).kind, MenuIntentKind::None,
                "empty bag selects nothing");
    item::inventoryAdd(inv, item::ItemKind::Lure, 11, 1);
    item::setHeldLure(11);
    inventoryMenuOpen(menu, inv);
    test.assert(menu.view.itemCount, uint8_t(0), "held-only bag is empty");
    test.assert(inventoryMenuSelect(menu).kind, MenuIntentKind::None,
                "held-only bag has no selectable item");
    item::setHeldLure(0xFF);
    item::inventoryClear(inv);

    item::inventoryAdd(inv, item::ItemKind::Consumable, 2, 1);
    inventoryMenuOpen(menu, inv);
    test.assert(menu.view.itemCount, uint8_t(1), "single item opens one row");
    const MenuIntent single = inventoryMenuSelect(menu);
    test.assert(single.kind, MenuIntentKind::SelectItem, "selection returns item intent");
    test.assert(single.index, uint8_t(0), "selection is the visible row");
    test.assert(menu.bagIds[0], uint8_t(24), "consumable 2 uses illustration 24");

    item::inventoryClear(inv);
    for (uint8_t id = 0; id < 4; ++id)
        item::inventoryAdd(inv, item::ItemKind::Lure, id, 1);
    item::inventoryAdd(inv, item::ItemKind::Consumable, 3, 1);
    inventoryMenuOpen(menu, inv);
    test.assert(menu.view.itemCount, uint8_t(5), "five nonzero items are listed");
    test.assert(menu.view.rows, uint8_t(3), "three illustrated rows");
    test.assert(menu.view.windowStart, uint8_t(0), "initial window starts at zero");
    for (uint8_t id = 0; id < 4; ++id)
        test.assert(menu.bagIds[id], id, "lures precede consumables in inventory order");
    test.assert(menu.bagIds[4], uint8_t(25), "offscreen consumable cached on open");
    inventoryMenuMove(menu, inv, 1);
    test.assert(menu.view.cursor, uint8_t(1), "move advances selection");
    test.assert(menu.view.windowStart, uint8_t(0), "cursor stays in the window");
    inventoryMenuMove(menu, inv, 100);
    test.assert(menu.view.cursor, uint8_t(4), "move clamps at end");
    test.assert(menu.view.windowStart, uint8_t(2), "window follows end cursor");
    const MenuIntent scrolled = inventoryMenuSelect(menu);
    test.assert(scrolled.kind, MenuIntentKind::SelectItem, "scrolled item intent");
    test.assert(scrolled.index, uint8_t(2), "selection stays window-relative");
    test.assert(menu.bagIds[menu.view.windowStart + scrolled.index], uint8_t(25),
                "consumable 3 does not alias lure 3");
    inventoryMenuMove(menu, inv, -100);
    test.assert(menu.view.cursor, uint8_t(0), "scroll returns to beginning");
    test.assert(menu.view.windowStart, uint8_t(0), "window returns to beginning");
    test.assert(menu.bagIds[0], uint8_t(0), "first item remains cached");

    // Fill every storage slot. Reserved lure IDs 22 and 23 cannot duplicate
    // consumable illustrations or overflow the 30-item world cache.
    item::inventoryClear(inv);
    for (uint8_t id = 0; id < item::LURE_COUNT; ++id)
        item::inventoryAdd(inv, item::ItemKind::Lure, id, 1);
    for (uint8_t id = 0; id < item::CONSUMABLE_COUNT; ++id)
        item::inventoryAdd(inv, item::ItemKind::Consumable, id, 1);
    inventoryMenuOpen(menu, inv);
    test.assert(menu.view.itemCount, uint8_t(30), "all authored items listed once");
    for (uint8_t id = 0; id < 30; ++id)
        test.assert(menu.bagIds[id], id, "full bag illustration order");
    inventoryMenuMove(menu, inv, -100);
    test.assert(menu.view.cursor, uint8_t(0), "up at the first row does not wrap");
    inventoryMenuMove(menu, inv, 100);
    test.assert(menu.view.cursor, uint8_t(29), "down clamps at the last row");
    test.assert(menu.view.windowStart, uint8_t(27), "end window holds three rows");
    test.assert(inventoryMenuSelect(menu).index, uint8_t(2), "last selection is visible");
    inventoryMenuMove(menu, inv, 1);
    test.assert(menu.view.cursor, uint8_t(29), "down at the last row does not wrap");
    test.assert(FxReadCounter::count(), uint8_t(0), "bag open and scroll need no metadata");

    // World overlay through the field menu: fresh B opens the
    // root, Down then A opens the bag, B closes it back to the root, and world motion
    // stays frozen for every frame a page is up.
    LureZone::dismissIntro();
    LureZone::closePicker();
    dialogMenu.clear();
    item::inventoryClear(LureZone::inventory());
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure, item::lureId(1, 0), 2);
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Consumable, 4, 3);
    gameState.playerLocation = static_cast<uint16_t>((64u << 8) | 7u);
    WorldEngine::init(worldState());
    worldMovementFake::reset();
    test.assert(inventoryMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()), false,
                "B cannot open the bag while the world is busy");
    test.assert(inventoryMenuWorldOpen(), false, "busy world leaves the bag closed");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), true, "fresh B opens the world root menu");
    test.assert(inventoryMenuWorldOpen(), false, "the root menu does not open the bag directly");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_DOWN;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = INVENTORY_MENU_A;
    WorldEngine::runMap(worldState());
    test.assert(inventoryMenuWorldOpen(), true, "A on BAG opens the bag page");
    test.assert(inventoryMenuWorldInput(0, false, LureZone::inventory()), true,
                "open page owns the world frame even when not idle");

    const uint16_t frozenLocation = gameState.playerLocation;
    worldInteractionFake::pickerButtons = 0;
    worldMovementFake::requestButtons(LEFT_BUTTON);
    WorldEngine::runMap(worldState());
    test.assert(worldMovementFake::inputCalls(), static_cast<uint16_t>(0),
                "open page never samples world movement");
    test.assert(gameState.playerLocation, frozenLocation,
                "open page cannot advance world movement");
    test.assert(worldState().motion.step, static_cast<uint8_t>(0),
                "open page leaves the step cursor parked");

    const uint8_t beforeCount = item::inventoryCount(LureZone::inventory(),
                                                     item::ItemKind::Lure,
                                                     item::lureId(1, 0));
    WorldEngine::runMap(worldState()); // A edge is not set; page still owns frame
    worldInteractionFake::pickerButtons = INVENTORY_MENU_A;
    WorldEngine::runMap(worldState());
    test.assert(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                     item::lureId(1, 0)),
                beforeCount, "A selection does not consume an item");
    test.assert(inventoryMenuWorldOpen(), true, "A selection keeps the page open");

    const auto &view = worldOverlayRows.bag.view;
    FxReadCounter::resetFrame();
    inventoryMenuWorldDraw(LureZone::inventory());
    worldInteractionFake::pickerButtons = INVENTORY_MENU_RIGHT;
    WorldEngine::runMap(worldState());
    inventoryMenuWorldDraw(LureZone::inventory());
    test.assert(worldOverlayRows.bag.bagIds[0], uint8_t(3), "right opens Lures");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_LEFT;
    WorldEngine::runMap(worldState());
    test.assert(worldOverlayRows.bag.bagIds[0], uint8_t(26), "left opens Items");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_A;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(inventoryMenuWorldOpen(), true, "B from zoom keeps the list open");
    test.assert(view.cursor, uint8_t(0), "list retains the inspected item");
    inventoryMenuWorldDraw(LureZone::inventory());
    test.assert(FxReadCounter::count(), uint8_t(0), "list and zoom draw without metadata");
    test.assert(LureZone::inventory().consumables[4], static_cast<uint8_t>(3),
                "inspecting a consumable spends nothing");
    test.assert(gameState.playerLocation, frozenLocation, "zoom keeps the world frozen");

    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(inventoryMenuWorldOpen(), false, "fresh B closes the bag page");
    test.assert(collectionMenuWorldOpen(), true, "B from the bag returns to the root menu");
    worldInteractionFake::pickerButtons = 0;
    worldMovementFake::reset();
    WorldEngine::runMap(worldState());
    test.assert(gameState.playerLocation, frozenLocation,
                "the root menu still freezes the world");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), false, "fresh B closes the root menu");
    worldInteractionFake::pickerButtons = 0;
    worldMovementFake::reset();
    WorldEngine::runMap(worldState());
    test.assert(gameState.playerLocation, frozenLocation, "world resumes without stepping");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_B;
    WorldEngine::runMap(worldState());
    test.assert(collectionMenuWorldOpen(), true, "a later fresh B reopens the root menu");
    worldInteractionFake::pickerButtons = INVENTORY_MENU_DOWN;
    WorldEngine::runMap(worldState());
    worldInteractionFake::pickerButtons = INVENTORY_MENU_A;
    WorldEngine::runMap(worldState());
    test.assert(inventoryMenuWorldOpen(), true, "A on BAG reopens the bag page");
    worldInteractionFake::pickerButtons = 0;
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    test.assert(inventoryMenuWorldOpen(), false, "final close leaves the world page clear");
    test.assert(collectionMenuWorldOpen(), false, "final close leaves the root menu clear");
    item::inventoryClear(LureZone::inventory());

    suite.addTest(test);
}

void InventoryTabPositionTest(TestSuite &suite) {
    Test test(__func__);
    item::Inventory inv;
    item::inventoryClear(inv);
    const auto oldHeldLure = item::heldLure();
    item::setHeldLure(0xFF);
    for (uint8_t id = 0; id < 5; ++id) {
        item::inventoryAdd(inv, item::ItemKind::Consumable, id, 1);
        item::inventoryAdd(inv, item::ItemKind::Lure, id + 6, 1);
    }

    // Four visible Keys. All other directory rows require and exclude flag 0.
    const auto oldBase = fxDataFake::dataBase;
    const auto oldFlags = saveState.flags[0];
    uint8_t oldDirectory[3 * (bagTabs - bagKeys) / 1539];
    std::memcpy(oldDirectory, fxDataFake::dataBytes, sizeof(oldDirectory));
    fxDataFake::dataBase = bagKeys;
    std::memset(fxDataFake::dataBytes, 0, sizeof(oldDirectory));
    saveState.flags[0] = 1;
    for (uint8_t i = 0; i < 4; ++i) fxDataFake::dataBytes[3 * i + 2] = 1;

    const auto &bag = worldOverlayRows.bag;
    const auto &v = bag.view;
    const auto press = [&](uint8_t edge) { inventoryMenuWorldInput(edge, true, inv); };
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_LEFT);
    test.assert(v.itemCount >= 1 && bag.bagIds[0] == 0, true,
                "World Map is first on Keys without a flag");
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_B);
    test.assert(bag.bagIds[v.cursor] == 0, true, "B returns from map to its key row");
    press(INVENTORY_MENU_RIGHT);
    for (uint8_t i = 0; i < 4; ++i) press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_UP); // In zoom, move back inside the last window.
    press(INVENTORY_MENU_RIGHT);
    test.assert(v.cursor == 0 && v.windowStart == 0, true, "Lures starts at the top");
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_LEFT);
    test.assert(v.cursor == 3 && v.windowStart == 2, true, "Items retains its zoom position");
    test.assert(inventoryMenuSelect(bag).index == 1 && bag.bagIds[3] == 25, true,
                "item 3 remains selected on the middle row");
    press(INVENTORY_MENU_LEFT);
    test.assert(v.itemCount, uint8_t(4), "left from Items wraps to Keys");
    for (uint8_t i = 0; i < 3; ++i) press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_RIGHT);
    test.assert(v.cursor == 3 && v.windowStart == 2, true, "wrap restores Items again");
    press(INVENTORY_MENU_RIGHT);
    test.assert(v.cursor == 1 && v.windowStart == 0 && bag.bagIds[1] == 7, true,
                "Lures remembers its own selection");
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_B);
    test.assert(inventoryMenuWorldOpen() && v.cursor == 1 && v.windowStart == 0, true,
                "B returns from zoom to the selected lure");
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_RIGHT);
    test.assert(v.cursor == 3 && v.windowStart == 1, true, "Keys retains its own window");
    press(INVENTORY_MENU_B);
    test.assert(inventoryMenuWorldOpen(), false, "switching from zoom lands on a list");

    item::inventoryClear(inv);
    item::inventoryAdd(inv, item::ItemKind::Consumable, 7, 1);
    press(INVENTORY_MENU_B);
    test.assert(v.itemCount == 1 && bag.bagIds[0] == 29 && !v.cursor && !v.windowStart,
                true, "fresh open starts at the first remaining item");
    press(INVENTORY_MENU_RIGHT);
    test.assert(!v.itemCount && !v.cursor && !v.windowStart, true, "empty Lures resets");
    test.assert(inventoryMenuSelect(bag).kind, MenuIntentKind::None, "empty tab has no selection");
    press(INVENTORY_MENU_RIGHT);
    test.assert(v.itemCount == 4 && !v.cursor && !v.windowStart, true, "fresh open resets Keys");
    press(INVENTORY_MENU_B);

    item::setHeldLure(oldHeldLure);
    saveState.flags[0] = oldFlags;
    fxDataFake::dataBase = oldBase;
    std::memcpy(fxDataFake::dataBytes, oldDirectory, sizeof(oldDirectory));
    FxReadCounter::resetFrame();
    suite.addTest(test);
}

void InventoryMenuSuite(TestRunner &runner) {
    TestSuite suite("Inventory Menu");
    InventoryMenuTest(suite);
    InventoryTabPositionTest(suite);
    runner.addTestSuite(suite);
}
