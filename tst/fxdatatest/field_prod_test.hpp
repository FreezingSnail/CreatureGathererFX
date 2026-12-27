#pragma once
// FF-7 permanent production-profile (no TEST/FX_READ_COUNTER) proof for the
// eleven authored fishing and fossil sites on the packed cart:
// actual FieldSources defs/rows, authored face scripts at all eleven
// approaches, bait-specific rosters, missing bait, exact lure spending and
// refund on refusal, fossil preview and store, level clamps, CollectionFull/
// JournalBlocked with SAVE/retry, and explicit reload persistence. Fixture
// suites check input transitions. Here each selected visitor is compared
// directly with its packed row before storing it.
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
extern uint16_t flag_zzz_tools_rod, flag_zzz_tools_brush, flag_zzz_tools_hook;

namespace field_prod_detail {

// Face north at each site except the box on the west bridge railing.
constexpr uint8_t APPROACH[][2] PROGMEM = {
    {17,74}, {26,82}, {125,80}, {118,77}, {85,73}, {23,59},
    {53,23}, {209,122}, {191,118}, {149,52}, {33,70}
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
    // Tool acquisition and refusals are exercised in the packed VM suite.
    setFlagById(gameState, flag_zzz_tools_rod);
    setFlagById(gameState, flag_zzz_tools_brush);
    setFlagById(gameState, flag_zzz_tools_hook);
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

bool previewField(uint8_t site, uint8_t bait = 0, bool both = false) {
    setFlagById(gameState, flag_started);
    const uint24_t base = FieldSources::fieldChoices + site * 16;
    const uint8_t lure = readByte(base + bait);
    if (!pressA() || !LureZone::pickerOpen() || LureZone::pickerCount() != (both ? 2 : 1))
        return false;
    if (both && bait) menuEdge(DOWN_BUTTON);
    uint8_t offered;
    uint24_t name;
    if (!LureZone::pickerRow(LureZone::pickerCursor(), offered, name) || offered != lure ||
        !pressA() || LureStation::page() != LureStation::Page::Reveal ||
        LureStation::activeSite() != (FieldSource::SITE_TAG | site) ||
        LureStation::activeLure() != lure || item::heldLure() != lure ||
        LureStation::drawAvailable()) return false;
    const uint24_t pool = base + 2 + 7 * bait;
    const uint8_t count = readByte(pool + 4);
    if (!count || count > 4 || LureZone::boxOfferCount() != count) return false;
    for (uint8_t i = 0; i < count; ++i) {
        uint8_t species;
        if (!LureZone::boxOfferName(i, species, name) || !name ||
            species != readByte(pool + i)) return false;
    }
    return pressA() && LureStation::page() == LureStation::Page::Choice;
}

bool keepField(uint8_t site, uint8_t choice = 0, bool refusal = false,
               uint8_t bait = 0, bool both = false) {
    if (!previewField(site, bait, both)) return false;
    while (choice--) menuEdge(DOWN_BUTTON);
    if (!pressA() || LureStation::page() != LureStation::Page::Confirm ||
        !pressA() || LureStation::active() || item::heldLure() != LureStation::LURE_NONE)
        return false;
    if (!refusal && (LureStation::page() != LureStation::Page::Reveal || !pressA()))
        return false;
    return !LureStation::openOverlay() && dialogMenu.peek();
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
// picker, immediately open Reveal/Choice/Confirm and commit
// species 48..51 and 92 through the production box transaction, verify the
// chosen global dialog and stored records/attack masks, then save/reload.
void test_crystal_site5_roster(FxTest &test) {
    constexpr uint8_t SITE5 = 5;
    static const uint8_t picks[20] PROGMEM = {
        0, 1, 48, 1, // spirit group [92,48,27] -> species 48
        1, 0, 49, 1, // water group [49,92,24] -> species 49
        2, 0, 50, 1, // wind group [50,28,108] -> species 50
        3, 0, 51, 2, // earth group [51,92,48] -> species 51 (2 lures)
        3, 1, 92, 0, // earth group remaining lure -> species 92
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
            {92, 48, 27}, {49, 92, 24}, {50, 28, 108}, {51, 92, 48}
        };
        uint8_t triple[3];
        memcpy_P(triple, visitors[type], sizeof triple);
        bool ok = row == SITE5 && item::lureTypeOf(lure) == type &&
                  triple[choice] == species &&
                  countBefore >= 1 && spendableBefore == countBefore;
        placeAt(151, 43, Direction::UP);
        ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
        uint8_t picked = 0;
        uint24_t n0 = 0;
        ok &= LureZone::pickerCount() == 1 &&
              LureZone::pickerRow(0, picked, n0) &&
              picked == lure && n0 == lureItemLabels + lure * 160;
        menuEdge(A_BUTTON);
        ok &= !LureZone::pickerOpen() && LureStation::active() &&
              LureStation::activeSite() == SITE5 &&
              LureStation::activeLure() == lure &&
              LureStation::boxFrameForSite(SITE5) == 4 &&
              LureStation::boxFrameForSite(0) == 4 &&
              item::heldLure() == lure &&
              lureCount(lure) == countBefore &&
              item::inventorySpendableCount(player.inventory,
                                            item::ItemKind::Lure, lure) ==
                  static_cast<uint8_t>(countBefore - 1);
        ok &= static_cast<uint8_t>(LureStation::page()) ==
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
// immediately open Reveal/Choice/Confirm and commit all
// seven visitors (58,105,63 / 44,84,42 / 62) plus the wind group
// representative 31 through the production box transaction, verify the chosen
// global dialog and stored records/attack masks, then save/reload.
void test_fossil_site6_roster(FxTest &test) {
    constexpr uint8_t SITE6 = 6;
    static const uint8_t picks[32] PROGMEM = {
        0, 0, 58, 3, // spirit group [58,105,63] -> species 58
        0, 1, 105, 0, // spirit group -> species 105
        0, 2, 63, 0, // spirit group -> species 63
        1, 0, 44, 3, // water group [44,84,42] -> species 44
        1, 1, 84, 0, // water group -> species 84
        1, 2, 42, 0, // water group -> species 42
        2, 0, 31, 1, // wind group [31,105,59] -> species 31
        3, 0, 62, 1, // earth group [62,58,31] -> species 62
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
            {58, 105, 63}, {44, 84, 42}, {31, 105, 59}, {62, 58, 31}
        };
        uint8_t triple[3];
        memcpy_P(triple, visitors[type], sizeof triple);
        bool ok = row == SITE6 && item::lureTypeOf(lure) == type &&
                  triple[choice] == species &&
                  countBefore >= 1 && spendableBefore == countBefore;
        placeAt(130, 75, Direction::UP);
        ok &= pressA() && LureZone::pickerOpen() && !LureStation::active();
        uint8_t picked = 0;
        uint24_t n0 = 0;
        ok &= LureZone::pickerCount() == 1 &&
              LureZone::pickerRow(0, picked, n0) &&
              picked == lure && n0 == lureItemLabels + lure * 160;
        menuEdge(A_BUTTON);
        ok &= !LureZone::pickerOpen() && LureStation::active() &&
              LureStation::activeSite() == SITE6 &&
              LureStation::activeLure() == lure &&
              LureStation::boxFrameForSite(SITE6) == 4 &&
              LureStation::boxFrameForSite(0) == 4 &&
              item::heldLure() == lure &&
              lureCount(lure) == countBefore &&
              item::inventorySpendableCount(player.inventory,
                                            item::ItemKind::Lure, lure) ==
                  static_cast<uint8_t>(countBefore - 1);
        ok &= static_cast<uint8_t>(LureStation::page()) ==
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

    ok = readByte(FieldSources::count) == 11;
    for (uint8_t i = 0; i < 44; ++i)
        ok &= readByte(FieldSources::fieldSourceDefs + i) ==
              pgm_read_byte(FieldSourceFixture::fieldSourceDefs + i);
    for (uint8_t i = 0; i < 192; ++i)
        ok &= readByte(FieldSources::fieldSourceTables + i) ==
              pgm_read_byte(FieldSourceFixture::fieldSourceTables + i);
    test.expectEq(ok, true, F("packed field sources 0..10"));

    // Exercise arrival through the production world loop, including the
    // returned Warp. A VM-only check cannot prove the gate blocks a step.
    placeAt(51, 134, Direction::RIGHT);
    bool gate = !walk(Direction::RIGHT, 1) && WorldEngine::location() == at(51, 134);
    placeAt(51, 134, Direction::LEFT);
    gate &= pressA() && dialogMenu.peek() && pressA();
    gate &= walk(Direction::RIGHT, 1) && WorldEngine::location() == at(52, 134);
    test.expectEq(gate, true, F("Seed gate closes and opens"));

    // Each pool is selectable with only its own bait. Check every visitor
    // and both wrap directions, then cancel without writing or spending.
    for (uint8_t site = 0; site < 11; ++site) {
        for (uint8_t bait = 0; bait < 2; ++bait) {
            const uint8_t lure = readByte(FieldSources::fieldChoices + 16 * site + bait);
            if (lure == 255) continue;
            item::inventoryClear(player.inventory);
            addLure(lure, 1);
            placeAt(pgm_read_byte(&APPROACH[site][0]), pgm_read_byte(&APPROACH[site][1]),
                    site == 8 ? Direction::LEFT : Direction::UP);
            ok = previewField(site, bait);
            const uint8_t count = LureZone::boxOfferCount();
            for (uint8_t i = 0; ok && i < count; ++i) {
                ok &= LureStation::cursor() == i;
                menuEdge(DOWN_BUTTON);
            }
            ok &= LureStation::cursor() == 0;
            menuEdge(UP_BUTTON);
            ok &= LureStation::cursor() + 1 == count;
            menuEdge(B_BUTTON);
            ok &= !LureStation::openOverlay() && item::heldLure() == LureStation::LURE_NONE &&
                  lureCount(lure) == 1 && !journalCount() && !occupiedRecords();
            test.expectEqIdx(ok, true, F("field bait browse"), site * 2 + bait);
        }
    }

    const uint8_t sponge = 5;
    const uint8_t bell = 2;
    const uint8_t tooth = 18;
    StoreRecord catchRecord = {};
    freshBoot();
    addLure(sponge, 2);
    addLure(13, 1);
    placeAt(17, 74, Direction::UP);
    ok = keepField(0, 2, false, 1, true) && recordBelongsTo(0, 1, 4) &&
         storeRead(0, catchRecord) && catchRecord.id == 99 &&
         !lureCount(13) && lureCount(sponge) == 2;
    test.expectEq(ok, true, F("second bait spent"));
    pressA();
    ok = keepField(0, 3) && recordBelongsTo(1, 0, 4) && storeRead(1, catchRecord) &&
         catchRecord.id == 83 && lureCount(sponge) == 1 && !player.party[0].occupied();
    test.expectEq(ok, true, F("A2 fourth fish"));
    pressA();
    placeAt(26, 82, Direction::UP);
    ok = keepField(1) && recordBelongsTo(2, 2, 4) && !lureCount(sponge) &&
         !player.party[0].occupied();
    test.expectEq(ok, true, F("A2 fossil"));
    pressA();

    freshBoot();
    addLure(bell, 2);
    placeAt(125, 80, Direction::UP);
    ok = pressA() && LureZone::pickerOpen() && !LureZone::pickerCount() &&
         !occupiedRecords() && lureCount(bell) == 2;
    test.expectEq(ok, true, F("A7 fish missing lure"));
    menuEdge(B_BUTTON);
    addLure(sponge, 2);
    ok = keepField(2, 2) && recordBelongsTo(0, 3, 14) &&
         storeRead(0, catchRecord) && catchRecord.id == 18 && lureCount(sponge) == 1;
    test.expectEq(ok, true, F("A7 lake"));
    pressA();
    placeAt(118, 77, Direction::UP);
    ok = pressA() && LureZone::pickerOpen() && !LureZone::pickerCount();
    menuEdge(B_BUTTON);
    test.expectEq(ok && occupiedRecords() == 1, true, F("A7 fossil rejects Sponge"));
    addLure(tooth, 2);
    ok = keepField(3) && recordBelongsTo(1, 5, 14) && lureCount(tooth) == 1 &&
         !player.party[0].occupied() && occupiedRecords() == 2 && lureCount(sponge) == 1;
    test.expectEq(ok, true, F("A7 fossil min"));
    pressA();
    player.party[0].id = 0;
    player.party[0].level = 20;
    ok = keepField(3) && recordBelongsTo(2, 5, 16) && !lureCount(tooth) &&
         player.party[0].id == 0 && player.party[0].level == 20;
    test.expectEq(ok, true, F("A7 fossil max"));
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
    addLure(bell, 2);
    addLure(sponge, 1);
    placeAt(125, 80, Direction::UP);
    ok = keepField(2, 1, true) && filled && occupiedRecords() == STORE_CAPACITY &&
         lureCount(sponge) == 1 &&
         lureCount(bell) == 2 && journalCount() == 0;
    test.expectEq(ok, true, F("A7 fish full refund"));
    pressA();

    // --- JournalBlocked on authored fish source: exact lure restored, SAVE
    // drains, retry stores, and explicit SAVE/reload preserves record + bag.
    freshBoot();
    addLure(bell, 2);
    addLure(sponge, 1);
    StoreRecord pending = {};
    pending.id = 0;
    pending.exp = 27;
    pending.attackMask = 2;
    for (uint8_t i = 0; i < 16; ++i) storeWrite(i, pending);
    placeAt(125, 80, Direction::UP);
    ok = keepField(2, 1, true) && journalCount() == 16 && occupiedRecords() == 16 &&
         lureCount(sponge) == 1 &&
         lureCount(bell) == 2;
    test.expectEq(ok, true, F("A7 fish journal refund"));
    pressA(); // first refusal page
    pressA();
    ok = !dialogMenu.peek() && runSave() && journalCount() == 0;
    placeAt(125, 80, Direction::UP);
    ok &= keepField(2, 1) && recordBelongsTo(16, 3, 14) &&
          lureCount(sponge) == 0 &&
          lureCount(bell) == 2;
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
          lureCount(sponge) == 0 &&
          lureCount(bell) == 2 &&
          !player.party[0].occupied() && occupiedRecords() == 17 &&
          storeRead(16, restored) && speciesInRow(restored.id, 3) &&
          restored.exp == levelExpThreshold(14) &&
          restored.attackMask == readCreatureMask(restored.id);
    test.expectEq(ok, true, F("field reload persistence"));
}

} // namespace field_prod_detail
