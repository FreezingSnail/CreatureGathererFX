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
static bool sameFrame(uint8_t frame) {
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
    for (uint8_t i=0;i<3;++i) pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_A);
    bool digits = true;
    for (uint8_t col=67;col<82;col+=5) {
        uint8_t ink = 0;
        for (uint8_t j=0;j<5;++j) ink |= Arduboy2Base::sBuffer[col+j];
        digits &= ink!=0;
    }
    test.expectEq(digits,true,F("compendium total has three digits"));
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_DOWN);
    test.expectEq(sameFrame(4),true,F("lure book on root"));
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Lures,true,F("book opens"));
    // Pearl is the sixth design. Source pages are available before pickup.
    for (uint8_t i=0;i<5;++i) pressMenu(INVENTORY_MENU_DOWN);
    const uint8_t pearl = FxRead::indexed8(lureNav,10*8+2);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(pearl),true,F("source portrait from high FX address"));
    pressMenu(INVENTORY_MENU_A);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(pearl),true,F("notes locked until first discovery"));
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,13,1);
    item::inventoryTake(player.inventory,item::ItemKind::Lure,13,1);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(24),true,F("spent pearl keeps its field note"));
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameFrame(62),true,F("Crystal visitor preview"));
    test.expectEq(item::lureRouteUsed(29),false,F("read only preview"));
    item::markLureRoute(29);
    pressMenu(0);
    test.expectEq(sameFrame(62),false,F("USED overlay on successful visit"));
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_B);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Root,true,F("returns to menu"));
    test.report(F("test_lure_book"));
}
void loop() { exit(0); }
