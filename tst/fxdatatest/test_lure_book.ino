#include "harness/fx_globals.hpp"
#include "fxtest.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/lib/FxRead.hpp"
#include "src/save/SaveFile.hpp"

extern SaveFile saveState;

static void pressMenu(uint8_t button) {
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(button, true, player.inventory);
    collectionMenuWorldDraw(player.inventory);
}

// Compare against the packed frame without keeping a second framebuffer.
static bool sameFrame(uint16_t frame) {
    uint8_t bytes[16];
    for (uint16_t start=0; start<1024; start+=sizeof(bytes)) {
        FX::readDataBytes(lurePages + (static_cast<uint24_t>(frame)<<10) + start, bytes, sizeof(bytes));
        if (memcmp(bytes, Arduboy2Base::sBuffer + start, sizeof(bytes))) return false;
    }
    return true;
}

void setup() {
    fxTestSetup();
    FxTest test;
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Status,true,F("party status"));
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Sections,true,F("sections"));
    pressMenu(INVENTORY_MENU_A);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(9),false,F("unknown locked"));
    recordSeen(0);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(9),false,F("seen locked"));
    recordOwned(0);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(9),true,F("owned note"));
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(151),true,F("habitat"));
    for (uint8_t i=0;i<3;++i) pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Lures,true,F("lures"));
    for (uint8_t i=0;i<5;++i) pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(142),false,F("unfound locked"));
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,13,1);
    item::inventoryTake(player.inventory,item::ItemKind::Lure,13,1);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(142),true,F("spent pearl note"));
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(284),true,F("pearl map"));
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(426),true,F("visitors"));
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(568),true,F("sources"));
    pressMenu(INVENTORY_MENU_A);
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_B);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Root,true,F("returns to menu"));
    test.report(F("test_lure_book"));
}
void loop() { exit(0); }
