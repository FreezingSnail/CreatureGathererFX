#pragma once
// Device proof for the four-row stable-slot collection view and the world
// BAG/COLLECTION root menu (jp8.11.8). Complements the host suite: this one
// runs the real v3 save store, the real FX name-address lookups and the
// metadata-read counter on AVR.
//
// Wired by tst/fxdatatest/test_collection.ino.

#include <string.h>

#include "fxtest.hpp"
#include <Arduboy2.h>
#include "src/creature/LevelCurve.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/lib/FxReadCounter.hpp"
#include "src/lib/ReadData.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/Journal.hpp"
#include "src/save/SaveFile.hpp"

namespace collection_fx_test_detail {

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

// Fixtures in this suite allocate contiguous stable slots from zero, so the
// visible row equals the stable slot.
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

SaveStep save(SaveFile &state) {
    saveBegin();
    SaveStep result = SaveStep::Idle;
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i) {
        result = saveStepAdvance(state);
        FX::waitWhileBusy();
    }
    return result;
}

// Framebuffer pixel evidence helpers (128x64 1bpp native frame, real FX
// raster data on device).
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

// Both v3 checkpoint sectors are cleared before each scenario so storeFresh
// starts from erased storage instead of another suite's committed checkpoint.
void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < sizeof(pages) / sizeof(pages[0]); ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

void fresh() {
    eraseSaves();
    storeFresh();
}

} // namespace collection_fx_test_detail

void test_collection(FxTest &test) {
    using namespace collection_fx_test_detail;
    CollectionMenu menu = {};

    // Empty store: no rows, no name lookups, no selection.
    fresh();
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.expectEq(menu.view.itemCount, 0, F("empty collection has no rows"));
    test.expectEq(menu.rowSlot[0], 255, F("empty row cache is clear"));
    test.expectEq(FxReadCounter::count(), 0, F("empty open resolves no names"));
    test.expectEq(collectionMenuSelect(menu), 255, F("empty collection selects nothing"));
    drawCollectionMenu(menu);
    test.expectEq(FxReadCounter::count(), 0, F("empty draw resolves no names"));

    // Duplicate species own separate rows; a tombstone is skipped; the party
    // marker follows the stable slot.
    fresh();
    StoreRecord first = creature(3, 27);
    StoreRecord duplicate = creature(3, 125);
    StoreRecord removed = creature(5, 8);
    uint8_t slot0 = 255;
    uint8_t slot1 = 255;
    uint8_t slot2 = 255;
    test.expectEq(storeAdd(first, slot0), true, F("first duplicate accepted"));
    test.expectEq(storeAdd(duplicate, slot1), true, F("duplicate species accepted"));
    test.expectEq(storeAdd(removed, slot2), true, F("tombstone candidate accepted"));
    test.expectEq(storeRemove(slot2), true, F("candidate tombstoned"));
    test.expectEq(storeAssign(0, slot0, 0), true, F("party assignment accepted"));
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.expectEq(menu.view.itemCount, 2, F("tombstone is not counted"));
    test.expectEq(menu.rowSlot[0], slot0, F("first stable slot"));
    test.expectEq(menu.rowSlot[1], slot1, F("duplicate keeps its own slot"));
    test.expectEq(menu.rowId[0], 3, F("first row species"));
    test.expectEq(menu.rowId[1], 3, F("duplicate is not deduped"));
    test.expectEq(menu.rowLevel[0], levelFromExp(27), F("level derives from exp"));
    test.expectEq(menu.rowLevel[1], levelFromExp(125), F("duplicate level derives"));
    test.expectEq(menu.rowWidth[0], readCreatureNameWidth(3), F("cached name width"));
    test.expectEq(menu.rowParty, 1, F("only the assigned slot marks party"));
    test.expectEq(FxReadCounter::count(), 2, F("open resolves two visible names"));
    const uint8_t opened = FxReadCounter::count();
    drawCollectionMenu(menu);
    test.expectEq(FxReadCounter::count(), opened, F("draw uses cached names"));
    collectionMenuMove(menu, 1);
    test.expectEq(FxReadCounter::count(), opened, F("in-window move reads nothing"));
    test.expectEq(collectionMenuSelect(menu), slot1, F("selection carries the stable slot"));

    // Eight occupied slots: scrolling refreshes exactly one window and stops
    // at both ends.
    fresh();
    for (uint8_t i = 0; i < 8; ++i) {
        StoreRecord row = creature(static_cast<uint8_t>(10 + i),
                                   levelExpThreshold(1) + i);
        uint8_t slot = 255;
        storeAdd(row, slot);
    }
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.expectEq(menu.view.itemCount, 8, F("eight occupied rows"));
    test.expectEq(menu.rowSlot[3], 3, F("first window ends at slot 3"));
    test.expectEq(FxReadCounter::count(), 4, F("open resolves four names"));
    collectionMenuMove(menu, 100);
    test.expectEq(menu.view.cursor, 7, F("down clamps at the last row"));
    test.expectEq(menu.view.windowStart, 4, F("end window holds four rows"));
    test.expectEq(menu.rowSlot[0], 4, F("scrolled window starts at slot 4"));
    test.expectEq(menu.rowSlot[3], 7, F("scrolled window ends at slot 7"));
    test.expectEq(FxReadCounter::count(), 8, F("scroll resolves one window"));
    collectionMenuMove(menu, 1);
    test.expectEq(menu.view.cursor, 7, F("down at the end does not wrap"));
    collectionMenuMove(menu, -100);
    test.expectEq(menu.view.cursor, 0, F("up clamps at the first row"));
    test.expectEq(collectionMenuSelect(menu), 0, F("first selection is slot 0"));

    // Last stable slot 127 keeps its identity.
    fresh();
    test.expectEq(storeWrite(127, creature(9, 1)), true, F("slot 127 accepts an instance"));
    collectionMenuOpen(menu);
    test.expectEq(menu.view.itemCount, 1, F("slot 127 is listed"));
    test.expectEq(menu.rowSlot[0], 127, F("slot 127 keeps its identity"));
    test.expectEq(collectionMenuSelect(menu), 127, F("slot 127 selection stays 127"));

    // Full 128-slot collection survives explicit checkpoints and still reaches
    // slot 127 through four rows.
    fresh();
    SaveFile state = snapshot();
    uint8_t lastSlot = 255;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        StoreRecord row = creature(static_cast<uint8_t>(i % 32),
                                   levelExpThreshold(1) + i);
        uint8_t slot = 255;
        test.expectEq(storeAdd(row, slot), true, F("full-collection add accepted"));
        test.expectEq(slot, i, F("stable slot allocation"));
        lastSlot = slot;
        if ((i & 15) == 15)
            test.expectEq(static_cast<uint8_t>(save(state)),
                          static_cast<uint8_t>(SaveStep::Done),
                          F("batch checkpoint completes"));
    }
    test.expectEq(storeAdd(creature(0, 1), lastSlot), false,
                  F("full128 refuses an add"));
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.expectEq(menu.view.itemCount, 128, F("full collection lists 128 rows"));
    test.expectEq(menu.rowSlot[3], 3, F("full first window holds slots 0..3"));
    test.expectEq(FxReadCounter::count(), 4, F("full open resolves four names"));
    collectionMenuMove(menu, 127);
    test.expectEq(menu.view.cursor, 127, F("full collection reaches the last row"));
    test.expectEq(menu.view.windowStart, 124, F("last window starts at row 124"));
    test.expectEq(menu.rowSlot[3], 127, F("last window reaches slot 127"));
    test.expectEq(collectionMenuSelect(menu), 127, F("last selection is slot 127"));
    test.expectEq(FxReadCounter::count(), 8, F("full scroll resolves one window"));
    drawCollectionMenu(menu);
    test.expectEq(FxReadCounter::count(), 8, F("full draw reads cached names"));

    // World root menu: BAG/COLLECTION/SAVE, fresh edges only, B closes, and the
    // collection page owns every steady frame without metadata reads.
    fresh();
    item::inventoryClear(LureZone::inventory());
    item::inventoryAdd(LureZone::inventory(), item::ItemKind::Lure,
                       item::lureId(1, 0), 1);
    if (inventoryMenuWorldOpen())
        inventoryMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, false,
                                           LureZone::inventory()),
                  false, F("busy world cannot open the menu"));
    test.expectEq(collectionMenuWorldOpen(), false, F("busy world leaves it closed"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, true,
                                           LureZone::inventory()),
                  true, F("fresh B opens the root menu"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Root), F("root page"));
    test.expectEq(collectionMenuWorldChoice().slot, 255, F("open clears the choice"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_A, false,
                                           LureZone::inventory()),
                  true, F("A opens BAG"));
    test.expectEq(inventoryMenuWorldOpen(), true, F("bag page opens"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, false,
                                           LureZone::inventory()),
                  true, F("B closes BAG"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Root),
                  F("B returns to root"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false,
                                           LureZone::inventory()),
                  true, F("down moves to COLLECTION"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false,
                                           LureZone::inventory()),
                  true, F("down moves to SAVE"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false,
                                           LureZone::inventory()),
                  true, F("down reaches COMPENDIUM"));
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Book), F("compendium page"));
    collectionMenuWorldDraw(LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_UP, false, LureZone::inventory());
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_UP, false,
                                           LureZone::inventory()),
                  true, F("up returns to COLLECTION"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_A, false,
                                           LureZone::inventory()),
                  true, F("A opens the collection"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::List), F("list page"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_A, false,
                                           LureZone::inventory()),
                  true, F("A on an empty collection stays put"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::List), F("empty list page"));
    uint8_t worldSlot = 255;
    test.expectEq(storeAdd(creature(6, levelExpThreshold(3)), worldSlot), true,
                  F("world fixture accepted"));
    // Reopen the collection so the newly added instance is visible.
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_A, false,
                                           LureZone::inventory()),
                  true, F("A reopens the collection"));
    test.expectEq(FxReadCounter::count(), 1, F("list open resolves one name"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_A, false,
                                           LureZone::inventory()),
                  true, F("A opens party-slot selection"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Party), F("party page"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_B, false,
                                           LureZone::inventory()),
                  true, F("B cancels party selection"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::List), F("cancel returns to list"));
    test.expectEq(collectionMenuWorldChoice().slot, 255, F("cancel commits no choice"));
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false,
                                           LureZone::inventory()),
                  true, F("down selects party slot 2"));
    test.expectEq(collectionMenuWorldInput(INVENTORY_MENU_A, false,
                                           LureZone::inventory()),
                  true, F("A confirms the party choice"));
    test.expectEq(collectionMenuWorldChoice().slot, worldSlot,
                  F("choice carries the stable slot"));
    test.expectEq(collectionMenuWorldChoice().partySlot, 2, F("choice carries party slot 2"));
    FxReadCounter::resetFrame();
    for (uint8_t frame = 0; frame < 3; ++frame)
        test.expectEq(collectionMenuWorldInput(0, false, LureZone::inventory()), true,
                      F("list owns steady frames"));
    test.expectEq(FxReadCounter::count(), 0, F("steady frames read no names"));
    collectionMenuWorldDraw(LureZone::inventory());
    test.expectEq(FxReadCounter::count(), 0, F("steady draw reads no names"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Root), F("root after list B"));
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.expectEq(collectionMenuWorldOpen(), false, F("root B closes the menu"));
    item::inventoryClear(LureZone::inventory());

    // jp8.11.9: consuming the confirmed choice replaces exactly one party slot
    // on the real AVR store. The outgoing member's current HP is mirrored to its
    // own record first, then the selected duplicate is assigned its encoded HP.
    fresh();
    player = Player();
    StoreRecord swapOut = creature(3, 126, 8);  // 7 current HP
    StoreRecord swapIn = creature(3, 200, 4);   // duplicate species, 3 HP
    StoreRecord swapOther = creature(6, 150, 0);
    uint8_t swapOutSlot = 255, swapInSlot = 255, swapOtherSlot = 255;
    test.expectEq(storeAdd(swapOut, swapOutSlot), true, F("swap outgoing added"));
    test.expectEq(storeAdd(swapIn, swapInSlot), true, F("swap incoming added"));
    test.expectEq(storeAdd(swapOther, swapOtherSlot), true, F("swap other added"));
    const uint8_t swapOtherHP = fullHP(swapOther);
    test.expectEq(storeAssign(0, swapOutSlot, 7), true, F("swap outgoing assigned"));
    test.expectEq(storeAssign(1, swapOtherSlot, swapOtherHP), true, F("swap other assigned"));
    player.party[0].load(swapOut);
    player.creatureHPs[0] = 7;
    player.party[1].load(swapOther);
    player.creatureHPs[1] = swapOtherHP;
    player.party[2].id = 255;
    player.creatureHPs[2] = 0;
    chooseSlot(swapInSlot, 0);
    test.expectEq(collectionMenuWorldApplyChoice(player), true, F("swap choice consumed"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                  static_cast<uint8_t>(CollectionFeedback::None),
                  F("swap succeeds without feedback"));
    test.expectEq(storePartySlot(0), swapInSlot, F("swap assigns incoming slot"));
    test.expectEq(storePartyHP(0), 3, F("swap installs incoming HP"));
    test.expectEq(player.party[0].id, 3, F("swap rebuilds incoming species"));
    test.expectEq(player.party[0].level, levelFromExp(200), F("swap rebuilds incoming level"));
    test.expectEq(player.party[0].attackMask, swapIn.attackMask, F("swap preserves moves"));
    test.expectEq(player.creatureHPs[0], 3, F("swap installs exact live HP"));
    test.expectEq(storePartySlot(1), swapOtherSlot, F("swap leaves other slot"));
    test.expectEq(storePartyHP(1), swapOtherHP, F("swap leaves other HP"));
    test.expectEq(player.party[1].id, 6, F("swap leaves other species"));
    test.expectEq(player.creatureHPs[1], swapOtherHP, F("swap leaves other live HP"));
    StoreRecord swapRead = {};
    test.expectEq(storeRead(swapOutSlot, swapRead), true, F("swap outgoing readable"));
    test.expectEq(storeInstanceHP(swapRead), 7, F("swap mirrors outgoing HP"));
    test.expectEq(swapRead.exp, 126, F("swap preserves outgoing XP"));
    test.expectEq(swapRead.attackMask, swapOut.attackMask, F("swap preserves outgoing moves"));
    test.expectEq(storeRead(swapInSlot, swapRead), true, F("swap incoming readable"));
    test.expectEq(storeInstanceHP(swapRead), 3, F("swap leaves incoming record HP"));
    test.expectEq(swapRead.exp, 200, F("swap leaves incoming record XP"));

    // Selecting an instance already in any party slot is a no-op refusal.
    fresh();
    player = Player();
    StoreRecord assigned = creature(4, 126, 10);  // 9 HP
    uint8_t assignedSlot = 255;
    test.expectEq(storeAdd(assigned, assignedSlot), true, F("assigned instance added"));
    test.expectEq(storeAssign(1, assignedSlot, 9), true, F("assigned instance placed"));
    player.party[1].load(assigned);
    player.creatureHPs[1] = 9;
    player.party[0].id = 255;
    player.creatureHPs[0] = 0;
    const uint16_t assignedJournal = journalCount();
    chooseSlot(assignedSlot, 0);
    test.expectEq(collectionMenuWorldApplyChoice(player), true,
                  F("already-assigned choice consumed"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                  static_cast<uint8_t>(CollectionFeedback::InParty),
                  F("already-assigned feedback"));
    test.expectEq(journalCount(), assignedJournal, F("already assigned publishes nothing"));
    test.expectEq(storePartySlot(0), 255, F("already assigned leaves target empty"));
    test.expectEq(storePartySlot(1), assignedSlot, F("already assigned keeps its party slot"));
    test.expectEq(storePartyHP(1), 9, F("already assigned keeps its HP"));
    test.expectEq(player.party[0].id, 255, F("already assigned live target unchanged"));
    test.expectEq(player.creatureHPs[0], 0, F("already assigned live target HP unchanged"));
    test.expectEq(player.party[1].id, 4, F("already assigned live member unchanged"));
    test.expectEq(player.creatureHPs[1], 9, F("already assigned live HP unchanged"));

    // Empty target and legacy zero HP: the encoded record derives full HP and
    // the RAM-only assignment publishes no journal record.
    fresh();
    player = Player();
    StoreRecord legacy = creature(6, 27, 0);
    uint8_t legacySlot = 255;
    test.expectEq(storeAdd(legacy, legacySlot), true, F("legacy instance added"));
    player.party[2].id = 255;
    player.creatureHPs[2] = 0;
    const uint16_t legacyJournal = journalCount();
    chooseSlot(legacySlot, 2);
    test.expectEq(collectionMenuWorldApplyChoice(player), true, F("legacy swap consumed"));
    const uint8_t legacyFull = fullHP(legacy);
    test.expectEq(journalCount(), legacyJournal, F("legacy swap publishes no journal record"));
    test.expectEq(storePartySlot(2), legacySlot, F("legacy instance assigned"));
    test.expectEq(storePartyHP(2), legacyFull, F("legacy zero derives full party HP"));
    test.expectEq(player.party[2].id, 6, F("legacy member rebuilt"));
    test.expectEq(player.creatureHPs[2], legacyFull, F("legacy member gets full live HP"));

    // KO outgoing and KO incoming stay KO; the swap never revives either one.
    fresh();
    player = Player();
    StoreRecord koOut = creature(0, 126, 1);
    StoreRecord koIn = creature(0, 126, 1);
    uint8_t koOutSlot = 255, koInSlot = 255;
    test.expectEq(storeAdd(koOut, koOutSlot), true, F("KO outgoing added"));
    test.expectEq(storeAdd(koIn, koInSlot), true, F("KO incoming added"));
    test.expectEq(storeAssign(2, koOutSlot, 0), true, F("KO outgoing assigned"));
    player.party[2].load(koOut);
    player.creatureHPs[2] = 0;
    chooseSlot(koInSlot, 2);
    test.expectEq(collectionMenuWorldApplyChoice(player), true, F("KO swap consumed"));
    test.expectEq(storePartySlot(2), koInSlot, F("KO incoming assigned"));
    test.expectEq(storePartyHP(2), 0, F("KO incoming keeps zero party HP"));
    test.expectEq(player.creatureHPs[2], 0, F("KO incoming live HP stays zero"));
    test.expectEq(storeRead(koOutSlot, swapRead), true, F("KO outgoing readable"));
    test.expectEq(storeInstanceHP(swapRead), 0, F("KO outgoing record stays KO"));
    test.expectEq(storeRead(koInSlot, swapRead), true, F("KO incoming readable"));
    test.expectEq(storeInstanceHP(swapRead), 0, F("KO incoming record stays KO"));

    // Full pending index refuses the outgoing mirror before any publication.
    fresh();
    player = Player();
    StoreRecord blockedOut = creature(3, 126, 8);
    StoreRecord blockedIn = creature(3, 200, 4);
    uint8_t blockedOutSlot = 255, blockedInSlot = 255;
    test.expectEq(storeAdd(blockedOut, blockedOutSlot), true, F("blocked outgoing added"));
    test.expectEq(storeAdd(blockedIn, blockedInSlot), true, F("blocked incoming added"));
    test.expectEq(storeAssign(0, blockedOutSlot, 7), true, F("blocked outgoing assigned"));
    SaveFile pendingState = snapshot();
    test.expectEq(static_cast<uint8_t>(save(pendingState)),
                  static_cast<uint8_t>(SaveStep::Done),
                  F("pending-index baseline commits"));
    player.party[0].load(blockedOut);
    player.creatureHPs[0] = 2;
    for (uint8_t i = 0; i < 16; ++i)
        test.expectEq(storeWrite(static_cast<uint8_t>(10 + i),
                                 creature(static_cast<uint8_t>(10 + i), 27)),
                      true, F("pending index fills"));
    const uint16_t blockedJournal = journalCount();
    chooseSlot(blockedInSlot, 0);
    test.expectEq(collectionMenuWorldApplyChoice(player), true,
                  F("blocked swap consumed"));
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldFeedback()),
                  static_cast<uint8_t>(CollectionFeedback::SaveNeeded),
                  F("full index reports save needed"));
    test.expectEq(journalCount(), blockedJournal, F("full index publishes nothing"));
    test.expectEq(storePartySlot(0), blockedOutSlot, F("full index keeps outgoing slot"));
    test.expectEq(storePartyHP(0), 7, F("full index keeps assignment HP"));
    test.expectEq(player.creatureHPs[0], 2, F("full index keeps live HP"));
    test.expectEq(storeRead(blockedOutSlot, swapRead), true,
                  F("blocked outgoing readable"));
    test.expectEq(storeInstanceHP(swapRead), 7, F("full index leaves old record HP"));

    // P02/FB-3: the party-slot picker shows all three current slots before
    // any change is confirmed — rows at y=12/26/40 with cursor+slot, name
    // (<=80 px, longest name fits) and level or EMPTY — keeps the incoming
    // identity in the footer, rebuilds the cached list rows at every page
    // boundary including B-return, and shows the saved assignment after a
    // swap + reload. Frame equality is a whole-128x64 framebuffer pixel
    // checksum against a locally built expected menu; band ink asserts pin
    // the frozen row geometry on the real FX raster.
    fresh();
    player = Player();
    StoreRecord dupA = creature(3, 27);
    StoreRecord dupB = creature(3, 125);
    const uint16_t incomingExp = levelExpThreshold(4);
    StoreRecord incoming = creature(2, incomingExp);
    uint8_t sA = 255, sB = 255, sC = 255;
    test.expectEq(storeAdd(dupA, sA), true, F("picker duplicate A added"));
    test.expectEq(storeAdd(dupB, sB), true, F("picker duplicate B added"));
    test.expectEq(storeAdd(incoming, sC), true, F("picker incoming added"));
    test.expectEq(storeAssign(0, sA, fullHP(dupA)), true, F("dup A in party slot 1"));
    test.expectEq(storeAssign(1, sB, fullHP(dupB)), true, F("dup B in party slot 2"));
    player.party[0].load(dupA);
    player.creatureHPs[0] = player.party[0].hp;
    player.party[1].load(dupB);
    player.creatureHPs[1] = player.party[1].hp;
    player.party[2].id = 255;
    player.creatureHPs[2] = 0;
    test.expectEq(readCreatureNameWidth(2), 70, F("longest name width is 70px"));
    test.expectEq(readCreatureNameWidth(2) <= 80, true, F("longest name fits the cell"));
    closeWorldMenu();
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::List), F("picker list opens"));
    test.expectEq(FxReadCounter::count(), 3, F("list open resolves three names"));
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Party), F("party page opens"));
    test.expectEq(FxReadCounter::count(), 2,
                  F("party entry resolves only occupied party names"));
    test.expectEq(collectionMenuWorldChoice().slot, 255,
                  F("no choice before confirming on party page"));

    CollectionMenu expected = {};
    expected.page = static_cast<uint8_t>(CollectionPage::Party);
    expected.slotCursor = 0;
    setRow(expected, 0, sA, 3, 27);
    setRow(expected, 1, sB, 3, 125);
    expected.rowSlot[2] = 255;
    setRow(expected, 3, sC, 2, incomingExp);
    drawCollectionMenu(expected);
    const uint32_t partySum = frameSum();
    FxReadCounter::resetFrame();
    collectionMenuWorldDraw(LureZone::inventory());
    test.expectEq(frameSum(), partySum,
                  F("party frame pixels: dup by slot/level, EMPTY, IN footer"));
    test.expectEq(FxReadCounter::count(), 0, F("party draw reads no metadata"));
    test.expectEq(frameInk(16, 12, 95, 19), true, F("row 1 name band at y12"));
    test.expectEq(frameInk(16, 26, 95, 33), true, F("row 2 name band at y26"));
    test.expectEq(frameInk(16, 40, 41, 47), true, F("EMPTY band at y40"));
    test.expectEq(frameInk(16, 54, 95, 61), true, F("incoming footer band at y54"));
    test.expectEq(frameInk(0, 48, 127, 53), false, F("gap band y48-53 empty"));
    test.expectEq(frameInk(44, 40, 127, 47), false,
                  F("vacant row 3 has no name or level pixels"));
    test.expectEq(frameInk(88, 54, 99, 61), false,
                  F("footer name ends before the level column"));
    test.expectEq(frameInk(100, 13, 111, 17), true, F("row 1 level pixels at x100"));

    FxReadCounter::resetFrame();
    collectionMenuWorldInput(0, false, LureZone::inventory());
    collectionMenuWorldInput(0, false, LureZone::inventory());
    test.expectEq(FxReadCounter::count(), 0, F("steady party frames read nothing"));

    // Cancel: B returns to the list with rebuilt rows, nothing committed.
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::List), F("cancel returns to list"));
    test.expectEq(collectionMenuWorldChoice().slot, 255, F("cancel commits no choice"));
    test.expectEq(FxReadCounter::count(), 3, F("B return rebuilds three list rows"));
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
    test.expectEq(frameSum(), listSum,
                  F("B-return frame pixels show rebuilt list rows and marks"));

    // Confirm into the vacant third slot and apply: marks rebuild in place.
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.expectEq(collectionMenuWorldChoice().slot, sC, F("confirm carries incoming"));
    test.expectEq(collectionMenuWorldChoice().partySlot, 3, F("confirm carries slot 3"));
    test.expectEq(collectionMenuWorldApplyChoice(player), true, F("picker swap applied"));
    test.expectEq(storePartySlot(2), sC, F("vacant slot holds the incoming"));
    test.expectEq(player.party[2].id, 2, F("live incoming rebuilt"));
    expectedList.rowParty = 0b111;
    drawCollectionMenu(expectedList);
    const uint32_t swappedSum = frameSum();
    collectionMenuWorldDraw(LureZone::inventory());
    test.expectEq(frameSum(), swappedSum,
                  F("post-swap list frame pixels carry the new party mark"));

    // Save the swap, reload it, and the party page shows the saved trio.
    SaveFile pickerState = snapshot();
    test.expectEq(static_cast<uint8_t>(save(pickerState)),
                  static_cast<uint8_t>(SaveStep::Done), F("picker swap saves"));
    SaveFile loaded = snapshot();
    test.expectEq(storeBoot(loaded), true, F("picker swap reboots"));
    test.expectEq(loaded.partySlots[0], sA, F("reloaded slot 1 is dup A"));
    test.expectEq(loaded.partySlots[1], sB, F("reloaded slot 2 is dup B"));
    test.expectEq(loaded.partySlots[2], sC, F("reloaded slot 3 is the incoming"));
    closeWorldMenu();
    collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.expectEq(static_cast<uint8_t>(collectionMenuWorldPage()),
                  static_cast<uint8_t>(CollectionPage::Party),
                  F("party page reopens after reload"));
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
    test.expectEq(frameSum(), reloadedSum,
                  F("reloaded party frame pixels show all three saved slots"));
    closeWorldMenu();
}
