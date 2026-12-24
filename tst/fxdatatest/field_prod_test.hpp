#pragma once
// FF-7 permanent production-profile (no TEST/FX_READ_COUNTER) proof for the
// REAL authored Shellstone/Fossil field sources 0..3 on the packed cart:
// actual FieldSources defs/rows, authored face scripts at all four reserved
// approaches, fish tier selection/missing-lure refusal/exact lure consume and
// refund on refusal, fossil preview and store, level clamps, CollectionFull/
// JournalBlocked with SAVE/retry, and explicit reload persistence. Fixture
// suites cover deterministic RNG slots and the wider refusal/UI matrix;
// production RNG is observed only by authored-row membership and level bands.
#include <string.h>
#include <ArduboyFX.h>

#include "fxtest.hpp"
#include "generated/field_source_data.hpp"
#include "flag_operand.hpp"
#include "src/GameState.hpp"
#include "src/creature/LevelCurve.hpp"
#include "src/engine/draw.h"
#include "src/engine/world/FieldSource.hpp"
#include "src/engine/world/LureStation.hpp"
#include "src/engine/world/LureZone.hpp"
#include "src/engine/world/World.hpp"
#include "src/flags/flag_bit_array.hpp"
#include "src/fxdata.h"
#include "src/item/Inventory.hpp"
#include "src/item/ItemIds.hpp"
#include "src/lib/ReadData.hpp"
#include "src/player/Player.hpp"
#include "src/save/Compaction.hpp"
#include "src/save/FlashBackend.hpp"
#include "src/save/Journal.hpp"
#include "src/save/SaveController.hpp"
#include "src/save/SaveFile.hpp"

extern uint16_t flag_started;

namespace field_prod_detail {

constexpr uint8_t EXPECTED_DEFS[16] PROGMEM = {
    0, 0, 3, 0, // source 0 fish rows 0..2
    1, 3, 1, 0, // source 1 fossil row 3
    0, 4, 3, 0, // source 2 fish rows 4..6
    1, 7, 1, 0, // source 3 fossil row 7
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
void menuEdge(uint8_t button) { worldFrame(0, button); }

uint8_t directionButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

void face(Direction direction) {
    WorldEngine::inputFromButtons(worldState(), 0);
    worldState().motion.directionAndFlags = static_cast<uint8_t>(
        (worldState().motion.directionAndFlags & ~0x03) |
        static_cast<uint8_t>(direction));
}

bool walk(Direction direction, uint8_t tiles) {
    for (uint8_t tile = 0; tile < tiles; ++tile) {
        if (gameState.state != GameState_t::WORLD) return false;
        drawMapFast(worldState());
        const uint16_t start = gameState.playerLocation;
        const uint8_t button = directionButton(direction);
        for (uint8_t frame = 0; frame < 16; ++frame) {
            WorldEngine::inputFromButtons(worldState(), button);
            WorldEngine::moveChar(worldState());
            if (gameState.state != GameState_t::WORLD) return false;
        }
        if (gameState.playerLocation == start) return false;
    }
    return true;
}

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

uint8_t recordsOfSpecies(uint8_t id) {
    uint8_t count = 0;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id == id) ++count;
    }
    return count;
}

bool recordMatches(uint8_t species, uint8_t offerLevel) {
    uint8_t matches = 0;
    bool ok = true;
    for (uint8_t slot = 0; slot < STORE_CAPACITY; ++slot) {
        StoreRecord record = {};
        if (storeRead(slot, record) && record.id == species) {
            ++matches;
            ok &= record.attackMask == readCreatureMask(species) &&
                  record.exp == levelExpThreshold(offerLevel) &&
                  record.hpEncoded == 0 &&
                  (record.reserved[0] | record.reserved[1] |
                   record.reserved[2]) == 0;
        }
    }
    return ok && matches == 1;
}

bool speciesInRow(uint8_t species, uint8_t row) {
    const uint8_t base = static_cast<uint8_t>(row * 12);
    for (uint8_t i = 0; i < 10; ++i)
        if (species == pgm_read_byte(FieldSourceFixture::fieldSourceTables + base + i)) return true;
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
bool previewField() {
    return pressA() && outcome() == static_cast<uint8_t>(FieldSource::Preview);
}
bool keepField() { return previewField() && pressA(); }
bool stored() { return outcome() == static_cast<uint8_t>(FieldSource::Stored); }
bool needLure() { return outcome() == static_cast<uint8_t>(FieldSource::NeedLure); }
bool collectionFull() {
    return outcome() == static_cast<uint8_t>(FieldSource::CollectionFull);
}
bool journalBlocked() {
    return outcome() == static_cast<uint8_t>(FieldSource::JournalBlocked);
}

// Real regional offers must survive the trip through the collection, party
// and v3 save. Include both capsules and the original/expanded ID boundary.
void test_station_roster(FxTest &test) {
    freshBoot();
    struct Offer { uint8_t site, type, choice, species; };
    const Offer offers[] = {{4, 0, 0, 21}, {4, 1, 0, 22}, {6, 2, 0, 31},
                            {2, 1, 1, 32}, {6, 0, 2, 63}};
    uint8_t index = 0;
    for (const Offer &offer : offers) {
        const uint8_t lure = item::lureId(offer.type, 2);
        addLure(lure, 1);
        uint8_t species = 255, width = 0, slot = 255;
        uint24_t name = 0;
        bool ok = LureZone::openStationOffers(LureStation::rowForSite(offer.site),
                                              offer.site, lure) &&
                  LureZone::boxOfferRow(offer.choice, species, name, width) &&
                  species == offer.species && width > 0 &&
                  LureZone::boxCommit({lure, static_cast<uint8_t>(offer.type + 1),
                                       offer.choice, species}, slot) == LureZone::BoxResult::Stored &&
                  slot == index && lureCount(lure) == 0;
        LureZone::closePicker();
        StoreRecord record = {};
        ok = ok && storeRead(slot, record) && record.id == offer.species &&
             record.attackMask == readCreatureMask(record.id);
        if (ok && index >= 2) {
            const uint8_t party = index - 2;
            player.party[party].load(record);
            player.creatureHPs[party] = index;
            ok = storeAssign(party, slot, index);
        }
        test.expectEqIdx(ok, true, F("station recruit"), offer.species);
        ++index;
    }
    bool ok = runSave();
    player = Player();
    ok &= SaveController::load();
    index = 0;
    for (const Offer &offer : offers) {
        StoreRecord record = {};
        ok &= storeRead(index, record) && record.id == offer.species &&
              record.attackMask == readCreatureMask(offer.species);
        if (index >= 2)
            ok &= player.party[index - 2].id == offer.species &&
                  player.creatureHPs[index - 2] == index && record.hpEncoded == index + 1;
        ++index;
    }
    test.expectEq(ok, true, F("station v3 reload"));
}

// Site 5 (Crystal Cavern) lure-group runtime roster proof: place every
// offered lure type at the authored station through the World box/station
// picker, advance the authored 12 steps, open Reveal/Choice/Confirm and commit
// expansion species 48..52 through the production box transaction, verify the
// chosen global dialog and stored records/attack masks, then save/reload.
void test_crystal_site5_roster(FxTest &test) {
    constexpr uint8_t SITE5 = 5;
    static const uint8_t picks[20] PROGMEM = {
        0, 1, 48, 1, // spirit group [92,48,27] -> species 48
        1, 0, 49, 1, // water group [49,23,52] -> species 49
        2, 0, 50, 1, // wind group [50,28,108] -> species 50
        3, 0, 51, 2, // earth group [51,52,48] -> species 51 (2 lures)
        3, 1, 52, 0, // earth group remaining lure -> species 52
    };
    const uint8_t offerLevel = readByte(Rewards::offerLevel);
    freshBoot();
    LureStation::reset();
    LureStation::close();
    setFlagById(gameState, flag_started);
    const uint8_t row = LureStation::rowForSite(SITE5);
    uint8_t expectedCount = 0;
    for (uint8_t i = 0; i < 5; ++i) {
        const uint8_t type = pgm_read_byte(picks + i * 4 + 0);
        const uint8_t choice = pgm_read_byte(picks + i * 4 + 1);
        const uint8_t species = pgm_read_byte(picks + i * 4 + 2);
        const uint8_t add = pgm_read_byte(picks + i * 4 + 3);
        const uint8_t lure = item::lureId(type, 2);
        if (add != 0) addLure(lure, add);
        const uint8_t countBefore = lureCount(lure);
        const uint8_t spendableBefore =
            item::inventorySpendableCount(player.inventory,
                                          item::ItemKind::Lure, lure);
        static const uint8_t visitors[4][3] PROGMEM = {
            {92, 48, 27}, {49, 23, 52}, {50, 28, 108}, {51, 52, 48}
        };
        uint8_t triple[3];
        memcpy_P(triple, visitors[type], sizeof triple);
        bool ok = row == SITE5 && item::lureTypeOf(lure) == type &&
                  triple[choice] == species &&
                  countBefore >= 1 && spendableBefore == countBefore;
        placeAt(151, 43, Direction::UP);
        ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
        uint8_t picked = 0, parts = 0;
        uint24_t n0 = 0, n1 = 0;
        ok &= LureZone::pickerCount() == 1 &&
              LureZone::pickerRow(0, picked, parts, n0, n1) &&
              picked == lure && parts == 1 && n0 != 0 && n1 == 0;
        menuEdge(A_BUTTON);
        ok &= !LureZone::pickerOpen() && LureStation::active() &&
              LureStation::activeSite() == SITE5 &&
              LureStation::activeLure() == lure &&
              LureStation::activeSteps() == 0 &&
              LureStation::boxFrameForSite(SITE5) == 5 &&
              LureStation::boxFrameForSite(0) == 4 &&
              item::heldLure() == lure &&
              lureCount(lure) == countBefore &&
              item::inventorySpendableCount(player.inventory,
                                            item::ItemKind::Lure, lure) ==
                  static_cast<uint8_t>(countBefore - 1);
        for (uint8_t step = 0; step < 6; ++step)
            ok &= walk(Direction::RIGHT, 1) && walk(Direction::LEFT, 1);
        face(Direction::UP);
        ok &= WorldEngine::location() == at(151, 43) &&
              LureStation::activeSteps() == 12 &&
              static_cast<uint8_t>(LureStation::phase(SITE5)) ==
                  static_cast<uint8_t>(LureStation::Phase::Ready) &&
              LureStation::boxFrameForSite(SITE5) == 7 &&
              LureStation::boxFrameForSite(0) == 4;
        ok &= pressA() &&
              static_cast<uint8_t>(LureStation::page()) ==
                  static_cast<uint8_t>(LureStation::Page::Reveal);
        uint8_t s0 = 0, s1 = 0, s2 = 0;
        uint24_t m0 = 0, m1 = 0, m2 = 0;
        LureZone::boxOfferName(0, s0, m0);
        LureZone::boxOfferName(1, s1, m1);
        LureZone::boxOfferName(2, s2, m2);
        ok &= s0 == triple[0] && s1 == triple[1] && s2 == triple[2] &&
              m0 != 0 && m1 != 0 && m2 != 0;
        menuEdge(A_BUTTON); // Reveal -> Choice
        ok &= static_cast<uint8_t>(LureStation::page()) ==
                  static_cast<uint8_t>(LureStation::Page::Choice) &&
              LureZone::boxOfferCursor() == 0;
        for (uint8_t cursor = 0; cursor < choice; ++cursor)
            menuEdge(DOWN_BUTTON);
        ok &= LureZone::boxOfferCursor() == choice;
        menuEdge(A_BUTTON); // Choice -> Confirm
        ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Confirm);
        menuEdge(A_BUTTON); // Confirm -> boxCommit/Stored
        ok &= !LureStation::active() &&
              item::heldLure() == LureStation::LURE_NONE &&
              LureStation::openOverlay() &&
              static_cast<uint8_t>(LureStation::page()) ==
                  static_cast<uint8_t>(LureStation::Page::Reveal) &&
              LureZone::boxResult() == LureZone::BoxResult::Stored &&
              lureCount(lure) == static_cast<uint8_t>(countBefore - 1) &&
              item::inventorySpendableCount(player.inventory,
                                            item::ItemKind::Lure, lure) ==
                  static_cast<uint8_t>(countBefore - 1) &&
              occupiedRecords() == static_cast<uint8_t>(expectedCount + 1) &&
              recordMatches(species, offerLevel);
        menuEdge(A_BUTTON); // joining cue -> chosen global dialog
        ok &= !LureStation::openOverlay() && !LureStation::active() &&
              dialogMenu.peek() && dialogMenu.dialogCount == 1;
        pressA();
        ok &= !dialogMenu.peek();
        test.expectEqIdx(ok, true, F("site5 pick/store"), species);
        ++expectedCount;
    }

    // All five expansion records and the consumed lures persist through v3
    // SAVE/reload with no active station or held lure left behind.
    bool ok = occupiedRecords() == 5;
    for (uint8_t i = 0; i < 5; ++i) {
        const uint8_t type = pgm_read_byte(picks + i * 4 + 0);
        const uint8_t species = pgm_read_byte(picks + i * 4 + 2);
        const uint8_t lure = item::lureId(type, 2);
        ok &= recordMatches(species, offerLevel) &&
              recordsOfSpecies(species) == 1 && lureCount(lure) == 0;
    }
    test.expectEq(ok, true, F("site5 roster"));
    ok = runSave();
    player = Player();
    item::inventoryClear(player.inventory);
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    FieldSource::reset();
    LureZone::clear();
    LureZone::closePicker();
    LureZone::boxReset();
    LureStation::reset();
    LureStation::close();
    ok &= SaveController::load();
    ok &= WorldEngine::location() == at(151, 43) &&
          occupiedRecords() == 5 && !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          getFlagById(gameState, flag_started) && !dialogMenu.peek();
    for (uint8_t i = 0; i < 5; ++i) {
        const uint8_t type = pgm_read_byte(picks + i * 4 + 0);
        const uint8_t species = pgm_read_byte(picks + i * 4 + 2);
        const uint8_t lure = item::lureId(type, 2);
        ok &= recordMatches(species, offerLevel) &&
              recordsOfSpecies(species) == 1 && lureCount(lure) == 0;
    }
    test.expectEq(ok, true, F("site5 v3 reload"));
}

// Site 6 (Fossil Grotto) lure-group runtime roster proof: place every offered
// lure type at the authored station through the World box/station picker,
// advance the authored 12 steps, open Reveal/Choice/Confirm and commit all
// seven A7 expansion species (58,59,63 / 45,46,47 / 62) plus the wind group
// representative 31 through the production box transaction, verify the chosen
// global dialog and stored records/attack masks, then save/reload.
void test_fossil_site6_roster(FxTest &test) {
    constexpr uint8_t SITE6 = 6;
    static const uint8_t picks[32] PROGMEM = {
        0, 0, 58, 3, // spirit group [58,59,63] -> species 58
        0, 1, 59, 0, // spirit group -> species 59
        0, 2, 63, 0, // spirit group -> species 63
        1, 0, 45, 3, // water group [45,46,47] -> species 45
        1, 1, 46, 0, // water group -> species 46
        1, 2, 47, 0, // water group -> species 47
        2, 0, 31, 1, // wind group [31,105,59] -> species 31
        3, 0, 62, 1, // earth group [62,58,47] -> species 62
    };
    const uint8_t offerLevel = readByte(Rewards::offerLevel);
    freshBoot();
    LureStation::reset();
    LureStation::close();
    setFlagById(gameState, flag_started);
    const uint8_t row = LureStation::rowForSite(SITE6);
    uint8_t expectedCount = 0;
    for (uint8_t i = 0; i < 8; ++i) {
        const uint8_t type = pgm_read_byte(picks + i * 4 + 0);
        const uint8_t choice = pgm_read_byte(picks + i * 4 + 1);
        const uint8_t species = pgm_read_byte(picks + i * 4 + 2);
        const uint8_t add = pgm_read_byte(picks + i * 4 + 3);
        const uint8_t lure = item::lureId(type, 2);
        if (add != 0) addLure(lure, add);
        const uint8_t countBefore = lureCount(lure);
        const uint8_t spendableBefore =
            item::inventorySpendableCount(player.inventory,
                                          item::ItemKind::Lure, lure);
        static const uint8_t visitors[4][3] PROGMEM = {
            {58, 59, 63}, {45, 46, 47}, {31, 105, 59}, {62, 58, 47}
        };
        uint8_t triple[3];
        memcpy_P(triple, visitors[type], sizeof triple);
        bool ok = row == SITE6 && item::lureTypeOf(lure) == type &&
                  triple[choice] == species &&
                  countBefore >= 1 && spendableBefore == countBefore;
        placeAt(130, 75, Direction::UP);
        ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
        uint8_t picked = 0, parts = 0;
        uint24_t n0 = 0, n1 = 0;
        ok &= LureZone::pickerCount() == 1 &&
              LureZone::pickerRow(0, picked, parts, n0, n1) &&
              picked == lure && parts == 1 && n0 != 0 && n1 == 0;
        menuEdge(A_BUTTON);
        ok &= !LureZone::pickerOpen() && LureStation::active() &&
              LureStation::activeSite() == SITE6 &&
              LureStation::activeLure() == lure &&
              LureStation::activeSteps() == 0 &&
              LureStation::boxFrameForSite(SITE6) == 5 &&
              LureStation::boxFrameForSite(0) == 4 &&
              item::heldLure() == lure &&
              lureCount(lure) == countBefore &&
              item::inventorySpendableCount(player.inventory,
                                            item::ItemKind::Lure, lure) ==
                  static_cast<uint8_t>(countBefore - 1);
        for (uint8_t step = 0; step < 6; ++step)
            ok &= walk(Direction::RIGHT, 1) && walk(Direction::LEFT, 1);
        face(Direction::UP);
        ok &= WorldEngine::location() == at(130, 75) &&
              LureStation::activeSteps() == 12 &&
              static_cast<uint8_t>(LureStation::phase(SITE6)) ==
                  static_cast<uint8_t>(LureStation::Phase::Ready) &&
              LureStation::boxFrameForSite(SITE6) == 7 &&
              LureStation::boxFrameForSite(0) == 4;
        ok &= pressA() &&
              static_cast<uint8_t>(LureStation::page()) ==
                  static_cast<uint8_t>(LureStation::Page::Reveal);
        uint8_t s0 = 0, s1 = 0, s2 = 0;
        uint24_t m0 = 0, m1 = 0, m2 = 0;
        LureZone::boxOfferName(0, s0, m0);
        LureZone::boxOfferName(1, s1, m1);
        LureZone::boxOfferName(2, s2, m2);
        ok &= s0 == triple[0] && s1 == triple[1] && s2 == triple[2] &&
              m0 != 0 && m1 != 0 && m2 != 0;
        menuEdge(A_BUTTON); // Reveal -> Choice
        ok &= static_cast<uint8_t>(LureStation::page()) ==
                  static_cast<uint8_t>(LureStation::Page::Choice) &&
              LureZone::boxOfferCursor() == 0;
        for (uint8_t cursor = 0; cursor < choice; ++cursor)
            menuEdge(DOWN_BUTTON);
        ok &= LureZone::boxOfferCursor() == choice;
        menuEdge(A_BUTTON); // Choice -> Confirm
        ok &= static_cast<uint8_t>(LureStation::page()) ==
              static_cast<uint8_t>(LureStation::Page::Confirm);
        menuEdge(A_BUTTON); // Confirm -> boxCommit/Stored
        ok &= !LureStation::active() &&
              item::heldLure() == LureStation::LURE_NONE &&
              LureStation::openOverlay() &&
              static_cast<uint8_t>(LureStation::page()) ==
                  static_cast<uint8_t>(LureStation::Page::Reveal) &&
              LureZone::boxResult() == LureZone::BoxResult::Stored &&
              lureCount(lure) == static_cast<uint8_t>(countBefore - 1) &&
              item::inventorySpendableCount(player.inventory,
                                            item::ItemKind::Lure, lure) ==
                  static_cast<uint8_t>(countBefore - 1) &&
              occupiedRecords() == static_cast<uint8_t>(expectedCount + 1) &&
              recordMatches(species, offerLevel);
        menuEdge(A_BUTTON); // joining cue -> chosen global dialog
        ok &= !LureStation::openOverlay() && !LureStation::active() &&
              dialogMenu.peek() && dialogMenu.dialogCount == 1;
        pressA();
        ok &= !dialogMenu.peek();
        test.expectEqIdx(ok, true, F("site6 pick/store"), species);
        ++expectedCount;
    }

    // All eight committed records and the consumed lures persist through v3
    // SAVE/reload with no active station or held lure left behind.
    bool ok = occupiedRecords() == 8;
    for (uint8_t i = 0; i < 8; ++i) {
        const uint8_t type = pgm_read_byte(picks + i * 4 + 0);
        const uint8_t species = pgm_read_byte(picks + i * 4 + 2);
        const uint8_t lure = item::lureId(type, 2);
        ok &= recordMatches(species, offerLevel) &&
              recordsOfSpecies(species) == 1 && lureCount(lure) == 0;
    }
    test.expectEq(ok, true, F("site6 roster"));
    ok = runSave();
    player = Player();
    item::inventoryClear(player.inventory);
    gameState.playerLocation = 0;
    memset(FLAG_BIT_ARRAY, 0, sizeof(FLAG_BIT_ARRAY));
    dialogMenu.clear();
    FieldSource::reset();
    LureZone::clear();
    LureZone::closePicker();
    LureZone::boxReset();
    LureStation::reset();
    LureStation::close();
    ok &= SaveController::load();
    ok &= WorldEngine::location() == at(130, 75) &&
          occupiedRecords() == 8 && !LureStation::active() &&
          item::heldLure() == LureStation::LURE_NONE &&
          item::inventoryNonZeroCount(player.inventory) == 0 &&
          getFlagById(gameState, flag_started) && !dialogMenu.peek();
    for (uint8_t i = 0; i < 8; ++i) {
        const uint8_t type = pgm_read_byte(picks + i * 4 + 0);
        const uint8_t species = pgm_read_byte(picks + i * 4 + 2);
        const uint8_t lure = item::lureId(type, 2);
        ok &= recordMatches(species, offerLevel) &&
              recordsOfSpecies(species) == 1 && lureCount(lure) == 0;
    }
    test.expectEq(ok, true, F("site6 v3 reload"));
}

void test_field_prod(FxTest &test) {
    test_station_roster(test);
    test_crystal_site5_roster(test);
    test_fossil_site6_roster(test);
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
        ok &= rows[i] == pgm_read_byte(FieldSourceFixture::fieldSourceTables + i);
    test.expectEq(ok, true, F("packed field sources 0..3"));

    // --- Shellstone authored face scripts: source 0 fish, source 1 fossil --
    freshBoot();
    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 1);
    addLure(item::lureId(1, 2), 1);
    placeAt(17, 74, Direction::UP);
    ok = previewField() && occupiedRecords() == 0 &&
         lureCount(item::lureId(1, 2)) == 1;
    menuEdge(B_BUTTON);
    ok &= !FieldSource::dialogOpen() && occupiedRecords() == 0 &&
          lureCount(item::lureId(1, 2)) == 1 && journalCount() == 0;
    test.expectEq(ok, true, F("A2 decline"));
    ok = keepField() && stored() && recordBelongsTo(0, 2, 4) &&
         lureCount(item::lureId(1, 2)) == 0 &&
         lureCount(item::lureId(1, 1)) == 1 &&
         lureCount(item::lureId(1, 0)) == 1 &&
         !player.party[0].occupied();
    test.expectEq(ok, true, F("A2 field0 tier2"));
    pressA();
    ok = !FieldSource::dialogOpen();
    placeAt(26, 82, Direction::UP);
    ok &= keepField() && stored() && recordBelongsTo(1, 3, 4) &&
          lureCount(item::lureId(1, 1)) == 1 &&
          !player.party[0].occupied();
    test.expectEq(ok, true, F("A2 field1 fossil"));
    pressA();

    // --- Fossil Grotto authored face scripts: source 2 fish, source 3 fossil
    freshBoot();
    addLure(item::lureId(0, 2), 2); // non-water lure ignored by fishing
    placeAt(125, 80, Direction::UP);
    pressA();
    ok = needLure() && occupiedRecords() == 0 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 missing lure"));
    pressA();

    addLure(item::lureId(1, 0), 1);
    placeAt(125, 80, Direction::UP);
    ok = keepField() && stored() && recordBelongsTo(0, 4, 14) &&
         lureCount(item::lureId(1, 0)) == 0 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 tier0"));
    pressA();

    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 1), 1);
    placeAt(125, 80, Direction::UP);
    ok = keepField() && stored() && recordBelongsTo(1, 5, 14) &&
         lureCount(item::lureId(1, 1)) == 0 &&
         lureCount(item::lureId(1, 0)) == 1 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 tier1"));
    pressA();

    addLure(item::lureId(1, 0), 1);
    addLure(item::lureId(1, 2), 1);
    placeAt(125, 80, Direction::UP);
    ok = keepField() && stored() && recordBelongsTo(2, 6, 14) &&
         lureCount(item::lureId(1, 2)) == 0 &&
         lureCount(item::lureId(1, 0)) == 2 &&
         lureCount(item::lureId(0, 2)) == 2;
    test.expectEq(ok, true, F("A7 field2 tier2"));
    pressA();

    placeAt(118, 77, Direction::UP);
    ok = keepField() && stored() && recordBelongsTo(3, 7, 14) &&
         !player.party[0].occupied() &&
         occupiedRecords() == 4 &&
         lureCount(item::lureId(1, 0)) == 2;
    test.expectEq(ok, true, F("A7 field3 fossil min"));
    pressA();

    player.party[0].id = 0;
    player.party[0].level = 20;
    placeAt(118, 77, Direction::UP);
    ok = keepField() && stored() && recordBelongsTo(4, 7, 16) &&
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
    placeAt(125, 80, Direction::UP);
    ok = keepField() && filled && collectionFull() && occupiedRecords() == STORE_CAPACITY &&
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
    placeAt(125, 80, Direction::UP);
    ok = keepField() && journalBlocked() && journalCount() == 16 && occupiedRecords() == 16 &&
         lureCount(item::lureId(1, 2)) == 1 &&
         lureCount(item::lureId(1, 0)) == 2;
    test.expectEq(ok, true, F("A7 fish journal refund"));
    ok = runSave() && journalCount() == 0;
    pressA();
    ok &= !FieldSource::dialogOpen();
    placeAt(125, 80, Direction::UP);
    ok &= keepField() && stored() && recordBelongsTo(16, 6, 14) &&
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
          WorldEngine::location() == at(125, 80) &&
          lureCount(item::lureId(1, 2)) == 0 &&
          lureCount(item::lureId(1, 0)) == 2 &&
          !player.party[0].occupied() && occupiedRecords() == 17 &&
          storeRead(16, restored) && speciesInRow(restored.id, 6) &&
          restored.exp == levelExpThreshold(14) &&
          restored.attackMask == readCreatureMask(restored.id);
    test.expectEq(ok, true, F("field reload persistence"));
}

} // namespace field_prod_detail
