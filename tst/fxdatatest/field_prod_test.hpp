#pragma once
// FF-7 permanent production-profile (no TEST/FX_READ_COUNTER) proof for the
// REAL authored Shellstone/Fossil field sources 0..3 on the packed cart:
// actual FieldSources defs/rows, authored face scripts at all four reserved
// approaches, fish tier selection/missing-lure refusal/exact lure consume and
// refund on refusal, fossil direct store, level clamps, CollectionFull/
// JournalBlocked with SAVE/retry, and explicit reload persistence. Fixture
// suites cover deterministic RNG slots and the wider refusal/UI matrix;
// production RNG is observed only by authored-row membership and level bands.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "src/GameState.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/lib/ReadData.hpp"
#include "src/player/Player.hpp"
#include "src/plants/PlantGamestate.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/Journal.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"

namespace field_prod_detail {

constexpr uint8_t EXPECTED_DEFS[16] PROGMEM = {
    0, 0, 3, 0, // source 0 fish rows 0..2
    1, 3, 1, 0, // source 1 fossil row 3
    0, 4, 3, 0, // source 2 fish rows 4..6
    1, 7, 1, 0, // source 3 fossil row 7
};
constexpr uint8_t EXPECTED_ROWS[96] PROGMEM = {
    6, 6, 3, 6, 17, 6, 17, 3, 6, 14, 4, 6,   // source 0 tier0
    6, 6, 17, 17, 24, 18, 6, 17, 24, 18, 4, 6, // source 0 tier1
    7, 18, 24, 6, 17, 18, 7, 24, 18, 17, 4, 6, // source 0 tier2
    3, 14, 15, 3, 14, 15, 9, 3, 14, 15, 4, 6, // source 1 fossil
    6, 6, 17, 6, 17, 18, 6, 24, 17, 18, 14, 16, // source 2 tier0
    6, 17, 18, 24, 7, 17, 18, 24, 17, 18, 14, 16, // source 2 tier1
    7, 18, 24, 17, 18, 7, 24, 18, 7, 24, 14, 16, // source 2 tier2
    14, 15, 3, 9, 14, 15, 3, 14, 15, 9, 14, 16, // source 3 fossil
};

constexpr uint16_t at(uint8_t x, uint8_t y) {
    return static_cast<uint16_t>(x) |
           static_cast<uint16_t>(static_cast<uint16_t>(y) << 8);
}

uint8_t readByte(uint24_t address) {
    uint8_t value = 0;
    FX::readDataBytes(address, &value, 1);
    return value;
}

bool worldFrame(uint8_t held, uint8_t edge) {
    arduboy.currentButtonState = static_cast<uint8_t>(held | edge);
    arduboy.previousButtonState = held;
    WorldEngine::runMap(worldState());
    arduboy.currentButtonState = 0;
    arduboy.previousButtonState = 0;
    return gameState.state == GameState_t::WORLD;
}

bool pressA() { return worldFrame(0, A_BUTTON); }

void placeAt(uint8_t x, uint8_t y, Direction dir) {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = at(x, y);
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(dir);
}

void eraseSaves() {
    const uint16_t pages[] = {32, 48};
    for (uint8_t i = 0; i < 2; ++i) {
        flash.eraseSector(pages[i]);
        while (flash.busy()) {}
    }
}

void freshBoot() {
    eraseSaves();
    player = Player();
    item::inventoryClear(player.inventory);
    plants = PlantGameState{};
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    FieldSource::reset();
    LureZone::clear();
    LureZone::closePicker();
    LureZone::boxReset();
    item::setBattleInventory(&player.inventory);
    SaveController::seedEmptyParty();
}

bool runSave() {
    SaveController::begin(GameState_t::WORLD);
    for (uint16_t frame = 0; frame < 4096 &&
                             gameState.state == GameState_t::SAVING; ++frame) {
        SaveController::advance();
        FX::waitWhileBusy();
    }
    return gameState.state == GameState_t::WORLD;
}

uint8_t lureCount(uint8_t id) {
    return item::inventoryCount(player.inventory, item::ItemKind::Lure, id);
}

void addLure(uint8_t id, uint8_t count) {
    item::inventoryAdd(player.inventory, item::ItemKind::Lure, id, count);
}

uint8_t occupiedRecords() {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id != 255) ++count;
    }
    return count;
}

bool speciesInRow(uint8_t species, uint8_t row) {
    const uint8_t base = static_cast<uint8_t>(row * 12);
    for (uint8_t i = 0; i < 10; ++i)
        if (species == pgm_read_byte(EXPECTED_ROWS + base + i)) return true;
    return false;
}

bool recordBelongsTo(uint8_t slot, uint8_t row, uint8_t level) {
    StoreRecord record = {};
    if (!storeRead(slot, record)) return false;
    return speciesInRow(record.id, row) &&
           record.exp == levelExpThreshold(level) &&
           record.attackMask == readCreatureMask(record.id) &&
           record.hpEncoded == 0 &&
           (record.reserved[0] | record.reserved[1] | record.reserved[2]) == 0;
}

uint8_t outcome() { return FieldSource::outcome(); }
bool stored() { return outcome() == static_cast<uint8_t>(FieldSource::Stored); }
bool needLure() { return outcome() == static_cast<uint8_t>(FieldSource::NeedLure); }
bool collectionFull() {
    return outcome() == static_cast<uint8_t>(FieldSource::CollectionFull);
}
bool journalBlocked() {
    return outcome() == static_cast<uint8_t>(FieldSource::JournalBlocked);
}

void test_field_prod(FxTest &test) {
    bool ok = true;
    freshBoot();

    // Actual packed FieldSources descriptor: count 4, defs and eight rows
    // from Shellstone 0/1 plus Fossil 2/3.
    ok = readByte(FieldSources::count) == 4;
    uint8_t defs[16] = {};
    FX::readDataBytes(FieldSources::fieldSourceDefs, defs, sizeof(defs));
    for (uint8_t i = 0; i < sizeof(defs); ++i)
        ok &= defs[i] == pgm_read_byte(EXPECTED_DEFS + i);
    uint8_t rows[96] = {};
    FX::readDataBytes(FieldSources::fieldSourceTables, rows, sizeof(rows));
    for (uint8_t i = 0; i < sizeof(rows); ++i)
        ok &= rows[i] == pgm_read_byte(EXPECTED_ROWS + i);
    test.expectEq(ok, true, F("packed field sources 0..3"));

    // --- Shellstone authored face scripts: source 0 fish, source 1 fossil --
    freshBoot();
    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 1);
    addLure(item::lureId(1, 2), 1);
    placeAt(25, 10, Direction::UP);
    pressA();
    ok = stored() && recordBelongsTo(0, 2, 4) &&
         lureCount(item::lureId(1, 2)) == 0 &&
         lureCount(item::lureId(1, 1)) == 1 &&
         lureCount(item::lureId(1, 0)) == 1 &&
         !player.party[0].occupied();
    test.expectEq(ok, true, F("A2 field0 tier2"));
    pressA();
    ok = !FieldSource::dialogOpen();
    placeAt(34, 18, Direction::UP);
    pressA();
    ok &= stored() && recordBelongsTo(1, 3, 4) &&
          lureCount(item::lureId(1, 1)) == 1 &&
          !player.party[0].occupied();
    test.expectEq(ok, true, F("A2 field1 fossil"));
    pressA();

    // --- Fossil Grotto authored face scripts: source 2 fish, source 3 fossil
    freshBoot();
    addLure(item::lureId(0, 2), 2); // non-water lure ignored by fishing
    placeAt(62, 38, Direction::UP);
    pressA();
    ok = needLure() && occupiedRecords() == 0 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 missing lure"));
    pressA();

    addLure(item::lureId(1, 0), 1);
    placeAt(62, 38, Direction::UP);
    pressA();
    ok = stored() && recordBelongsTo(0, 4, 14) &&
         lureCount(item::lureId(1, 0)) == 0 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 tier0"));
    pressA();

    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 1);
    placeAt(62, 38, Direction::UP);
    pressA();
    ok = stored() && recordBelongsTo(1, 5, 14) &&
         lureCount(item::lureId(1, 1)) == 0 &&
         lureCount(item::lureId(1, 0)) == 1 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 tier1"));
    pressA();

    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 2), 1);
    placeAt(62, 38, Direction::UP);
    pressA();
    ok = stored() && recordBelongsTo(2, 6, 14) &&
         lureCount(item::lureId(1, 2)) == 0 &&
         lureCount(item::lureId(1, 0)) == 2 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 tier2"));
    pressA();

    placeAt(56, 40, Direction::UP);
    pressA();
    ok = stored() && recordBelongsTo(3, 7, 14) &&
         !player.party[0].occupied() &&
         occupiedRecords() == 4 &&
         lureCount(item::lureId(1, 0)) == 2;
    test.expectEq(ok, true, F("A7 field3 fossil min"));
    pressA();

    player.party[0].id = 0;
    player.party[0].level = 20;
    placeAt(56, 40, Direction::UP);
    pressA();
    ok = stored() && recordBelongsTo(4, 7, 16) &&
         player.party[0].id == 0 && player.party[0].level == 20;
    test.expectEq(ok, true, F("A7 field3 max clamp"));
    pressA();

    // --- CollectionFull refusal on authored fish source: exact lure restored
    freshBoot();
    StoreRecord fill = {};
    fill.id = 0;
    fill.exp = 27;
    fill.attackMask = 2;
    uint8_t fillSlot = 255;
    bool filled = true;
    for (uint8_t i = 0; i < STORE_CAPACITY; ++i) {
        filled &= storeAdd(fill, fillSlot);
        if ((i & 15) == 15) runSave();
    }
    addLure(item::lureId(1, 0), 2);
    addLure(item::lureId(1, 2), 1);
    placeAt(62, 38, Direction::UP);
    pressA();
    ok = filled && collectionFull() && occupiedRecords() == STORE_CAPACITY &&
         lureCount(item::lureId(1, 2)) == 1 &&
         lureCount(item::lureId(1, 0)) == 2 && journalCount() == 0;
    test.expectEq(ok, true, F("A7 fish full refund"));
    pressA();

    // --- JournalBlocked on authored fish source: exact lure restored, SAVE
    // drains, retry stores, and explicit SAVE/reload preserves record + bag.
    freshBoot();
    addLure(item::lureId(1, 0), 2);
    addLure(item::lureId(1, 2), 1);
    StoreRecord pending = {};
    pending.id = 0;
    pending.exp = 27;
    pending.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i) storeWrite(i, pending);
    placeAt(62, 38, Direction::UP);
    pressA();
    ok = journalBlocked() && journalCount() == 16 && occupiedRecords() == 16 &&
         lureCount(item::lureId(1, 2)) == 1 &&
         lureCount(item::lureId(1, 0)) == 2;
    test.expectEq(ok, true, F("A7 fish journal refund"));
    ok = runSave() && journalCount() == 0;
    pressA();
    ok &= !FieldSource::dialogOpen();
    placeAt(62, 38, Direction::UP);
    pressA();
    ok &= stored() && recordBelongsTo(16, 6, 14) &&
          lureCount(item::lureId(1, 2)) == 0 &&
          lureCount(item::lureId(1, 0)) == 2;
    test.expectEq(ok, true, F("A7 fish retry after save"));
    pressA();

    ok = runSave();
    player = Player();
    item::inventoryClear(player.inventory);
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    FieldSource::reset();
    dialogMenu.clear();
    ok &= SaveController::load();
    StoreRecord restored = {};
    ok &= FieldSource::dialogOpen() == false &&
          WorldEngine::location() == at(62, 38) &&
          lureCount(item::lureId(1, 2)) == 0 &&
          lureCount(item::lureId(1, 0)) == 2 &&
          !player.party[0].occupied() && occupiedRecords() == 17 &&
          storeRead(16, restored) && speciesInRow(restored.id, 6) &&
          restored.exp == levelExpThreshold(14) &&
          restored.attackMask == readCreatureMask(restored.id);
    test.expectEq(ok, true, F("field reload persistence"));
}

} // namespace field_prod_detail
