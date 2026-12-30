#include "harness/fx_globals.hpp"
#include "fxtest.hpp"
#include "src/engine/world/RegionCue.hpp"
#include "src/engine/menu/CollectionMenu.hpp"
#include "src/engine/menu/InventoryMenu.hpp"
#include "src/lib/FxRead.hpp"
#include "src/save/SaveFile.hpp"
#include "src/save/Compaction.hpp"
#include "src/creature/LevelCurve.hpp"

extern SaveFile saveState;

static void pressMenu(uint8_t button) {
    FxReadCounter::resetFrame();
    collectionMenuWorldInput(button, true, player.inventory);
    collectionMenuWorldDraw(player.inventory);
}

// Compare against the packed frame without keeping a second framebuffer.
static bool sameFrame(uint16_t frame, uint24_t bank = lurePages) {
    uint8_t bytes[16];
    for (uint16_t start=0; start<1024; start+=sizeof(bytes)) {
        FX::readDataBytes(bank + (static_cast<uint24_t>(frame)<<10) + start, bytes, sizeof(bytes));
        if (memcmp(bytes, Arduboy2Base::sBuffer + start, sizeof(bytes))) return false;
    }
    return true;
}

static bool pixelAt(uint8_t x, uint8_t y) {
    const uint16_t offset = x + uint16_t(y >> 3) * 128;
    return (Arduboy2Base::sBuffer[offset] & (uint8_t(1) << (y & 7))) != 0;
}

static bool mapPinCentersLit(const RegionCue &cue) {
    const uint8_t xs[] = {cue.x, cue.worldX};
    const uint8_t ys[] = {cue.y, cue.worldY};
    for (uint8_t i = 0; i < 2; ++i) {
        const uint8_t x = xs[i], y = ys[i];
        if (x == 0 || x >= 127 || y == 0 || y >= 63 || !pixelAt(x, y) ||
            pixelAt(x - 1, y) || pixelAt(x + 1, y) ||
            pixelAt(x, y - 1) || pixelAt(x, y + 1)) return false;
    }
    return true;
}

// A seen-only habitat has a LIST label composited over the right edge of its
// normal detail image. Build that expected frame in 16-byte chunks so the
// device test does not need another 1024-byte framebuffer.
static bool sameSeenHabitatWithList(uint16_t frame) {
    uint8_t bytes[16];
    uint8_t strip[38];
    FX::readDataBytes(lurePages + 857UL * 1024 + 128, strip, sizeof(strip));
    for (uint16_t start = 0; start < 1024; start += sizeof(bytes)) {
        FX::readDataBytes(lurePages + (static_cast<uint24_t>(frame) << 10) + start,
                          bytes, sizeof(bytes));
        const uint16_t lo = start < 90 ? 90 : start;
        const uint16_t hi = start + sizeof(bytes) > 128 ? 128 : start + sizeof(bytes);
        if (lo < hi) memcpy(bytes + lo - start, strip + lo - 90, hi - lo);
        if (memcmp(bytes, Arduboy2Base::sBuffer + start, sizeof(bytes))) return false;
    }
    return true;
}

static bool sameSeenHabitatForId(uint8_t id) {
    return sameSeenHabitatWithList(151 + id);
}

static uint16_t siteFrame(uint16_t site, uint8_t phase) {
    uint8_t record[4];
    FX::readDataBytes(lureNav + static_cast<uint24_t>(site) * 12, record,
                      sizeof(record));
    const uint8_t offset = phase * 2;
    return uint16_t(record[offset]) | (uint16_t(record[offset + 1]) << 8);
}

static uint16_t siteLink(uint16_t site, uint8_t direction) {
    uint8_t link[2];
    FX::readDataBytes(lureNav + static_cast<uint24_t>(site) * 12 + 4 + direction * 2,
                      link, sizeof(link));
    return uint16_t(link[0]) | (uint16_t(link[1]) << 8);
}

void setup() {
    fxTestSetup();
    FxTest test;
    storeFresh();
    RegionCue cue{};
    cue.observe(0x6213); // reload indoors
    test.expectEq(cue.remaining,uint8_t(0),F("initial region"));
    cue.observe(0x4a4b); // door to Starter Town
    test.expectEq(cue.remaining,uint8_t(48),F("arrival"));
    cue.draw();
    cue.observe(0x4a4a);
    test.expectEq(cue.remaining,uint8_t(47),F("same region"));
    FxReadCounter::resetFrame();
    cue.observe(0x4a4a);
    cue.draw();
    test.expectEq(FxReadCounter::count(),uint8_t(0),F("steady region"));
    cue.observe(0x4a47);
    test.expectEq(cue.page,uint8_t(1),F("Meadow"));
    test.expectEq(cue.remaining,uint8_t(48),F("new region"));
    const uint8_t additions[] = {0, 127, 0};
    for (uint8_t species : additions) {
        collectionMenuShowJoined(species);
        pressMenu(0);
        test.expectEq(sameFrame(9 + species), true, F("joined profile"));
        pressMenu(INVENTORY_MENU_DOWN);
        test.expectEq(sameFrame(9 + species), true, F("profile waits"));
        pressMenu(INVENTORY_MENU_A);
        test.expectEq(collectionMenuWorldOpen(), false, F("profile returns"));
    }
    pressMenu(INVENTORY_MENU_B);
    for (uint8_t step=0;step<3;++step) pressMenu(INVENTORY_MENU_DOWN);
    const uint16_t locations[] = {uint16_t(0x4c4e), uint16_t(0x4c47), uint16_t(0x4c1e),
                          uint16_t(0x0a14), uint16_t(0x6213), uint16_t(0x9de3),
                          uint16_t(0x257c), uint16_t(0x3263), uint16_t(0x404a)};
    for (uint16_t tile : locations) {
        gameState.playerLocation = tile;
        pressMenu(INVENTORY_MENU_LEFT);
        test.expectEq(collectionMenuWorldPage()==CollectionPage::Map,true,F("map"));
#if defined(FX_READ_COUNTER) || defined(DEBUG) || defined(TEST)
        test.expectEq(FxReadCounter::count(),uint8_t(1),F("map lookup"));
#endif
        pressMenu(INVENTORY_MENU_A);
        test.expectEq(FxReadCounter::count(),uint8_t(0),F("map steady"));
        pressMenu(INVENTORY_MENU_B);
        test.expectEq(collectionMenuWorldPage()==CollectionPage::Root,true,F("map return"));
        test.expectEq(gameState.playerLocation,tile,F("map preserves position"));
    }
    // Check both a top-edge gallery tile and its indoor landing. The two map
    // coordinates must stay anchored while the animated pin changes phase.
    const uint16_t mapTiles[] = {uint16_t(0x8a40), uint16_t(0x8e4b)};
    const uint16_t oldLocation = gameState.playerLocation;
    const RegionCue oldCue = regionCue;
    const uint8_t oldButtons = Arduboy2Base::currentButtonState;
    const uint8_t oldPreviousButtons = Arduboy2Base::previousButtonState;
    const uint16_t oldFrameCount = Arduboy2Base::frameCount;
    for (uint16_t tile : mapTiles) {
        gameState.playerLocation = tile;
        regionCue.observe(tile);
        Arduboy2Base::currentButtonState = 0;
        pressMenu(INVENTORY_MENU_LEFT);
        test.expectEq(collectionMenuWorldPage()==CollectionPage::Map,true,F("pin map"));
        Arduboy2Base::currentButtonState = 0;
        Arduboy2Base::frameCount = 0;
        pressMenu(0);
        test.expectEq(mapPinCentersLit(regionCue),true,F("pin phase zero"));
        Arduboy2Base::frameCount = 16;
        pressMenu(0);
        test.expectEq(mapPinCentersLit(regionCue),true,F("pin phase two"));
        Arduboy2Base::currentButtonState = A_BUTTON;
        pressMenu(0);
        test.expectEq(sameFrame(regionCue.page, atlasPages),true,F("A hides pins"));
        Arduboy2Base::currentButtonState = 0;
        pressMenu(INVENTORY_MENU_B);
    }
    regionCue = oldCue;
    gameState.playerLocation = oldLocation;
    Arduboy2Base::currentButtonState = oldButtons;
    Arduboy2Base::previousButtonState = oldPreviousButtons;
    Arduboy2Base::frameCount = oldFrameCount;
    test.expectEq(sameFrame(3),true,F("save cursor retained"));
    for (uint8_t step=0;step<3;++step) pressMenu(INVENTORY_MENU_UP);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Status,true,F("party status"));
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_DOWN);
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Sections,true,F("sections"));
    pressMenu(INVENTORY_MENU_RIGHT);
    test.expectEq(sameFrame(0, questEmpty), true, F("empty questbook"));
    pressMenu(INVENTORY_MENU_B);
    saveState.flags[questStartBit >> 3] |= 1u << (questStartBit & 7);
    pressMenu(INVENTORY_MENU_RIGHT);
    test.expectEq(sameFrame(0, questPages + questPagesCount * 8), true, F("started quest"));
    pressMenu(INVENTORY_MENU_RIGHT);
    test.expectEq(sameFrame(0, questPages + questPagesCount * 8), true, F("single quest"));
    pressMenu(INVENTORY_MENU_B);
    Arduboy2Base::frameCount = 0;
    pressMenu(INVENTORY_MENU_A);
    // #042 is zero-based ID 41. Also check ID 42 and the shared progress
    // bytes at the 63/64 boundary and the last species.
    const uint8_t ids[] = {0, 41, 42, 63, 64, 127};
    const uint8_t stays[] = {INVENTORY_MENU_A, INVENTORY_MENU_LEFT,
                             INVENTORY_MENU_RIGHT};
    uint8_t cursor = 0;
    for (uint8_t id : ids) {
        while (cursor < id) {
            collectionMenuWorldInput(INVENTORY_MENU_DOWN, true, player.inventory);
            ++cursor;
        }
        pressMenu(INVENTORY_MENU_A);
        test.expectEq(sameFrame(9 + id) || sameFrame(151 + id), false, F("unknown hidden"));
        recordSeen(id);
        for (uint8_t key : stays) {
            pressMenu(INVENTORY_MENU_A);
            test.expectEq(sameSeenHabitatForId(id), true, F("seen habitat list strip"));
            pressMenu(key);
            test.expectEq(collectionMenuWorldOpen(), true, F("seen stays in book"));
            test.expectEq(sameSeenHabitatForId(id), true, F("A/L/R keep habitat open"));
        }
        if (id == 0) {
            // Exercise the seen-only controls before this species evolves to owned.
            const uint16_t next = siteLink(id, 1);
            test.expectEq(next >= 142, true, F("additional site outside entry roots"));
            pressMenu(INVENTORY_MENU_DOWN);
            test.expectEq(FxReadCounter::count(), uint8_t(1), F("one site lookup"));
            test.expectEq(sameSeenHabitatWithList(siteFrame(next, 0)), true, F("next site"));
            pressMenu(INVENTORY_MENU_UP);
            test.expectEq(siteLink(next, 0), uint16_t(id), F("reverse link"));
            test.expectEq(sameSeenHabitatForId(id), true, F("previous site"));
            Arduboy2Base::frameCount = 16;
            pressMenu(0);
            test.expectEq(FxReadCounter::count(), uint8_t(0), F("no animation lookup"));
            test.expectEq(sameSeenHabitatWithList(siteFrame(id, 1)), true, F("second phase"));
            Arduboy2Base::frameCount = 0;
        }
        pressMenu(INVENTORY_MENU_B);
        test.expectEq(collectionMenuWorldOpen(), true, F("B keeps book open"));
        test.expectEq(sameSeenHabitatForId(id), false, F("B returns to list"));
    }
    // Both chains retain the source and target after evolution and release.
    for (uint8_t id = 0; id <= 64; id += 64) {
        StoreRecord source = {};
        source.id = id;
        source.exp = LEVEL_EXP_CAP;
        source.attackMask = 1;
        test.expectEq(storeWrite(0, source) && storeEvolve(0) && storeRemove(0),
                      true, F("evolve and release"));
    }
    saveBegin();
    for (uint16_t step = 0; step < 256 && saveInProgress(); ++step) {
        saveStepAdvance(saveState);
        FX::waitWhileBusy();
    }
    worldProgress() = {};
    test.expectEq(storeBoot(saveState), true, F("journal reboot"));
    for (uint8_t id : ids) {
        const bool owned = id == 0 || id == 64;
        test.expectEq(speciesStatus(id), owned ? 'O' : 'S', F("history restored"));
        if (owned) test.expectEq(speciesStatus(id + 1), 'O', F("released target owned"));
    }
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(sameSeenHabitatForId(127), true, F("reloaded seen habitat"));
    pressMenu(INVENTORY_MENU_B);
    for (uint8_t i = 0; i < 127; ++i)
        collectionMenuWorldInput(INVENTORY_MENU_UP, true, player.inventory);
    cursor = 0;
    for (uint8_t id : ids) {
        while (cursor < id) {
            collectionMenuWorldInput(INVENTORY_MENU_DOWN, true, player.inventory);
            ++cursor;
        }
        recordOwned(id);
        for (uint8_t tab = 0; tab < 4; ++tab) {
            pressMenu(tab ? INVENTORY_MENU_RIGHT : INVENTORY_MENU_A);
            test.expectEq(sameFrame(9 + 142 * tab + id), true, F("owned tabs"));
            if (tab == 1 && id == 0) {
                pressMenu(INVENTORY_MENU_UP);
                test.expectEq(sameFrame(siteFrame(siteLink(id, 0), 0)), true, F("owned wraps to last"));
                pressMenu(INVENTORY_MENU_DOWN);
                test.expectEq(sameFrame(151), true, F("owned wraps to first"));
            }
        }
        pressMenu(INVENTORY_MENU_A);
    }
    pressMenu(INVENTORY_MENU_B);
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
    // Bell is shared. Select a station on the map, inspect that same
    // station on both later tabs and follow its previous link back.
    for (uint8_t i=0;i<5;++i) pressMenu(INVENTORY_MENU_UP);
    item::inventoryAdd(player.inventory,item::ItemKind::Lure,0,1);
    pressMenu(INVENTORY_MENU_A);
    pressMenu(INVENTORY_MENU_RIGHT);
    pressMenu(INVENTORY_MENU_DOWN);
    test.expectEq(sameFrame(siteFrame(siteLink(128, 1), 0)), true, F("next box map"));
    pressMenu(INVENTORY_MENU_RIGHT);
    test.expectEq(sameFrame(868), true, F("visitors stay on mapped box"));
    pressMenu(INVENTORY_MENU_RIGHT);
    test.expectEq(sameFrame(872), true, F("gather stays in mapped region"));
    pressMenu(INVENTORY_MENU_UP);
    pressMenu(INVENTORY_MENU_LEFT);
    pressMenu(INVENTORY_MENU_LEFT);
    test.expectEq(sameFrame(279), true, F("map follows changed area"));
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_B);
    pressMenu(INVENTORY_MENU_B);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Root,true,F("returns to menu"));
    pressMenu(INVENTORY_MENU_UP);
    pressMenu(INVENTORY_MENU_A);
    pressMenu(INVENTORY_MENU_LEFT);
    gameState.playerLocation = 0x4a2c;
    regionCue.observe(gameState.playerLocation);
    Arduboy2Base::currentButtonState = 0;
    pressMenu(INVENTORY_MENU_A);
    test.expectEq(mapPinCentersLit(regionCue), true, F("key shows both live pins"));
    Arduboy2Base::currentButtonState = A_BUTTON;
    pressMenu(0);
    test.expectEq(sameFrame(regionCue.page, atlasPages),true,F("key peeks same map"));
    Arduboy2Base::currentButtonState = oldButtons;
    Arduboy2Base::frameCount = oldFrameCount;
    pressMenu(INVENTORY_MENU_B);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Bag,true,F("key back to bag"));
    pressMenu(INVENTORY_MENU_B);
    test.expectEq(collectionMenuWorldPage()==CollectionPage::Root,true,F("bag back to root"));
    test.report(F("test_lure_book"));
}
void loop() { exit(0); }
