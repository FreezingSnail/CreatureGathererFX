#pragma once
// Permanent device proof for the first-beta menu metadata-read policy
// (CreatureGathererFX-jp8.4.10). Every current menu is exercised through its
// production entry point on the real FX image and the logical read counter:
// lookups are allowed only on the transition that resolves them and a steady
// frame performs none. Raster blits are not part of the counter.
//
// Scope is the shipping beta world views: the BAG/COLLECTION root and bag
// pages, the lure picker, and full-world dialogs. The duel BattleMenu page
// matrix lives in test_items.ino beside the shared item pages; arena suites
// keep their own enabled-profile counter proof.
//
// Wired by tst/fxdatatest/test_world_bag.ino.

#include "fxtest.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/DialogMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"

namespace menurun_test_detail {

StoreRecord storedCreature(uint8_t id, uint16_t exp, uint8_t hpEncoded = 0) {
    StoreRecord record = {};
    record.id = id;
    record.exp = exp;
    record.attackMask = 2;
    record.hpEncoded = hpEncoded;
    return record;
}

// Both v3 checkpoint sectors are erased before a scenario so the store starts
// from erased storage instead of another case's committed data.
void eraseStore() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
    storeFresh();
}

void closeWorldMenu() {
    for (uint8_t i = 0; i < 4 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    if (inventoryMenuWorldOpen())
        inventoryMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
}

// --- Full-world dialogs ----------------------------------------------------
// The u8 page queue is RAM-only: push/pop perform no metadata reads, page ID
// 255 is a live entry distinct from an empty queue, and drawing the resident
// panel is raster-only (no program-data lookup).
void menuRunDialogs(FxTest &test) {
    dialogMenu.clear();
    FxReadCounter::resetFrame();
    test.expectEq(dialogMenu.pushScriptPage(0),
                  true, F("world dialog push accepted"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("dialog push reads no metadata"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("dialog push stays steady"));
    for (uint8_t frame = 0; frame < 3; ++frame) dialogMenu.drawPopMenu();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("dialog draw is raster only"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("dialog render reads no metadata"));

    FxReadCounter::resetFrame();
    test.expectEq(dialogMenu.pushScriptPage(1),
                  true, F("queued dialog accepted"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("queued push reads nothing"));
    dialogMenu.popMenu();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("pop reads no metadata"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("dialog pop stays steady"));
    FxReadCounter::resetFrame();
    dialogMenu.popMenu();
    test.expectEq(dialogMenu.peek(), false, F("last dialog closes"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("closing the last dialog reads nothing"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("empty dialog close stays steady"));

    FxReadCounter::resetFrame();
    test.expectEq(dialogMenu.peek(), false, F("empty queue has no head"));
    test.expectEq(dialogMenu.pushScriptPage(1535), true,
                  F("max page dialog accepted"));
    test.expectEq(dialogMenu.pageIndex[0], static_cast<uint16_t>(1535),
                  F("max page id retained"));
    test.expectEq(dialogMenu.peek(), true,
                  F("max page id is not the empty queue"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("max page push reads no metadata"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("max page push stays steady"));
    dialogMenu.clear();
    test.expectEq(dialogMenu.peek(), false, F("clear empties the queue"));
    dialogMenu.drawPopMenu();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty script draw reads nothing"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("empty queue renders no metadata"));
    dialogMenu.clear();
}

// --- Lure picker -----------------------------------------------------------
// Five visible rows use direct raw lure labels, so opening and scrolling the
// lure list resolve no name table entries. The P10 modal flow still reads
// offer options/names on entry and commit data on confirm.
void menuRunPicker(FxTest &test) {
    item::inventoryClear(LureZone::inventory());
    for (uint8_t id = 0; id < 6; ++id)
        item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure, id, 1);
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Consumable, 0, 1);
    LureZone::closePicker();
    LureZone::clear();

    FxReadCounter::resetFrame();
    LureZone::openPicker();
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(6),
                  F("picker lists only the six lures"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("picker open uses raw lure labels"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("picker open is a transition"));
    for (uint8_t frame = 0; frame < 3; ++frame) {
        LureZone::pickerInput(0);
        LureZone::drawOverlay();
    }
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("steady picker frames read no names"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("picker render reads no metadata"));

    FxReadCounter::resetFrame();
    for (uint8_t step = 0; step < 4; ++step)
        LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    test.expectEq(LureZone::pickerWindow(), static_cast<uint8_t>(0),
                  F("in-window cursor moves keep the window"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("in-window picker moves read no names"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("in-window picker move is steady"));

    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_DOWN);
    test.expectEq(LureZone::pickerWindow(), static_cast<uint8_t>(1),
                  F("the fifth cursor step scrolls the window"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("picker scroll uses cached raw labels"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("picker scroll is a transition"));
    FxReadCounter::resetFrame();
    for (uint8_t step = 0; step < 4; ++step)
        LureZone::pickerInput(LureZone::PICKER_BTN_UP);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("scroll-back cursor moves keep the cache"));
    LureZone::pickerInput(LureZone::PICKER_BTN_UP);
    test.expectEq(LureZone::pickerWindow(), static_cast<uint8_t>(0),
                  F("scroll-back reaches the first window"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("scroll back uses cached raw labels"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("picker scroll back is a transition"));

    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.expectEq(LureZone::pickerOpen(), false, F("B closes the picker"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("picker close reads nothing"));
    test.expectEq(FxReadCounter::markUpdate(), true, F("picker close stays steady"));

    // P10 modal flow: A previews (offer bytes + three species names),
    // A confirms (no reads), a fresh A commits (the transaction's two
    // transition reads), and the stored result dismisses with A.
    FxReadCounter::resetFrame();
    LureZone::openPicker();
    FxReadCounter::resetFrame();
    test.expectEq(LureZone::pickerInput(LureZone::PICKER_BTN_A), false,
                  F("A opens the preview without spending"));
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Offers),
                  F("preview shows offers"));
    test.expectEq(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                       item::lureId(0, 0)),
                  static_cast<uint8_t>(1), F("preview spends nothing"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("offer entry reads the trio once, names use fixed offsets"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("offer entry is a transition"));
    FxReadCounter::resetFrame();
    for (uint8_t frame = 0; frame < 3; ++frame) {
        LureZone::pickerInput(0);
        LureZone::drawOverlay();
    }
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("steady offer frames read nothing"));
    test.expectEq(LureZone::pickerInput(LureZone::PICKER_BTN_DOWN), false,
                  F("offer scroll spends nothing"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("offer scroll reads no names"));
    LureZone::pickerInput(LureZone::PICKER_BTN_UP);
    FxReadCounter::resetFrame();
    test.expectEq(LureZone::pickerInput(LureZone::PICKER_BTN_A), false,
                  F("A opens confirmation"));
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Confirm),
                  F("confirmation shows the choice"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("confirmation entry reads nothing"));
    FxReadCounter::resetFrame();
    test.expectEq(LureZone::pickerInput(LureZone::PICKER_BTN_A), false,
                  F("confirm A shows the result"));
    test.expectEq(static_cast<uint8_t>(LureZone::boxResult()),
                  static_cast<uint8_t>(LureZone::BoxResult::Stored),
                  F("confirm stores exactly once"));
    test.expectEq(static_cast<uint8_t>(LureZone::boxPage()),
                  static_cast<uint8_t>(LureZone::BoxPage::Picker),
                  F("single result flashes on the picker"));
    test.expectEq(LureZone::pickerOpen(), true,
                  F("the result stays until dismissed"));
    test.expectEq(LureZone::active(), false,
                  F("the exchange activates no zone"));
    test.expectEq(static_cast<uint8_t>(item::inventoryCount(
                      LureZone::inventory(), item::ItemKind::Lure,
                      item::lureId(0, 0))),
                  static_cast<uint8_t>(0), F("cursor lure taken from the bag"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(2),
                  F("commit reads offers plus mask"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("commit is a declared transition"));
    FxReadCounter::resetFrame();
    LureZone::drawOverlay();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("result draw reads nothing"));
    test.expectEq(LureZone::pickerInput(LureZone::PICKER_BTN_B), false,
                  F("flash B dismisses"));
    test.expectEq(LureZone::pickerOpen(), false,
                  F("result dismissal closes the picker"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("result dismissal reads nothing"));
    LureZone::clear();

    // Empty bag: open, A refusal and draw are all zero-read steady states.
    item::inventoryClear(LureZone::inventory());
    FxReadCounter::resetFrame();
    LureZone::openPicker();
    test.expectEq(LureZone::pickerCount(), static_cast<uint8_t>(0),
                  F("empty picker lists nothing"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty picker open reads nothing"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("empty picker open is steady"));
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(LureZone::pickerFeedback(), false,
                  F("empty picker refuses the deposit"));
    LureZone::drawOverlay();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty picker refusal and draw read nothing"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);

    // The last lure: the modal commit empties the stack (two transition
    // reads), the result dismisses to a closed picker, and fresh edges on
    // the closed picker are inert zero-read states.
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                       item::lureId(1, 0), 1);
    FxReadCounter::resetFrame();
    LureZone::openPicker();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("single-lure open uses raw label"));
    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("last-lure preview reads one trio"));
    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("last-lure confirmation reads nothing"));
    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(static_cast<uint8_t>(LureZone::boxResult()),
                  static_cast<uint8_t>(LureZone::BoxResult::Stored),
                  F("last-lure confirm stores"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(2),
                  F("last-lure commit reads offers plus mask"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("last-lure commit is a transition"));
    test.expectEq(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                       item::lureId(1, 0)),
                  static_cast<uint8_t>(0),
                  F("committing the last lure empties its stack"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    test.expectEq(LureZone::pickerOpen(), false,
                  F("result dismissal closes the emptied picker"));
    FxReadCounter::resetFrame();
    LureZone::pickerInput(LureZone::PICKER_BTN_A);
    test.expectEq(item::inventoryCount(LureZone::inventory(), item::ItemKind::Lure,
                                       item::lureId(1, 0)),
                  static_cast<uint8_t>(0), F("a closed picker ignores A"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("closed-picker refusal reads nothing"));
    LureZone::pickerInput(LureZone::PICKER_BTN_B);
    LureZone::clear();
    item::inventoryClear(LureZone::inventory());
}

// --- World BAG/COLLECTION root --------------------------------------------
// Root navigation is RAM-only. The bag page uses three rows of packed art;
// the collection list uses direct labels on open and on
// a window scroll, and a swap checks max HP and loads the incoming member.
void menuRunWorld(FxTest &test) {
    item::Inventory &bag = LureZone::inventory();
    item::inventoryClear(bag);
    closeWorldMenu();

    // Empty bag through the root: every step and frame reads nothing.
    FxReadCounter::resetFrame();
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, true, bag), true,
                  F("fresh B opens the root"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("root open reads nothing"));
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Bag),
                  F("A opens BAG"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty bag open reads nothing"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("empty bag open is steady"));
    for (uint8_t frame = 0; frame < 3; ++frame) {
        collectionMenuWorldInput(0, false, bag);
        collectionMenuWorldDraw(bag);
    }
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty bag frames read nothing"));
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag); // never takes an item
    test.expectEq(item::inventoryNonZeroCount(bag), static_cast<uint8_t>(0),
                  F("BAG A never takes the empty bag"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    test.expectEq(collectionMenuWorldOpen(), false, F("root B closes the menu"));

    // Scroll the four lures separately from the consumable.
    for (uint8_t id = 0; id < 4; ++id)
        item::inventoryAdd(bag, item::ItemKind::Lure, id, 1);
    item::inventoryAdd(bag, item::ItemKind::Consumable, 4, 1);
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, bag);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("bag open caches illustration IDs"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("bag open is a transition"));
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    FxReadCounter::resetFrame();
    for (uint8_t step = 0; step < 2; ++step)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("in-window bag moves read nothing"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("in-window bag move is steady"));
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("bag scroll uses cached raw labels"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("bag scroll is a transition"));
    const auto &bagView = worldOverlayRows.bag.view;
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_LEFT, false, bag);
    test.expectEq(bagView.itemCount == 1 && !bagView.cursor && !bagView.windowStart,
                  true, F("Items at top"));
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(bagView.itemCount == 4 && bagView.cursor == 3 &&
                  bagView.windowStart == 1 && FxReadCounter::count() == 0 &&
                  FxReadCounter::markUpdate(), true, F("Lures restored"));
    for (uint8_t frame = 0; frame < 2; ++frame) collectionMenuWorldDraw(bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("bag draw reads only the cache"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("bag render reads no metadata"));
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    collectionMenuWorldDraw(bag);
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    test.expectEq(collectionMenuWorldPage() == CollectionPage::Bag &&
                  worldOverlayRows.bag.view.cursor == 3 && bag.consumables[4] == 1 &&
                  FxReadCounter::count() == 0 && FxReadCounter::markUpdate() &&
                  FxReadCounter::renderExact(0), true, F("zoom back to BAG"));
    // Switch out of Items detail. A single B must now reach the root.
    collectionMenuWorldInput(INVENTORY_MENU_LEFT, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_RIGHT, false, bag);
    test.expectEq(bagView.cursor == 3 && bagView.windowStart == 1 &&
                  bag.lures[3] == 1 && bag.consumables[4] == 1,
                  true, F("zoom to Lures"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    test.expectEq(collectionMenuWorldPage() == CollectionPage::Root, true, F("bag to root"));
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);
    test.expectEq(collectionMenuWorldPage() == CollectionPage::Bag &&
                  bagView.itemCount == 1 && !bagView.cursor && !bagView.windowStart,
                  true, F("fresh Items"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    item::inventoryClear(bag);

    // Empty collection list, then a populated one: open/scroll/page/back.
    eraseStore();
    closeWorldMenu();
    FxReadCounter::resetFrame();
    collectionMenuOpenStorage();
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::List),
                  F("A opens the empty collection"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty collection open reads nothing"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("empty collection open is steady"));
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag); // no row to confirm
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("empty collection A reads nothing"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag); // back to root
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag); // close

    for (uint8_t i = 0; i < 2; ++i) {
        uint8_t slot = 255;
        storeAdd(storedCreature(static_cast<uint8_t>(10 + i),
                                static_cast<uint16_t>(10 + i)), slot);
    }
    closeWorldMenu();
    FxReadCounter::resetFrame();
    collectionMenuOpenStorage();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("two rows use direct labels"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("collection open is a transition"));
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("in-window collection move reads nothing"));
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag); // party page
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Party),
                  F("A opens the party-slot page"));
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag); // confirm slot 2
    test.expectEq(collectionMenuWorldChoice().partySlot, static_cast<uint8_t>(2),
                  F("confirmation carries party slot 2"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("picker resolves HP on entry"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("party page navigation is steady"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag); // list
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag); // root
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag); // closed
    test.expectEq(collectionMenuWorldOpen(), false, F("root B closes the menu"));

    // Eight instances: the window scrolls one four-row page at a time.
    eraseStore();
    for (uint8_t i = 0; i < 8; ++i) {
        uint8_t slot = 255;
        storeAdd(storedCreature(static_cast<uint8_t>(10 + i),
                                static_cast<uint16_t>(20 + i)), slot);
    }
    closeWorldMenu();
    FxReadCounter::resetFrame();
    collectionMenuOpenStorage();
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("eight-row collection opens without lookups"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("collection open stays in budget"));
    FxReadCounter::resetFrame();
    for (uint8_t step = 0; step < 3; ++step)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("three in-window steps read nothing"));
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("the fourth step scrolls without lookups"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("collection scroll is a transition"));
    collectionMenuWorldDraw(bag);
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("collection draw uses direct labels"));
    test.expectEq(FxReadCounter::renderExact(0), true,
                  F("collection render reads no metadata"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);
    collectionMenuWorldInput(INVENTORY_MENU_B, false, bag);

    // Box-to-party replacement installs exactly one species read; the
    // already-assigned refusal reads nothing and mutates nothing.
    eraseStore();
    player = Player();
    uint8_t outgoing = 255;
    uint8_t incoming = 255;
    uint8_t fullHP = 255;
    storeAdd(storedCreature(3, 126, 5), outgoing); // 4 current HP
    storeAdd(storedCreature(6, 200, 3), incoming); // 2 current HP
    storeAdd(storedCreature(9, 30, 0), fullHP);    // legacy full HP
    storeAssign(0, outgoing, 4);
    player.creatureHPs[0] = 4;
    closeWorldMenu();
    collectionMenuOpenStorage();
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag); // already in party
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag); // confirm slot 1
    test.expectEq(collectionMenuWorldApplyChoice(player), false,
                  F("already-assigned row publishes no choice"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                  static_cast<uint8_t>(CollectionFeedback::InParty),
                  F("already-assigned refusal is reported"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(0),
                  F("party confirm reuses cached list"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("already-assigned refusal stays steady"));

    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag); // row 1
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);    // party page
    collectionMenuWorldInput(INVENTORY_MENU_UP, false, bag);   // first vacancy -> lead
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);    // confirm slot 1
    FxReadCounter::resetFrame();
    test.expectEq(collectionMenuWorldApplyChoice(player), true,
                  F("box-to-party swap is consumed"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("swap loads member with cached HP"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("swap transition is declared"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(6),
                  F("the incoming instance is installed"));
    test.expectEq(player.creatureHPs[0], static_cast<uint8_t>(2),
                  F("the incoming instance keeps its stored HP"));

    // Both full and encoded HP are checked against the current HP curve.
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, bag); // row 2
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);    // party page
    collectionMenuWorldInput(INVENTORY_MENU_UP, false, bag);   // first vacancy -> lead
    collectionMenuWorldInput(INVENTORY_MENU_A, false, bag);    // confirm slot 1
    FxReadCounter::resetFrame();
    test.expectEq(collectionMenuWorldApplyChoice(player), true,
                  F("full-HP swap is consumed"));
    test.expectEq(FxReadCounter::count(), static_cast<uint8_t>(1),
                  F("full-HP swap loads member with cached HP"));
    test.expectEq(FxReadCounter::markUpdate(), true,
                  F("full-HP swap transition is declared"));
    test.expectEq(player.party[0].id, static_cast<uint8_t>(9),
                  F("the full-HP instance is installed"));
    test.expectEq(player.creatureHPs[0], storePartyHP(0),
                  F("the full-HP instance keeps its maximum"));
    test.expectEq(player.creatureHPs[0] != 0, true,
                  F("the full-HP instance is live"));
    closeWorldMenu();
    item::inventoryClear(bag);
}

inline void test_menurun(FxTest &test) {
    menuRunDialogs(test);
    menuRunPicker(test);
    menuRunWorld(test);
}

} // namespace menurun_test_detail
