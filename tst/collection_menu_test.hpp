#pragma once

#include <string.h>
#include <cstdio>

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
#include "../src/lib/CreatureLabel.hpp"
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
    for (uint8_t i = 0; i < 7 && collectionMenuWorldOpen(); ++i)
        collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    if (inventoryMenuWorldOpen())
        inventoryMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory());
}

// Drive the town storage -> collection -> party-slot path. Fixtures in this test
// allocate contiguous stable slots from zero, so row index equals stable slot.
void chooseSlot(uint8_t slot, uint8_t partySlot) {
    closeWorldMenu();
    collectionMenuOpenStorage();
    for (uint8_t row = 0; row < slot; ++row)
        collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    if (collectionMenuWorldPage() != CollectionPage::Party) return;
    // Start from the first row even when the picker found a vacancy.
    for (uint8_t i = 0; i < 2; ++i)
        collectionMenuWorldInput(INVENTORY_MENU_UP, false, LureZone::inventory());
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

// Map just the two packed frames for this species into the host FX window.
// Calculate the offset independently of the firmware's address helper.
struct LabelFixture {
    uint24_t base = fxDataFake::dataBase;
    uint8_t backup[160];
    bool loaded = false;

    explicit LabelFixture(uint8_t id) {
        memcpy(backup, fxDataFake::dataBytes, sizeof(backup));
        fxDataFake::dataBase = creatureLabels + id * 160;
        if (auto *file = std::fopen("fxdata/generated/creatureLabels.bin", "rb")) {
            loaded = !std::fseek(file, id * 160, SEEK_SET) &&
                     std::fread(fxDataFake::dataBytes, 1, 160, file) == 160;
            std::fclose(file);
        }
    }

    ~LabelFixture() {
        fxDataFake::dataBase = base;
        memcpy(fxDataFake::dataBytes, backup, sizeof(backup));
    }

    bool matches(uint8_t x, uint8_t y, bool selected) const {
        if (!loaded) return false;
        const auto *pixels = fxDataFake::dataBytes + (selected ? 80 : 0);
        for (uint8_t col = 0; col < 80; ++col) {
            for (uint8_t bit = 0; bit < 8; ++bit) {
                const bool expected = (pixels[col] >> bit) & 1;
                if (frameInk(x + col, y + bit, x + col, y + bit) != expected) return false;
            }
        }
        return true;
    }
};

uint32_t frameSum() {
    uint32_t sum = 0;
    for (uint16_t i = 0; i < 1024; ++i) sum += Arduboy2Base::sBuffer[i];
    return sum;
}

// Fill one cache row the way a store record resolves: stable slot, species,
// and exp-derived level. Species IDs select fixed-width label rasters.
void setRow(CollectionMenu &m, uint8_t row, uint8_t slot, uint8_t id,
            uint16_t exp) {
    m.rowSlot[row] = slot;
    m.rowId[row] = id;
    m.rowLevel[row] = levelFromExp(exp);
}

SaveStep save(SaveFile &state) {
    saveBegin();
    SaveStep result = SaveStep::Idle;
    for (uint16_t i = 0; i < 256 && saveInProgress(); ++i)
        result = saveStepAdvance(state);
    return result;
}
} // namespace collection_menu_test_detail

// jp8.11.8: four-row stable-slot collection view plus the field
// root menu. The suite proves occupancy/tombstone/duplicate/slot127/full128
// ordering, lookup-free name drawing and the root/page/cancel state machine.
void CollectionMenuTest(TestSuite &suite) {
    using namespace collection_menu_test_detail;
    Test test(__func__);
    CollectionMenu menu = {};
    // Match collectionMenuOpenStorage. collectionMenuOpen only loads rows.
    menu.page = static_cast<uint8_t>(CollectionPage::List);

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
    test.assert(CreatureLabel::width, uint8_t(80), "fixed label width");
    test.assert(CreatureLabel::address(menu.rowId[0]), creatureLabels + 3 * 160,
                "two label frames per species");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "duplicate rows need no metadata");
    const uint8_t duplicateReads = FxReadCounter::count();
    {
        LabelFixture label(3);
        drawCollectionMenu(menu);
        test.assert(frameInk(120,13,123,17), true, "first duplicate shows its party number");
        test.assert(frameInk(120,25,123,29), false, "second duplicate boxed");
        test.assert(label.matches(8, 12, true), true, "selected duplicate uses inverse label");
        test.assert(label.matches(8, 24, false), true, "other duplicate uses normal label");
    }
    test.assert(FxReadCounter::count(), duplicateReads,
                "draw uses direct labels");
    collectionMenuMove(menu, 1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(1), "move advances selection");
    test.assert(FxReadCounter::count(), duplicateReads,
                "in-window move performs no name lookup");
    test.assert(collectionMenuSelect(menu), slot1,
                "selection carries the duplicate's own stable slot");

    test.assert(storeWrite(127, creature(Creature::SPECIES_COUNT, 1)), true,
                "out-of-range record fixture");
    // The guide reads discovery history and packed FX pages directly.
    auto press = [](uint8_t key) {
        collectionMenuWorldInput(key, true, LureZone::inventory());
    };
    auto render = []() {
        collectionMenuWorldDraw(LureZone::inventory());
        return fxDataFake::lastDataAddress;
    };
    constexpr uint32_t entries = 128 + 14;
    constexpr uint32_t profiles = lurePages + 9UL * 1024;
    constexpr uint32_t rows = profiles + (4 * entries + 129) * 1024;
    // The fake maps one address window at a time. Supply the selected
    // directory row for the transition, then restore its framebuffer fixture.
    auto openSite = [&](uint16_t id, uint8_t key, uint16_t next = 0,
                        uint16_t visitors = 0, uint16_t sources = 0) {
        const auto base = fxDataFake::dataBase;
        const uint16_t row[] = {uint16_t(151 + id), uint16_t(990 + id), id, next,
            visitors ? visitors : uint16_t(293 + id), sources ? sources : uint16_t(435 + id)};
        uint8_t saved[sizeof(row)];
        memcpy(saved, fxDataFake::dataBytes, sizeof(row));
        fxDataFake::dataBase = lureNav + id * sizeof(row);
        memcpy(fxDataFake::dataBytes, row, sizeof(row));
        press(key);
        test.assert(fxDataFake::lastDataAddress, fxDataFake::dataBase, "reads selected site directory");
        test.assert(fxDataFake::lastDataLength, sizeof(row), "one fixed-size site read");
        memcpy(fxDataFake::dataBytes, saved, sizeof(row));
        fxDataFake::dataBase = base;
    };
    closeWorldMenu();
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::Sections, "compendium sections open");
    test.assert(render(), lurePages + 4UL * 1024, "creatures selected first");
    test.assert(frameInk(17, 21, 17, 25), true, "removed species stays in the total");
    test.assert(frameInk(19, 21, 19, 25), false, "duplicates count just once");
    {
        // Mirror just the directory, as the FX fake records full-frame addresses.
        const auto base = fxDataFake::dataBase;
        uint8_t backup[questPagesCount * 8];
        memcpy(backup, fxDataFake::dataBytes, sizeof(backup));
        fxDataFake::dataBase = questPages;
        auto *dir = fxDataFake::dataBytes;
        memset(dir, 255, sizeof(backup));
        for (uint8_t i = 0; i < questPagesCount; ++i) dir[i * 8] = i + 2;
        dir[0] = 0;
        constexpr uint32_t lastFrame = questPagesCount + 1;
        dir[1] = 1; dir[2] = 3;
        for (uint8_t i = 1; i <= 7; ++i) dir[sizeof(backup) - 8 + i] = i;
        uint8_t flags[sizeof(saveState.flags)];
        memcpy(flags, gameState.flags, sizeof(flags));
        memset(gameState.flags, 0, sizeof(flags));
        auto startQuest = [&](uint8_t index) {
            const uint8_t bit = questStartBit + index;
            gameState.flags[bit >> 3] |= uint8_t(1u << (bit & 7));
        };
        constexpr uint32_t first = questPages + sizeof(backup);
        FxReadCounter::resetFrame();
        press(INVENTORY_MENU_RIGHT);
        test.assert(collectionMenuWorldPage(), CollectionPage::Quests, "right opens quests");
        test.assert(render(), uint32_t(questEmpty), "empty book");
        press(INVENTORY_MENU_DOWN);
        test.assert(render(), uint32_t(questEmpty), "empty navigation stays empty");
        press(INVENTORY_MENU_B);
        startQuest(20);
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + 22UL * 1024, "single discovered entry");
        press(INVENTORY_MENU_LEFT);
        test.assert(render(), first + 22UL * 1024, "single entry clamps");
        press(INVENTORY_MENU_B);
        startQuest(0);
        press(INVENTORY_MENU_RIGHT);
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + 22UL * 1024, "skip undiscovered entries");
        press(INVENTORY_MENU_UP);
        test.assert(render(), first, "reverse through gap");
        press(INVENTORY_MENU_B);
        FxReadCounter::resetFrame();
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first, "first discovered quest card");
        press(INVENTORY_MENU_UP);
        press(0);
        test.assert(render(), first, "first card stops at top");
        test.assert(FxReadCounter::count(), uint8_t(1), "no repeated quest lookup");
        press(INVENTORY_MENU_B);
        gameState.flags[0] = 2;
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + 1024UL, "quest advances on partial progress");
        press(INVENTORY_MENU_B);
        memset(gameState.flags, 0, sizeof(flags));
        gameState.flags[0] = 255;
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + 2UL * 1024, "completed without discovery");
        press(INVENTORY_MENU_B);
        for (uint8_t i = 0; i < questPagesCount; ++i) startQuest(i);
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + 3UL * 1024, "skip completed starter on entry");
        press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + 13UL * 1024, "jump ten from first unfinished quest");
        press(INVENTORY_MENU_LEFT);
        test.assert(render(), first + 3UL * 1024, "jump back to first unfinished quest");
        press(INVENTORY_MENU_UP);
        test.assert(render(), first + 2UL * 1024, "completed starter still accessible");
        for (uint8_t i = 0; i < (questPagesCount + 9) / 10; ++i) press(INVENTORY_MENU_RIGHT);
        test.assert(render(), first + (lastFrame + 7) * 1024, "jump clamps at last quest");
        press(INVENTORY_MENU_DOWN);
        test.assert(render(), first + (lastFrame + 7) * 1024, "last quest with all seven steps done");
        gameState.flags[0] &= ~uint8_t(8);
        press(INVENTORY_MENU_UP);
        press(INVENTORY_MENU_DOWN);
        test.assert(render(), first + (lastFrame + 2) * 1024, "first unmet island despite later visits");
        press(INVENTORY_MENU_B);
        test.assert(collectionMenuWorldPage(), CollectionPage::Sections, "back to sections");
        press(INVENTORY_MENU_DOWN);
        press(INVENTORY_MENU_DOWN);
        press(INVENTORY_MENU_A);
        test.assert(collectionMenuWorldPage(), CollectionPage::Quests, "third row opens quests");
        press(INVENTORY_MENU_B);
        press(INVENTORY_MENU_UP);
        press(INVENTORY_MENU_UP);
        memcpy(gameState.flags, flags, sizeof(flags));
        fxDataFake::dataBase = base;
        memcpy(fxDataFake::dataBytes, backup, sizeof(backup));
    }
    FxReadCounter::resetFrame();
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::Book, "creatures open");
    test.assert(render(), rows + 2 * 256, "three blank rows for unknown species");
    press(INVENTORY_MENU_A);
    render();
    test.assert(fxDataFake::lastDataLength, size_t(256), "unknown species has no detail");
    recordSeen(2);
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_DOWN);
    {
        const auto base = fxDataFake::dataBase;
        const uint8_t marker = fxDataFake::dataBytes[0];
        fxDataFake::dataBase = profiles + (entries + 2) * 1024;
        fxDataFake::dataBytes[0] = 0x5a;
        openSite(2, INVENTORY_MENU_A);
        const uint8_t keys[] = {0, INVENTORY_MENU_LEFT, INVENTORY_MENU_RIGHT, INVENTORY_MENU_A};
        for (uint8_t key : keys) {
            press(key);
            test.assert(render(), lurePages + 857UL * 1024 + 128, "seen shows B LIST");
            test.assert(Arduboy2Base::sBuffer[0], uint8_t(0x5a), "seen stays on Habitat");
        }
        fxDataFake::dataBytes[0] = marker;
        fxDataFake::dataBase = base;
        press(INVENTORY_MENU_B);
        test.assert(render(), rows + (entries + 2) * 256, "B exits directly to seen row");
    }
    press(INVENTORY_MENU_DOWN);
    test.assert(render(), rows + (2 * entries + 3) * 256, "scroll reveals owned fourth species");
    for (uint8_t page = 0; page < 4; ++page) {
        if (page == 0) openSite(3, INVENTORY_MENU_A);
        else press(INVENTORY_MENU_A);
        test.assert(render(), profiles + (page * entries + 3) * 1024,
                    "owned entry opens profile, habitat, battle and evolution in order");
    }
    press(INVENTORY_MENU_A);
    test.assert(render(), rows + (2 * entries + 3) * 256, "return keeps the selected species");
    test.assert(FxReadCounter::count(), uint8_t(2), "only the two habitat entries needed a lookup");
    test.assert(storeAdd(creature(127, 8), slot2), true, "last kind accepted");
    for (uint8_t i = 0; i < Creature::SPECIES_COUNT; ++i)
        press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    test.assert(render(), profiles + 127 * 1024, "book stops at last kind");
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_B);
    test.assert(collectionMenuWorldPage(), CollectionPage::Sections, "back to sections");
    render();
    test.assert(frameInk(19, 21, 19, 25), true, "three kinds ever owned");
    press(INVENTORY_MENU_A);
    openSite(127, INVENTORY_MENU_A);
    test.assert(render(), profiles + 127 * 1024, "section keeps the last species cursor");
    press(INVENTORY_MENU_RIGHT);
    test.assert(render(), profiles + (entries + 127) * 1024, "right opens the habitat");
    press(INVENTORY_MENU_LEFT);
    test.assert(render(), profiles + 127 * 1024, "left restores the portrait");
    closeWorldMenu();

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
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "four rows need no name lookups");
    collectionMenuMove(menu, 100);
    test.assert(menu.view.cursor, static_cast<uint8_t>(7), "down clamps at the last row");
    test.assert(menu.view.windowStart, static_cast<uint8_t>(4), "end window holds four rows");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(4), "scrolled window starts at slot 4");
    test.assert(menu.rowSlot[3], static_cast<uint8_t>(7), "scrolled window ends at slot 7");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "scroll needs no name lookups");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(7),
                "scrolled selection is the stable slot");
    collectionMenuMove(menu, 1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(7), "down at the end does not wrap");
    collectionMenuMove(menu, -100);
    test.assert(menu.view.cursor, static_cast<uint8_t>(0), "up clamps at the first row");
    test.assert(menu.view.windowStart, static_cast<uint8_t>(0), "window returns to the start");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(0), "scroll back refreshes row 0");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "reverse scroll needs no lookups");
    collectionMenuMove(menu, -1);
    test.assert(menu.view.cursor, static_cast<uint8_t>(0), "up at the start does not wrap");

    // Last stable slot 127 is reachable and keeps its identity.
    flashFakeReset();
    test.assert(storeWrite(127, creature(9, 1)), true, "slot 127 accepts an instance");
    FxReadCounter::resetFrame();
    collectionMenuOpen(menu);
    test.assert(menu.view.itemCount, static_cast<uint8_t>(1), "slot 127 is listed");
    collectionMenuMove(menu, 10);
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(127), "slot 127 keeps its stable identity");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(127),
                "slot 127 selection stays 127");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0), "last slot needs no lookup");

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
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "full open needs no metadata");
    collectionMenuMove(menu, 127);
    test.assert(menu.view.cursor, static_cast<uint8_t>(127), "full collection reaches the last row");
    test.assert(menu.view.windowStart, static_cast<uint8_t>(124), "last window starts at row 124");
    test.assert(menu.rowSlot[0], static_cast<uint8_t>(124), "window starts at slot 124");
    test.assert(menu.rowSlot[3], static_cast<uint8_t>(127), "window ends at slot 127");
    test.assert(collectionMenuSelect(menu), static_cast<uint8_t>(127),
                "last selection is the real slot 127");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "full scroll needs no metadata");
    drawCollectionMenu(menu);
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "full page draw performs no metadata lookup");

    FxReadCounter::resetFrame();
    if (Creature::SPECIES_COUNT > 64) {
        test.assert(speciesStatus(64), uint8_t('O'), "first expanded kind retained owned status");
        test.assert(speciesStatus(127), uint8_t('O'), "last expanded kind retained owned status");
        uint8_t expandedOwned = 0;
        for (uint8_t entry : worldProgress().species)
            if (entry & 0x80) ++expandedOwned;
        test.assert(expandedOwned, uint8_t(64), "all expanded owned flags survive checkpoints");
    }
    CollectionMenu sections = {};
    sections.page = uint8_t(CollectionPage::Sections);
    sections.rootCursor = 2;
    const uint8_t saved = worldProgress().species[63];
    worldProgress().species[63] &= 0x7f;
    recordSeen(127);
    drawCollectionMenu(sections);
    test.assert(fxDataFake::lastDataAddress, lurePages + 4UL * 1024, "127 owned and one seen has no note");
    worldProgress().species[63] = saved;
    drawCollectionMenu(sections);
    test.assert(fxDataFake::lastDataAddress, lurePages + 857UL * 1024, "128 owned unlocks the guide note");
    test.assert(fxDataFake::lastDataLength, size_t(128), "one strip for the guide note");
    sections.feedback = 1;
    drawCollectionMenu(sections);
    test.assert(fxDataFake::lastDataAddress, lurePages + 857UL * 1024, "note remains on lure selection");
    test.assert(frameInk(90, 13, 92, 17), true, "three-digit OWNED count is visible");
    test.assert(frameInk(124, 21, 124, 25), true, "all 128 species fill the progress bar");

    // World root menu. Every open page owns the frame.
    flashFakeReset();
    extern SaveFile saveState;
    memset(saveState.lureBookReserved, 0, sizeof(saveState.lureBookReserved));
    player = Player();
    player.party[0].load(first);
    player.creatureHPs[0] = 1;
    player.party[1].id = 255;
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
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::Status, "first root option opens party");
    press(INVENTORY_MENU_A);
    render();
    constexpr uint32_t moves = lurePages + 980UL * 1024;
    test.assert(fxDataFake::lastDataAddress, moves + (first.attackMask + 1UL)*152 - 1,
                "portrait uses this individual's moves without a lead action");
    test.assert(frameInk(89, 25, 92, 29), true, "live HP is visible on the portrait");
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    render();
    test.assert(fxDataFake::lastDataLength, size_t(256), "empty slot stays on the list");
    test.assert(collectionMenuWorldChoice().slot, uint8_t(255), "empty slot has no action");
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_DOWN);
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A opens the selected page");
    test.assert(inventoryMenuWorldOpen(), true, "A on BAG opens the three-row bag page");
    test.assert(collectionMenuWorldPage(), CollectionPage::Bag, "bag page is current");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B closes the bag page");
    test.assert(inventoryMenuWorldOpen(), false, "bag page closes");
    test.assert(collectionMenuWorldPage(), CollectionPage::Root,
                "B from the bag returns to the root menu");

    // The bag and lure picker reuse the same ID array. Opening the picker
    // overwrites that cache, so verify the bag rebuilds on the next visit.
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
    // Reopen root -> BAG after picker reuse.
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    test.assert(inventoryMenuWorldOpen(), true, "BAG reopens after picker reuse");
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), bagFrame,
                "bag page rebuilds after the picker reused its rows");
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory()),
                true, "down reaches COMPENDIUM");
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::Lures, "lure section opens");
    press(INVENTORY_MENU_A);
    test.assert(render(), rows + 130 * 256, "unfound lure stays on blank list");
    test.assert(item::inventoryTake(LureZone::inventory(), item::ItemKind::Lure,
                                   item::lureId(1, 0), 1), true, "spend the last lure");
    press(INVENTORY_MENU_DOWN);
    openSite(129, INVENTORY_MENU_A, 142);
    test.assert(render(), profiles + 129 * 1024, "spent lure retains its illustrated profile");
    press(INVENTORY_MENU_RIGHT);
    openSite(142, INVENTORY_MENU_DOWN, 129, 869, 873);
    test.assert(render(), lurePages + 293UL*1024, "second area opens its habitat");
    press(INVENTORY_MENU_RIGHT);
    test.assert(render(), lurePages + 869UL*1024, "second area names visitors");
    press(INVENTORY_MENU_RIGHT);
    test.assert(render(), lurePages + 873UL*1024, "wild sources keep area");
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_B);
    test.assert(collectionMenuWorldPage(), CollectionPage::Sections, "lures back to sections");
    press(INVENTORY_MENU_B);
    test.assert(collectionMenuWorldPage(), CollectionPage::Root, "sections back to root");
    press(INVENTORY_MENU_B);
    test.assert(collectionMenuWorldOpen(), false, "root B leaves the world frame free");
    collectionMenuOpenStorage();
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "collection list is current");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A on an empty collection keeps the page");
    test.assert(collectionMenuWorldPage(), CollectionPage::List,
                "empty collection cannot open a party choice");
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory()),
                true, "B leaves storage");
    test.assert(collectionMenuWorldOpen(), false, "storage exits directly to the world");

    // SAVE is the fourth root action. A closes the menu and starts
    // exactly one explicit WORLD checkpoint; the now-closed menu cannot re-enter
    // it, and Done returns to WORLD.
    gameState.state = GameState_t::WORLD;
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_B, true, LureZone::inventory()),
                true, "fresh B reopens the root for SAVE");
    press(INVENTORY_MENU_DOWN);
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    test.assert(collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory()),
                true, "A on SAVE consumes the frame");
    test.assert(saveInProgress(), false, "confirmation precedes writing");
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::Root, "cancel returns to root");
    test.assert(saveInProgress(), false, "cancel makes no snapshot");
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_A);
    test.assert(gameState.state, GameState_t::SAVING, "confirm enters save state");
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
    press(INVENTORY_MENU_B);
    collectionMenuOpenStorage();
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
    test.assert(collectionMenuWorldPage(), CollectionPage::Closed, "storage closes");

    // Steady world frames on the open collection page perform no lookups.
    FxReadCounter::resetFrame();
    collectionMenuOpenStorage();
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "single row needs no name lookup");
    for (uint8_t frame = 0; frame < 3; ++frame) {
        test.assert(collectionMenuWorldInput(0, false, LureZone::inventory()), true,
                    "open list owns every steady frame");
    }
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "steady world frames resolve no names");
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "steady world draw uses direct labels");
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
    test.assert(collectionMenuWorldApplyChoice(party), false, "assigned row does not publish");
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

// Deliberate release of a non-party stable slot is journaled,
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
    duplicate.hpEncoded = 2; // same species and level, one HP left
    test.assert(storeAdd(duplicate, duplicateB), true, "second duplicate added");
    test.assert(storeAssign(0, partySlot, fullHP(protectedMember)), true,
                "first instance assigned to party");
    party.party[0].load(protectedMember);
    party.creatureHPs[0] = fullHP(protectedMember);

    auto press = [](uint8_t key) {
        collectionMenuWorldInput(key, false, LureZone::inventory());
    };
    closeWorldMenu();
    collectionMenuOpenStorage();
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "party release blocked");
    test.assert(collectionMenuWorldApplyChoice(party), false, "assigned member has no choice");
    test.assert(collectionMenuWorldFeedback(), CollectionFeedback::InParty, "party protected");
    test.assert(storePartySlot(0), partySlot, "refusal keeps party assignment");

    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_RIGHT);
    test.assert(collectionMenuWorldPage(), CollectionPage::Release, "separate release panel");
    FxReadCounter::resetFrame();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(fxDataFake::lastDataAddress, lurePages + 916UL*1024 + (128+3)*256UL,
                "release uses this species' protected confirmation header");
    test.assert(frameInk(19, 9, 21, 13), true, "healthy duplicate shows two-digit HP");
    test.assert(frameInk(37, 31, 39, 35), true, "stable number on panel");
    test.assert(FxReadCounter::count(), uint8_t(0), "steady panel uses cached HP");
    press(INVENTORY_MENU_UP | INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::Release, "single chord cannot release");
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "default A cancels");
    test.assert(collectionMenuWorldChoice().slot, uint8_t(255), "default publishes nothing");
    press(INVENTORY_MENU_DOWN);
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_RIGHT);
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameInk(15, 9, 17, 13), true, "wounded duplicate shows HP");
    test.assert(frameInk(19, 9, 21, 13), false, "one HP distinguishes duplicate");
    press(INVENTORY_MENU_UP);
    press(INVENTORY_MENU_B);
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "B cancels armed release");
    test.assert(collectionMenuWorldChoice().slot, uint8_t(255), "B leaves spare untouched");
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_RIGHT);
    press(INVENTORY_MENU_UP);
    press(INVENTORY_MENU_B | INVENTORY_MENU_A);
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "B overrides armed A");
    test.assert(collectionMenuWorldChoice().slot, uint8_t(255), "cancel publishes nothing");
    StoreRecord record = {};
    test.assert(storeRead(duplicateB, record), true, "cancelled duplicate readable");
    test.assert(record.id, duplicate.id, "cancel leaves duplicate intact");

    auto releaseLast = [&]() {
        closeWorldMenu();
        collectionMenuOpenStorage();
        for (uint8_t i = 0; i < 13; ++i) press(INVENTORY_MENU_RIGHT);
        press(INVENTORY_MENU_LEFT);
        press(INVENTORY_MENU_A);
        press(INVENTORY_MENU_A);
        test.assert(collectionMenuWorldChoice().slot, uint8_t(117), "left jumps ten rows");
        collectionMenuOpenStorage();
        for (uint8_t i = 0; i < 13; ++i) press(INVENTORY_MENU_RIGHT);
        press(INVENTORY_MENU_A);
        press(INVENTORY_MENU_RIGHT);
        test.assert(collectionMenuWorldPage(), CollectionPage::Release, "confirm last spare");
        press(INVENTORY_MENU_UP);
        press(INVENTORY_MENU_A);
        test.assert(collectionMenuWorldChoice().partySlot, uint8_t(4), "confirmed release");
    };

    // Fill the store to capacity, then release the duplicate at slot 127.
    // The other copy remains and species history is still OWNED after save/load.
    closeWorldMenu();
    state = snapshot();
    for (uint8_t i = 3; i < STORE_CAPACITY - 1; ++i) {
        StoreRecord fill = creature(i, 27);
        uint8_t slot = 255;
        test.assert(storeAdd(fill, slot), true, "full fixture add");
        test.assert(slot, i, "full fixture stable slot");
        if (i == 3 || i == 4 || i == 119) {
            collectionMenuOpenStorage();
            for (uint8_t jump = 0; jump < 12; ++jump) press(INVENTORY_MENU_RIGHT);
            press(INVENTORY_MENU_A);
            press(INVENTORY_MENU_A);
            test.assert(collectionMenuWorldChoice().slot, i, "jump clamps at last slot");
            closeWorldMenu();
        }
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
    releaseLast();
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

    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_A);
    test.assert(collectionMenuWorldChoice().slot, uint8_t(126), "previous row after last release");
    closeWorldMenu();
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

    // BuoyBud occupies stable slot 91 in this scrolled fixture. Repeated DOWN
    // must stop on the third party member without exposing the release row.
    for (uint8_t slot : {67, 91, 104, 116}) {
        collectionMenuOpenStorage();
        for (uint8_t i = 0; i < slot; ++i) press(INVENTORY_MENU_DOWN);
        press(INVENTORY_MENU_A);
        press(INVENTORY_MENU_RIGHT);
        test.assert(collectionMenuWorldPage(), CollectionPage::Party, "quest companion protected");
        closeWorldMenu();
    }
    chooseSlot(91, 4);
    test.assert(collectionMenuWorldChoice().slot, uint8_t(91), "selected BuoyBud");
    test.assert(collectionMenuWorldChoice().partySlot, uint8_t(3),
                "one-time companion cannot select release");
    test.assert(collectionMenuWorldApplyChoice(party), true, "BuoyBud can join the party");
    test.assert(storePartySlot(2), uint8_t(91), "third slot assigned to BuoyBud");
    test.assert(storeRead(91, record), true, "BuoyBud record readable");
    test.assert(record.id, uint8_t(91), "BuoyBud remains stored");

    // A full journal refuses release atomically: record and journal stay exact.
    StoreRecord reused = creature(127, 27);
    while (journalLength() < JOURNAL_CAPACITY && storeWrite(recoveredSlot, reused)) {}
    test.assert(journalLength(), JOURNAL_CAPACITY, "fill journal on one stable slot");
    const uint16_t fullJournal = journalCount();
    releaseLast();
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

// Town swaps preserve the cached collection list. The picker uses live party
// rows, with the incoming name and level in the header.
void PartyPickerRowsTest(TestSuite &suite) {
    using namespace collection_menu_test_detail;
    Test test(__func__);
    player = Player();
    SaveFile state = snapshot();

    fresh();
    StoreRecord dupA = creature(3, 27);
    StoreRecord dupB = creature(3, 125);
    const uint16_t incomingExp = levelExpThreshold(4);
    StoreRecord incoming = creature(2, incomingExp);
    incoming.hpEncoded = 6; // five HP, stored as HP + 1
    uint8_t sA = 255, sB = 255, sC = 255;
    test.assert(storeAdd(dupA, sA), true, "picker duplicate A added");
    test.assert(storeAdd(dupB, sB), true, "picker duplicate B added");
    test.assert(storeAdd(incoming, sC), true, "picker incoming added");
    test.assert(storeAssign(0, sA, fullHP(dupA)), true, "dup A in party slot 1");
    test.assert(storeAssign(1, sB, fullHP(dupB)), true, "dup B in party slot 2");
    player.party[0].load(dupA);
    player.creatureHPs[0] = player.party[0].hp;
    player.party[1].load(dupB);
    player.creatureHPs[1] = player.party[1].hp;
    player.party[2].id = 255;
    player.creatureHPs[2] = 0;
    // Longest authored creature name: species 2, 13 chars -> 70 px <= 80 px.
    test.assert(readCreatureNameWidth(2), static_cast<uint8_t>(70),
                "longest name width is 70px");
    test.assert(readCreatureNameWidth(2) <= 80, true, "longest name fits the cell");
    test.assert(levelFromExp(27) != levelFromExp(125), true,
                "identical species carry distinguishable levels");

    closeWorldMenu();
    FxReadCounter::resetFrame();
    collectionMenuOpenStorage();
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "picker list opens");
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "three visible rows need no lookups");
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    collectionMenuWorldInput(INVENTORY_MENU_DOWN, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::Party, "party page opens");
    // Host getCreatureFromStore uses fixtures. The FX suite counts the seed read.
    test.assert(FxReadCounter::count(), uint8_t(0),
                "party entry needs no name lookups");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "no choice before confirming on the party page");

    FxReadCounter::resetFrame();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameInk(79, 1, 82, 5), true, "incoming level is in the header");
    test.assert(frameInk(15, 9, 18, 13), true, "incoming HP is in the header");
    test.assert(frameInk(109, 33, 116, 37), true, "second duplicate shows its level");
    test.assert(frameInk(89, 41, 100, 45), true, "second duplicate shows live HP");
    test.assert(frameInk(89, 49, 116, 61), true, "first vacancy starts selected");
    test.assert(FxReadCounter::count(), uint8_t(0), "drawing picker reads no metadata");

    FxReadCounter::resetFrame();
    collectionMenuWorldInput(0, false, LureZone::inventory());
    collectionMenuWorldInput(0, false, LureZone::inventory());
    test.assert(FxReadCounter::count(), static_cast<uint8_t>(0),
                "steady party frames resolve nothing");

    // Cancel: B returns to the list with preserved rows, nothing committed.
    collectionMenuWorldInput(INVENTORY_MENU_B, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "cancel returns to list");
    test.assert(collectionMenuWorldChoice().slot, static_cast<uint8_t>(255),
                "cancel commits no choice");
    test.assert(FxReadCounter::count(), uint8_t(0),
                "B return preserves all three list rows");
    CollectionMenu expectedList = {};
    expectedList.page = static_cast<uint8_t>(CollectionPage::List);
    expectedList.view.rows = 4;
    expectedList.view.cursor = 2;
    expectedList.view.itemCount = 3;
    expectedList.rowSlot[3] = 255;
    setRow(expectedList, 0, sA, 3, 27);
    setRow(expectedList, 1, sB, 3, 125);
    setRow(expectedList, 2, sC, 2, incomingExp);
    drawCollectionMenu(expectedList);
    const uint32_t listSum = frameSum();
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameSum(), listSum,
                "B-return frame pixels show preserved list rows and marks");

    // Default confirmation selects the first vacancy without a direction.
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(FxReadCounter::count(), uint8_t(0), "confirmation preserves the list cache");
    test.assert(collectionMenuWorldChoice().slot, sC, "confirm carries incoming slot");
    test.assert(collectionMenuWorldChoice().partySlot, static_cast<uint8_t>(3),
                "confirm carries vacant party slot 3");
    test.assert(collectionMenuWorldApplyChoice(player), true, "picker swap applied");
    test.assert(storePartySlot(2), sC, "vacant slot now holds the incoming");
    test.assert(player.party[2].id, static_cast<uint8_t>(2), "live incoming rebuilt");
    test.assert(player.creatureHPs[2], uint8_t(5), "picker applies the stored incoming HP");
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
    player = Player();
    test.assert(SaveController::load(), true, "restore the live party after reboot");
    test.assert(player.party[2].id, incoming.id, "third slot restored");
    collectionMenuOpenStorage();
    collectionMenuWorldInput(INVENTORY_MENU_A, false, LureZone::inventory());
    test.assert(collectionMenuWorldPage(), CollectionPage::List, "assigned row stays in list");
    collectionMenuWorldDraw(LureZone::inventory());
    test.assert(frameInk(120,37,123,41), true, "saved third assignment marked");
    closeWorldMenu();
    auto press = [](uint8_t key) {
        collectionMenuWorldInput(key, true, LureZone::inventory());
    };
    press(INVENTORY_MENU_B);
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_UP);
    press(INVENTORY_MENU_UP);
    press(INVENTORY_MENU_DOWN);
    player.creatureHPs[1] = 0;
    press(INVENTORY_MENU_A);
    press(INVENTORY_MENU_A);
    test.assert(storePartySlot(0), sA, "fainted reserve cannot lead");
    player.creatureHPs[1] = 7;
    player.creatureHPs[0] = 2;
    player.party[1].attackMask = 9;
    press(INVENTORY_MENU_A);
    test.assert(storePartySlot(0), sB, "living duplicate becomes lead");
    test.assert(storePartySlot(1), sA, "previous lead moves to reserve");
    test.assert(player.party[0].attackMask, uint8_t(9), "moves follow live identity");
    test.assert(storePartyHP(0), uint8_t(7), "new lead keeps HP");
    test.assert(storePartyHP(1), uint8_t(2), "former lead keeps HP");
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
