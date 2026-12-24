#pragma once

#include <string.h>

#include "test.hpp"
#include "src/FXDataFake.hpp"
#include "../src/fxdata.h"
#include "../src/creature/LevelCurve.hpp"
#include "../src/engine/menu/CollectionMenu.hpp"
#include "../src/engine/menu/InventoryMenu.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/globals.hpp"
#include "../src/item/Inventory.hpp"
#include "../src/item/ItemIds.hpp"
#include "../src/lib/FxReadCounter.hpp"
#include "../src/lib/ReadData.hpp"
#include "../src/save/Compaction.hpp"

#include <Arduboy2.h>
#include "../src/save/FlashBackend.hpp"
#include "../src/save/Journal.hpp"
#include "../src/save/SaveController.hpp"

namespace collection_menu_test_detail {
void fresh() { flashFakeReset(); }

StoreRecord creature(uint8_t id, uint16_t exp, uint8_t hpEncoded = 0) {
    StoreRecord record = {};
    record.id = id;
    record.exp = exp;
    record.attackMask = 2;
    record.hpEncoded = hpEncoded;
    return record;
}

uint8_t fullHP(const StoreRecord &record) {
    Creature instance;
    instance.load(record);
    return instance.hp;
}

void closeWorldMenu() {
    for (uint8_t i = 0; i < 4 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    if (inventoryMenuWorldOpen())
        inventoryMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
}

// Drive the real root -> collection -> party-slot path. Fixtures in this test
// allocate contiguous stable slots from zero, so row index equals stable slot.
void chooseSlot(uint8_t slot, uint8_t partySlot) {
    closeWorldMenu();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    for (uint8_t row = 0; row < slot; ++row)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    for (uint8_t i = 0; i < partySlot; ++i)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
}

SaveFile snapshot() {
    SaveFile state = {};
    memset(state.partySlots, 255, 3);
    return state;
}

// Framebuffer pixel evidence helpers (128x64 1bpp native frame).
bool frameInk(uint8_t x0, uint8_t y0, uint8_t x1, uint8_t y1) {
    for (uint8_t y = y0; y <= y1; ++y)
        for (uint8_t x = x0; x <= x1; ++x)
            if ((Arduboy2Base::sBuffer[(y >> 3) * 128 + x] >> (y & 7)) & 1)
                return true;
    return false;
}

uint32_t frameSum() {
    uint32_t sum = 0;
    for (uint16_t i = 0; i < 1024; ++i) sum += Arduboy2Base::sBuffer[i];
    return sum;
}

// Fill one cache row the way a store record resolves: stable slot, species,
// exp-derived level, name address and width capped at the 80 px cell.
void setRow(CollectionMenu &m, uint8_t row, uint8_t slot, uint8_t id,
            uint16_t exp) {
    m.rowSlot[row] = slot;
    m.rowId[row] = id;
    m.rowLevel[row] = levelFromExp(exp);
    const uint8_t width = readCreatureNameWidth(id);
    m.rowWidth[row] = width > 80 ? 80 : width;
    m.rowName[row] = readCreatureNameAddress(id);
}

SaveStep save(SaveFile &state) {
    saveBegin();
    SaveStep result = SaveStep::Idle;
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i)
        result = saveStepAdvance(state);
    return result;
}
} // namespace collection_menu_test_detail

// jp8.11.8: four-row stable-slot collection view plus the world BAG/COLLECTION
// root menu. The suite proves occupancy/tombstone/duplicate/slot127/full128
// ordering, transition-only name reads and the root/page/cancel state machine.
void CollectionMenuTest(TestSuite &suite) {
    using namespace collection_menu_test_detail;
    Test test(__func__);
    CollectionMenu menu = {};

    // Empty store: no rows, no cached facts, no metadata lookup.
    flashFakeReset();
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(0), "empty collection has no rows");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(255), "empty row cache is clear");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "opening an empty collection resolves no names");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(255),
                "empty collection selects nothing");
    drawCollectionMenu(menu);
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "drawing the empty page resolves no names");
    collectionMenuMove(menu, 1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(0), "empty page cannot move");
    collectionMenuMove(menu, -1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(0), "empty page never wraps");

    // Duplicate species stay separate rows; a tombstone is skipped; the party
    // marker follows the stable slot, not the row or species.
    flashFakeReset();
    StoreRecord first = creature(3, 27);
    StoreRecord duplicate = creature(3, 125);
    StoreRecord removed = creature(5, 8);
    uint8_t slot0 = 255;
    uint8_t slot1 = 255;
    uint8_t slot2 = 255;
    test.assert(storeAdd(first, slot0), true, "first duplicate accepted");
    test.assert(storeAdd(duplicate, slot1), true, "duplicate species accepted");
    test.assert(storeAdd(removed, slot2), true, "tombstone candidate accepted");
    test.assert(storeRemove(slot2), true, "candidate tombstoned");
    test.assert(storeAssign(0, slot0, 0), true, "party assignment accepted");
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(2), "tombstone is not counted");
    test.assert(menu.rowSlot[0], slot0, "first row keeps the first stable slot");
    test.assert(menu.rowSlot[1], slot1, "duplicate owns its own row and slot");
    test.assert(menu.rowId[0], static_cast<uint8_t>(3), "first row species");
    test.assert(menu.rowId[1], static_cast<uint8_t>(3),
                "duplicate row keeps the same species, not deduped");
    test.assert(menu.rowLevel[0], levelFromExp(27), "first row derives level from exp");
    test.assert(menu.rowLevel[1], levelFromExp(125), "duplicate derives its own level");
    test.assert(menu.rowWidth[0], static_cast<uint8_t>(60), "cached name width");
    test.assert(menu.rowName[0], static_cast<uint24_t>(0x10003),
                "cached name address");
    test.assert(menu.rowParty, static_cast<uint8_t>(0b01),
                "only the assigned stable slot shows the party marker");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                "open resolves only the two occupied visible names");
    const uint8_t duplicateReads = FxReadCounter::count();
    drawCollectionMenu(menu);
    test.assert(FxReadCounter::count(), duplicateReads,
                "draw reads cached names only");
    collectionMenuMove(menu, 1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(1), "move advances selection");
    test.assert(FxReadCounter::count(), duplicateReads,
                "in-window move performs no name lookup");
    test.assert(collectionMenuSelect(menu), slot1,
                "selection carries the duplicate's own stable slot");

    test.assert(storeWrite(127, creature(Creature::SPECIES_COUNT, 1)), true,
                "out-of-range record fixture");
    CollectionMenu book = {};
    book.page = static_cast<uint8_t>(CollectionPage::Book);
    FxReadCounter::resetFrame();
    collectionMenuOpen(book);
    test.assert(book.view.itemCount, Creature::SPECIES_COUNT, "all kinds listed");
    test.assert(book.slotCursor, uint8_t(2), "duplicates count once and removed kinds stay owned");
    test.assert(book.rowParty, uint8_t(8), "fourth kind marked gathered");
    test.assert(book.rowLevel[3], uint8_t(4), "book uses one-based numbers");
    test.assert(book.rowName[3], menu.rowName[0], "book uses roster order");
    drawCollectionMenu(book);
    test.assert(FxReadCounter::count(), uint8_t(4), "only four cached names");
    test.assert(storeAdd(creature(static_cast<uint8_t>(Creature::SPECIES_COUNT - 1), 8), slot2),
                true, "last kind accepted");
    for (uint8_t i = 0; i < Creature::SPECIES_COUNT; ++i) {
        FxReadCounter::resetFrame();
        collectionMenuMove(book, 1);
    }
    test.assert(book.view.cursor, static_cast<uint8_t>(Creature::SPECIES_COUNT - 1),
                "book stops at last kind");
    test.assert(book.rowLevel[3], Creature::SPECIES_COUNT, "last number");
    test.assert(book.rowParty, uint8_t(8), "last kind marked");
    test.assert(book.slotCursor, uint8_t(3), "three kinds ever owned");

    // Eight occupied rows: the window follows the cursor, stops at both ends
    // and refreshes exactly the four visible rows on a scroll.
    flashFakeReset();
    for (uint8_t i = 0; i < 8; ++i) {
        StoreRecord row = creature(static_cast<uint8_t>(10 + i),
                                   levelExpThreshold(1) + i);
        uint8_t slot = 255;
        test.assert(storeAdd(row, slot), true, "scroll fixture accepted");
    }
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(8), "eight occupied rows");
    test.assert(menu.rowSlot[3], static_cast<uint8_t>(3), "first window ends at slot 3");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(4),
                "open resolves four visible names once");
    collectionMenuMove(menu, 100);
    test.assert(menu.view.cursor, static_cast<uint8_t>(7), "down clamps at the last row");
    test.assert(menu.view.windowStart, static_cast<uint8_t>(4), "end window holds four rows");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(4), "scrolled window starts at slot 4");
    test.assert(menu.rowSlot[3], static_cast<uint8_t>(7), "scrolled window ends at slot 7");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(8),
                "scroll resolves only the shifted window");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(7),
                "scrolled selection is the stable slot");
    collectionMenuMove(menu, 1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(7), "down at the end does not wrap");
    collectionMenuMove(menu, -100);
    test.assert(menu.view.cursor, static_cast<uint8_t>(0), "up clamps at the first row");
    test.assert(menu.view.windowStart, static_cast<uint8_t>(0), "window returns to the start");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(0), "scroll back refreshes row 0");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(12),
                "scroll back refreshes one window");
    collectionMenuMove(menu, -1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(0), "up at the start does not wrap");

    // Last stable slot 127 is reachable and keeps its identity.
    flashFakeReset();
    test.assert(storeWrite(127, creature(9, 1)), true, "slot 127 accepts an instance");
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(1), "slot 127 is listed");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(127), "slot 127 keeps its stable identity");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(127),
                "slot 127 selection stays 127");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1), "one visible name resolved");

    // Full 128-slot collection: ascending stable order, slot 127 selectable.
    flashFakeReset();
    SaveFile state = snapshot();
    uint8_t lastSlot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        StoreRecord row = creature(static_cast<uint8_t>(i % Creature::SPECIES_COUNT),
                                   levelExpThreshold(1) + i);
        uint8_t slot = 255;
        test.assert(storeAdd(row, slot), true, "bounded full-collection add");
        test.assert(slot, i, "stable slot allocation");
        lastSlot = slot;
        if ((i & 15) == 15)
            test.assert(save(state), SaveStep::Done, "explicit batch checkpoint");
    }
    test.assert(storeAdd(creature(0, 1), lastSlot), false, "full128 refuses an add");
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(128), "full collection lists 128 rows");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(0), "full window starts at slot 0");
    test.assert(menu.rowSlot[3], static_cast<uint8_t>(3), "full window holds slots 0..3");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(4),
                "full open resolves only four names");
    collectionMenuMove(menu, 127);
    test.assert(menu.view.cursor, static_cast<uint8_t>(127), "full collection reaches the last row");
    test.assert(menu.view.windowStart, static_cast<uint8_t>(124), "last window starts at row 124");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(124), "window starts at slot 124");
    test.assert(menu.rowSlot[3], static_cast<uint8_t>(127), "window ends at slot 127");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(127),
                "last selection is the real slot 127");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(8),
                "full scroll refreshes one window");
    drawCollectionMenu(menu);
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(8),
                "full page draw performs no metadata lookup");

    FxReadCounter::resetFrame();
    collectionMenuOpen(book);
    if (Creature::SPECIES_COUNT > 64) {
        test.assert(speciesStatus(64), uint8_t('O'), "first expanded kind retained owned status");
        test.assert(speciesStatus(127), uint8_t('O'), "last expanded kind retained owned status");
        uint8_t expandedOwned = 0;
        for (uint8_t entry : worldProgress().species)
            if (entry & 0x80) ++expandedOwned;
        test.assert(expandedOwned, uint8_t(64), "all expanded owned flags survive checkpoints");
    }
    test.assert(book.slotCursor, Creature::SPECIES_COUNT, "two of each kind completes the book");
    test.assert(book.rowParty, uint8_t(15), "all visible kinds gathered");
    if (Creature::SPECIES_COUNT > 99) {
        // The static total is baked into the third collection backdrop.
        const auto previousBase = fxDataFake::dataBase;
        fxDataFake::dataBase = menuPages + 3 * 1024;
        const uint8_t previous = fxDataFake::dataBytes[66];
        fxDataFake::dataBytes[66] = 0x3e;
        drawCollectionMenu(book);
        fxDataFake::dataBytes[66] = previous;
        fxDataFake::dataBase = previousBase;
        test.assert(frameInk(34, 1, 50, 7), true, "three-digit OWNED count is visible");
        test.assert(frameInk(66, 1, 80, 7), true, "compendium backdrop is loaded at the total");
    }

    // World root menu: BAG/COLLECTION/SAVE/COMPENDIUM, fresh edges
    // only, B closes, and each page freezes the world by owning the frame.
    flashFakeReset();
    item::inventoryClear(LureZone::inventory());
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                       item::lureId(1, 0), 1);
    if (inventoryMenuWorldOpen())
        inventoryMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                false, "B cannot open the menu while the world is busy");
    test.assert(collectionMenuWorldOpen(), false, "busy world leaves the menu closed");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory()),
                true, "fresh B on an idle world opens the root menu");
    test.assert(collectionMenuWorldPage(), CollectionPage::Root, "root page is current");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "opening clears the previous choice");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_UP, false, LureZone::inventory()),
                true, "open menu owns the frame even when the world is not idle");
    test.assert(collectionMenuWorldPage(), CollectionPage::Root, "root cursor stays on BAG");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A opens the selected page");
    test.assert(inventoryMenuWorldOpen(), true, "A on BAG opens the three-row bag page");
    test.assert(collectionMenuWorldPage(), CollectionPage::Bag, "bag page is current");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B closes the bag page");
    test.assert(inventoryMenuWorldOpen(), false, "bag page closes");
    test.assert(collectionMenuWorldPage(), CollectionPage::Root,
                "B from the bag returns to the root menu");

    // A16: the BAG page and the box lure picker share one 41-byte row page.
    // World::runMap dispatches an open picker and returns before the root menu
    // accepts edges, and the open root menu owns every edge, so the two can
    // never be live together. Overwrite the page with picker rows and prove
    // the bag rebuilds instead of showing stale entries.
    test.assert(static_cast<void *>(&worldOverlayRows.bag) ==
                    static_cast<void *>(&worldOverlayRows.lure),
                true, "bag page and picker rows share one storage page");
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(inventoryMenuWorldOpen(), true, "BAG page reopens from the root");
    collectionMenuWorldDraw(LureZone::inventory());
    const uint32_t bagFrame = frameSum();
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.assert(collectionMenuWorldOpen(), false, "menu closes before the picker");
    LureZone::openPicker();
    test.assert(LureZone::pickerOpen(), true, "box picker opens over the shared rows");
    test.assert(LureZone::pickerCount(), static_cast<uint8_t>(1),
                "picker reads the same one-lure bag");
    LureZone::closePicker();
    // Reopen root -> BAG: every cached row must come back from the inventory.
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(inventoryMenuWorldOpen(), true, "BAG reopens after picker reuse");
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), bagFrame,
                "bag page rebuilds after the picker reused its rows");
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory()),
                true, "down moves the root cursor");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory()),
                true, "down moves the root cursor to SAVE");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory()),
                true, "down reaches COMPENDIUM");
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::Book, "A cannot assign from book");
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_UP, false, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_UP, false, LureZone::inventory()),
                true, "up returns the root cursor to COLLECTION");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A opens COLLECTION");
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "collection list is current");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A on an empty collection keeps the page");
    test.assert(collectionMenuWorldPage(), CollectionPage::List,
                "empty collection cannot open a party choice");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B returns to the root menu");
    test.assert(collectionMenuWorldPage(), CollectionPage::Root, "root page after B");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B closes the root menu");
    test.assert(collectionMenuWorldOpen(), false, "root B leaves the world frame free");

    // jp8.11.23: SAVE is the third root action. A closes the menu and starts
    // exactly one explicit WORLD checkpoint; the now-closed menu cannot re-enter
    // it, and Done returns to WORLD.
    gameState.state = GameState_t::WORLD;
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory()),
                true, "fresh B reopens the root for SAVE");
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A on SAVE consumes the frame");
    test.assert(gameState.state, GameState_t::SAVING, "A on SAVE enters the save state");
    test.assert(collectionMenuWorldOpen(), false, "SAVE closes the world menu");
    test.assert(saveInProgress(), true, "SAVE starts one snapshot");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "SAVE selection reads no FX metadata");
    for (uint16_t frame = 0; frame < 256 && saveInProgress(); ++frame)
        SaveController::advance();
    test.assert(saveInProgress(), false, "menu checkpoint completes");
    test.assert(gameState.state, GameState_t::WORLD, "menu checkpoint returns to WORLD");
    test.assert(collectionMenuWorldInput(0, true, LureZone::inventory()), false,
                "a held activation leaves the menu closed");

    // Populate two instances and drive the collection page -> party slot page.
    uint8_t worldSlot = 255;
    test.assert(storeAdd(creature(6, levelExpThreshold(3)), worldSlot), true,
                "world selection fixture accepted");
    FxReadCounter::resetFrame();
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory()),
                true, "fresh B reopens the root menu");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "root page performs no metadata lookup");
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A opens the populated collection");
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "list page is current");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A opens party-slot selection");
    test.assert(collectionMenuWorldPage(), CollectionPage::Party, "party page is current");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "no choice is committed before A");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B cancels party-slot selection");
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "cancel returns to the list");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "cancel commits no choice");
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory()),
                true, "down moves the party choice to slot 2");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A confirms the party choice");
    test.assert(collectionMenuWorldPage(), CollectionPage::List,
                "confirmation returns to the collection list");
    test.assert(collectionMenuWorldChoice().slot, worldSlot,
                "choice carries the instance's stable slot");
    test.assert(collectionMenuWorldChoice().partySlot, static_cast<uint8_t>(2),
                "choice carries the selected party slot");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B leaves the collection page");
    test.assert(collectionMenuWorldPage(), CollectionPage::Root, "root page after leaving list");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B closes the root menu");

    // Steady world frames on the open collection page perform no lookups.
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory()),
                true, "reopen the root menu");
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "opening the list resolves only its one visible name");
    for (uint8_t frame = 0; frame < 3; ++frame) {
        test.assert(collectionMenuWorldInput(0, false, LureZone::inventory()), true,
                    "open list owns every steady frame");
    }
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "steady world frames resolve no names");
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(1),
                "steady world draw reads only cached names");
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    item::inventoryClear(LureZone::inventory());

    suite.addTest(test);
}

// jp8.11.9: consuming the confirmed box-to-party choice replaces exactly one
// party slot. The outgoing member's current HP is mirrored to its own record
// first, the selected instance is assigned with its encoded HP, and only then
// is the one live party member rebuilt. A reboot restores the last committed
// checkpoint.
void BoxToPartyReplacementTest(TestSuite &suite) {
    using namespace collection_menu_test_detail;
    Test test(__func__);
    Player party = Player();
    SaveFile state = snapshot();

    // Injured duplicate swap: exact per-instance HP/XP/moves, the outgoing
    // record is mirrored, and the remaining party slots are untouched.
    fresh();
    StoreRecord outgoing = creature(3, 126, 1 + 7);
    StoreRecord incoming = creature(3, 200, 1 + 3);
    StoreRecord other = creature(6, 150, 0);
    uint8_t sOut = 255, sIn = 255, sOther = 255;
    test.assert(storeAdd(outgoing, sOut), true, "outgoing duplicate added");
    test.assert(storeAdd(incoming, sIn), true, "incoming duplicate added");
    test.assert(storeAdd(other, sOther), true, "other party member added");
    test.assert(sOut, static_cast<uint8_t>(0), "outgoing stable slot");
    test.assert(sIn, static_cast<uint8_t>(1), "incoming stable slot");
    const uint8_t otherHP = fullHP(other);
    test.assert(storeAssign(0, sOut, 7), true, "outgoing assigned with current HP");
    test.assert(storeAssign(1, sOther, otherHP), true, "other member assigned");
    party.party[0].load(outgoing);
    party.creatureHPs[0] = 7;
    party.party[1].load(other);
    party.creatureHPs[1] = otherHP;
    party.party[2].id = 255;
    party.creatureHPs[2] = 0;
    const uint16_t journalBefore = journalCount();
    chooseSlot(sIn, 0);
    test.assert(collectionMenuWorldChoice().slot, sIn, "choice carries the duplicate slot");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::None),
                "no feedback before the world consumes the choice");
    test.assert(collectionMenuWorldApplyChoice(party), true, "swap choice consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::None),
                "successful swap is silent");
    test.assert(journalCount(), static_cast<uint16_t>(journalBefore + 1),
                "only the outgoing HP mirror is journaled");
    test.assert(storePartySlot(0), sIn, "selected duplicate is assigned");
    test.assert(storePartyHP(0), static_cast<uint8_t>(3), "incoming assignment HP");
    test.assert(party.party[0].id, static_cast<uint8_t>(3), "incoming species rebuilt");
    test.assert(party.party[0].level, levelFromExp(200), "incoming XP-derived level");
    test.assert(party.party[0].attackMask, incoming.attackMask,
                "incoming moves preserved");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(3), "incoming exact HP installed");
    test.assert(storePartySlot(1), sOther, "other party slot not reordered");
    test.assert(storePartyHP(1), otherHP, "other party HP not changed");
    test.assert(party.party[1].id, static_cast<uint8_t>(6), "other species unchanged");
    test.assert(party.creatureHPs[1], otherHP, "other live HP unchanged");
    test.assert(storePartySlot(2), static_cast<uint8_t>(255), "empty slot stays empty");
    StoreRecord read = {};
    test.assert(storeRead(sOut, read), true, "outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(7), "outgoing HP mirrored");
    test.assert(read.exp, static_cast<uint16_t>(126), "outgoing XP preserved");
    test.assert(read.attackMask, outgoing.attackMask, "outgoing moves preserved");
    test.assert(storeRead(sIn, read), true, "incoming record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(3), "incoming record HP untouched");
    test.assert(read.exp, static_cast<uint16_t>(200), "incoming record XP untouched");
    FxReadCounter::resetFrame();
    for (uint8_t frame = 0; frame < 3; ++frame)
        test.assert(collectionMenuWorldInput(0, false, LureZone::inventory()), true,
                    "post-swap list owns steady frames");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "post-swap steady frames resolve no names");
    CollectionMenu feedbackPage = {};
    collectionMenuOpen(feedbackPage);
    feedbackPage.feedback = static_cast<uint8_t>(CollectionFeedback::SaveNeeded);
    FxReadCounter::resetFrame();
    drawCollectionMenu(feedbackPage);
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "save-needed feedback draws from the row cache only");
    closeWorldMenu();

    // Empty target slot: no outgoing pub, legacy zero HP derives full, and the
    // RAM-only assignment publishes no journal record.
    fresh();
    StoreRecord legacy = creature(6, 27, 0);
    uint8_t sLegacy = 255;
    test.assert(storeAdd(legacy, sLegacy), true, "legacy instance added");
    party = Player();
    party.party[2].id = 255;
    party.creatureHPs[2] = 0;
    const uint16_t emptyBefore = journalCount();
    chooseSlot(sLegacy, 2);
    test.assert(collectionMenuWorldApplyChoice(party), true, "empty-slot swap consumed");
    const uint8_t legacyFull = fullHP(legacy);
    test.assert(journalCount(), static_cast<uint16_t>(emptyBefore),
                "empty target publishes no journal record");
    test.assert(storePartySlot(2), sLegacy, "legacy instance assigned");
    test.assert(storePartyHP(2), legacyFull, "legacy zero derives full assignment HP");
    test.assert(party.party[2].id, static_cast<uint8_t>(6), "legacy member rebuilt");
    test.assert(party.creatureHPs[2], legacyFull, "legacy member keeps exact full HP");

    // KO outgoing and KO incoming: neither instance is revived.
    fresh();
    StoreRecord koOut = creature(0, 126, 1);
    StoreRecord koIn = creature(0, 126, 1);
    uint8_t sKoOut = 255, sKoIn = 255;
    test.assert(storeAdd(koOut, sKoOut), true, "KO outgoing added");
    test.assert(storeAdd(koIn, sKoIn), true, "KO incoming added");
    test.assert(storeAssign(2, sKoOut, 0), true, "KO outgoing assigned");
    party = Player();
    party.party[2].load(koOut);
    party.creatureHPs[2] = 0;
    chooseSlot(sKoIn, 2);
    test.assert(collectionMenuWorldApplyChoice(party), true, "KO swap consumed");
    test.assert(storePartySlot(2), sKoIn, "KO incoming assigned");
    test.assert(storePartyHP(2), static_cast<uint8_t>(0), "KO incoming keeps zero HP");
    test.assert(party.creatureHPs[2], static_cast<uint8_t>(0), "live KO incoming not revived");
    test.assert(storeRead(sKoOut, read), true, "KO outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(0), "KO outgoing record stays KO");
    test.assert(storeRead(sKoIn, read), true, "KO incoming record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(0), "KO incoming record stays KO");

    // Selecting an instance already in any party slot reports InParty without
    // mutation or reordering.
    fresh();
    StoreRecord member = creature(4, 126, 1 + 9);
    uint8_t sMember = 255;
    test.assert(storeAdd(member, sMember), true, "assigned instance added");
    test.assert(storeAssign(1, sMember, 9), true, "instance assigned to slot 2");
    party = Player();
    party.party[1].load(member);
    party.creatureHPs[1] = 9;
    party.party[0].id = 255;
    party.creatureHPs[0] = 0;
    const uint16_t assignedBefore = journalCount();
    chooseSlot(sMember, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "already-assigned consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::InParty),
                "already in party is reported");
    test.assert(journalCount(), assignedBefore, "already assigned publishes nothing");
    test.assert(storePartySlot(0), static_cast<uint8_t>(255), "target slot stays empty");
    test.assert(storePartySlot(1), sMember, "existing assignment is not moved");
    test.assert(storePartyHP(1), static_cast<uint8_t>(9), "existing assignment HP unchanged");
    test.assert(party.party[0].id, static_cast<uint8_t>(255), "live target stays empty");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(0), "empty target HP stays zero");
    test.assert(party.party[1].id, static_cast<uint8_t>(4), "live existing member unchanged");
    test.assert(party.creatureHPs[1], static_cast<uint8_t>(9), "live existing HP unchanged");

    // The write-through journal accepts the torn write. The swap still
    // completes in RAM, while the diagnostic count stops at the torn record.
    fresh();
    StoreRecord dirtyOut = creature(3, 126, 1 + 7);
    StoreRecord dirtyIn = creature(3, 200, 1 + 3);
    uint8_t sDirtyOut = 255, sDirtyIn = 255;
    test.assert(storeAdd(dirtyOut, sDirtyOut), true, "dirty outgoing added");
    test.assert(storeAdd(dirtyIn, sDirtyIn), true, "dirty incoming added");
    test.assert(storeAssign(0, sDirtyOut, 7), true, "dirty outgoing assigned");
    party = Player();
    party.party[0].load(dirtyOut);
    party.creatureHPs[0] = 2;
    flashFakeSetWriteLimit(15);
    test.assert(storeWrite(63, creature(9, 1)), true, "torn journal write is accepted");
    flashFakeSetWriteLimit(-1);
    const uint16_t dirtyJournal = journalCount();
    chooseSlot(sDirtyIn, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "dirty-tail swap consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::None),
                "dirty tail no longer blocks the swap");
    test.assert(journalCount(), dirtyJournal, "journal count stops at the torn record");
    test.assert(storePartySlot(0), sDirtyIn, "swap installs the incoming member");
    test.assert(storePartyHP(0), static_cast<uint8_t>(3), "swap installs incoming HP");
    test.assert(party.party[0].id, static_cast<uint8_t>(3), "live species becomes incoming");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(3), "live HP becomes incoming");
    test.assert(storeRead(sDirtyOut, read), true, "dirty outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(2),
                "outgoing mirror carries the live HP");

    // Full pending index: a non-pending outgoing slot refuses before any write.
    fresh();
    StoreRecord pendingOut = creature(3, 126, 1 + 7);
    StoreRecord pendingIn = creature(3, 200, 1 + 3);
    uint8_t sPendingOut = 255, sPendingIn = 255;
    test.assert(storeAdd(pendingOut, sPendingOut), true, "pending outgoing added");
    test.assert(storeAdd(pendingIn, sPendingIn), true, "pending incoming added");
    test.assert(storeAssign(0, sPendingOut, 7), true, "pending outgoing assigned");
    test.assert(save(state), SaveStep::Done, "pending-index baseline commits");
    party = Player();
    party.party[0].load(pendingOut);
    party.creatureHPs[0] = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.assert(storeWrite(static_cast<uint8_t>(10 + i),
                               creature(static_cast<uint8_t>(10 + i), 27)),
                    true, "pending index fills");
    const uint16_t fullJournal = journalCount();
    chooseSlot(sPendingIn, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "full-index swap consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::SaveNeeded),
                "full pending index reports save needed");
    test.assert(journalCount(), fullJournal, "full index publishes nothing");
    test.assert(storePartySlot(0), sPendingOut, "full index keeps the outgoing member");
    test.assert(storePartyHP(0), static_cast<uint8_t>(7), "full index keeps assignment HP");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(2), "full index keeps live HP");
    test.assert(storeRead(sPendingOut, read), true, "full-index outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(7),
                "full index leaves the old record HP");

    // An active save refuses the outgoing HP mirror, so neither the box record
    // nor the live party arrays change.
    fresh();
    StoreRecord busyOut = creature(6, 27, 0);
    StoreRecord busyIn = creature(6, 150, 1 + 4);
    uint8_t sBusyOut = 255, sBusyIn = 255;
    test.assert(storeAdd(busyOut, sBusyOut), true, "busy-save outgoing added");
    test.assert(storeAdd(busyIn, sBusyIn), true, "busy-save incoming added");
    test.assert(storeAssign(0, sBusyOut, 7), true, "busy-save outgoing assigned");
    party = Player();
    party.party[0].load(busyOut);
    party.creatureHPs[0] = 2;
    const uint16_t busyJournal = journalCount();
    saveBegin();
    chooseSlot(sBusyIn, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "busy-save swap consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::SaveNeeded),
                "active save reports save needed");
    test.assert(journalCount(), busyJournal, "active save publishes nothing");
    test.assert(storePartySlot(0), sBusyOut, "active save keeps the outgoing member");
    test.assert(storePartyHP(0), static_cast<uint8_t>(7), "active save keeps assignment HP");
    test.assert(party.party[0].id, static_cast<uint8_t>(6), "active save keeps live species");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(2), "active save keeps live HP");
    storeFresh();

    // The last journal slot can hold the outgoing HP mirror. The assignment
    // completes in RAM, and another occupied swap must wait for a save.
    fresh();
    uint8_t lastOut = 255, lastIn = 255;
    test.assert(storeAdd(outgoing, lastOut), true, "last-slot outgoing added");
    test.assert(storeAdd(incoming, lastIn), true, "last-slot incoming added");
    test.assert(storeAssign(0, lastOut, 7), true, "last-slot outgoing assigned");
    test.assert(save(state), SaveStep::Done, "last-slot baseline commits");
    while (journalLength() < JOURNAL_CAPACITY - 1 && storeWrite(lastIn, incoming)) {
    }
    test.assert(journalCount(), JOURNAL_CAPACITY - 1, "one journal record remains");
    party = Player();
    party.party[0].load(outgoing);
    party.creatureHPs[0] = 2;
    chooseSlot(lastIn, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "last-slot swap consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::None),
                "the last-slot swap completes in RAM");
    test.assert(journalCount(), JOURNAL_CAPACITY, "the outgoing mirror fills the journal");
    test.assert(storePartySlot(0), lastIn, "last-slot swap installs the incoming member");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(3), "last-slot swap installs incoming HP");
    test.assert(storeRead(lastOut, read), true, "last-slot outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(2),
                "last-slot swap publishes the outgoing mirror");
    chooseSlot(lastOut, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "full-journal choice consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::SaveNeeded),
                "full journal refuses another outgoing mirror");
    test.assert(storePartySlot(0), lastIn, "full journal keeps the current member");
    test.assert(party.creatureHPs[0], static_cast<uint8_t>(3), "full journal keeps live HP");

    SaveFile loaded = snapshot();
    test.assert(storeBoot(loaded), true, "unsaved swap reboots");
    test.assert(loaded.partySlots[0], lastOut, "reboot keeps the saved party slot");
    test.assert(loaded.partyHP[0], static_cast<uint8_t>(7),
                "boot clears the journal; snapshot HP is the authority");
    test.assert(storeRead(lastOut, read), true, "recovered outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(7),
                "checkpoint record keeps its saved HP");

    party.party[0].load(outgoing);
    party.creatureHPs[0] = 2;
    chooseSlot(lastIn, 0);
    test.assert(collectionMenuWorldApplyChoice(party), true, "retried swap consumed");
    test.assert(save(state), SaveStep::Done, "manual save commits the retried swap");
    test.assert(storeBoot(loaded), true, "saved swap reboots");
    test.assert(loaded.partySlots[0], lastIn, "reboot restores the saved incoming member");
    test.assert(loaded.partyHP[0], static_cast<uint8_t>(3), "reboot restores the saved incoming HP");
    test.assert(storeRead(lastOut, read), true, "saved outgoing record readable");
    test.assert(storeInstanceHP(read), static_cast<uint8_t>(2), "saved swap preserves the outgoing HP");
    closeWorldMenu();

    suite.addTest(test);
}

// Fourth party-page row releases a non-party stable slot. Release is journaled,
// leaves the species' owned history intact and makes the exact slot reusable.
void CollectionReleaseTest(TestSuite &suite) {
    using namespace collection_menu_test_detail;
    Test test(__func__);
    Player party = Player();
    SaveFile state = snapshot();

    fresh();
    uint8_t partySlot = 255, duplicateA = 255, duplicateB = 255;
    StoreRecord protectedMember = creature(0, 27);
    StoreRecord duplicate = creature(3, 27);
    test.assert(storeAdd(protectedMember, partySlot), true, "party member added");
    test.assert(storeAdd(duplicate, duplicateA), true, "first duplicate added");
    duplicate.exp = 125;
    test.assert(storeAdd(duplicate, duplicateB), true, "second duplicate added");
    test.assert(storeAssign(0, partySlot, fullHP(protectedMember)), true,
                "first instance assigned to party");
    party.party[0].load(protectedMember);
    party.creatureHPs[0] = fullHP(protectedMember);

    // The release row cannot remove any currently assigned party instance.
    chooseSlot(partySlot, 3);
    test.assert(collectionMenuWorldChoice().partySlot, static_cast<uint8_t>(4),
                "fourth row carries the release choice");
    test.assert(collectionMenuWorldApplyChoice(party), true,
                "protected release choice is consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::InParty),
                "party member release is refused");
    test.assert(storePartySlot(0), partySlot, "refusal keeps party assignment");
    StoreRecord record = {};
    test.assert(storeRead(partySlot, record), true, "protected record remains readable");
    test.assert(record.id, protectedMember.id, "refusal keeps protected record");

    // B from the fourth row returns to the list and publishes no choice.
    closeWorldMenu();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    for (uint8_t row = 0; row < duplicateB; ++row)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    for (uint8_t row = 0; row < 3; ++row)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()), true,
                "B cancels release confirmation");
    test.assert(collectionMenuWorldPage(), CollectionPage::List,
                "cancel returns to collection list");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "cancel publishes no release choice");
    test.assert(storeRead(duplicateB, record), true, "cancelled duplicate remains readable");
    test.assert(record.id, duplicate.id, "cancel leaves duplicate intact");

    // Fill the store to capacity, then release the duplicate at slot 127.
    // The other copy remains and species history is still OWNED after save/load.
    closeWorldMenu();
    state = snapshot();
    for (uint8_t i = 3; i < STORE_CAPACITY - 1; ++i) {
        StoreRecord fill = creature(i, 27);
        uint8_t slot = 255;
        test.assert(storeAdd(fill, slot), true, "full fixture add");
        test.assert(slot, i, "full fixture stable slot");
        if ((i & 15) == 15) {
            state.progress = worldProgress();
            test.assert(save(state), SaveStep::Done, "full fixture checkpoint");
        }
    }
    duplicate.exp = 125;
    test.assert(storeAdd(duplicate, duplicateB), true, "last duplicate fills slot 127");
    test.assert(duplicateB, static_cast<uint8_t>(127), "last duplicate stable slot");
    test.assert(storeAdd(creature(127, 27), partySlot), false,
                "full 128-slot collection refuses another record");
    test.assert(storeAssign(0, 0, fullHP(protectedMember)), true,
                "party remains assigned during full-store test");
    state.progress = worldProgress();
    state.partySlots[0] = 0;
    state.partyHP[0] = fullHP(protectedMember);
    test.assert(save(state), SaveStep::Done, "full collection checkpoint commits history");

    test.assert(speciesStatus(3), static_cast<uint8_t>('O'),
                "duplicate species is owned before release");
    const uint16_t beforeRelease = journalCount();
    chooseSlot(duplicateB, 3);
    test.assert(collectionMenuWorldChoice().slot, duplicateB,
                "release targets the duplicate's stable slot");
    test.assert(collectionMenuWorldApplyChoice(party), true, "release choice consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::None),
                "non-party duplicate release succeeds");
    test.assert(journalCount(), static_cast<uint16_t>(beforeRelease + 1),
                "release publishes one tombstone record");
    test.assert(storeRead(duplicateB, record), true, "released slot reads as empty");
    test.assert(record.id, static_cast<uint8_t>(255), "released slot is tombstoned");
    test.assert(storeRead(duplicateA, record), true, "other duplicate remains readable");
    test.assert(record.id, duplicate.id, "release keeps the other duplicate");
    test.assert(speciesStatus(3), static_cast<uint8_t>('O'),
                "release preserves owned history");

    state.progress = worldProgress();
    SaveFile loaded = snapshot();
    test.assert(save(state), SaveStep::Done, "save commits released slot and history");
    test.assert(storeBoot(loaded), true, "saved release reboots");
    test.assert(storeRead(duplicateB, record), true, "released slot stays empty after boot");
    test.assert(record.id, static_cast<uint8_t>(255), "boot preserves the tombstone");
    test.assert(speciesStatus(3), static_cast<uint8_t>('O'),
                "boot preserves owned history after release");
    test.assert(storeRead(duplicateA, record), true, "duplicate remains after boot");
    test.assert(record.id, duplicate.id, "boot keeps the remaining duplicate");
    uint8_t recoveredSlot = 255;
    test.assert(storeAdd(creature(127, 27), recoveredSlot), true,
                "released stable slot can be reused");
    test.assert(recoveredSlot, duplicateB, "allocation recovers slot 127");

    // A full journal refuses release atomically: record and journal stay exact.
    StoreRecord reused = creature(127, 27);
    while (journalLength() < JOURNAL_CAPACITY)
        test.assert(storeWrite(recoveredSlot, reused), true, "fill journal on one stable slot");
    const uint16_t fullJournal = journalCount();
    chooseSlot(recoveredSlot, 3);
    test.assert(collectionMenuWorldApplyChoice(party), true,
                "full-journal release choice consumed");
    test.assert(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                static_cast<uint8_t>(CollectionFeedback::SaveNeeded),
                "full journal refuses release");
    test.assert(journalCount(), fullJournal, "refused release publishes no tombstone");
    test.assert(storeRead(recoveredSlot, record), true, "refused slot remains readable");
    test.assert(record.id, static_cast<uint8_t>(127), "refusal keeps the record");

    closeWorldMenu();
    suite.addTest(test);
}

// P02/FB-3: the party-slot picker shows all three current slots before any
// change is confirmed — rows at y=12/26/40 with cursor+slot, name (<=80 px,
// longest name fits) and level or EMPTY — keeps the incoming identity in the
// footer, rebuilds the cached list rows at every page boundary including
// B-return, and shows the saved assignment after a swap + reload. Frame
// equality is a whole-128x64 framebuffer pixel checksum against a locally
// built expected menu; the frozen row-geometry band ink asserts live in the
// device suite, whose raster data is the real FX cart (the host fake raster
// is synthetic zeros).
void PartyPickerRowsTest(TestSuite &suite) {
    using namespace collection_menu_test_detail;
    Test test(__func__);
    Player party = Player();
    SaveFile state = snapshot();

    fresh();
    StoreRecord dupA = creature(3, 27);
    StoreRecord dupB = creature(3, 125);
    const uint16_t incomingExp = levelExpThreshold(4);
    StoreRecord incoming = creature(2, incomingExp);
    uint8_t sA = 255, sB = 255, sC = 255;
    test.assert(storeAdd(dupA, sA), true, "picker duplicate A added");
    test.assert(storeAdd(dupB, sB), true, "picker duplicate B added");
    test.assert(storeAdd(incoming, sC), true, "picker incoming added");
    test.assert(storeAssign(0, sA, fullHP(dupA)), true, "dup A in party slot 1");
    test.assert(storeAssign(1, sB, fullHP(dupB)), true, "dup B in party slot 2");
    party.party[0].load(dupA);
    party.creatureHPs[0] = party.party[0].hp;
    party.party[1].load(dupB);
    party.creatureHPs[1] = party.party[1].hp;
    party.party[2].id = 255;
    party.creatureHPs[2] = 0;
    // Longest authored creature name: species 2, 13 chars -> 70 px <= 80 px.
    test.assert(readCreatureNameWidth(2), static_cast<uint8_t>(70),
                "longest name width is 70px");
    test.assert(readCreatureNameWidth(2) <= 80, true, "longest name fits the cell");
    test.assert(levelFromExp(27) != levelFromExp(125), true,
                "identical species carry distinguishable levels");

    closeWorldMenu();
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "picker list opens");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(3),
                "list open resolves three visible names");
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::Party, "party page opens");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(2),
                "party entry resolves only the two occupied party names");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "no choice before confirming on the party page");

    CollectionMenu expected = {};
    expected.page = static_cast<uint8_t>(CollectionPage::Party);
    expected.slotCursor = 0;
    setRow(expected, 0, sA, 3, 27);
    setRow(expected, 1, sB, 3, 125);
    expected.rowSlot[2] = 255;
    setRow(expected, 3, sC, 2, incomingExp);
    drawCollectionMenu(expected);
    const uint32_t partySum = frameSum();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), partySum,
                "party frame pixels: dup species by slot/level, EMPTY, IN footer");
    // Host raster data is a synthetic fake, so name/glyph band ink is only
    // asserted on device (real FX data); here the level digits are real
    // PROGMEM glyphs drawn straight into the framebuffer.
    test.assert(frameInk(100, 13, 111, 17), true, "row 1 level pixels at x100");

    FxReadCounter::resetFrame();
    collectionMenuWorldInput(0, false, LureZone::inventory());
    collectionMenuWorldInput(0, false, LureZone::inventory());
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "steady party frames resolve nothing");

    // Cancel: B returns to the list with rebuilt rows, nothing committed.
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "cancel returns to list");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "cancel commits no choice");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(3),
                "B return rebuilds the three list rows");
    CollectionMenu expectedList = {};
    expectedList.page = static_cast<uint8_t>(CollectionPage::List);
    expectedList.view.rows = 4;
    expectedList.view.cursor = 2;
    expectedList.view.itemCount = 3;
    expectedList.rowSlot[3] = 255;
    setRow(expectedList, 0, sA, 3, 27);
    setRow(expectedList, 1, sB, 3, 125);
    setRow(expectedList, 2, sC, 2, incomingExp);
    expectedList.rowParty = 0b011;
    drawCollectionMenu(expectedList);
    const uint32_t listSum = frameSum();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), listSum,
                "B-return frame pixels show rebuilt list rows and marks");

    // Confirm into the vacant third slot and apply: marks rebuild in place.
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldChoice().slot, sC, "confirm carries incoming slot");
    test.assert(collectionMenuWorldChoice().partySlot, static_cast<uint8_t>(3),
                "confirm carries vacant party slot 3");
    test.assert(collectionMenuWorldApplyChoice(party), true, "picker swap applied");
    test.assert(storePartySlot(2), sC, "vacant slot now holds the incoming");
    test.assert(party.party[2].id, static_cast<uint8_t>(2), "live incoming rebuilt");
    expectedList.rowParty = 0b111;
    drawCollectionMenu(expectedList);
    const uint32_t swappedSum = frameSum();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), swappedSum,
                "post-swap list frame pixels carry the new party mark");

    // Save the swap, reload it, and the party page shows the saved trio.
    test.assert(save(state), SaveStep::Done, "picker swap saves");
    SaveFile loaded = snapshot();
    test.assert(storeBoot(loaded), true, "picker swap reboots");
    test.assert(loaded.partySlots[0], sA, "reloaded slot 1 is dup A");
    test.assert(loaded.partySlots[1], sB, "reloaded slot 2 is dup B");
    test.assert(loaded.partySlots[2], sC, "reloaded slot 3 is the incoming");
    closeWorldMenu();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::Party,
                "party page reopens after reload");
    CollectionMenu expectedReloaded = {};
    expectedReloaded.page = static_cast<uint8_t>(CollectionPage::Party);
    expectedReloaded.slotCursor = 0;
    setRow(expectedReloaded, 0, sA, 3, 27);
    setRow(expectedReloaded, 1, sB, 3, 125);
    setRow(expectedReloaded, 2, sC, 2, incomingExp);
    setRow(expectedReloaded, 3, sA, 3, 27);
    drawCollectionMenu(expectedReloaded);
    const uint32_t reloadedSum = frameSum();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), reloadedSum,
                "reloaded party frame pixels show all three saved slots");
    closeWorldMenu();

    suite.addTest(test);
}

void CollectionMenuSuite(TestRunner &runner) {
    TestSuite suite("Collection Menu");
    CollectionMenuTest(suite);
    BoxToPartyReplacementTest(suite);
    CollectionReleaseTest(suite);
    PartyPickerRowsTest(suite);
    runner.addTestSuite(suite);
}
