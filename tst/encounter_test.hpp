#pragma once

#include <cstring>

#include "test.hpp"
#include "../src/engine/world/Encounter.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/StepEvent.hpp"
#include "../src/engine/world/TilePropertyWindow.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/fxdata.h"
#include "../src/globals.hpp"
#include "src/FXDataFake.hpp"

namespace encounter_test_detail {

uint8_t forcedRoll = 0;
uint8_t rngCalls = 0;
uint8_t lastLower = 0;
uint8_t lastUpper = 0;

// Mirrors the authored zone-0 tables: base wild mix plus four distinct
// lure-biased groups, all species below the 32-entry store.
constexpr uint8_t kFixtureTables[Encounter::TABLE_COUNT][Encounter::SLOT_COUNT] = {
    {0, 1, 2, 3, 4, 5, 6, 7, 8, 9},
    {10, 11, 12, 13, 14, 15, 16, 17, 18, 19},
    {20, 21, 22, 23, 24, 25, 26, 27, 28, 29},
    {30, 31, 0, 1, 2, 3, 4, 5, 6, 7},
    {8, 9, 10, 11, 12, 13, 14, 15, 16, 17}
};

uint8_t forcedRng(uint8_t lower, uint8_t upper) {
    ++rngCalls;
    lastLower = lower;
    lastUpper = upper;
    return forcedRoll;
}

void clearParty() {
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) {
        player.party[slot] = Creature();
        player.creatureHPs[slot] = 0;
    }
}

void prepareParty(uint8_t first, uint8_t second, uint8_t third) {
    clearParty();
    player.basic();
    player.party[0].level = first;
    player.party[1].level = second;
    player.party[2].level = third;
    player.creatureHPs[0] = player.party[0].hp;
    player.creatureHPs[1] = player.party[1].hp;
    player.creatureHPs[2] = player.party[2].hp;
}

void prepareFx(uint16_t chunkId, int8_t levelOffset = 0,
               uint8_t tableBase = 0,
               uint8_t tableCount = Encounter::TABLE_COUNT) {
    fxDataFake::dataBase = EncounterFXData::zoneDefs;
    std::memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::readCount = 0;
    const uint16_t zoneOffset = static_cast<uint16_t>(0);
    fxDataFake::dataBytes[zoneOffset] = static_cast<uint8_t>(chunkId);
    fxDataFake::dataBytes[zoneOffset + 1] = static_cast<uint8_t>(chunkId >> 8);
    fxDataFake::dataBytes[zoneOffset + 2] = tableBase;
    fxDataFake::dataBytes[zoneOffset + 3] = tableCount;
    fxDataFake::dataBytes[zoneOffset + 4] = 1;
    fxDataFake::dataBytes[zoneOffset + 5] = 1;
    fxDataFake::dataBytes[zoneOffset + 6] = 2;
    fxDataFake::dataBytes[zoneOffset + 7] = 3;
    fxDataFake::dataBytes[zoneOffset + 8] = 4;
    fxDataFake::dataBytes[zoneOffset + 9] = static_cast<uint8_t>(levelOffset);
    for (uint8_t zone = 1; zone < Encounter::ZONE_COUNT; ++zone) {
        const uint8_t offset = static_cast<uint8_t>(zone * Encounter::ZONE_BYTES);
        fxDataFake::dataBytes[offset] = 255;
        fxDataFake::dataBytes[offset + 1] = 255;
    }
    const uint8_t tableOffset = Encounter::ZONE_COUNT * Encounter::ZONE_BYTES;
    for (uint8_t table = 0; table < Encounter::TABLE_COUNT; ++table) {
        const uint8_t base = static_cast<uint8_t>(
            tableOffset + table * Encounter::TABLE_BYTES);
        for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
            fxDataFake::dataBytes[base + slot] = kFixtureTables[table][slot];
        }
        fxDataFake::dataBytes[base + Encounter::SLOT_COUNT] = 2;
        fxDataFake::dataBytes[base + Encounter::SLOT_COUNT + 1] = 5;
    }
}

void fillProperties(WorldTransient &world, uint8_t x, uint8_t y,
                    bool encounter) {
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];
    const uint8_t properties = static_cast<uint8_t>(
        TileProps::PROP_WALKABLE |
        (encounter ? TileProps::PROP_ENCOUNTER : 0));
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
            cells[row][col] = TileProps::packTile(1, properties);
        }
    }
    TilePropertyWindow window(world.propertyWindow);
    window.begin(0, 0);
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        window.writeRow(row, cells[row]);
    }
    (void)x;
    (void)y;
}

void prepareWorld(uint16_t location, bool encounter) {
    gameState.playerLocation = location;
    gameState.state = GameState_t::WORLD;
    prepareParty(9, 6, 0);
    prepareFx(Chunk::chunkOfLocation(location));
    LureZone::clear();
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    fillProperties(worldState(), static_cast<uint8_t>(location),
                   static_cast<uint8_t>(location >> 8), encounter);
    forcedRoll = 0;
    rngCalls = 0;
    lastLower = 0;
    lastUpper = 0;
    StepEventTest::setEncounterRng(forcedRng);
}

void seedCache(uint8_t *cache, int8_t offset, uint8_t floor, uint8_t ceil) {
    std::memset(cache, 0, Encounter::CACHE_BYTES);
    for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
        cache[slot] = slot;
    }
    cache[Encounter::SLOT_COUNT] = floor;
    cache[Encounter::SLOT_COUNT + 1] = ceil;
    cache[Encounter::CACHE_VALID_OFFSET] = 1;
    cache[Encounter::CACHE_TABLE_BASE_OFFSET] = 0;
    cache[Encounter::CACHE_TABLE_COUNT_OFFSET] = 1;
    cache[Encounter::CACHE_LEVEL_OFFSET] = static_cast<uint8_t>(offset);
    cache[Encounter::CACHE_TABLE_INDEX_OFFSET] = 0;
    cache[Encounter::CACHE_NIBBLES_OFFSET] = 0x21;
    cache[Encounter::CACHE_NIBBLES_OFFSET + 1] = 0x43;
}

} // namespace encounter_test_detail

void EncounterDecisionTest(TestSuite &suite) {
    using namespace encounter_test_detail;
    Test test(__func__);
    Creature party[PARTY_SIZE] = {};
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) {
        party[slot].level = 0;
    }
    party[0].level = 9;
    party[1].level = 6;
    test.assert(Encounter::partyAverageLevel(party), static_cast<uint8_t>(7),
                "average counts occupied slots only");

    uint8_t cache[Encounter::CACHE_BYTES];
    seedCache(cache, 0, 2, 8);
    Encounter::Decision decision = {};
    rngCalls = 0;
    for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
        forcedRoll = slot;
        test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), true,
                    "injected roll selects a valid table slot");
        test.assert(decision.slot, slot, "injected roll reaches its table slot");
        test.assert(decision.creatureId, slot, "selected slot supplies creature ID");
        test.assert(decision.level, static_cast<uint8_t>(7), "ordinary level");
    }
    test.assert(rngCalls, static_cast<uint8_t>(Encounter::SLOT_COUNT),
                "one injected RNG call per table slot");
    test.assert(lastLower, static_cast<uint8_t>(0), "RNG lower bound");
    test.assert(lastUpper, static_cast<uint8_t>(9), "RNG inclusive upper bound");

    seedCache(cache, -20, 2, 8);
    forcedRoll = 0;
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), true,
                "negative offset clamps safely");
    test.assert(decision.level, static_cast<uint8_t>(2), "lower inclusive clamp");
    seedCache(cache, 20, 2, 8);
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), true,
                "positive offset clamps safely");
    test.assert(decision.level, static_cast<uint8_t>(8), "upper inclusive clamp");

    cache[Encounter::CACHE_VALID_OFFSET] = 0;
    rngCalls = 0;
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), false,
                "invalid cache skips without RNG");
    test.assert(rngCalls, static_cast<uint8_t>(0), "invalid cache has no roll");

    seedCache(cache, 0, 1, 31);
    cache[4] = 32;
    forcedRoll = 4;
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), false,
                "invalid creature ID skips safely");

    // Authored/packed validation rejects malformed spans and bounds before
    // shipping, so selection only refuses a wholly empty party; it must not roll.
    seedCache(cache, 0, 1, 31);
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) party[slot].level = 0;
    rngCalls = 0;
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), false,
                "empty party has no encounter");
    test.assert(rngCalls, static_cast<uint8_t>(0), "empty party has no roll");

    // Lone valid species 0 at level 3 averages 3 (species 0 is a real
    // member, never a vacancy) and encounters at that average.
    party[0].id = 0;
    party[0].level = 3;
    party[1].clearVacancy();
    party[2].clearVacancy();
    test.assert(Encounter::partyAverageLevel(party), static_cast<uint8_t>(3),
                "lone species 0 level 3 averages 3");
    seedCache(cache, 0, 1, 31);
    forcedRoll = 0;
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET, decision), true,
                "lone species 0 can encounter");
    test.assert(decision.level, static_cast<uint8_t>(3),
                "lone species 0 encounters at level 3");

    // Middle vacancy: occupied levels 4 and 2 average 3, the vacant slot
    // contributes nothing (no phantom member, no species-255 lookup).
    party[0].id = 3;
    party[0].level = 4;
    party[1].clearVacancy();
    party[2].id = 6;
    party[2].level = 2;
    test.assert(Encounter::partyAverageLevel(party), static_cast<uint8_t>(3),
                "gap party averages occupied levels only");

    suite.addTest(test);
}

void EncounterWorldIntegrationTest(TestSuite &suite) {
    using namespace encounter_test_detail;
    Test test(__func__);
    const uint16_t tile = 0x0203;
    prepareWorld(tile, false);
    const uint32_t readsAfterLoad = fxDataFake::readCount;
    onStep(tile);
    test.assert(gameState.state, GameState_t::WORLD,
                "ordinary destination without encounter property stays in world");
    test.assert(rngCalls, static_cast<uint8_t>(0), "non-encounter tile does not roll");
    test.assert(fxDataFake::readCount, readsAfterLoad,
                "step hook performs no FX reads");

    prepareWorld(tile, true);
    const uint32_t readsBeforeStep = fxDataFake::readCount;
    forcedRoll = 9;
    onStep(tile);
    test.assert(gameState.state, GameState_t::BATTLE,
                "tagged destination enters battle");
    test.assert(battleSession().isActive(), true, "battle session is active");
    test.assert(battleSession().state().active[static_cast<uint8_t>(battle::Side::Opponent)].id,
                static_cast<uint8_t>(9), "battle receives slot-nine creature");
    test.assert(battleSession().state().active[static_cast<uint8_t>(battle::Side::Opponent)].level,
                static_cast<uint8_t>(5),
                "battle receives occupied average clamped to the table ceil");
    test.assert(battleSession().state().active[static_cast<uint8_t>(battle::Side::Player)].id,
                player.party[0].id, "battle entry binds persistent player party");
    // P05: an ordinary wild battle is gather-eligible with no active zone;
    // the foe draw pair (read at entry) decides the GATHER row, not zone
    // state, and ordinary entries carry no gauge tier rate.
    test.assert(battleSession().state().gatherable, true,
                "inert zone enters a gather-eligible ordinary wild battle");
    test.assert(battleSession().state().gather.tierRate, static_cast<uint8_t>(0),
                "ordinary entry carries no gather rate");
    // P04: entry additionally reads the foe's resident draw pair exactly once.
    test.assert(fxDataFake::readCount, readsBeforeStep + 1,
                "battle entry reads only the resident draw pair");
    const uint8_t callsAfterEntry = rngCalls;
    onStep(tile);
    test.assert(rngCalls, callsAfterEntry,
                "battle state prevents duplicate encounter entry");

    // P05: a deposited lure changes nothing about ordinary entry -- the
    // same encounter is gather-eligible at tier rate zero after either
    // tier's deposit (zone state no longer snapshots into the battle).
    exitBattle();
    gameState.state = GameState_t::WORLD;
    prepareWorld(tile, true);
    LureZone::deposit(LureZone::lureId(0, 0));
    forcedRoll = 9;
    onStep(tile);
    test.assert(battleSession().state().gatherable, true,
                "active tier-zero lure enters a gatherable battle");
    test.assert(battleSession().state().gather.tierRate, static_cast<uint8_t>(0),
                "tier-zero deposit carries no ordinary gather rate (P05)");

    exitBattle();
    gameState.state = GameState_t::WORLD;
    prepareWorld(tile, true);
    LureZone::deposit(LureZone::lureId(0, 1));
    forcedRoll = 9;
    onStep(tile);
    test.assert(battleSession().state().gatherable, true,
                "active tier-one lure enters a gatherable battle");
    test.assert(battleSession().state().gather.tierRate, static_cast<uint8_t>(0),
                "tier-one deposit carries no ordinary gather rate (P05)");
    exitBattle();

    // Empty party: the step guard refuses before any encounter roll.
    prepareWorld(tile, true);
    clearParty();
    forcedRoll = 0;
    onStep(tile);
    test.assert(gameState.state, GameState_t::WORLD,
                "empty party cannot enter a random encounter");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "empty party consumes no encounter roll");

    // All-fainted party: occupied but nobody can fight, still no roll.
    prepareWorld(tile, true);
    for (uint8_t i = 0; i < PARTY_SIZE; ++i) player.creatureHPs[i] = 0;
    forcedRoll = 0;
    onStep(tile);
    test.assert(gameState.state, GameState_t::WORLD,
                "all-fainted party cannot enter a random encounter");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "all-fainted party consumes no encounter roll");

    // Lone species 0 at level 3 enters at average level 3.
    prepareWorld(tile, true);
    clearParty();
    player.loadCreature(0, 0);
    player.party[0].level = 3;
    player.creatureHPs[0] = player.party[0].hp;
    forcedRoll = 0;
    onStep(tile);
    test.assert(gameState.state, GameState_t::BATTLE,
                "lone species 0 enters battle");
    test.assert(battleSession().state().active[static_cast<uint8_t>(battle::Side::Player)].id,
                static_cast<uint8_t>(0), "lone species 0 leads the battle");
    test.assert(battleSession().state().active[static_cast<uint8_t>(battle::Side::Opponent)].level,
                static_cast<uint8_t>(3), "lone species 0 meets a level-3 foe");
    exitBattle();
    gameState.state = GameState_t::WORLD;

    suite.addTest(test);
}

void EncounterLureSelectionTest(TestSuite &suite) {
    using namespace encounter_test_detail;
    Test test(__func__);
    Creature party[PARTY_SIZE] = {};
    party[0].level = 9;
    party[1].level = 6;
    party[2].level = 0;

    const uint16_t chunk = Chunk::chunkOfLocation(0x0203);
    prepareFx(chunk);
    uint8_t cache[Encounter::CACHE_BYTES];
    test.assert(Encounter::load(cache, chunk), true, "lure zone table loads");

    Encounter::Decision decision = {};
    forcedRoll = 4;
    test.assert(Encounter::select(cache, party, forcedRng, Encounter::INERT_OFFSET,
                                  decision), true,
                "inert lure selects the base table");
    test.assert(decision.creatureId, kFixtureTables[0][4], "inert lure uses table zero");

    for (uint8_t lure = 0; lure < Encounter::NIBBLE_COUNT; ++lure) {
        const uint8_t table = static_cast<uint8_t>(lure + 1);
        forcedRoll = 0;
        test.assert(Encounter::select(cache, party, forcedRng, lure, decision), true,
                    "active lure selects its biased table");
        test.assert(decision.creatureId, kFixtureTables[table][0],
                    "lure type maps through its nibble");
    }

    suite.addTest(test);
}

void EncounterSuite(TestRunner &runner) {
    TestSuite suite("Wild encounter integration");
    EncounterDecisionTest(suite);
    EncounterLureSelectionTest(suite);
    EncounterWorldIntegrationTest(suite);
    runner.addTestSuite(suite);
}
