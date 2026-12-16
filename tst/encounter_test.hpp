#pragma once

#include <cstring>

#include "test.hpp"
#include "../src/engine/world/Encounter.hpp"
#include "../src/engine/world/LureZone.hpp"
#include "../src/engine/world/LureStation.hpp"
#include "../src/engine/world/StepEvent.hpp"
#include "../src/engine/world/TilePropertyWindow.hpp"
#include "../src/engine/world/World.hpp"
#include "../src/engine/ModeState.hpp"
#include "../src/fxdata.h"
#include "../src/globals.hpp"
#include "../src/item/ItemIds.hpp"
#include "src/FXDataFake.hpp"
#include "src/WorldInteractionFake.hpp"

namespace worldMovementFake {
void reset();
void requestButtons(uint8_t buttons);
}

namespace encounter_test_detail {

uint8_t forcedRoll = 0;
uint8_t rngCalls = 0;
uint8_t lastLower = 0;
uint8_t lastUpper = 0;

// Mirrors the authored zone-0 tables: base wild mix plus four distinct
// lure-biased groups, all species below the 32-entry store.
constexpr uint8_t kFixtureTableCount = 5;
constexpr uint8_t kFixtureTables[kFixtureTableCount][Encounter::SLOT_COUNT] = {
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

void prepareFx(uint16_t chunkId, int8_t levelOffset = 0) {
    fxDataFake::dataBase = encounter_rows;
    std::memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::readCount = 0;
    const std::size_t row =
        static_cast<std::size_t>(chunkId) * Encounter::ROW_BYTES;
    for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
        fxDataFake::dataBytes[row + slot] = kFixtureTables[0][slot];
    }
    fxDataFake::dataBytes[row + Encounter::ROW_MIN_OFFSET] = 2;
    fxDataFake::dataBytes[row + Encounter::ROW_MAX_OFFSET] = 5;
    fxDataFake::dataBytes[row + Encounter::ROW_LEVEL_OFFSET] =
        static_cast<uint8_t>(levelOffset);
    fxDataFake::dataBytes[row + Encounter::ROW_PRESENT_OFFSET] = 1;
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
    cache[Encounter::ROW_MIN_OFFSET] = floor;
    cache[Encounter::ROW_MAX_OFFSET] = ceil;
    cache[Encounter::ROW_LEVEL_OFFSET] = static_cast<uint8_t>(offset);
    cache[Encounter::CACHE_VALID_OFFSET] = 1;
}

// Authored wild ground (maps/world_map.json + maps/tiles.tsx): grove cap
// x18-20/y4-6 and route tracks (16,9)/(17,9). The host test seeds the same
// property masks the packed map supplies so the real movement/step path runs
// without the cart; JS/device suites pin the packed map words.
bool authoredWildAt(int16_t x, int16_t y) {
    return (x >= 18 && x <= 20 && y >= 4 && y <= 6) ||
           ((x == 16 || x == 17) && y == 9);
}

uint8_t directionButton(Direction direction) {
    switch (direction) {
    case Direction::LEFT: return LEFT_BUTTON;
    case Direction::RIGHT: return RIGHT_BUTTON;
    case Direction::UP: return UP_BUTTON;
    case Direction::DOWN: return DOWN_BUTTON;
    }
    return 0;
}

// Install fixture encounter rows for every reachable authored chunk so chunk
// seam steps load a real zone row and preserve the lure/station path.
void prepareStoryFx() {
    fxDataFake::dataBase = encounter_rows;
    std::memset(fxDataFake::dataBytes, 0, sizeof(fxDataFake::dataBytes));
    fxDataFake::readCount = 0;
    const uint16_t chunks[] = {1, 2, 33, 34, 65, 66};
    for (uint8_t index = 0; index < sizeof(chunks) / sizeof(chunks[0]); ++index) {
        const std::size_t row =
            static_cast<std::size_t>(chunks[index]) * Encounter::ROW_BYTES;
        for (uint8_t slot = 0; slot < Encounter::SLOT_COUNT; ++slot) {
            fxDataFake::dataBytes[row + slot] = kFixtureTables[0][slot];
        }
        fxDataFake::dataBytes[row + Encounter::ROW_MIN_OFFSET] = 2;
        fxDataFake::dataBytes[row + Encounter::ROW_MAX_OFFSET] = 5;
        fxDataFake::dataBytes[row + Encounter::ROW_LEVEL_OFFSET] = 0;
        fxDataFake::dataBytes[row + Encounter::ROW_PRESENT_OFFSET] = 1;
    }
}

// Seed the 9x5 property window the render path would fill around the player
// tile: all authored ground is walkable, wild cells add encounter, and an
// optional block cell is a solid non-walkable tile.
void seedStoryWindow(WorldTransient &world, int16_t playerX, int16_t playerY,
                     int16_t blockX = -1, int16_t blockY = -1) {
    uint16_t cells[TilePropertyWindow::WINDOW_HEIGHT]
                  [TilePropertyWindow::WINDOW_WIDTH];
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        const int16_t y = static_cast<int16_t>(playerY - 2 + row);
        for (uint8_t col = 0; col < TilePropertyWindow::WINDOW_WIDTH; ++col) {
            const int16_t x = static_cast<int16_t>(playerX - 3 + col);
            if (x == blockX && y == blockY) {
                cells[row][col] = TileProps::packTile(2, 0);
            } else {
                const uint8_t properties = static_cast<uint8_t>(
                    TileProps::PROP_WALKABLE |
                    (authoredWildAt(x, y) ? TileProps::PROP_ENCOUNTER : 0));
                cells[row][col] = TileProps::packTile(1, properties);
            }
        }
    }
    TilePropertyWindow window(world.propertyWindow);
    window.begin(static_cast<int16_t>(playerX - 3),
                 static_cast<int16_t>(playerY - 2));
    for (uint8_t row = 0; row < TilePropertyWindow::WINDOW_HEIGHT; ++row) {
        window.writeRow(row, cells[row]);
    }
}

void armStationAndPlant() {
    plants = PlantGameState{};
    uint8_t stages[8] = {1, 0, 0, 0, 0, 0, 0, 0};
    plants.plantStages.restore(stages);
    plants.ticker = 0;
    LureStation::reset();
    LureStation::restore(
        static_cast<uint8_t>((0 << 5) | (item::lureId(0, 1) + 1)), 0);
}

void resetStoryWorld(uint8_t x, uint8_t y, bool fitParty) {
    gameState.state = GameState_t::WORLD;
    gameState.playerLocation = To1D(x, y);
    if (fitParty) prepareParty(9, 6, 0);
    else clearParty();
    prepareStoryFx();
    LureZone::clear();
    armStationAndPlant();
    dialogMenu.clear();
    worldInteractionFake::reset();
    worldMovementFake::reset();
    WorldEngine::init(worldState());
    WorldEngine::loadMap(worldState(), 0, 0);
    forcedRoll = 0;
    rngCalls = 0;
    lastLower = 0;
    lastUpper = 0;
    StepEventTest::setEncounterRng(forcedRng);
}

// Drive one manual tile through the real frame loop. The window is reseeded
// every frame like the render path; returns false when the step entered battle.
bool manualStoryStep(uint8_t &x, uint8_t &y, Direction direction,
                     int16_t blockX = -1, int16_t blockY = -1) {
    worldMovementFake::requestButtons(directionButton(direction));
    for (uint8_t frame = 0; frame < 16; ++frame) {
        seedStoryWindow(worldState(), x, y, blockX, blockY);
        WorldEngine::runMap(worldState());
        if (gameState.state != GameState_t::WORLD) return false;
    }
    const uint16_t location = gameState.playerLocation;
    x = static_cast<uint8_t>(location & 0xFF);
    y = static_cast<uint8_t>(location >> 8);
    return true;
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
        test.assert(Encounter::select(cache, party, forcedRng, decision), true,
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
    test.assert(Encounter::select(cache, party, forcedRng, decision), true,
                "negative offset clamps safely");
    test.assert(decision.level, static_cast<uint8_t>(2), "lower inclusive clamp");
    seedCache(cache, 20, 2, 8);
    test.assert(Encounter::select(cache, party, forcedRng, decision), true,
                "positive offset clamps safely");
    test.assert(decision.level, static_cast<uint8_t>(8), "upper inclusive clamp");

    cache[Encounter::CACHE_VALID_OFFSET] = 0;
    rngCalls = 0;
    test.assert(Encounter::select(cache, party, forcedRng, decision), false,
                "invalid cache skips without RNG");
    test.assert(rngCalls, static_cast<uint8_t>(0), "invalid cache has no roll");

    // Authored/packed validation rejects malformed spans and bounds before
    // shipping, so selection only refuses a wholly empty party; it must not roll.
    seedCache(cache, 0, 1, 31);
    for (uint8_t slot = 0; slot < PARTY_SIZE; ++slot) party[slot].level = 0;
    rngCalls = 0;
    test.assert(Encounter::select(cache, party, forcedRng, decision), false,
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
    test.assert(Encounter::select(cache, party, forcedRng, decision), true,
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
    test.assert(Encounter::load(cache, chunk), true, "zone table loads");

    Encounter::Decision decision = {};
    forcedRoll = 4;
    test.assert(Encounter::select(cache, party, forcedRng,                                   decision), true,
                "base selection selects the cached table");
    test.assert(decision.creatureId, kFixtureTables[0][4], "base selection uses table zero");

    suite.addTest(test);
}

void EncounterMovementTest(TestSuite &suite) {
    using namespace encounter_test_detail;
    Test test(__func__);

    // Safe step within a chunk that visibly contains wild grove ground: zero
    // encounter RNG; station and plant ticks still advance on that completed
    // manual step. Destination (17,5) is safe; (18..20,4..6) is wild in the
    // same chunk 34 and inside the 9x5 window.
    resetStoryWorld(16, 5, true);
    uint8_t x = 16, y = 5;
    forcedRoll = 0;
    test.assert(manualStoryStep(x, y, Direction::RIGHT), true,
                "safe step stays in world");
    test.assert(To1D(x, y), To1D(17, 5), "safe step lands on (17,5)");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "safe step in wild chunk uses zero encounter RNG");
    test.assert(Chunk::chunkOfLocation(To1D(17, 5)), static_cast<uint16_t>(34),
                "safe step stays in chunk 34");
    test.assert(plants.ticker, static_cast<uint8_t>(1),
                "safe step advances plant ticker");
    test.assert(plants.plantStages.getStage(FIRST_BETA_PLOT_INDEX),
                static_cast<uint8_t>(1), "safe step keeps planted planter");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(1),
                "safe step advances active station progress");

    // Safe chunk-seam step into chunk 66 from chunk 65: destination (16,8) is
    // safe bypass row 8 while tracked wild cells (16,9)/(17,9) share the chunk
    // and window. Zero RNG; ticks advance.
    resetStoryWorld(15, 8, true);
    x = 15;
    y = 8;
    forcedRoll = 0;
    test.assert(manualStoryStep(x, y, Direction::RIGHT), true,
                "safe seam step stays in world");
    test.assert(To1D(x, y), To1D(16, 8), "safe seam step lands on (16,8)");
    test.assert(Chunk::chunkOfLocation(To1D(15, 8)), static_cast<uint16_t>(65),
                "seam origin is chunk 65");
    test.assert(Chunk::chunkOfLocation(To1D(16, 8)), static_cast<uint16_t>(66),
                "seam destination is chunk 66");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "safe seam step uses zero encounter RNG");
    test.assert(plants.ticker, static_cast<uint8_t>(1),
                "safe seam step advances plant ticker");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(1),
                "safe seam step advances station progress");

    // Forced wild hit with a fit party on the grove cap cell: the gate's
    // ordinary roll (<10) enters battle, ticks advanced before the roll.
    resetStoryWorld(17, 5, true);
    x = 17;
    y = 5;
    forcedRoll = 0;
    test.assert(manualStoryStep(x, y, Direction::RIGHT), false,
                "wild step enters battle");
    test.assert(gameState.state, GameState_t::BATTLE,
                "wild grove step starts a wild battle");
    test.assert(gameState.playerLocation, To1D(18, 5),
                "wild step commits destination (18,5)");
    test.assert(rngCalls >= static_cast<uint8_t>(1), true,
                "wild hit consumes the encounter roll");
    test.assert(battleSession().isActive(), true, "wild battle session is active");
    test.assert(
        battleSession().state().active[static_cast<uint8_t>(battle::Side::Opponent)].id,
        static_cast<uint8_t>(0), "wild hit draws the authored base table slot");
    test.assert(plants.ticker, static_cast<uint8_t>(1),
                "wild step ticks plant before battle entry");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(1),
                "wild step advances station before battle entry");
    exitBattle();
    gameState.state = GameState_t::WORLD;

    // Same wild cell with roll 99 (>10) stays in world and consumes exactly
    // the gate roll; the original 10% eligible-step behavior is preserved.
    resetStoryWorld(17, 5, true);
    x = 17;
    y = 5;
    forcedRoll = 99;
    test.assert(manualStoryStep(x, y, Direction::RIGHT), true,
                "wild high roll stays in world");
    test.assert(To1D(x, y), To1D(18, 5), "wild high roll still moves");
    test.assert(gameState.state, GameState_t::WORLD,
                "wild high roll refuses battle");
    test.assert(rngCalls, static_cast<uint8_t>(1),
                "wild high roll performs one gate roll");
    test.assert(plants.ticker, static_cast<uint8_t>(1),
                "wild high roll still ticks plant");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(1),
                "wild high roll still advances station");

    // Forced hit on tracked sand across the chunk 65 -> 66 seam.
    resetStoryWorld(15, 9, true);
    x = 15;
    y = 9;
    forcedRoll = 0;
    test.assert(manualStoryStep(x, y, Direction::RIGHT), false,
                "track seam wild step enters battle");
    test.assert(gameState.playerLocation, To1D(16, 9),
                "track seam wild step commits (16,9)");
    test.assert(Chunk::chunkOfLocation(To1D(16, 9)), static_cast<uint16_t>(66),
                "track seam destination is chunk 66");
    test.assert(gameState.state, GameState_t::BATTLE,
                "track wild seam step starts battle");
    exitBattle();
    gameState.state = GameState_t::WORLD;

    // Empty party on wild ground: no encounter roll; ticks still advance.
    resetStoryWorld(17, 5, false);
    x = 17;
    y = 5;
    forcedRoll = 0;
    test.assert(manualStoryStep(x, y, Direction::RIGHT), true,
                "empty party wild step stays in world");
    test.assert(To1D(x, y), To1D(18, 5), "empty party wild step still moves");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "empty party consumes zero encounter rolls");
    test.assert(plants.ticker, static_cast<uint8_t>(1),
                "empty party wild step ticks plant");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(1),
                "empty party wild step advances station");

    // Blocked move: no step event, ticks or RNG. The destination east of
    // (17,5) is seeded non-walkable.
    resetStoryWorld(17, 5, true);
    x = 17;
    y = 5;
    forcedRoll = 0;
    worldMovementFake::requestButtons(RIGHT_BUTTON);
    for (uint8_t frame = 0; frame < 16; ++frame) {
        seedStoryWindow(worldState(), x, y, 18, 5);
        WorldEngine::runMap(worldState());
    }
    test.assert(To1D(x, y), To1D(17, 5), "blocked move does not change location");
    test.assert(gameState.playerLocation, To1D(17, 5),
                "blocked move leaves published location");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "blocked move performs zero encounter RNG");
    test.assert(plants.ticker, static_cast<uint8_t>(0),
                "blocked move performs no plant tick");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(0),
                "blocked move performs no station step");

    // Scripted move onto wild ground: the authored walk path suppresses
    // step effects and encounter rolls entirely, and never ticks the station.
    resetStoryWorld(17, 5, true);
    forcedRoll = 0;
    WorldEngine::queueScriptMove(worldState(), Direction::RIGHT, 1);
    for (uint8_t frame = 0; frame < 32 &&
         WorldEngine::scriptMoveStepsForTest() != 0; ++frame) {
        seedStoryWindow(worldState(), 17, 5);
        WorldEngine::runMap(worldState());
    }
    test.assert(gameState.playerLocation, To1D(18, 5),
                "scripted move lands on wild (18,5)");
    test.assert(gameState.state, GameState_t::WORLD,
                "scripted move onto wild never starts battle");
    test.assert(rngCalls, static_cast<uint8_t>(0),
                "scripted move consumes zero encounter RNG");
    test.assert(plants.ticker, static_cast<uint8_t>(0),
                "scripted move performs no plant tick");
    test.assert(LureStation::activeSteps(), static_cast<uint8_t>(0),
                "scripted move performs no station step");
    test.assert(WorldEngine::scriptMoveStepsForTest(), static_cast<uint8_t>(0),
                "scripted move clears its queue");

    // Restore shared globals so later suites see the same idle state.
    LureStation::reset();
    LureZone::clear();
    item::setHeldLure(LureStation::LURE_NONE);
    plants = PlantGameState{};
    player = Player();
    dialogMenu.clear();
    worldInteractionFake::reset();
    worldMovementFake::reset();
    gameState.state = GameState_t::WORLD;
    WorldEngine::init(worldState());
    StepEventTest::setEncounterRng(nullptr);
    suite.addTest(test);
}

void EncounterSuite(TestRunner &runner) {
    TestSuite suite("Wild encounter integration");
    EncounterDecisionTest(suite);
    EncounterLureSelectionTest(suite);
    EncounterWorldIntegrationTest(suite);
    EncounterMovementTest(suite);
    runner.addTestSuite(suite);
}
