#include "harness/fx_globals.hpp"
#include "save_test.hpp"
#include "src/lib/FxReadCounter.hpp"

// P10 device proof on the real packed cart: the modal preview derives the
// offer group from the selected lure, spends nothing until a fresh
// confirm A, and commits exactly once through boxCommit. (The held-A
// justPressed path through WorldEngine::runMap lives in test_world_player.)
// FRAMEBUFFER PIXEL ASSERTS
// below check lit regions of the 128x64 sBuffer after drawOverlay(); they
// are pixel-presence proofs, not visual/legibility approval.
static bool regionLit(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    for (uint8_t y = y0; y < y1; ++y)
        for (uint8_t x = x0; x < x1; ++x)
            if (Arduboy2Base::sBuffer[(y >> 3) * 128 + x] != 0) return true;
    return false;
}

// Bit-exact row-bounded presence check: a page byte may contain ink on rows
// outside [y0,y1), so mask the exact rows the region owns.
static bool regionPixelLit(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    for (uint8_t y = y0; y < y1; ++y)
        for (uint8_t x = x0; x < x1; ++x)
            if ((Arduboy2Base::sBuffer[(y >> 3) * 128 + x] >> (y & 7)) & 1u)
                return true;
    return false;
}

static void boxPreviewDevice(FxTest &test) {
    save_fx_test_detail::fresh();
    player = Player();
    for (uint8_t i = 0; i < 3; ++i) player.clearSlot(i);
    item::inventoryClear(player.inventory);
    LureZone::closePicker();
    LureZone::clear();
    const uint8_t water = item::lureId(1, 0);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, water, 2);
    item::inventoryAdd(player.inventory, item::ItemKind::Lure,
                       item::lureId(0, 1), 1);

    // Picker -> offers: group derives from the cursor lure (water -> 2).
    LureZone::openPicker();
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(2),
                  F("device preview lists both stacks"));
    // Bounded native framebuffer geometry for the picker page: prompt row,
    // two rows at y8/y16 with a count at x1 and a single name at x17. Unused
    // rows/footer region below the drawn rows stay clear.
    LureZone::drawOverlay();
    test.expectEq(regionPixelLit(0, 0, 45, 8), true,
                  F("PICKER FRAMEBUFFER prompt row lit"));
    test.expectEq(regionPixelLit(1, 8, 16, 16), true,
                  F("PICKER FRAMEBUFFER row0 count lit"));
    test.expectEq(regionPixelLit(17, 8, 97, 16), true,
                  F("PICKER FRAMEBUFFER row0 label lit"));
    test.expectEq(regionPixelLit(1, 16, 16, 24), true,
                  F("PICKER FRAMEBUFFER row1 count lit"));
    test.expectEq(regionPixelLit(17, 16, 97, 24), true,
                  F("PICKER FRAMEBUFFER row1 label lit"));
    test.expectEq(regionPixelLit(0, 24, 128, 48), false,
                  F("PICKER FRAMEBUFFER unused rows stay clear"));
    test.expectEq(regionPixelLit(0,48,128,56),true,F("picker advertises preview and spend"));
    LureZone::pickerInput(LureZone::PICKER_BTN_DOWN); // water stack (id 3)
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Offers),
                  F("device A opens offers"));
    test.expectEq(LureZone::boxOfferLure(), water, F("device preview lure"));
    test.expectEq(LureZone::boxOfferGroup(), static_cast<uint8_t>(2),
                  F("device group derives from lure type"));
    const uint8_t waterOffers[3] = {0, 3, 6};
    for (uint8_t row = 0; row < 3; ++row) {
        uint8_t species;
        uint24_t name;
        uint8_t width;
        test.expectEq(LureZone::boxOfferRow(row, species, name, width), true,
                      F("device offer row resolves"));
        test.expectEq(species, waterOffers[row], F("device offer species"));
        test.expectEq(width <= 80, true, F("device offer width capped 80px"));
        test.expectEq(name != 0, true, F("device offer name cached"));
    }
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       water),
                  static_cast<uint8_t>(2), F("device preview spends nothing"));
    LureZone::drawOverlay();
    test.expectEq(regionLit(0, 0, 128, 8), true,
                  F("FRAMEBUFFER PIXEL ASSERT offers cost header lit"));
    test.expectEq(regionLit(8, 12, 88, 20), true,
                  F("FRAMEBUFFER PIXEL ASSERT offers first row lit"));
    test.expectEq(regionLit(8, 24, 88, 32), true,
                  F("FRAMEBUFFER PIXEL ASSERT offers second row lit"));
    test.expectEq(regionLit(0, 56, 70, 64), true,
                  F("FRAMEBUFFER PIXEL ASSERT offers A/B footer lit"));

    // Scroll, confirm, and walk the B edges back: still nothing spent.
    LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    test.expectEq(LureZone::boxOfferCursor(), static_cast<uint8_t>(1),
                  F("device offer scroll moves cursor"));
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Confirm),
                  F("device A opens confirmation"));
    LureZone::drawOverlay();
    test.expectEq(regionLit(0, 0, 88, 8), true,
                  F("FRAMEBUFFER PIXEL ASSERT confirm cost header lit"));
    test.expectEq(regionLit(0, 12, 90, 20), true,
                  F("FRAMEBUFFER PIXEL ASSERT confirm selected row lit"));
    test.expectEq(regionPixelLit(2,27,96,33),true,F("confirm shows opening move"));
    test.expectEq(regionPixelLit(0,34,128,40),false,F("confirm hides other candidates"));
    test.expectEq(regionLit(0, 56, 60, 64), true,
                  F("FRAMEBUFFER PIXEL ASSERT confirm footer lit"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Offers),
                  F("device B confirm returns to offers"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Picker),
                  F("device B offers returns to picker"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       water),
                  static_cast<uint8_t>(2), F("device B edges spend nothing"));

    // Direct confirm: one fresh A commits exactly once. (The held-A
    // justPressed path through WorldEngine::runMap is proven in
    // test_world_player, which already links the world; pulling World.cpp
    // into this suite overflowed its sketch.)
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureZone::boxResult()),
                  static_cast<uint8_t>(LureZone::BoxResult::Stored),
                  F("device confirm stores once"));
    test.expectEq(item::inventoryCount(player.inventory, item::ItemKind::Lure,
                                       water),
                  static_cast<uint8_t>(1), F("device confirm spends one"));
    {
        StoreRecord rec = {};
        test.expectEq(storeRead(0, rec), true, F("device stored record reads"));
        test.expectEq(rec.id, waterOffers[0],
                      F("device stored species is the water choice"));
    }
    LureZone::drawOverlay();
    test.expectEq(regionLit(0, 0, 45, 8), true,
                  F("FRAMEBUFFER PIXEL ASSERT stored result lit"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.expectEq(LureZone::pickerOpen(), false,
                  F("flash B dismisses the stored result"));
    LureZone::closePicker();
}

static void emptyPickerDevice(FxTest &test) {
    save_fx_test_detail::fresh();
    player = Player();
    item::inventoryClear(player.inventory);
    LureZone::closePicker();
    LureZone::clear();
    LureZone::openPicker();
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(0),
                  F("empty picker lists no stacks"));
    LureZone::drawOverlay();
    test.expectEq(regionPixelLit(0, 0, 45, 8), true,
                  F("PICKER FRAMEBUFFER empty prompt lit"));
    test.expectEq(regionPixelLit(0, 24, 45, 32), true,
                  F("PICKER FRAMEBUFFER empty message lit"));
    test.expectEq(regionPixelLit(0, 36, 95, 44), true,
                  F("PICKER FRAMEBUFFER empty gather hint lit"));
    test.expectEq(regionPixelLit(0, 8, 128, 24), false,
                  F("PICKER FRAMEBUFFER empty page draws no rows"));
    test.expectEq(regionPixelLit(0, 44, 128, 64), false,
                  F("PICKER FRAMEBUFFER empty page bottom stays clear"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.expectEq(LureZone::pickerOpen(), false, F("empty picker B closes"));
    LureZone::closePicker();
}

void setup() {
    fxTestSetup();
    FxTest test;
    test_saveBoxCommit(test);
    boxPreviewDevice(test);
    emptyPickerDevice(test);
    test.report(F("test_box_commit"));
}
void loop() { exit(0); }
